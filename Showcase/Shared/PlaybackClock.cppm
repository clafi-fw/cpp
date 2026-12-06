export module ClaFiApps.PlaybackClock;

import ClaFi.Core.Foundation;
import ClaFi.StdLib;

namespace ClaFiApps
{
    export class PlaybackClock
    {
    public:
        PlaybackClock(ClaFi::FormBase&, std::function<void()> tick);
        ~PlaybackClock();
        void start();
        void stop();
        [[nodiscard]] bool active() const;
    private:
        struct Timer;
        std::unique_ptr<Timer> m_timer;
    };
}
