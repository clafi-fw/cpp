module ClaFi.PathArt.DustPuffEffect;

import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    using namespace ::ClaFi::Graphics;

    void drawDustPuff(const SceneFrame& frame, const DustPuff& puff)
    {
        const float unit = frame.unit;
        const float settle = puff.settle;
        static const auto s_rises = [] {
            std::array<float, 6> rises{};
            for (int i = 0; i < std::ssize(rises); ++i)
                rises[i] = pseudoRandom(i, 131.0f);
            return rises;
        }();
        for (int i = 0; i < std::ssize(s_rises); ++i)
        {
            const float offset = (static_cast<float>(i) - 2.5f) * 16.0f * unit * (0.4f + settle);
            const float rise = (6.0f + 16.0f * settle * s_rises[i]) * unit;
            const float opacity = 0.6f * (1.0f - settle);
            frame.fillCircle({ puff.ground.x + offset, puff.ground.y - rise },
                (5.0f + 12.0f * settle) * unit, SolidColor{ puff.color.withOpacity(opacity) });
        }
    }
}
