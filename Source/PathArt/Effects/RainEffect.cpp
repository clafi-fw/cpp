module ClaFi.PathArt.RainEffect;

import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    using namespace ::ClaFi::Graphics;

    // Each drop falls the frame's height four to six times a cycle at pace 1.
    void drawRain(const SceneFrame& frame, const float cycleTime, const Rain& rain,
        ParticlePositions* tile, const IntSize grid)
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
        const auto samples = particleSamples(rain.count, rain.seed, [](const int i, const float seed) {
            return FloatPoint{ pseudoRandom(i, seed), pseudoRandom(i, seed + 2.0f) };
        });
        const auto positionAt = [&](const int i) {
            const float x = samples[i].x * w;
            // Every row in a single column sees the same horizontal interval.
            if (!tile && grid.x == 1 && (x < visible.left || x >= visible.right))
            {
                return FloatPoint{ x, 0 };
            }
            const float loopCount = std::max(1.0f,
                std::round(static_cast<float>(4 + (i % 3)) * rain.pace));
            const float y = std::fmod(samples[i].y * h
                + cycleTime * (loopCount * h), h);
            return FloatPoint{ x, y };
        };
        const auto draw = [&](const SceneFrame& placement, int, const FloatPoint position) {
            path.clear();
            path.moveTo(position);
            path.lineTo(position.x - length * s, position.y + length * c);
            placement.drawPath(path, drop, stroke);
        };
        ParticlePositions::draw(tile, frame, grid, visible, rain.count, positionAt, draw);
    }
}
