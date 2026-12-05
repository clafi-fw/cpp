export module ClaFi.App.FramePacer;

import ClaFi.Core.Foundation;
import ClaFi.Core.System.Events;
import ClaFi.StdLib;

namespace ClaFi
{
    // Schedules playback frames on the form's UI thread. See Application#framepacer
    export class FramePacer
    {
    public:
        static constexpr std::array k_frameLimits{ 0, 15, 30, 60, 120 };
        [[nodiscard]] static constexpr int supportedLimit(const int limit)
        {
            return std::ranges::find(k_frameLimits, limit) != k_frameLimits.end() ? limit : 0;
        }
    public:
        FramePacer(FormBase&, std::function<void()> requestFrame);
        FramePacer(const FramePacer&) = delete;
        FramePacer& operator=(const FramePacer&) = delete;
    public:
        void start();
        void stop();
        [[nodiscard]] bool active() const { return m_timer != nullptr; }
    private:
        using Clock = std::chrono::steady_clock;
        class Timer
        {
        public:
            virtual ~Timer() = default;
            virtual void scheduleAt(Clock::time_point deadline) = 0;
            virtual void requestIdleFrame() = 0;
        };
        class PlatformTimer;
    private:
        [[nodiscard]] std::unique_ptr<Timer> createTimer();
        void applyLimit();
        void frameDue();
    private:
        FormBase& m_form;
        std::function<void()> m_requestFrame;
        Clock::duration m_period{};
        Clock::time_point m_deadline{};
        std::unique_ptr<Timer> m_timer{};
        ScopedEventConnection m_painted{};
        ScopedEventConnection m_limitChanged{};
    };
}
