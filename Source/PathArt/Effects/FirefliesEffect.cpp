module ClaFi.PathArt.FirefliesEffect;

import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    using namespace ::ClaFi::Graphics;

    void drawFireflies(const SceneFrame& frame, const float cycleTime, const Fireflies& fireflies,
        FireflyTile* tile, const IntSize grid)
    {
        const float opacity = fireflies.opacity;
        if (opacity <= 0.001f)
            return;

        const float t = cycleTime;
        const FloatRect& area = fireflies.area;
        const float unit = frame.unit * fireflies.size;
        const float glowRadius = 15 * unit;
        const FloatRect visible = frame.visibleBounds().inflated(glowRadius);
        const auto samples = particleSamples(fireflies.count, fireflies.seed, [](const int i, const float seed) {
            return FloatPoint{ pseudoRandom(i, seed), pseudoRandom(i, seed + 5.0f) };
        });
        const auto positionAt = [&](const int i) -> std::optional<FloatPoint> {
            float phase = static_cast<float>(i) + fireflies.seed;
            float sway = phase * 0.7f;
            FloatPoint pos;
            if (fireflies.driftSteps != 0 && area.width() > 0)
            {
                // The lights trade places after a whole number of steps. Their height and sway
                // follow their place in the stream so the exchange closes the loop.
                const float along = fractionalPart((i + t * fireflies.driftSteps
                    + samples[0].x) / fireflies.count);
                const float place = along * fireflies.count;
                const int from = static_cast<int>(place) % fireflies.count;
                const int to = (from + 1) % fireflies.count;
                const float height = std::lerp(samples[from].y,
                    samples[to].y, smoothStep(0, 1, fractionalPart(place)));
                pos = area.relativePt(along, height);
                phase = along * k_2Pi + fireflies.seed;
                sway = phase;
            }
            else
            {
                pos = area.relativePt(samples[i].x, samples[i].y);
                pos.x += std::sin(t * k_2Pi + phase) * 50.0f * unit;
            }
            if (fireflies.blink && (std::sin(t * k_2Pi * 2.0f + phase) + 1.0f) * 0.5f <= 0.4f)
                return std::nullopt;
            pos.y += std::cos(t * k_2Pi + sway) * 30.0f * unit;
            return pos;
        };
        const auto draw = [&](const SceneFrame& placement, int, const std::optional<FloatPoint> position) {
            placement.drawGlow(*position, glowRadius, fireflies.glow.faded(0.5f * opacity));
            placement.fillCircle(*position, 3.5f * unit, SolidColor{ fireflies.light.faded(opacity) });
        };
        FireflyTile::draw(tile, frame, grid, visible, fireflies.count, positionAt, draw);
    }
}
