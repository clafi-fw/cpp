module ClaFi.PathArt.LightningEffect;

import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    using namespace ::ClaFi::Graphics;

    void drawLightning(const SceneFrame& frame, const float cycleTime, const Lightning& lightning)
    {
        if (lightning.strength <= 0.001f)
        {
            return;
        }
        const float strikePhase = cycleTime * 3.0f;
        const float age = std::fmod(strikePhase, 1.0f);
        if (age >= 0.15f || std::sin(age * 150.0f) <= 0)
        {
            return;
        }

        const float w = frame.width;
        const float h = frame.height;
        const float unit = frame.unit;
        const float seed = std::floor(strikePhase);
        const float opacity = lightning.strength * (1.0f - age / 0.15f);
        const Color flash = lightning.color.withOpacity(opacity * .15f);
        const Color bolt = lightning.color.withOpacity(opacity);
        const FloatRect sky = FloatRect::FromSize({ w, h });
        if (lightning.fadesAtEdges)
        {
            frame.fillRectangle(sky, RadialGradient{
                .center = sky.center(),
                .radiusX = w * .5f,
                .radiusY = h * .5f,
                .stops = { { 0, flash }, { .55f, flash }, { 1, flash.withAlpha(0) } }
            });
        }
        else
        {
            frame.fillRectangle(sky, SolidColor{ flash });
        }

        constexpr int k_segments{ 6 };
        struct Segment
        {
            float x;
            float y;
            bool hasBranch;
            float branchX;
            float branchY;
        };
        const auto segments = particleSamples(k_segments, seed, [](const int index, const float shift) {
            const int i = index + 1;
            return Segment{
                pseudoRandom(i, shift),
                pseudoRandom(i + 10, shift),
                pseudoRandom(i + 20, shift) > 0.5f,
                pseudoRandom(i + 30, shift) * 100.0f - 50.0f,
                pseudoRandom(i + 40, shift)
            };
        });
        PixelPath path;
        float lx = w * (0.3f + 0.4f * segments[0].x);
        float ly = 0.0f;
        path.moveTo(lx, ly);
        for (int i = 0; i < k_segments; ++i)
        {
            const Segment& segment = segments[i];
            lx += (segment.x * 120.0f - 60.0f) * unit;
            ly += h * 0.1f + segment.y * h * 0.1f;
            path.lineTo(lx, ly);

            if (segment.hasBranch)
            {
                const float bx = lx + segment.branchX * unit;
                const float by = ly + h * 0.15f + segment.branchY * h * 0.05f;
                path.lineTo(bx, by);
                path.moveTo(lx, ly);
            }
        }

        PathDrawLayer stroke = PathDrawLayer::Stroke(bolt, 3 * unit);
        PathDrawLayer glow = PathDrawLayer::OuterGlow(bolt, 20 * unit);
        if (lightning.fadesAtEdges)
        {
            const Color clear = bolt.withAlpha(0);
            stroke.brush = LinearGradient{ { 0, 0 }, { 0, h }, {
                { 0, clear }, { .12f, bolt }, { .88f, bolt }, { 1, clear }
            } };
            glow.brush = stroke.brush;
        }
        frame.drawPath(path, { stroke, glow });
    }
}
