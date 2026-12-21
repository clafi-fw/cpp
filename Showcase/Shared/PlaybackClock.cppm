export module ClaFiApps.PlaybackClock;

import ClaFi.Core.Foundation;
import ClaFi.StdLib;

namespace ClaFiApps
{
#ifdef _WIN32
    export class WindowsFrameTimer
    {
    public:
        // When to fall back to a standard timer if high-resolution timer creation fails.
        enum class FallbackPolicy
        {
            OnUnsupportedResolution,
            OnAnyFailure
        };
        WindowsFrameTimer();
        ~WindowsFrameTimer();
        [[nodiscard]] std::error_code open(ClaFi::FormBase& form, FallbackPolicy);
        [[nodiscard]] std::error_code arm(std::chrono::steady_clock::duration delay);
        // Returns whether the timer fired and clears the pending signal.
        [[nodiscard]] bool consumeFrameSignal();
        void cancel();
        void close();
    private:
        struct State;
        std::unique_ptr<State> m_state;
    };
#endif

    export enum class PlaybackDisplay
    {
        FormWindow,
        SelectedByHost
    };

    export class PlaybackClock
    {
    public:
        PlaybackClock(ClaFi::FormBase&, std::function<void()> tick, PlaybackDisplay = PlaybackDisplay::FormWindow);
        ~PlaybackClock();
        void start();
        void stop();
        [[nodiscard]] bool active() const;
    private:
        struct Timer;
        std::unique_ptr<Timer> m_timer;
    };
}
