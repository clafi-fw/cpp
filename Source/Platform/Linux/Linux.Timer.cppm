module;
#include <sys/eventfd.h>
#include <unistd.h>
export module ClaFi.Platform.Linux.Timer;

import ClaFi.Platform.Linux.Diagnostic;

import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Timer;
import ClaFi.StdLib;

namespace ClaFi::PlatformImplementation::Linux
{
    struct ScheduledTimer
    {
        const void* owner;
        std::chrono::steady_clock::time_point targetTime;
        std::function<void()> fire;
    };

    // Where every UiTimer ticks on Linux. See Platform#timermanager-linux
    export class TimerManager
    {
    public:
        TimerManager();
        ~TimerManager();
        TimerManager(const TimerManager&) = delete;
        TimerManager& operator=(const TimerManager&) = delete;
        // **The one standing**, or null while the platform holds none. A UiTimer sits below every
        // context - the animation controller's, a directory watcher's, a control's - so the two
        // hooks in Linux.Timer.cpp reach the manager through this and nothing else; the manager
        // sets it as it is built and clears it as it goes. The platform stands before anything
        // that owns a UiTimer and after it - see Application - so a hook finding none is a
        // broken order.
        [[nodiscard]] static TimerManager* standing() { return s_standing; }
        void schedule(UiTimer*, MilliSeconds);
        void scheduleAt(const void* owner, std::chrono::steady_clock::time_point deadline, std::function<void()> fire);
        void cancel(const void* owner);
        void cancel(UiTimer* timer) { cancel(static_cast<const void*>(timer)); }
        void dispatchPending();
        [[nodiscard]] int eventFd() const { return m_eventFd; }
    private:
        void threadLoop();
        void cancelInternal(const void* owner);
        [[nodiscard]] std::function<void()> takeFiredTimer();
    private:
        inline static TimerManager* s_standing{ nullptr };
        int m_eventFd{ -1 };
        std::thread m_thread;
        std::mutex m_mutex;
        std::condition_variable m_cv;
        bool m_running{ true };
        std::vector<ScheduledTimer> m_timers;
        std::vector<ScheduledTimer> m_firedTimers;
    };
}

namespace ClaFi::PlatformImplementation::Linux
{
    TimerManager::TimerManager()
    {
        m_eventFd = ::eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
        check(m_eventFd != -1);
        m_thread = std::thread{ [this]() {
            threadLoop();
        } };
        s_standing = this;
    }

    TimerManager::~TimerManager()
    {
        s_standing = nullptr;
        {
            std::lock_guard<std::mutex> lock{ m_mutex };
            m_running = false;
        }
        m_cv.notify_one();
        if (m_thread.joinable())
        {
            m_thread.join();
        }
        if (m_eventFd != -1)
        {
            ::close(m_eventFd);
        }
    }

    void TimerManager::schedule(UiTimer* timer, MilliSeconds delay)
    {
        // A zero delay means "as often as the loop allows", and it has to be given a floor.
        // The framework asks for one - k_animationTimerInterval is 0ms - and on Windows that
        // is answered by SetTimer, which clamps to USER_TIMER_MINIMUM and delivers WM_TIMER
        // as a synthesised low-priority message that is coalesced and never generated while
        // input is pending. The effective rate is around 100Hz.
        //
        // An eventfd has no such manners. Taken literally, zero re-arms the moment it fires:
        // poll returns immediately, the animation ticks, the timer is restarted with zero,
        // and the loop runs at whatever the CPU manages - tens of thousands of frames, almost
        // all of them advancing nothing, because AnimationController::timerTick skips any
        // animation less than a millisecond old. Same clamp, same reason.
        constexpr std::uint32_t k_minimumDelayMs = 10;

        scheduleAt(timer, std::chrono::steady_clock::now()
            + std::chrono::milliseconds(std::max(delay.value, k_minimumDelayMs)), [timer]() {
                timer->fire();
            });
    }

    void TimerManager::scheduleAt(const void* owner, const std::chrono::steady_clock::time_point deadline,
        std::function<void()> fire)
    {
        std::lock_guard<std::mutex> lock{ m_mutex };
        cancelInternal(owner);
        auto it = std::upper_bound(m_timers.begin(), m_timers.end(), deadline,
            [](std::chrono::steady_clock::time_point val, const ScheduledTimer& item) {
                return val < item.targetTime;
            });

        m_timers.insert(it, ScheduledTimer{ owner, deadline, std::move(fire) });
        m_cv.notify_one();
    }

    void TimerManager::cancel(const void* owner)
    {
        std::lock_guard<std::mutex> lock{ m_mutex };
        cancelInternal(owner);
    }

    // **One at a time, each taken just before it fires.** A handler may run a loop of its own -
    // a menu opening a list beside a line - and the timers still waiting are on the shared list,
    // where that loop's dispatch fires them. Taken whole up front, they would wait for the inner
    // loop to end: the window's repaint timer among them, and the window would stand still.
    void TimerManager::dispatchPending()
    {
        std::uint64_t counter = 0;
        ::read(m_eventFd, &counter, sizeof(counter));

        while (auto fire = takeFiredTimer())
        {
            fire();
        }
    }

    void TimerManager::threadLoop()
    {
        std::unique_lock<std::mutex> lock{ m_mutex };
        while (m_running)
        {
            if (m_timers.empty())
            {
                m_cv.wait(lock);
            }
            else
            {
                auto now = std::chrono::steady_clock::now();
                auto nextExpireTime = m_timers.front().targetTime;

                if (now >= nextExpireTime)
                {
                    m_firedTimers.push_back(std::move(m_timers.front()));
                    m_timers.erase(m_timers.begin());

                    std::uint64_t counter = 1;
                    ::write(m_eventFd, &counter, sizeof(counter));
                }
                else
                {
                    m_cv.wait_until(lock, nextExpireTime);
                }
            }
        }
    }

    void TimerManager::cancelInternal(const void* owner)
    {
        const auto matches = [owner](const ScheduledTimer& item) {
            return item.owner == owner;
        };
        std::erase_if(m_timers, matches);
        std::erase_if(m_firedTimers, matches);
    }

    // **What is left stays signaled**, so a loop the next handler runs wakes for it.
    std::function<void()> TimerManager::takeFiredTimer()
    {
        std::lock_guard<std::mutex> lock{ m_mutex };
        if (m_firedTimers.empty())
        {
            return {};
        }
        auto fire = std::move(m_firedTimers.front().fire);
        m_firedTimers.erase(m_firedTimers.begin());
        if (!m_firedTimers.empty())
        {
            std::uint64_t counter = 1;
            ::write(m_eventFd, &counter, sizeof(counter));
        }
        return fire;
    }
}
