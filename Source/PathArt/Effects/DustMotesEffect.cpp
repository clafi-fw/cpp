module ClaFi.PathArt.DustMotesEffect;

import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    using namespace ::ClaFi::Graphics;

    // A mote scatters wider the nearer the floor it is, as the beam widens.
    void drawDustMotes(const SceneFrame& frame, const float cycleTime, const DustMotes& motes)
    {
        struct MoteSample
        {
            float rise;
            float scatter;
            float radius;
        };
        const auto samples = particleSamples(motes.count, 0.0f, [](const int i, const float seed) {
            return MoteSample{
                pseudoRandom(i, seed + 1.0f),
                pseudoRandom(i, seed) - 0.5f,
                0.7f + 1.1f * pseudoRandom(i, seed + 2.0f)
            };
        });
        for (int i = 0; i < motes.count; ++i)
        {
            const float rise = fractionalPart(samples[i].rise
                - cycleTime * motes.risesPerCycle);
            const float y = std::lerp(motes.pool.y, motes.top, rise);
            const float depth = (y - motes.lamp.y) / (motes.pool.y - motes.lamp.y);
            const float scatter = samples[i].scatter * motes.spread;
            const float x = std::lerp(motes.lamp.x, motes.pool.x, depth) + scatter * depth;
            const float radius = samples[i].radius * frame.unit;
            const float opacity = 0.45f * std::sin(std::numbers::pi_v<float> * rise);
            frame.fillCircle({ x, y }, radius, SolidColor{ motes.color.withOpacity(opacity) });
        }
    }
}
