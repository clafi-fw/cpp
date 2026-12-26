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

        struct DustParticle
        {
            FloatPoint center;
            FloatPoint velocity;
        };

        [[nodiscard]] DustParticle dustParticleAt(const SceneFrame& frame, const float cycleTime,
            const int i, const float seed, const float travelPerCycle)
        {
            const float drift = std::abs(travelPerCycle);
            const float turn = cycleTime * k_2Pi;
            // Gusts push a mote on and hold it back, and eddies lift and drop it, each a whole
            // number of turns a cycle, so the cycle closes.
            const float gustTurns = std::round(4.0f + 6.0f * pseudoRandom(i, seed + 2.0f));
            const float liftTurns = std::round(5.0f + 9.0f * pseudoRandom(i, seed + 3.0f));
            const float gustAngle = turn * gustTurns + k_2Pi * pseudoRandom(i, seed + 4.0f);
            const float liftAngle = turn * liftTurns + k_2Pi * pseudoRandom(i, seed + 5.0f);
            const float gustReach = std::min((10.0f + 30.0f * pseudoRandom(i, seed + 6.0f)) * frame.unit,
                k_gustHold * drift / (k_2Pi * gustTurns));
            const float liftReach = (4.0f + 14.0f * pseudoRandom(i, seed + 8.0f)) * frame.unit;
            const float along = pseudoRandom(i, seed) * frame.width + cycleTime * drift
                + gustReach * std::sin(gustAngle);
            const float x = std::fmod(along + frame.width, frame.width);
            const float y = pseudoRandom(i, seed + 7.0f) * frame.height + liftReach * std::sin(liftAngle);
            const float speedX = drift + gustReach * k_2Pi * gustTurns * std::cos(gustAngle);
            const float speedY = liftReach * k_2Pi * liftTurns * std::cos(liftAngle);
            return {
                .center = { travelPerCycle < 0 ? frame.width - x : x, y },
                .velocity = { std::copysign(speedX, travelPerCycle), speedY }
            };
        }
    }

    void drawBlowingDust(const SceneFrame& frame, const float cycleTime, const BlowingDust& dust, DustTile* tile)
    {
        if (dust.opacity <= 0.001f || frame.width <= 0)
            return;

        constexpr float k_longestStreak{ 5.0f };
        const FloatRect visible = frame.visibleBounds().inflated((k_longestStreak + .5f) * frame.unit);
        const auto streakAt = [&](const int i) {
            const float widths = std::max(1.0f,
                std::round((1.5f + 3.0f * pseudoRandom(i, dust.seed + 1.0f)) * dust.pace));
            const float drift = frame.width * widths;
            const DustParticle particle = dustParticleAt(frame, cycleTime, i, dust.seed, -drift);
            // The streak lies along the way the mote moves, longer the faster it goes.
            const FloatPoint velocity = particle.velocity;
            const float speed = std::max(0.001f, velocity.length());
            const float length = 2.5f * frame.unit * std::clamp(speed / drift, 0.4f, 2.0f);
            const FloatPoint tip = particle.center + velocity / speed * length;
            return DustStreak{ particle.center, tip };
        };
        DustTile::draw(tile, dust.count, streakAt, [&](const int i, const DustStreak& streak) {
            if (!visible.contains(streak.center))
            {
                return;
            }
            const Color color = Color::between(dust.color1, dust.color2, pseudoRandom(i, dust.seed + 9.0f));
            frame.drawLine(streak.center, streak.tip, SolidColor{ color.faded(dust.opacity) }, frame.unit);
        });
    }

    void drawBlowingDust(const SceneFrame& frame, const float cycleTime, const int count, const float seed,
        const float travelPerCycle, const DustParticleDrawing& drawParticle)
    {
        if (frame.width <= 0 || !drawParticle)
            return;
        for (int i = 0; i < count; ++i)
        {
            const float age = fractionalPart(cycleTime + pseudoRandom(i, seed + 10.0f));
            const DustParticle particle = dustParticleAt(frame, age, i, seed, travelPerCycle);
            drawParticle(particle.center, age, i);
        }
    }
}
