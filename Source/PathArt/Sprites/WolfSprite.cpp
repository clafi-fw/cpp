module ClaFi.PathArt.WolfSprite;

import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    using namespace ::ClaFi::Graphics;

    namespace WolfColors
    {
        constexpr Color Ink{ 0xFF1B1D22 };
        constexpr Color EyeWhite{ 0xFFFFFFFF };
    }

    namespace
    {
        // The share of the way to black his shade goes where the light reaches him least.
        constexpr float k_unlitShare{ 0.25f };

        constexpr float k_legSegmentLength{ 22.0f };
        constexpr float k_thighRadius{ 4.5f };
        constexpr float k_shinRadius{ 3.5f };

        // A tooth on the edge of a jaw, in units of the wolf; `along` runs from the back of the
        // mouth to the front.
        struct Tooth
        {
            float along;
            float length;
            float width;
        };

        // A fang to each jaw, longer than the snout is deep, with small teeth behind it.
        constexpr std::array<Tooth, 3> k_upperTeeth{
            Tooth{ 0.3f, 7.0f, 4.5f },
            Tooth{ 0.56f, 8.0f, 4.5f },
            Tooth{ 0.88f, 19.0f, 7.5f }
        };
        constexpr std::array<Tooth, 3> k_lowerTeeth{
            Tooth{ 0.3f, 6.0f, 4.5f },
            Tooth{ 0.5f, 7.0f, 4.5f },
            Tooth{ 0.74f, 16.0f, 7.0f }
        };

        // A happy tail sweeps 180 times a cycle, so it comes round with the cycle.
        constexpr float k_wagsPerCycle{ 180.0f };

        // Teeth along a jaw's edge from `back` to `front`, grown out to `growth` of their size.
        void drawTeeth(const SceneFrame&, const WolfCoat&, FloatPoint back, FloatPoint front,
            bool upward, std::span<const Tooth> teeth, float growth);
        // The head and snout as one outline, the snout lifted `snoutAngle` about `hinge`.
        [[nodiscard]] PixelPath headOutline(FloatPoint hinge, float snoutAngle);
        // `color` scaled channel by channel by the ratio that takes `from` to `to`.
        [[nodiscard]] Color relit(Color color, Color from, Color to);
    }

    // Drawn about the middle of his body, facing right; a leg's angles are measured from straight
    // down.
    void drawWolf(const SceneFrame& frame, const WolfPose& pose, const WolfCoat& coat)
    {
        const SceneFrame wolf = frame.within(Matrix3x2::Translation(pose.center)
            * Matrix3x2::Rotation(pose.turn) * Matrix3x2::Scale(pose.size));
        const Color unlit = Color::between(coat.shade, Color{ 0xFF000000 }, k_unlitShare);
        const Brush bodyGradient = LinearGradient::Simple({ 0.0f, -24.0f }, { 0.0f, 20.0f },
            coat.light, unlit);
        // The far legs stand a step below the near ones, the step that takes coat to far.
        const Color farLight = relit(coat.light, coat.coat, coat.far);
        const Color farUnlit = relit(unlit, coat.coat, coat.far);
        // A near paw stands that step below the tips, and a far paw that step below a near one.
        const Color nearPad = relit(coat.tips, coat.coat, coat.far);
        const Color farPad = relit(nearPad, coat.coat, coat.far);
        const Color nearStud = Color::between(coat.light, Color{ 0xFFFFFFFF }, 0.4f);
        const Color farStud = relit(nearStud, coat.coat, coat.far);

        struct Leg
        {
            FloatPoint hip;
            bool far;
            float phase;
            bool hind;
        };
        constexpr std::array<Leg, 4> k_legs{
            Leg{ { -30.0f, 4.0f }, true, std::numbers::pi_v<float> + 0.5f, true },
            Leg{ { 22.0f, 4.0f }, true, 0.5f, false },
            Leg{ { -24.0f, 7.0f }, false, std::numbers::pi_v<float>, true },
            Leg{ { 28.0f, 7.0f }, false, 0.0f, false }
        };
        const auto drawLeg = [&](const Leg& leg) {
            const float phase = pose.stride + leg.phase;
            float upper = (leg.hind ? -0.1f : 0.15f) + 0.7f * std::sin(phase);
            float lower = leg.hind
                ? upper + 0.35f + 0.5f * std::max(0.0f, -std::cos(phase))
                : upper - 0.3f - 0.55f * std::max(0.0f, std::cos(phase));
            // In a leap the forepaws reach down ahead and the hind legs trail; sprawled, the legs
            // stretch out fore and aft; on his back they twitch in the air.
            upper = std::lerp(upper, leg.hind ? -1.25f : 1.15f, pose.leap);
            lower = std::lerp(lower, leg.hind ? -1.5f : 0.7f, pose.leap);
            upper = std::lerp(upper, leg.hind ? -1.45f : 1.4f, pose.sprawl);
            lower = std::lerp(lower, leg.hind ? -1.55f : 1.5f, pose.sprawl);
            const float twitch = 0.3f * std::sin(k_2Pi * 60.0f * pose.cycleTime + leg.phase * 3.0f);
            upper = std::lerp(upper, twitch, pose.onBack);
            lower = std::lerp(lower, twitch + 0.5f, pose.onBack);
            // Hanging, each leg falls straight down from its hip, fore and hind a little apart.
            upper = std::lerp(upper, leg.hind ? -0.12f : 0.12f, pose.dangle);
            lower = std::lerp(lower, leg.hind ? -0.05f : 0.05f, pose.dangle);
            const FloatPoint thighDirection = { std::sin(upper), std::cos(upper) };
            const FloatPoint shinDirection = { std::sin(lower), std::cos(lower) };
            const FloatPoint knee = leg.hip + thighDirection * k_legSegmentLength;
            const FloatPoint paw = knee + shinDirection * k_legSegmentLength;
            const FloatPoint shinStart = knee + shinDirection * k_shinRadius;
            const Brush legGradient = LinearGradient::Simple(leg.hip, paw,
                leg.far ? farLight : coat.light, leg.far ? farUnlit : unlit);
            drawSegment(wolf, shinStart, paw, legGradient, 2.0f * k_shinRadius);
            drawSegment(wolf, leg.hip, knee, legGradient, 2.0f * k_thighRadius);
            const SolidColor pad{ leg.far ? farPad : nearPad };
            fillOval(wolf, paw + FloatPoint{ 2.0f, 1.0f }, 6.5f, 3.6f, pad, -lower * 0.3f);
            const SolidColor studFace{ leg.far ? farStud : nearStud };
            fillDisc(wolf, leg.hip, 1.6f, pad);
            fillDisc(wolf, leg.hip + FloatPoint{ -0.15f, -0.2f }, 1.1f, studFace);
        };
        drawLeg(k_legs[0]);
        drawLeg(k_legs[1]);

        const float swish = std::sin(pose.stride)
            * std::max(0.0f, 1.0f - pose.leap - pose.sprawl - pose.onBack);
        // Wagging, the tail sweeps from side to side; seen side on, it looks shortest as it
        // passes the middle, pointing at the audience.
        const float restingTurn = -0.15f + 0.35f * swish + 0.4f * pose.onBack - 1.1f * pose.dangle;
        const float wagAngle = k_2Pi * k_wagsPerCycle * pose.cycleTime;
        const float tailTurn = std::lerp(restingTurn, 0.8f + 0.32f * std::sin(wagAngle), pose.wag);
        const float tailLength = 1.0f - 0.32f * pose.wag * std::abs(std::cos(wagAngle));
        const SceneFrame tail = wolf.within(Matrix3x2::Translation(-42.0f, -6.0f)
            * Matrix3x2::Rotation(tailTurn) * Matrix3x2::Scale(tailLength, 1.0f));
        PixelPath brush;
        brush.moveTo(0.0f, -5.0f);
        brush.quadTo({ -22.0f, -20.0f }, { -42.0f, -10.0f });
        brush.quadTo({ -30.0f, 3.0f }, { 0.0f, 6.0f });
        brush.close();
        fillShape(tail, brush, LinearGradient::Simple({ 0.0f, -14.0f }, { 0.0f, 6.0f },
            coat.light, coat.coat));
        PixelPath tip;
        tip.moveTo(-30.0f, -15.0f);
        tip.quadTo({ -38.0f, -15.0f }, { -42.0f, -10.0f });
        tip.quadTo({ -37.0f, -5.0f }, { -31.0f, -4.0f });
        tip.close();
        fillShape(tail, tip, SolidColor{ coat.tips });

        PixelPath body;
        body.moveTo(-40.0f, -6.0f);
        body.cubicTo({ -30.0f, -22.0f }, { 20.0f, -26.0f }, { 36.0f, -12.0f });
        body.cubicTo({ 46.0f, -4.0f }, { 44.0f, 14.0f }, { 30.0f, 16.0f });
        body.cubicTo({ 10.0f, 22.0f }, { -20.0f, 20.0f }, { -34.0f, 14.0f });
        body.cubicTo({ -46.0f, 10.0f }, { -48.0f, -2.0f }, { -40.0f, -6.0f });
        body.close();
        fillShape(wolf, body, bodyGradient);
        PixelPath belly;
        belly.moveTo(-26.0f, 12.0f);
        belly.cubicTo({ -10.0f, 20.0f }, { 16.0f, 20.0f }, { 32.0f, 12.0f });
        belly.cubicTo({ 20.0f, 10.0f }, { -10.0f, 8.0f }, { -26.0f, 12.0f });
        belly.close();
        fillShape(wolf, belly, SolidColor{ coat.belly });
        drawLeg(k_legs[2]);
        drawLeg(k_legs[3]);

        const SceneFrame head = wolf.within(Matrix3x2::Translation(34.0f, -14.0f)
            * Matrix3x2::Rotation(pose.headTurn));
        PixelPath ears;
        ears.moveTo(4.0f, -20.0f);
        ears.lineTo(2.0f, -38.0f);
        ears.lineTo(14.0f, -24.0f);
        ears.close();
        fillShape(head, ears, SolidColor{ coat.tips });
        ears.clear();
        ears.moveTo(12.0f, -22.0f);
        ears.lineTo(14.0f, -40.0f);
        ears.lineTo(22.0f, -21.0f);
        ears.close();
        fillShape(head, ears, SolidColor{ coat.tips });

        // Opening, the snout lifts and the lower jaw drops, both about the back of the mouth.
        const FloatPoint hinge = { 24.0f, 3.0f };
        const auto aboutHinge = [&](float angle) {
            return head.within(Matrix3x2::Translation(hinge) * Matrix3x2::Rotation(angle)
                * Matrix3x2::Translation(-hinge.x, -hinge.y));
        };
        const float snoutAngle = -0.45f * pose.jawOpen;
        const float jawAngle = 0.9f * pose.jawOpen;
        const SceneFrame snoutFrame = aboutHinge(snoutAngle);
        const SceneFrame jawFrame = aboutHinge(jawAngle);
        // Lit from above like the body, the head and snout take one gradient as one shape.
        fillShape(head, headOutline(hinge, snoutAngle), LinearGradient::Simple({ 0.0f, -21.0f },
            { 0.0f, 5.0f }, coat.light, coat.coat));
        if (pose.jawOpen > 0.0f)
        {
            // The teeth grow out of the gums as the jaws part.
            const float growth = smoothStep(0.2f, 0.8f, pose.jawOpen);
            PixelPath mouth;
            mouth.moveTo(hinge - FloatPoint{ 3.0f, 0.0f });
            mouth.lineTo(hinge + rotated(FloatPoint{ 44.0f, -1.0f } - hinge, snoutAngle));
            mouth.lineTo(hinge + rotated(FloatPoint{ 42.0f, 2.0f } - hinge, jawAngle));
            mouth.close();
            fillShape(head, mouth, SolidColor{ coat.mouth });
            drawTeeth(snoutFrame, coat, { 25.0f, 2.8f }, { 44.0f, -1.0f }, false, k_upperTeeth,
                growth);
            drawTeeth(jawFrame, coat, { 25.0f, 3.0f }, { 42.0f, 2.0f }, true, k_lowerTeeth, growth);
        }
        // The lower jaw deepens as it drops, so it reads as a jaw under the teeth.
        PixelPath jaw;
        jaw.moveTo(24.0f, 3.0f);
        jaw.lineTo(42.0f, 2.0f);
        jaw.lineTo(42.0f - pose.jawOpen, 2.0f + 5.0f * pose.jawOpen);
        jaw.lineTo(26.0f + 3.0f * pose.jawOpen, 9.0f + 2.0f * pose.jawOpen);
        jaw.close();
        fillShape(jawFrame, jaw, SolidColor{ coat.tips });
        const SceneFrame tongue = jawFrame.within(Matrix3x2::Translation(33.0f, 3.0f)
            * Matrix3x2::Rotation(pose.tongueTurn));
        PixelPath lick;
        lick.moveTo(0.0f, 0.0f);
        lick.quadTo({ 7.0f, 10.0f }, { 3.0f, 18.0f });
        lick.quadTo({ -1.0f, 21.0f }, { -4.0f, 16.0f });
        lick.quadTo({ -3.0f, 8.0f }, { 0.0f, 0.0f });
        lick.close();
        fillShape(tongue, lick, SolidColor{ coat.tongue });
        fillOval(snoutFrame, { 45.0f, -6.0f }, 3.8f, 3.2f, SolidColor{ WolfColors::Ink });
        if (pose.dazed > 0.5f)
        {
            PixelPath crossed;
            crossed.moveTo(16.0f, -16.0f);
            crossed.lineTo(24.0f, -8.0f);
            crossed.moveTo(24.0f, -16.0f);
            crossed.lineTo(16.0f, -8.0f);
            strokeShape(head, crossed, SolidColor{ WolfColors::Ink }, 2.2f);
        }
        else
        {
            fillDisc(head, { 20.0f, -12.0f }, 5.5f, SolidColor{ WolfColors::EyeWhite });
            fillDisc(head, { 22.5f, -12.0f + pose.glance }, 2.8f, SolidColor{ WolfColors::Ink });
        }
    }

    namespace
    {
        // A tooth stands from a root sunk into the gum and leans its tip toward the front.
        void drawTeeth(const SceneFrame& frame, const WolfCoat& coat, const FloatPoint back,
            const FloatPoint front, const bool upward, const std::span<const Tooth> teeth,
            const float growth)
        {
            const FloatPoint along = front - back;
            const FloatPoint edge = along * (1.0f / std::hypot(along.x, along.y));
            const FloatPoint out = FloatPoint{ -edge.y, edge.x } * (upward ? -1.0f : 1.0f);
            for (const Tooth& tooth : teeth)
            {
                const FloatPoint root = back + along * tooth.along - out * 1.5f;
                const FloatPoint half = edge * (0.5f * tooth.width * growth);
                const float length = tooth.length * growth + 1.5f;
                PixelPath shape;
                shape.moveTo(root - half);
                shape.quadTo(root - half * 0.4f + out * (0.6f * length),
                    root + edge * (0.25f * tooth.width * growth) + out * length);
                shape.lineTo(root + half);
                shape.close();
                fillShape(frame, shape, SolidColor{ coat.tooth });
                strokeShape(frame, shape, SolidColor{ coat.toothEdge }, 0.7f);
            }
        }

        // The oval's arc runs round the back of the head between the snout's two edges.
        PixelPath headOutline(const FloatPoint hinge, const float snoutAngle)
        {
            const FloatPoint center = { 16.0f, -8.0f };
            const float radiusX = 16.0f;
            const float radiusY = 13.0f;
            const float topEdgeAngle = -0.4159f; // where the snout's top edge leaves the oval
            const float lowerEdgeAngle = 0.9847f; // where its lower edge leaves it
            const float sweep = k_2Pi - (lowerEdgeAngle - topEdgeAngle);
            const int steps = 48;
            const auto lifted = [&](FloatPoint point) {
                return hinge + rotated(point - hinge, snoutAngle);
            };
            PixelPath outline;
            for (int step = 0; step <= steps; ++step)
            {
                const float angle = topEdgeAngle
                    - sweep * static_cast<float>(step) / static_cast<float>(steps);
                const FloatPoint point = center
                    + FloatPoint{ radiusX * std::cos(angle), radiusY * std::sin(angle) };
                if (step == 0)
                    outline.moveTo(point);
                else
                    outline.lineTo(point);
            }
            outline.lineTo(lifted({ 44.0f, -1.0f }));
            outline.quadTo(lifted({ 49.0f, -5.0f }), lifted({ 44.0f, -9.0f }));
            outline.close();
            return outline;
        }

        Color relit(const Color color, const Color from, const Color to)
        {
            const auto channel = [](const ColorByte value, const ColorByte fromValue,
                const ColorByte toValue) {
                if (fromValue == 0)
                    return value;
                const int scaled = (value * toValue + fromValue / 2) / fromValue;
                return static_cast<ColorByte>(std::min(scaled, 255));
            };
            return Color{
                channel(color.red, from.red, to.red),
                channel(color.green, from.green, to.green),
                channel(color.blue, from.blue, to.blue),
                color.alpha
            };
        }
    }
}
