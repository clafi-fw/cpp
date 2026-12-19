module;
#include "EventBindings.h"

export module ClaFi.Core.System.Timer;

import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi
{
    export class UiTimer;

    /// @brief The timer elapsed. sender() is the timer, so one handler can serve several.
    export class TimerEvent : public EventOf<UiTimer>
    {
    public:
        using EventOf<UiTimer>::EventOf;
    };
}

export namespace ClaFi::PlatformTimer
{
    void start(UiTimer* timer, MilliSeconds delay);
    void stop(UiTimer* timer);

    template<typename Manager>
    [[nodiscard]] Manager& standingManager()
    {
        Manager* manager = Manager::standing();
        if (!manager)
            noReach("PlatformTimer: no timer manager stands - a UiTimer outlives the platform");
        return *manager;
    }
}

namespace ClaFi
{
    // A timer that never ticks while user input is still being delivered. See UI-Types
    export class UiTimer : public EventComponent
    {
    public:
        // Takes the same handler pack every emitter does, so a timer can carry more than one
        // listener and each can disconnect. UiTimer{} with no handler is valid: connect later.
        template <typename... Args>
            requires NotSelfCopy<UiTimer, Args...>
        explicit UiTimer(const Args&... args)
            :
            EventComponent{ args... }
        {
        }
        ~UiTimer();
    public:
        DECLARE_EVENT(TimerEvent, OnTick, onTick)
    public:
        void start(MilliSeconds);
        void startIfIdle(MilliSeconds delay) { schedule(delay, true); }
        // Restarts the timer with zero delay.
        void post();
        // Requests a zero-delay tick only if the timer is inactive.
        void postIfIdle();
        void stop();
        void fire();
        [[nodiscard]] bool isActive() const;
    private:
        void schedule(MilliSeconds, bool onlyIfIdle);
        mutable std::mutex m_mutex{};
        bool m_active{ false };
    };
}

namespace ClaFi
{
    UiTimer::~UiTimer()
    {
        stop();
    }

    bool UiTimer::isActive() const
    {
        std::lock_guard<std::mutex> scopeGuard{ m_mutex };
        return m_active;
    }

    void UiTimer::start(MilliSeconds delay)
    {
        schedule(delay, false);
    }

    void UiTimer::post()
    {
        start(MilliSeconds{ 0u });
    }

    void UiTimer::postIfIdle()
    {
        startIfIdle(MilliSeconds{ 0u });
    }

    void UiTimer::schedule(const MilliSeconds delay, const bool onlyIfIdle)
    {
        std::lock_guard<std::mutex> scopeGuard{ m_mutex };
        if (onlyIfIdle && m_active)
            return;
        PlatformTimer::start(this, delay);
        m_active = true;
    }

    void UiTimer::stop()
    {
        std::lock_guard<std::mutex> scopeGuard{ m_mutex };
        if (!m_active)
            return;
        PlatformTimer::stop(this);
        m_active = false;
    }

    void UiTimer::fire()
    {
        {
            std::lock_guard<std::mutex> scopeGuard{ m_mutex };
            m_active = false;
        }
        emitEvent<TimerEvent>(*this);
    }
}
