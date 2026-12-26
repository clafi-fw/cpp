module ClaFi.PathArt.RainEffect;

import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    using namespace ::ClaFi::Graphics;

    // Each drop falls the frame's height four to six times a cycle at pace 1.
    void drawRain(const SceneFrame& frame, const float cycleTime, const Rain& rain, ParticlePositions* tile)
    {
        if (rain.opacity <= 0.001f)
            return;

        const float w = frame.width;
        const float h = frame.height;
        const float tilt = 0.15f;
        const float s = std::sin(tilt);
        const float c = std::cos(tilt);
        const SolidColor drop{ rain.color.faded(rain.opacity * 0.25f) };
        const float length = 12.5f * frame.unit;
        const float stroke = 1.5f * frame.unit;
        FloatRect visible = frame.visibleBounds().inflated(stroke * .5f);
        visible.right += length * s;
        visible.top -= length * c;
        PixelPath path;
        const auto positionAt = [&](const int i) {
            const float x = pseudoRandom(i, rain.seed) * w;
            // Only a single placement can discard a column before computing its drops' heights.
            if (!tile && (x < visible.left || x > visible.right))
            {
                return FloatPoint{ x, 0 };
            }
            const float loopCount = std::max(1.0f,
                std::round(static_cast<float>(4 + (i % 3)) * rain.pace));
            const float y = std::fmod(pseudoRandom(i, rain.seed + 2.0f) * h
                + cycleTime * (loopCount * h), h);
            return FloatPoint{ x, y };
        };
        ParticlePositions::draw(tile, rain.count, positionAt, [&](int, const FloatPoint position) {
            if (!visible.contains(position))
            {
                return;
            }
            path.clear();
            path.moveTo(position);
            path.lineTo(position.x - length * s, position.y + length * c);
            frame.drawPath(path, drop, stroke);
        });
    }
}
