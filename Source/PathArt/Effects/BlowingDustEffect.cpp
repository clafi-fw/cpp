module ClaFi.PathArt.BlowingDustEffect;

import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    using namespace ::ClaFi::Graphics;

    namespace
    {
        // The share of a mote's own drift its gusts may take back at their strongest.
        constexpr float k_gustHold{ 0.8f };

        struct DustSample
        {
            FloatPoint start;
            float widths;
            float gustTurns;
            float liftTurns;
            float gustPhase;
            float liftPhase;
            float gustReach;
            float liftReach;
            float color;
            float age;
        };

        [[nodiscard]] std::shared_ptr<const DustSample[]> dustSamples(const int count, const float seed)
        {
            return particleSamples(count, seed, [](const int i, const float shift) {
                return DustSample{
                    .start = { pseudoRandom(i, shift), pseudoRandom(i, shift + 7.0f) },
                    .widths = 1.5f + 3.0f * pseudoRandom(i, shift + 1.0f),
                    .gustTurns = std::round(4.0f + 6.0f * pseudoRandom(i, shift + 2.0f)),
                    .liftTurns = std::round(5.0f + 9.0f * pseudoRandom(i, shift + 3.0f)),
                    .gustPhase = k_2Pi * pseudoRandom(i, shift + 4.0f),
                    .liftPhase = k_2Pi * pseudoRandom(i, shift + 5.0f),
                    .gustReach = 10.0f + 30.0f * pseudoRandom(i, shift + 6.0f),
                    .liftReach = 4.0f + 14.0f * pseudoRandom(i, shift + 8.0f),
                    .color = pseudoRandom(i, shift + 9.0f),
                    .age = pseudoRandom(i, shift + 10.0f)
                };
            });
        }

        struct DustParticle
        {
            FloatPoint center;
            FloatPoint velocity;
        };

        [[nodiscard]] DustParticle dustParticleAt(const SceneFrame& frame, const float cycleTime,
            const DustSample& sample, const float travelPerCycle)
        {
            const float drift = std::abs(travelPerCycle);
            const float turn = cycleTime * k_2Pi;
            // Gusts push a mote on and hold it back, and eddies lift and drop it, each a whole
            // number of turns a cycle, so the cycle closes.
            const float gustAngle = turn * sample.gustTurns + sample.gustPhase;
            const float liftAngle = turn * sample.liftTurns + sample.liftPhase;
            const float gustReach = std::min(sample.gustReach * frame.unit,
                k_gustHold * drift / (k_2Pi * sample.gustTurns));
            const float liftReach = sample.liftReach * frame.unit;
            const float along = sample.start.x * frame.width + cycleTime * drift + gustReach * std::sin(gustAngle);
            const float x = std::fmod(along + frame.width, frame.width);
            const float y = sample.start.y * frame.height + liftReach * std::sin(liftAngle);
            const float speedX = drift + gustReach * k_2Pi * sample.gustTurns * std::cos(gustAngle);
            const float speedY = liftReach * k_2Pi * sample.liftTurns * std::cos(liftAngle);
            return {
                .center = { travelPerCycle < 0 ? frame.width - x : x, y },
                .velocity = { std::copysign(speedX, travelPerCycle), speedY }
            };
        }
    }

    void drawBlowingDust(const SceneFrame& frame, const float cycleTime, const BlowingDust& dust,
        DustTile* tile, const IntSize grid)
    {
        if (dust.opacity <= 0.001f || frame.width <= 0)
            return;

        constexpr float k_longestStreak{ 5.0f };
        const FloatRect visible = frame.visibleBounds().inflated((k_longestStreak + .5f) * frame.unit);
        const auto samples = dustSamples(dust.count, dust.seed);
        const auto streakAt = [&](const int i) {
            const DustSample& sample = samples[i];
            const float widths = std::max(1.0f, std::round(sample.widths * dust.pace));
            const float drift = frame.width * widths;
            const DustParticle particle = dustParticleAt(frame, cycleTime, sample, -drift);
            // The streak lies along the way the mote moves, longer the faster it goes.
            const FloatPoint velocity = particle.velocity;
            const float speed = std::max(0.001f, velocity.length());
            const float length = 2.5f * frame.unit * std::clamp(speed / drift, 0.4f, 2.0f);
            const FloatPoint tip = particle.center + velocity / speed * length;
            return DustStreak{ particle.center, tip };
        };
        const auto draw = [&](const SceneFrame& placement, const int i, const DustStreak& streak) {
            const Color color = Color::between(dust.color1, dust.color2, samples[i].color);
            placement.drawLine(streak.center, streak.tip, SolidColor{ color.faded(dust.opacity) }, frame.unit);
        };
        DustTile::draw(tile, frame, grid, visible, dust.count, streakAt, draw, &DustStreak::center);
    }

    void drawBlowingDust(const SceneFrame& frame, const float cycleTime, const int count, const float seed,
        const float travelPerCycle, const DustParticleDrawing& drawParticle)
    {
        if (frame.width <= 0 || !drawParticle)
            return;
        const auto samples = dustSamples(count, seed);
        for (int i = 0; i < count; ++i)
        {
            const float age = fractionalPart(cycleTime + samples[i].age);
            const DustParticle particle = dustParticleAt(frame, age, samples[i], travelPerCycle);
            drawParticle(particle.center, age, i);
        }
    }
}
