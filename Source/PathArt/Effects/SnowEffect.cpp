module ClaFi.PathArt.SnowEffect;

import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    using namespace ::ClaFi::Graphics;

    void createSnowFlakePath(PixelPath& p)
    {
        p.clear();
        for (int i = 0; i < 6; ++i)
        {
            const float angle = static_cast<float>(i) * k_2Pi / 6.0f;
            const float sa = std::sin(angle);
            const float ca = std::cos(angle);
            p.moveTo(0.0f, 0.0f);
            p.lineTo(12.0f * sa, 12.0f * ca);
            float sideAngle = angle + 0.8f;
            p.moveTo(6.0f * sa, 6.0f * ca);
            p.lineTo(
                6.0f * sa + 5.0f * std::sin(sideAngle),
                6.0f * ca + 5.0f * std::cos(sideAngle)
            );
            sideAngle = angle - 0.8f;
            p.moveTo(6.0f * sa, 6.0f * ca);
            p.lineTo(
                6.0f * sa + 5.0f * std::sin(sideAngle),
                6.0f * ca + 5.0f * std::cos(sideAngle)
            );
        }
    }

    // Each flake falls the frame's height once or twice a cycle at pace 1, swaying as it goes.
    void drawSnow(const SceneFrame& frame, const float cycleTime, const Snow& snow,
        ParticlePositions* tile, const IntSize grid)
    {
        if (snow.opacity <= 0.001f)
            return;

        const float t = cycleTime;
        const float w = frame.width;
        const float h = frame.height;
        const float unit = frame.unit;
        const FloatRect visible = frame.visibleBounds().inflated((12 + .75f) * .6f * unit);
        PixelPath flake;
        const SolidColor color{ snow.color.faded(snow.opacity) };
        struct FlakeSample
        {
            float x;
            float y;
            float size;
        };
        const auto samples = particleSamples(snow.count, snow.seed, [](const int i, const float seed) {
            return FlakeSample{
                pseudoRandom(i, seed),
                pseudoRandom(i, seed + 3.0f),
                0.3f + pseudoRandom(i, seed + 5.0f) * 0.3f
            };
        });
        const auto positionAt = [&](const int i) {
            const float index = static_cast<float>(i);
            const float xBase = samples[i].x * w;
            const float drift = std::sin(t * k_2Pi * 1.0f + index) * 30.0f * unit;
            const float loopCount = std::max(1.0f,
                std::round(static_cast<float>(1 + (i % 2)) * snow.pace));
            const float y = std::fmod(samples[i].y * h
                + t * (loopCount * h), h);
            return FloatPoint{ xBase + drift, y };
        };
        const auto draw = [&](const SceneFrame& placement, const int i, const FloatPoint position) {
            if (flake.isEmpty())
                createSnowFlakePath(flake);
            const float s = samples[i].size * unit;
            const Matrix3x2 transform = Matrix3x2::Translation(position)
                * Matrix3x2::Scale(s)
                * Matrix3x2::Rotation(calculateSyncRotation(t, i, 6.0f) * k_2Pi);
            placement.drawPath(flake, color, 1.5f, StrokeCap::Round, transform);
        };
        ParticlePositions::draw(tile, frame, grid, visible, snow.count, positionAt, draw);
    }
}
