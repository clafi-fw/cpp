module ClaFi.Core.Context.AppContext;

import ClaFi.Core.DomEngine;
import ClaFi.Core.Dom_StdSerializers;
import ClaFi.Core.System.Events;

namespace ClaFi
{
    void AppContext::setPlaybackDisplayRate(double hz)
    {
        const double rate = validFrameRate(hz) ? hz : k_fallbackFrameRate;
        if (rate == m_playbackDisplayRate)
            return;

        m_playbackDisplayRate = rate;
        m_events.emit<PlaybackDisplayRateChangeEvent>();
    }

    double AppContext::playbackFrameRate()
    {
        const auto* limit = frameLimit();
        if (!limit)
            return 0.0;

        const double fps = limit->get();
        if (fps == k_useDetectedRefresh)
        {
            const double detected = detectedRefreshMilliHz()->get() / 1000.0;
            return validFrameRate(detected) ? detected : 0.0;
        }
        return validFrameRate(fps) ? fps : playbackDisplayRate();
    }
}
