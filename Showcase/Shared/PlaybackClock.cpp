module;
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <commctrl.h>
#pragma comment(lib, "comctl32.lib")
#endif

module ClaFiApps.PlaybackClock;

#ifdef _WIN32
import ClaFi.Platform.Windows.FormWindow;
#else
import ClaFi.Platform.Wayland.Window;
#endif
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.DomEngine;
import ClaFi.Core.Dom_StdSerializers;
import ClaFi.Core.Foundation;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Timer;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFiApps
{
    using namespace ClaFi;
    using Clock = std::chrono::steady_clock;

#ifdef _WIN32
    struct WindowsFrameTimer::State
    {
        ~State();
        void cancel();
        static void CALLBACK ready(PTP_CALLBACK_INSTANCE, void* data, PTP_WAIT, TP_WAIT_RESULT);

        HWND window{};
        HANDLE timer{};
        PTP_WAIT wait{};
        std::atomic_bool frameDue{};
    };

    WindowsFrameTimer::State::~State()
    {
        cancel();
        if (wait)
            CloseThreadpoolWait(wait);
        if (timer)
            CloseHandle(timer);
    }

    void WindowsFrameTimer::State::cancel()
    {
        if (!wait)
            return;

        SetThreadpoolWait(wait, nullptr, nullptr);
        WaitForThreadpoolWaitCallbacks(wait, TRUE);
        CancelWaitableTimer(timer);
        frameDue.store(false);
    }

    void CALLBACK WindowsFrameTimer::State::ready(PTP_CALLBACK_INSTANCE, void* data,
        PTP_WAIT, TP_WAIT_RESULT)
    {
        auto& state = *static_cast<State*>(data);
        state.frameDue.store(true);
        ::InvalidateRect(state.window, nullptr, FALSE);
    }

    WindowsFrameTimer::WindowsFrameTimer() = default;
    WindowsFrameTimer::~WindowsFrameTimer() = default;

    std::error_code WindowsFrameTimer::open(FormBase& form, const Retry retry)
    {
        close();
        auto state = std::make_unique<State>();
        state->window = static_cast<PlatformImplementation::Windows::FormWindow&>(
            form.window()).handle();
        constexpr DWORD access = TIMER_MODIFY_STATE | SYNCHRONIZE;
        state->timer = CreateWaitableTimerExW(nullptr, nullptr,
            CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, access);
        if (!state->timer)
        {
            const std::error_code error = lastWindowsError();
            if (retry == Retry::OnAnyFailure)
            {
                state->timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
            }
            else if (error.value() == ERROR_INVALID_PARAMETER)
            {
                state->timer = CreateWaitableTimerExW(nullptr, nullptr, 0, access);
            }
            else
            {
                return error;
            }

            if (!state->timer)
            {
                return lastWindowsError();
            }
        }

        state->wait = CreateThreadpoolWait(State::ready, state.get(), nullptr);
        if (!state->wait)
            return lastWindowsError();

        m_state = std::move(state);
        return {};
    }

    std::error_code WindowsFrameTimer::arm(const Clock::duration delay)
    {
        if (!m_state)
            return std::make_error_code(std::errc::bad_file_descriptor);

        using Tick = std::chrono::duration<LONGLONG, std::ratio<1, 10'000'000>>;
        LARGE_INTEGER due{};
        due.QuadPart = -std::max<LONGLONG>(1, std::chrono::ceil<Tick>(delay).count());
        if (!SetWaitableTimer(m_state->timer, &due, 0, nullptr, nullptr, FALSE))
            return lastWindowsError();

        SetThreadpoolWait(m_state->wait, m_state->timer, nullptr);
        return {};
    }

    bool WindowsFrameTimer::takeFrame()
    {
        return m_state && m_state->frameDue.exchange(false);
    }

    void WindowsFrameTimer::cancel()
    {
        if (m_state)
            m_state->cancel();
    }

    void WindowsFrameTimer::close()
    {
        m_state.reset();
    }
#endif

    struct PlaybackClock::Timer
    {
        Timer(FormBase&, std::function<void()>, PlaybackDisplay);
        ~Timer();
        void followRate();
        void followDisplay(bool force);
        void arm();
        void tickIfDue();
        void stop();
#ifdef _WIN32
        static LRESULT CALLBACK message(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
        HMONITOR monitor{};
        HWND window{};
        WindowsFrameTimer frameTimer;
#else
        double lastRefreshHz{ -1.0 };
#endif
        FormBase& form;
        const PlaybackDisplay display;
        UiTimer fallback;
        ScopedEventConnection limitChange;
        ScopedEventConnection displayChange;
        std::function<void()> tick;
        Clock::duration period{};
        Clock::time_point deadline{};
        bool running{};
    };

    PlaybackClock::Timer::Timer(FormBase& owner, std::function<void()> handler, PlaybackDisplay source)
        :
        form{ owner },
        display{ source },
        tick{ std::move(handler) }
    {
        fallback.onTick([this](TimerEvent&) {
            tickIfDue();
            arm();
        });
        AppContext& context = form.appContext();
        if (auto* limit = context.frameLimit())
        {
            limitChange = limit->onChange(this, &Timer::followRate);
            displayChange = context.events().connect(
                [this, limit](PlaybackDisplayRateChangeEvent&) {
                    if (!AppContext::validFrameRate(limit->get()))
                        followRate();
                });
        }
#ifdef _WIN32
        window = static_cast<PlatformImplementation::Windows::FormWindow&>(form.window()).handle();
        if (SetWindowSubclass(window, message, reinterpret_cast<UINT_PTR>(this),
            reinterpret_cast<DWORD_PTR>(this)))
        {
            // An unavailable frame timer falls back to the UI timer in arm().
            (void)frameTimer.open(form, WindowsFrameTimer::Retry::OnAnyFailure);
        }
#endif
        followDisplay(true);
        followRate();
    }

    PlaybackClock::Timer::~Timer()
    {
        stop();
#ifdef _WIN32
        if (IsWindow(window))
            RemoveWindowSubclass(window, message, reinterpret_cast<UINT_PTR>(this));
#endif
    }

#ifdef _WIN32
    LRESULT CALLBACK PlaybackClock::Timer::message(HWND window, UINT msg, WPARAM wParam, LPARAM lParam,
        UINT_PTR, DWORD_PTR data)
    {
        auto& clock = *reinterpret_cast<Timer*>(data);
        if (msg == WM_WINDOWPOSCHANGED || msg == WM_DISPLAYCHANGE || msg == WM_DEVICECHANGE)
            clock.followDisplay(msg != WM_WINDOWPOSCHANGED);
        if (msg == WM_NCDESTROY)
        {
            clock.stop();
            clock.window = nullptr;
        }
        // Windows delivers queued input before WM_PAINT. Rearm after drawing so a slow frame
        // leaves its missed deadlines behind when control returns to the message loop.
        if (msg == WM_PAINT && clock.frameTimer.takeFrame())
        {
            clock.tickIfDue();
            const LRESULT result = DefSubclassProc(window, msg, wParam, lParam);
            clock.arm();
            return result;
        }
        return DefSubclassProc(window, msg, wParam, lParam);
    }
#endif

    void PlaybackClock::Timer::stop()
    {
        running = false;
        fallback.stop();
#ifdef _WIN32
        frameTimer.cancel();
#endif
    }

    void PlaybackClock::Timer::followDisplay(bool force)
    {
        if (display != PlaybackDisplay::FormWindow)
            return;
#ifdef _WIN32
        const HMONITOR current = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
        if (!force && current == monitor)
            return;
        monitor = current;
        std::error_code error{};
        const PlatformImplementation::Windows::DisplayInfo info =
            PlatformImplementation::Windows::displayInfo(monitor, error);
        form.appContext().setPlaybackDisplaySize(info.bounds.dimensions());
        form.appContext().setPlaybackDisplayRate(info.refreshHz);
#else
        const auto [size, hz] = static_cast<PlatformImplementation::Wayland::Window&>(form.window()).outputMode();
        form.appContext().setPlaybackDisplaySize(size);
        if (!force && hz == lastRefreshHz)
            return;
        lastRefreshHz = hz;
        form.appContext().setPlaybackDisplayRate(hz);
#endif
    }

    void PlaybackClock::Timer::followRate()
    {
        const bool resume = running;
        stop();
        const double fps = form.appContext().playbackFrameRate();
        period = fps > 0.0
            ? std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>{ 1.0 / fps })
            : Clock::duration::zero();
        if (resume)
        {
            running = true;
            deadline = Clock::now();
            arm();
        }
    }

    void PlaybackClock::Timer::arm()
    {
        if (!running)
            return;
        if (period == Clock::duration::zero())
        {
            fallback.post();
            return;
        }
        const Clock::time_point now = Clock::now();
        if (deadline <= now)
            deadline += (1 + (now - deadline) / period) * period;
        const Clock::duration delay = deadline - now;
#ifdef _WIN32
        if (!frameTimer.arm(delay))
            return;
#endif
        fallback.start(MilliSeconds{ static_cast<unsigned>(std::chrono::ceil<std::chrono::milliseconds>(delay).count()) });
    }

    void PlaybackClock::Timer::tickIfDue()
    {
        if (!running)
            return;
#ifndef _WIN32
        followDisplay(false);
#endif
        const auto now = Clock::now();
        if (period == Clock::duration::zero() || now >= deadline)
        {
            if (period > Clock::duration::zero())
                deadline += (1 + (now - deadline) / period) * period;
            tick();
        }
    }

    PlaybackClock::PlaybackClock(FormBase& form, std::function<void()> tick, PlaybackDisplay display)
        :
        m_timer{ std::make_unique<Timer>(form, std::move(tick), display) }
    {
    }

    PlaybackClock::~PlaybackClock() = default;

    void PlaybackClock::start()
    {
        m_timer->running = true;
        m_timer->deadline = Clock::now();
        m_timer->tickIfDue();
        m_timer->arm();
    }

    void PlaybackClock::stop()
    {
        m_timer->stop();
    }

    bool PlaybackClock::active() const
    {
        return m_timer->running;
    }
}
