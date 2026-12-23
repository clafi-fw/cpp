module ClaFi.PathArt.HighWire.StreetLights;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.HighWire.StreetLayout;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi::PathArt::HighWire
{
    using namespace ::ClaFi::Graphics;

    namespace
    {
        [[nodiscard]] bool isWalkPhase(const float phase)
        {
            return phase >= k_walkStart && phase < k_walkEnd;
        }
    }

    Color pedestrianSignalLight(const float phase)
    {
        return isWalkPhase(phase)
            ? Color{ 0xFF79DCAC }
            : Color{ 0xFFF56853 };
    }

    void drawSignalHalo(const SceneFrame& frame, const FloatPoint center, const float lensRadius, const Color light)
    {
        drawGlow(frame, center, 3.8f * lensRadius, light.withOpacity(.62f));
    }

    void drawPedestrianFigure(const SceneFrame& face, const bool walking, const float gait,
        const Color ink)
    {
        const SolidColor body{ ink };
        constexpr float k_headRadius{ .7f };
        if (!walking)
        {
            fillDisc(face, { 0, 2.5f }, k_headRadius, body);
            drawSegment(face, { 0, 1.95f }, { 0, -.5f }, body, .9f);
            drawSegment(face, { 0, 1.45f }, { -1.0f, -.25f }, body, .65f);
            drawSegment(face, { 0, 1.45f }, { 1.0f, -.25f }, body, .65f);
            drawSegment(face, { 0, -.5f }, { -.55f, -2.9f }, body, .78f);
            drawSegment(face, { 0, -.5f }, { .55f, -2.9f }, body, .78f);
            return;
        }
        constexpr float k_legLength{ 2.6f };
        constexpr float k_armLength{ 2.0f };
        const float bob = .06f * std::abs(std::cos(gait));
        const float legSwing = .4f + .25f * std::sin(gait);
        const float armSwing = .3f + .2f * std::sin(gait + k_2Pi / 2);
        const FloatPoint hip = { 0, -.5f + bob };
        const FloatPoint leftShoulder = { -.2f, 1.45f + bob };
        const FloatPoint rightShoulder = { .2f, 1.45f + bob };
        fillDisc(face, { 0, 2.5f + bob }, k_headRadius, body);
        drawSegment(face, { 0, 1.95f + bob }, hip, body, .95f);
        const FloatPoint leg = { 0.0f, -k_legLength };
        drawSegment(face, hip, hip + rotated(leg, -legSwing), body, .82f);
        drawSegment(face, hip, hip + rotated(leg, legSwing), body, .82f);
        const FloatPoint arm = { 0.0f, -k_armLength };
        drawSegment(face, leftShoulder, leftShoulder + rotated(arm, -armSwing), body, .62f);
        drawSegment(face, rightShoulder, rightShoulder + rotated(arm, armSwing), body, .62f);
    }

    void drawPedestrianSignal(const SceneFrame& pole, const int side, const Color light,
        const float phase, const AvenueHaze& haze)
    {
        constexpr float k_lensRadius{ 3.05f };
        constexpr float k_bodyHalfWidth{ 4.25f };
        constexpr float k_bodyHalfHeight{ 4.75f };
        constexpr float k_figureScale{ .92f };
        const FloatPoint center = { -4.2f * side, -32 };
        const SceneFrame face = pole.within(Matrix3x2{
            .a = .78f * side, .b = .16f, .d = 1, .e = center.x, .f = center.y
        });
        fillRoundedBox(face,
            { -k_bodyHalfWidth, -k_bodyHalfHeight, k_bodyHalfWidth, k_bodyHalfHeight },
            1.0f, SolidColor{ haze(0xFF2A2630) });
        fillDisc(face, {}, k_lensRadius, SolidColor{ light });
        // The face's y grows down the canvas; the figure is drawn with its head up.
        const SceneFrame figure = face.within(Matrix3x2::Scale(k_figureScale, -k_figureScale));
        const Color ink = haze(0xFF1E2226);
        const bool walking = isWalkPhase(phase);
        if (!walking)
        {
            drawPedestrianFigure(figure, false, 0, ink);
        }
        else
        {
            constexpr float k_walkGaitHz{ 1.45f };
            constexpr float k_hurryGaitHz{ 2.70f };
            const float walkSeconds = (phase - k_walkStart) * k_signalCycleSeconds;
            const float hurrySeconds = std::max(0.0f, phase - k_walkHurryStart)
                * k_signalCycleSeconds;
            const float gaitSeconds = phase < k_walkHurryStart
                ? walkSeconds
                : (k_walkHurryStart - k_walkStart) * k_signalCycleSeconds
                    + hurrySeconds * (k_hurryGaitHz / k_walkGaitHz);
            drawPedestrianFigure(figure, true, k_2Pi * gaitSeconds * k_walkGaitHz, ink);
        }
        drawSignalHalo(pole, center, k_lensRadius, light);
    }

    void drawLuminaire(const SceneFrame& fixture, const float halfWidth, const Color emission, const AvenueHaze& haze)
    {
        const Color light = haze.glowing(emission);
        drawGlow(fixture, { 0, .5f }, halfWidth * 2.4f, light.withOpacity(.38f), .83f);
        fillRoundedBox(fixture, { -halfWidth, -1.9f, halfWidth, .35f }, 1.1f, SolidColor{ haze(0xFF51474A) });
        fillOval(fixture, { 0, .35f }, halfWidth - .4f, .65f, SolidColor{ light });
    }

    StreetPole streetPole(const SceneFrame& post, const float halfWidth, const int side, const AvenueHaze& haze)
    {
        constexpr float k_minWidthPixels = 1.5f;
        constexpr float k_shadedWidthPixels = 4.0f;
        constexpr Color k_flatColor = 0xFF6E5F66;
        const Matrix3x2 toPixels = post.canvas.transform() * post.toCanvas;
        const float pixelsPerUnit = toPixels.transformVector({ 1, 0 }).length();
        const float widthPixels = 2 * halfWidth * pixelsPerUnit;
        // On a narrow pole, a pan moves the same pixel between the dark edge and the highlight.
        if (widthPixels <= k_minWidthPixels)
        {
            const float visibleHalfWidth = pixelsPerUnit > 0 ? .5f * k_minWidthPixels / pixelsPerUnit : halfWidth;
            return { visibleHalfWidth, SolidColor{ haze(k_flatColor) } };
        }
        const float curbEdge = side * halfWidth;
        LinearGradient gradient = { { -curbEdge, 0 }, { curbEdge, 0 }, {
            { 0, 0xFF38323D }, { .34f, 0xFF5C5359 }, { .70f, 0xFFA89283 }, { 1, 0xFF564A4E }
        } };
        const float shading = smoothStep(k_minWidthPixels, k_shadedWidthPixels, widthPixels);
        for (GradientStop& stop : gradient.stops)
        {
            stop.color = haze(Color::between(k_flatColor, stop.color, shading));
        }
        return { halfWidth, std::move(gradient) };
    }

    void drawVehicleSignal(const SceneFrame& head, const float phase, const float greenStart, const AvenueHaze& haze)
    {
        struct Lamp
        {
            float y;
            Color color;
            bool lit;
        };
        constexpr float k_lensRadius{ 3.4f };
        const Lamp lamps[] = {
            { 4, 0xFFFF5543, phase < greenStart },
            { 12.6f, 0xFFFFBF43, phase >= k_amberStart },
            { 21.2f, 0xFF67D6A3, phase >= greenStart && phase < k_amberStart }
        };
        fillRoundedBox(head, { -6.5f, -2, 6.5f, 27 }, 2.5f, SolidColor{ haze(0xFF755C4B) });
        fillRoundedBox(head, { -5.6f, -1, 5.6f, 26.4f }, 2, SolidColor{ haze(0xFF292631) });
        for (const Lamp& lamp : lamps)
        {
            if (lamp.lit)
            {
                drawSignalHalo(head, { 0, lamp.y }, k_lensRadius, haze.glowing(lamp.color));
            }
        }
        for (const Lamp& lamp : lamps)
        {
            fillOval(head, { 0, lamp.y - .8f }, 4.3f, k_lensRadius, SolidColor{ haze(0xFF25232E) });
            fillDisc(head, { 0, lamp.y }, k_lensRadius,
                SolidColor{ lamp.lit ? haze.glowing(lamp.color) : haze(Color::between(0xFF25232E, lamp.color, .16f)) });
            if (lamp.lit)
            {
                fillDisc(head, { -.6f, lamp.y - .6f }, 1.5f,
                    SolidColor{ haze.glowing(Color::between(lamp.color, 0xFFFFE9BD, .55f)) });
            }
        }
    }

    // The reflective paint catches the light. The dark ink takes the full street haze.
    void drawCrosswalkSign(const SceneFrame& sign, const AvenueHaze& haze)
    {
        fillRoundedBox(sign, { -5.3f, -5.3f, 5.3f, 5.3f }, .7f, SolidColor{ haze.glowing(0xFFBEB9AF) });
        fillRoundedBox(sign, { -4.9f, -4.9f, 4.9f, 4.9f }, .5f, SolidColor{ haze.glowing(0xFF41657E) });
        PixelPath triangle;
        triangle.moveTo(0, -4.3f);
        triangle.lineTo(4.5f, 3.8f);
        triangle.lineTo(-4.5f, 3.8f);
        triangle.close();
        fillShape(sign, triangle, SolidColor{ haze.glowing(0xFFF1E8D6) });
        const SolidColor ink{ haze(0xFF343944) };
        fillDisc(sign, { .65f, -1.8f }, .63f, ink);
        PixelPath figure;
        figure.moveTo(.35f, -.8f);
        figure.lineTo(-.45f, .9f);
        figure.lineTo(-1.85f, 2.7f);
        figure.moveTo(-.45f, .9f);
        figure.lineTo(.8f, 1.55f);
        figure.lineTo(1.35f, 2.7f);
        figure.moveTo(-1.65f, .55f);
        figure.lineTo(-1.05f, -.55f);
        figure.lineTo(.35f, -.8f);
        figure.lineTo(1.15f, .15f);
        figure.lineTo(2.05f, .5f);
        strokeShape(sign, figure, ink, .72f);
    }

    void drawTwoWayTrafficSign(const SceneFrame& sign, const AvenueHaze& haze)
    {
        const SceneFrame diamond = sign.within(Matrix3x2::Rotation(k_2Pi / 8));
        const SolidColor ink{ haze(0xFF3E3536) };
        fillRoundedBox(diamond, { -3.9f, -3.9f, 3.9f, 3.9f }, .5f, ink);
        fillRoundedBox(diamond, { -3.5f, -3.5f, 3.5f, 3.5f }, .35f, SolidColor{ haze.glowing(0xFFEBC77D) });

        PixelPath arrow;
        arrow.moveTo(1.25f, -2.85f);
        arrow.lineTo(2.7f, -.85f);
        arrow.lineTo(1.8f, -.85f);
        arrow.lineTo(1.8f, 2.1f);
        arrow.lineTo(.7f, 2.1f);
        arrow.lineTo(.7f, -.85f);
        arrow.lineTo(-.2f, -.85f);
        arrow.close();
        fillShape(sign, arrow, ink);
        fillShape(sign, arrow, ink, Matrix3x2::Scale(-1));
    }

    void drawCrosswalkGantry(const Avenue& avenue, const SceneFrame& ground, const float phase, const float greenStart)
    {
        constexpr float k_halfSpan = 1.08f * k_roadHalfWidth;
        constexpr float k_top{ -46 };
        constexpr float k_bottom{ -40.5f };
        constexpr int k_braceCount{ 24 };
        const AvenueHaze haze = streetHaze(avenue.theme, k_signalDepth);
        const float depth = avenue.camera.projectDepth(k_signalDepth);
        const float scale = depth * avenue.roadHalfWidth / k_roadHalfWidth;
        const float curbHeight = k_curbHeightFraction * avenue.roadHalfWidth;
        const float y = std::lerp(avenue.horizon, avenue.height - curbHeight, depth);
        const SceneFrame gantry = ground.within(Matrix3x2::Translation(0, y) * Matrix3x2::Scale(scale));
        const SolidColor steel{ haze(0xFF544B50) };
        const SolidColor rim{ haze(0xFF827270) };
        const Color pedestrianLight = haze.glowing(pedestrianSignalLight(phase));
        // Draw the braces before the posts so each pole hides where they meet it.
        for (const int side : { -1, 1 })
        {
            const float postX = side * k_halfSpan;
            const SceneFrame post = gantry.within(Matrix3x2::Translation(postX, 0));
            drawSegment(post, { 0, k_bottom + 6 }, { -7.5f * side, k_bottom }, steel, 1.15f);
        }
        PixelPath braces;
        braces.moveTo(-k_halfSpan, k_bottom);
        for (int brace = 1; brace <= k_braceCount; ++brace)
        {
            const float x = std::lerp(-k_halfSpan, k_halfSpan, static_cast<float>(brace) / k_braceCount);
            braces.lineTo(x, brace % 2 == 0 ? k_bottom : k_top);
        }
        strokeShape(gantry, braces, steel, .83f);
        drawSegment(gantry, { -k_halfSpan, k_bottom }, { k_halfSpan, k_bottom }, steel, 1.65f);
        for (const int side : { -1, 1 })
        {
            const float postX = side * k_halfSpan;
            const SceneFrame post = gantry.within(Matrix3x2::Translation(postX, 0));
            fillOval(post, { .6f, 0 }, 2.45f, .85f, SolidColor{ haze(0x423E3339) });
            const StreetPole pole = streetPole(post, 1.1f, side, haze);
            const StreetPole base = streetPole(post, 1.7f, side, haze);
            fillBox(post, { -pole.halfWidth, k_top, pole.halfWidth, 0 }, pole.brush);
            fillRoundedBox(post, { -base.halfWidth, -2.8f, base.halfWidth, 0 }, .45f, base.brush);
            drawPedestrianSignal(post.within(Matrix3x2::Scale(.70f)), side, pedestrianLight, phase, haze);
        }
        // The top rail draws over the posts; the rest of the frame sits behind them.
        drawSegment(gantry, { -k_halfSpan, k_top }, { k_halfSpan, k_top }, rim, 1.45f);
        drawTwoWayTrafficSign(gantry.within(Matrix3x2::Translation(0, std::midpoint(k_top, k_bottom))), haze);
        for (const int side : { -1, 1 })
        {
            const float signalX = side * .65f * k_roadHalfWidth;
            const float signX = side * .86f * k_roadHalfWidth;
            const float lampX = side * k_crosswalkLampOffset * k_roadHalfWidth;
            drawSegment(gantry, { signalX, k_bottom }, { signalX, k_bottom + 2.5f }, steel, 1.05f);
            const SceneFrame head = gantry.within(Matrix3x2::Translation(signalX, k_bottom + 2.5f) * Matrix3x2::Scale(.4f));
            drawVehicleSignal(head, phase, greenStart, haze);
            drawCrosswalkSign(gantry.within(Matrix3x2::Translation(signX, std::midpoint(k_top, k_bottom))), haze);
            drawLuminaire(gantry.within(Matrix3x2::Translation(lampX, k_bottom + 1.5f)), 3.7f, k_crosswalkLight, haze);
        }
    }
}
