module ClaFi.PathArt.StarsEffect;

import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    using namespace ::ClaFi::Graphics;

    namespace
    {
        using StarRolls = std::array<float, 5>;

        [[nodiscard]] std::span<const StarRolls> defaultStarRolls()
        {
            static const auto s_rolls = [] {
                std::array<StarRolls, 256> stars{};
                for (int i = 0; i < std::ssize(stars); ++i)
                {
                    for (int shift = 0; shift < std::ssize(stars[i]); ++shift)
                    {
                        stars[i][shift] = pseudoRandom(i, static_cast<float>(shift));
                    }
                }
                return stars;
            }();
            return s_rolls;
        }
    }

    void drawStars(const SceneFrame& frame, const float cycleTime, const StarField& field)
    {
        if (field.opacity <= 0.001f || field.count <= 0)
        {
            return;
        }

        const auto rolls = field.seed == 0 ? defaultStarRolls() : std::span<const StarRolls>{};
        const Matrix3x2 toPixels = frame.canvas.transform() * frame.toCanvas;
        // Include the longest rays and one pixel for antialiasing under any rotation.
        const FloatPoint reach = toPixels.transformExtent(FloatPoint{ 3 * std::abs(frame.unit) }) + FloatPoint{ 1 };
        const FloatRect visible = FloatRect::FromSize(frame.canvas.size().toFloat()).inflated(reach.x, reach.y);
        PixelPath path;
        for (int i = 0; i < field.count; ++i)
        {
            const auto roll = [&](const int shift) {
                return i < std::ssize(rolls) ? rolls[i][shift] : pseudoRandom(i, field.seed + shift);
            };
            const float speed = std::floor(1.0f + roll(2) * 3.0f) * field.twinklesPerCycle;
            const float wave = std::sin(cycleTime * k_2Pi * speed + static_cast<float>(i));
            const float twinkle = (wave + 1.0f) * 0.5f;
            if (twinkle <= 0.2f)
            {
                continue;
            }
            const float visibleShare = (twinkle - 0.2f) / 0.8f;
            const float across = fractionalPart(roll(0) + field.drift.x);
            const float down = fractionalPart(roll(1) + field.drift.y);
            const FloatPoint center = {
                across * frame.width,
                std::lerp(field.top, field.bottom, down)
            };
            if (!visible.contains(toPixels.transform(center)))
            {
                continue;
            }
            const float maxRadius = (1.0f + roll(3) * 2.0f) * frame.unit;
            if (field.occluderRadius > 0)
            {
                // Allow for the longest rays so a twinkle cannot cross the rim of the disk.
                const float clearance = field.occluderRadius + maxRadius;
                if ((center - field.occluderCenter).lengthSquared() <= clearance * clearance)
                {
                    continue;
                }
            }
            const float radius = maxRadius * visibleShare;
            const float brightnessRoll = roll(4);
            const float brightness = std::lerp(0.22f, 1.0f, brightnessRoll * brightnessRoll);
            const float twinkleBrightness = std::lerp(0.55f, 1.0f, visibleShare);
            const float skyBrightness = std::lerp(1.0f, field.bottomBrightness,
                smoothStep(0.2f, 1.0f, down));
            const float opacity = field.opacity * brightness * twinkleBrightness * skyBrightness;
            const SolidColor color = { field.color.withOpacity(opacity) };
            path.clear();
            addSparkle(path, center, radius);
            // Fill each star on its own so overlapping stars blend together.
            frame.fillPath(path, color);
        }
    }
}
