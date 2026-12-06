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
#endif
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.DomEngine;
import ClaFi.Core.Dom_StdSerializers;
import ClaFi.Core.Foundation;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Timer;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFiApps
{
    using namespace ClaFi;
    using Clock = std::chrono::steady_clock;

    struct PlaybackClock::Timer
    {
        Timer(FormBase&, std::function<void()>);
        ~Timer();
        void followRate(AppContext&);
        void arm();
        void tickIfDue();
        void stop();
#ifdef _WIN32
        static void CALLBACK ready(PTP_CALLBACK_INSTANCE, void* data, PTP_WAIT, TP_WAIT_RESULT);
        static LRESULT CALLBACK message(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
        HWND window{};
        HANDLE timer{};
        PTP_WAIT wait{};
        std::atomic_bool frameDue{};
#endif
        UiTimer fallback;
        ScopedEventConnection limitChange;
        std::function<void()> tick;
        Clock::duration period{};
        Clock::time_point deadline{};
        bool running{};
    };

    PlaybackClock::Timer::Timer(FormBase& form, std::function<void()> handler)
        : tick{ std::move(handler) }
    {
        fallback.onTick([this](TimerEvent&) {
            tickIfDue();
            arm();
        });
        AppContext& context = form.appContext();
        const auto follow = [this, &context](Dom::ChangeEvent&) { followRate(context); };
        limitChange = ScopedEventConnection{ context.frameLimit()->connectEvent(follow) };
        followRate(context);
#ifdef _WIN32
        window = static_cast<PlatformImplementation::Windows::FormWindow&>(form.window()).handle();
        timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
            TIMER_MODIFY_STATE | SYNCHRONIZE);
        if (!timer)
            timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
        if (timer && SetWindowSubclass(window, message, reinterpret_cast<UINT_PTR>(this),
            reinterpret_cast<DWORD_PTR>(this)))
            wait = CreateThreadpoolWait(ready, this, nullptr);
#endif
    }

    PlaybackClock::Timer::~Timer()
    {
        stop();
#ifdef _WIN32
        if (wait)
            CloseThreadpoolWait(wait);
        if (timer)
            CloseHandle(timer);
        if (IsWindow(window))
            RemoveWindowSubclass(window, message, reinterpret_cast<UINT_PTR>(this));
#endif
    }

#ifdef _WIN32
    void CALLBACK PlaybackClock::Timer::ready(PTP_CALLBACK_INSTANCE, void* data, PTP_WAIT, TP_WAIT_RESULT)
    {
        auto& clock = *static_cast<Timer*>(data);
        clock.frameDue.store(true);
        ::InvalidateRect(clock.window, nullptr, FALSE);
    }

    LRESULT CALLBACK PlaybackClock::Timer::message(HWND window, UINT msg, WPARAM wParam, LPARAM lParam,
        UINT_PTR, DWORD_PTR data)
    {
        auto& clock = *reinterpret_cast<Timer*>(data);
        if (msg == WM_NCDESTROY)
        {
            clock.stop();
            clock.window = nullptr;
        }
        // Windows delivers queued input before WM_PAINT. Rearm after drawing so a slow frame
        // leaves its missed deadlines behind when control returns to the message loop.
        if (msg == WM_PAINT && clock.frameDue.exchange(false))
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
        if (wait)
        {
            SetThreadpoolWait(wait, nullptr, nullptr);
            WaitForThreadpoolWaitCallbacks(wait, TRUE);
            CancelWaitableTimer(timer);
            frameDue.store(false);
        }
#endif
    }

    void PlaybackClock::Timer::followRate(AppContext& context)
    {
        const bool resume = running;
        stop();
        const double fps = context.playbackFrameRate();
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
            fallback.start(MilliSeconds{ 0 });
            return;
        }
        const Clock::time_point now = Clock::now();
        if (deadline <= now)
            deadline += (1 + (now - deadline) / period) * period;
        const Clock::duration delay = deadline - now;
#ifdef _WIN32
        if (wait)
        {
            using Tick = std::chrono::duration<LONGLONG, std::ratio<1, 10000000>>;
            LARGE_INTEGER due{};
            due.QuadPart = -std::max<LONGLONG>(1, std::chrono::ceil<Tick>(delay).count());
            if (SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE))
            {
                SetThreadpoolWait(wait, timer, nullptr);
                return;
            }
        }
#endif
        fallback.start(MilliSeconds{ static_cast<unsigned>(std::chrono::ceil<std::chrono::milliseconds>(delay).count()) });
    }

    void PlaybackClock::Timer::tickIfDue()
    {
        if (!running)
            return;
        const auto now = Clock::now();
        if (period == Clock::duration::zero() || now >= deadline)
        {
            if (period > Clock::duration::zero())
                deadline += (1 + (now - deadline) / period) * period;
            tick();
        }
    }

    PlaybackClock::PlaybackClock(FormBase& form, std::function<void()> tick)
        : m_timer{ std::make_unique<Timer>(form, std::move(tick)) }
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
