export module ClaFiApps.PlaybackClock;

import ClaFi.Core.Foundation;
import ClaFi.StdLib;

namespace ClaFiApps
{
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
