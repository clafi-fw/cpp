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

    LampLight lampLight(const Color emission, const float intensity, const float presence)
    {
        // Subtract the halo's share before fading the lens and halo together.
        const Color halo = emission.withOpacity(intensity);
        const Color lens = Color::between(emission, 0xFF000000, halo.opacity());
        return { lens.withOpacity(presence), halo.faded(presence) };
    }

    void drawLampHalo(const SceneFrame& frame, const FloatPoint center, const FloatPoint reach,
        const float rim, const Color halo)
    {
        frame.fillRectangle(FloatRect::FromCenter(center, reach), RadialGradient{
            .center = center,
            .radiusX = reach.x,
            .radiusY = reach.y,
            .stops = {
                { 0, halo }, { rim, halo },
                { std::lerp(rim, 1.0f, .65f), halo.faded(.27f) },
                { 1, halo.withAlpha(0) }
            }
        }, BlendMode::Additive);
    }

    bool isWalkPhase(const float phase)
    {
        return phase >= k_walkStart && phase < k_walkEnd;
    }

    Color pedestrianSignalLight(const CityColors colors, const float phase)
    {
        const StreetLighting& lighting = cityLighting(colors.theme).street;
        return isWalkPhase(phase) ? lighting.roadTint.apply(colors(0xFF79DCAC)) : colors.materials().pedestrianStop;
    }

    struct SignalLamp
    {
        float y;
        Color color;
        bool isLit;
    };

    using SignalLamps = std::array<SignalLamp, 3>;

    SignalLamps vehicleSignalLamps(const CityColors colors, const float phase, const float greenStart)
    {
        const Color green = cityLighting(colors.theme).street.roadTint.apply(colors(0xFF67D6A3));
        return {
            SignalLamp{ 4, colors.materials().trafficStop, phase < greenStart },
            SignalLamp{ 12.6f, colors(0xFFFFBF43), phase >= k_amberStart },
            SignalLamp{ 21.2f, green, phase >= greenStart && phase < k_amberStart }
        };
    }

    constexpr float k_gantryHalfSpan = k_signalPostOffset * k_roadHalfWidth;
    constexpr float k_signalHaloWidth{ 3.808f }; // gantry units beyond the lens rim
    constexpr float k_vehicleSignalScale{ .4f };
    constexpr float k_walkSignalScale{ .90f };
    constexpr float k_walkLensRadius{ 4.1f };
    constexpr float k_walkLensInset{ 1.5f };
    constexpr float k_walkSignalOffset = k_gantryHalfSpan - k_walkLensInset;
    constexpr float k_lowerRailY{ -k_crosswalkLampHeight - 1.5f };
    constexpr float k_signalOffset = .65f * k_roadHalfWidth;
    constexpr float k_signalY = k_lowerRailY + 2.5f;
    constexpr float k_gantryLampOffset = k_crosswalkLampOffset * k_roadHalfWidth;

    SceneFrame gantryFrame(const Avenue& avenue, const SceneFrame& ground)
    {
        const float scale = k_signalDepth * avenue.roadHalfWidth / k_roadHalfWidth;
        const float curbHeight = k_curbHeightFraction * avenue.roadHalfWidth;
        return avenue.uprightAt(ground, avenue.roadPoint(k_signalDepth, 0, curbHeight), scale);
    }

    void drawSignalReflection(const SceneFrame& surface, const FloatPoint center, const float scale, const Color light)
    {
        surface.drawGlow(center, 17 * scale, light.withOpacity(.19f * light.opacity()), 2.5f, BlendMode::Additive);
        surface.drawGlow(center, 7 * scale, light.withOpacity(.10f * light.opacity()), 2.8f, BlendMode::Additive);
    }

    void drawCrosswalkReflections(const Avenue& avenue, const SceneFrame& ground, const float phase, const float greenStart)
    {
        // Keep each reflection directly below its light as the camera sways.
        const CityColors colors = { avenue.theme };
        SceneFrame reflection = gantryFrame(avenue, ground);
        constexpr float k_walkDepth = 1.20f * k_crosswalkMiddle;
        reflection.toCanvas.f = ground.toCanvas.transform(avenue.roadPoint(k_walkDepth, 0)).y;
        drawSignalReflection(reflection, { -k_walkSignalOffset, 0 }, k_walkDepth / k_signalDepth,
            avenue.streetHaze(k_walkDepth).glowing(pedestrianSignalLight(colors, phase)));

        constexpr float k_vehicleDepth = 1.15f * k_crosswalkMiddle;
        reflection.toCanvas.f = ground.toCanvas.transform(avenue.roadPoint(k_vehicleDepth, 0)).y;
        for (const SignalLamp& lamp : vehicleSignalLamps(colors, phase, greenStart))
        {
            if (lamp.isLit)
            {
                drawSignalReflection(reflection, { -k_signalOffset, 0 }, k_vehicleDepth / k_signalDepth,
                    avenue.streetHaze(k_vehicleDepth).glowing(lamp.color));
            }
        }

        constexpr float k_lampDepth = 1.12f * k_crosswalkMiddle;
        constexpr float k_lampScale = k_lampDepth / k_signalDepth;
        constexpr FloatPoint k_lampCenter{ -k_gantryLampOffset, 0 };
        reflection.toCanvas.f = ground.toCanvas.transform(avenue.roadPoint(k_lampDepth, 0)).y;
        const Color light = avenue.streetHaze(k_lampDepth).glowing(colors(k_crosswalkLight));
        reflection.drawGlow(k_lampCenter, 15 * k_lampScale, light.withOpacity(.18f), 2.0f, BlendMode::Additive);
        reflection.drawGlow(k_lampCenter, 6 * k_lampScale, light.withOpacity(.10f), 1.8f, BlendMode::Additive);
    }

    void drawSignalHalo(const SceneFrame& fixture, const float fixtureScale, const FloatPoint center,
        const float lensRadius, const Color halo)
    {
        const float reach = lensRadius + k_signalHaloWidth / fixtureScale;
        drawLampHalo(fixture, center, FloatPoint{ reach }, lensRadius / reach, halo);
    }

    void drawPedestrianFigure(const SceneFrame& face, const bool walking, const float gait,
        const Color ink)
    {
        const SolidColor body{ ink };
        constexpr float k_headRadius{ .7f };
        if (!walking)
        {
            face.fillCircle({ 0, 2.5f }, k_headRadius, body);
            face.drawLine({ 0, 1.95f }, { 0, -.5f }, body, .9f);
            face.drawLine({ 0, 1.45f }, { -1.0f, -.25f }, body, .65f);
            face.drawLine({ 0, 1.45f }, { 1.0f, -.25f }, body, .65f);
            face.drawLine({ 0, -.5f }, { -.55f, -2.9f }, body, .78f);
            face.drawLine({ 0, -.5f }, { .55f, -2.9f }, body, .78f);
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
        face.fillCircle({ 0, 2.5f + bob }, k_headRadius, body);
        face.drawLine({ 0, 1.95f + bob }, hip, body, .95f);
        const FloatPoint leg = { 0.0f, -k_legLength };
        face.drawLine(hip, hip + rotated(leg, -legSwing), body, .82f);
        face.drawLine(hip, hip + rotated(leg, legSwing), body, .82f);
        const FloatPoint arm = { 0.0f, -k_armLength };
        face.drawLine(leftShoulder, leftShoulder + rotated(arm, -armSwing), body, .62f);
        face.drawLine(rightShoulder, rightShoulder + rotated(arm, armSwing), body, .62f);
    }

    void drawPedestrianSignal(const SceneFrame& pole, const int side, const Color light,
        const float phase, const AtmosphericHaze& haze)
    {
        const CityColors colors = haze.colors;
        constexpr float k_bodyHalfWidth{ 5.25f };
        constexpr float k_bodyHalfHeight{ 5.75f };
        constexpr float k_figureScale{ 1.10f };
        constexpr float k_haloOpacity{ .35f };
        const SceneFrame fixture = pole.within(Matrix3x2::Translation(-k_walkLensInset * side, -22.4f)
            * Matrix3x2::Scale(k_walkSignalScale));
        const SceneFrame face = fixture.within(Matrix3x2{ .a = .78f * side, .b = .16f, .d = 1 });
        face.fillRoundedRectangle(
            { -k_bodyHalfWidth, -k_bodyHalfHeight, k_bodyHalfWidth, k_bodyHalfHeight },
            1.0f, SolidColor{ haze(colors(0xFF2A2630)) });
        const LampLight signal = lampLight(light, k_haloOpacity, 1);
        face.fillCircle({}, k_walkLensRadius, SolidColor{ signal.lens });
        // The face's y grows down the canvas; the figure is drawn with its head up.
        const SceneFrame figure = face.within(Matrix3x2::Scale(k_figureScale, -k_figureScale));
        const Color ink = haze(colors(0xFF1E2226));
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
        drawSignalHalo(fixture, k_walkSignalScale, {}, k_walkLensRadius, signal.halo);
    }

    void drawLampBulb(const SceneFrame& frame, const float halfWidth, const float lensHalfHeight,
        const Color emission, const float haloOpacity)
    {
        constexpr FloatPoint k_center{ 0, .35f };
        const float lensHalfWidth = halfWidth - .4f;
        const float spread = 2.4f * halfWidth;
        const FloatPoint reach{ spread / .83f, spread };
        const LampLight light = lampLight(emission, haloOpacity, 1);
        frame.fillEllipse(k_center, lensHalfWidth, lensHalfHeight, SolidColor{ light.lens });
        drawLampHalo(frame, k_center, reach, lensHalfWidth / reach.x, light.halo);
    }

    void drawLuminaire(const SceneFrame& fixture, const float halfWidth, const Color emission, const AtmosphericHaze& haze)
    {
        fixture.fillRoundedRectangle({ -halfWidth, -1.9f, halfWidth, .35f }, 1.1f, SolidColor{ haze(haze.colors(0xFF51474A)) });
        drawLampBulb(fixture, halfWidth, .65f, haze.glowing(emission), .38f);
    }

    struct StreetPole
    {
        float halfWidth;
        Brush brush;
    };

    StreetPole streetPole(const SceneFrame& post, const float halfWidth, const int side, const AtmosphericHaze& haze,
        const Color windowLight, const Color shadow)
    {
        const CityColors colors = haze.colors;
        constexpr float k_minWidthPixels = 1.5f;
        constexpr float k_shadedWidthPixels = 4.0f;
        const auto& lighting = cityLighting(colors.theme);
        const Color reflected = lighting.storefrontTint.apply(windowLight);
        const auto finish = [&](const Color paint, const float exposure) {
            return windowLight.isTransparent() ? paint
                : Color::between(shadow, reflected, exposure * lighting.artificialLightScale);
        };
        const Color flatColor = finish(colors(0xFF6E5F66), .36f);
        const Matrix3x2 toPixels = post.canvas.transform() * post.toCanvas;
        const float pixelsPerUnit = toPixels.transformVector({ 1, 0 }).length();
        const float widthPixels = 2 * halfWidth * pixelsPerUnit;
        // On a narrow pole, a pan moves the same pixel between the dark edge and the highlight.
        if (widthPixels <= k_minWidthPixels)
        {
            const float visibleHalfWidth = pixelsPerUnit > 0 ? .5f * k_minWidthPixels / pixelsPerUnit : halfWidth;
            return { visibleHalfWidth, SolidColor{ haze(flatColor) } };
        }
        const float curbEdge = side * halfWidth;
        LinearGradient gradient = { { -curbEdge, 0 }, { curbEdge, 0 }, {
            { 0, finish(colors(0xFF38323D), 0) }, { .34f, finish(colors(0xFF5C5359), .10f) },
            { .70f, finish(colors(0xFFA89283), .96f) }, { 1, finish(colors(0xFF564A4E), .38f) }
        } };
        const float shading = smoothStep(k_minWidthPixels, k_shadedWidthPixels, widthPixels);
        for (GradientStop& stop : gradient.stops)
        {
            stop.color = haze(Color::between(flatColor, stop.color, shading));
        }
        return { halfWidth, std::move(gradient) };
    }

    LinearGradient poleShade(const float top, const Color metal)
    {
        return { { 0, top }, { 0, 0 }, {
            { 0, metal.withOpacity(.86f) }, { .66f, metal.withOpacity(0) }, { 1, metal.withOpacity(.22f) }
        } };
    }

    void drawPoleBaseShadow(const SceneFrame& post, const float halfWidth, const int side, const AtmosphericHaze& haze)
    {
        const Color shadow = haze.colors(0xFF090916).withOpacity(1 - haze.amount);
        const FloatPoint towardCurb = {
            -.55f * side * halfWidth,
            .10f * halfWidth
        };
        post.drawGlow(towardCurb, .90f * halfWidth, shadow.faded(.68f), .38f);
        post.drawGlow({}, .42f * halfWidth, shadow.faded(.84f), .28f);
    }

    void drawStreetLamps(const Avenue& avenue, const SceneFrame& ground, const float depth)
    {
        const AtmosphericHaze haze = avenue.streetHaze(depth);
        const float scale = depth * avenue.roadHalfWidth / k_roadHalfWidth;
        const float curbHeight = k_curbHeightFraction * avenue.roadHalfWidth;
        const CityColors colors = { avenue.theme };
        const CityMaterials& materials = colors.materials();
        const Color light = haze.glowing(colors(k_streetLampLight));
        const bool isNearest = depth == k_streetLampDepths.back();
        for (const int side : { -1, 1 })
        {
            const float offset = side * k_streetLampPostOffset * avenue.roadHalfWidth;
            const SceneFrame post = avenue.uprightAt(ground, avenue.roadPoint(depth, offset, curbHeight), scale);
            if (!isVisible(post, { -24, -45, 24, 2 }))
            {
                continue;
            }
            const Color shopLight = side < 0 ? materials.iceCreamWindowLight : materials.opticianWindowLight;
            const Color windowLight = isNearest ? shopLight : Color{};
            const StreetPole pole = streetPole(post, .575f, side, haze, windowLight, materials.unlitSteel);
            const StreetPole base = streetPole(post, k_streetLampBaseHalfWidth, side, haze, windowLight,
                materials.unlitSteel);
            drawPoleBaseShadow(post, base.halfWidth, side, haze);
            const FloatPoint lamp{ -k_streetLampReach * side, -k_streetLampHeight };
            PixelPath mast;
            mast.moveTo(0, -1.5f);
            mast.lineTo(0, -28);
            mast.quadTo({ 0, -33 }, { -5.0f * side, -34 });
            mast.lineTo(lamp.x, lamp.y - .5f);
            post.drawPath(mast, pole.brush, 2 * pole.halfWidth);
            if (isNearest)
            {
                post.drawPath(mast, poleShade(lamp.y, haze(materials.unlitSteel)), 2 * pole.halfWidth);
                const auto spill = [&](const float opacity) {
                    return RadialGradient{
                        .center = lamp, .radiusX = .8f * k_streetLampHeight, .radiusY = 1.4f * k_streetLampHeight,
                        .stops = { { 0, light.withOpacity(opacity) }, { 1, light.withOpacity(0) } }
                    };
                };
                post.drawPath(mast, spill(.24f), 2 * pole.halfWidth);
                // The lamp catches the underside of the bend and the street side of the shaft.
                const float inset = .48f * pole.halfWidth;
                post.drawPath(mast, spill(.64f), .58f * pole.halfWidth, StrokeCap::Round,
                    Matrix3x2::Translation(-side * inset, inset));
            }
            const FloatRect footing{ -base.halfWidth, -3.4f, base.halfWidth, 0 };
            post.fillRoundedRectangle(footing, .4f, base.brush);
            if (isNearest)
            {
                post.fillRoundedRectangle(footing, .4f, RadialGradient{
                    .center = { -.56f * side * base.halfWidth, footing.top },
                    .radiusX = base.halfWidth, .radiusY = 1.6f * footing.height(),
                    .stops = { { 0, light.withOpacity(.58f) }, { 1, light.withOpacity(0) } }
                });
            }
            const SceneFrame fixture = post.within(Matrix3x2::Translation(lamp));
            drawLuminaire(fixture, k_streetLampHalfWidth, colors(k_streetLampLight), haze);
        }
    }

    void drawVehicleSignal(const SceneFrame& head, const float phase, const float greenStart, const AtmosphericHaze& haze)
    {
        const CityColors colors = haze.colors;
        constexpr float k_lensRadius{ 3.4f };
        constexpr float k_haloOpacity{ .62f };
        const SignalLamps lamps = vehicleSignalLamps(colors, phase, greenStart);
        head.fillRoundedRectangle({ -6.5f, -2, 6.5f, 27 }, 2.5f, SolidColor{ haze(colors(0xFF755C4B)) });
        head.fillRoundedRectangle({ -5.6f, -1, 5.6f, 26.4f }, 2, SolidColor{ haze(colors(0xFF292631)) });
        const Color shade = colors(0xFF25232E);
        for (const SignalLamp& lamp : lamps)
        {
            head.fillEllipse({ 0, lamp.y - .8f }, 4.3f, k_lensRadius, SolidColor{ haze(shade) });
            if (!lamp.isLit)
            {
                const Color glass = haze(Color::between(shade, lamp.color, .16f));
                head.fillCircle({ 0, lamp.y }, k_lensRadius, SolidColor{ glass });
            }
        }
        for (const SignalLamp& lamp : lamps)
        {
            if (lamp.isLit)
            {
                const FloatPoint center = { 0, lamp.y };
                const LampLight signal = lampLight(haze.glowing(lamp.color), k_haloOpacity, 1);
                head.fillCircle(center, k_lensRadius, SolidColor{ signal.lens });
                drawSignalHalo(head, k_vehicleSignalScale, center, k_lensRadius, signal.halo);
            }
        }
    }

    // The reflective paint catches the light. The dark ink takes the full street haze.
    void drawCrosswalkSign(const SceneFrame& sign, const AtmosphericHaze& haze)
    {
        const CityColors colors = haze.colors;
        const SolidColor rim{ haze.reflective(colors.sign(0xFFBEB9AF)) };
        const SolidColor field{ haze.reflective(colors.sign(0xFF41657E)) };
        sign.fillRoundedRectangle({ -5.3f, -5.3f, 5.3f, 5.3f }, .7f, rim);
        sign.fillRoundedRectangle({ -4.9f, -4.9f, 4.9f, 4.9f }, .5f, field);
        PixelPath triangle;
        triangle.moveTo(0, -4.3f);
        triangle.lineTo(4.5f, 3.8f);
        triangle.lineTo(-4.5f, 3.8f);
        triangle.close();
        sign.fillPath(triangle, SolidColor{ haze.reflective(colors.sign(0xFFF1E8D6)) });
        const SolidColor ink{ haze(colors.sign(0xFF343944)) };
        sign.fillCircle({ .65f, -1.8f }, .63f, ink);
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
        sign.drawPath(figure, ink, .72f);
    }

    void drawTwoWayTrafficSign(const SceneFrame& sign, const AtmosphericHaze& haze)
    {
        const CityColors colors = haze.colors;
        const SceneFrame diamond = sign.within(Matrix3x2::Rotation(k_2Pi / 8));
        const SolidColor ink{ haze(colors.sign(0xFF3E3536)) };
        diamond.fillRoundedRectangle({ -3.9f, -3.9f, 3.9f, 3.9f }, .5f, ink);
        const SolidColor field{ haze.reflective(colors.sign(0xFFEBC77D)) };
        diamond.fillRoundedRectangle({ -3.5f, -3.5f, 3.5f, 3.5f }, .35f, field);

        PixelPath arrow;
        arrow.moveTo(1.25f, -2.85f);
        arrow.lineTo(2.7f, -.85f);
        arrow.lineTo(1.8f, -.85f);
        arrow.lineTo(1.8f, 2.1f);
        arrow.lineTo(.7f, 2.1f);
        arrow.lineTo(.7f, -.85f);
        arrow.lineTo(-.2f, -.85f);
        arrow.close();
        sign.fillPath(arrow, ink);
        sign.fillPath(arrow, ink, Matrix3x2::Scale(-1));
    }

    void GantryLights::draw() const
    {
        for (const int side : { -1, 1 })
        {
            const float signalX = side * k_signalOffset;
            const float lampX = side * k_gantryLampOffset;
            const SceneFrame head = gantry.within(Matrix3x2::Translation(signalX, k_signalY)
                * Matrix3x2::Scale(k_vehicleSignalScale));
            if (isVisible(head, { -14, -10, 14, 35 }))
            {
                drawVehicleSignal(head, phase, greenStart, haze);
            }
            const SceneFrame fixture = gantry.within(Matrix3x2::Translation(lampX, -k_crosswalkLampHeight));
            if (isVisible(fixture, { -12, -10, 12, 10 }))
            {
                drawLuminaire(fixture, k_crosswalkLampHalfWidth, haze.colors(k_crosswalkLight), haze);
            }
        }
    }

    GantryLights drawCrosswalkGantry(const Avenue& avenue, const SceneFrame& ground, const float phase,
        const float greenStart)
    {
        constexpr float k_top{ -46 };
        constexpr float k_postReach = k_walkLensInset + k_walkLensRadius * k_walkSignalScale + k_signalHaloWidth;
        constexpr float k_gantryReach = k_gantryHalfSpan + k_postReach;
        constexpr float k_signY = std::midpoint(k_top, k_lowerRailY);
        constexpr int k_braceCount{ 24 };
        const AtmosphericHaze haze = avenue.streetHaze(k_signalDepth);
        const SceneFrame gantry = gantryFrame(avenue, ground);
        if (!isVisible(gantry, { -k_gantryReach, k_top - 6, k_gantryReach, 2 }))
        {
            return { gantry, haze, phase, greenStart };
        }
        const CityColors colors = { avenue.theme };
        const StreetLighting& lighting = cityLighting(avenue.theme).street;
        const Color poleShadow = lighting.gantryShadow;
        const Color metal = haze(lighting.gantrySteel);
        const SolidColor steel{ metal };
        const SolidColor rim{ haze(lighting.gantryRim) };
        const Color pedestrianLight = haze.glowing(pedestrianSignalLight(colors, phase));

        const FloatPoint diskOnCanvas = avenue.frame.toCanvas.transform(sunPosition(avenue));
        const Color light = haze(cityPalette(avenue.theme).sunGlow);
        const Brush contour = RadialGradient{
            .center = { gantry.toCanvas.inverse().transform(diskOnCanvas).x, k_top },
            .radiusX = k_gantryHalfSpan,
            .radiusY = 2 * (k_lowerRailY - k_top),
            .stops = {
                { 0, light.withOpacity(.72f) }, { .5f, light.withOpacity(.48f) }, { 1, light.withOpacity(.26f) }
            }
        };
        const auto drawBeam = [&](const FloatPoint from, const FloatPoint to, const SolidColor& paint,
            const float width) {
            gantry.drawLine(from, to, paint, width);
            const float edgeWidth = .20f * width;
            const FloatPoint offset = {
                0,
                .5f * (edgeWidth - width)
            };
            gantry.drawLine(from + offset, to + offset, contour, edgeWidth);
        };

        // Draw the braces before the posts so each pole hides where they meet it.
        for (const int side : { -1, 1 })
        {
            const float postX = side * k_gantryHalfSpan;
            drawBeam({ postX, k_lowerRailY + 6 }, { postX - 7.5f * side, k_lowerRailY }, steel, 1.15f);
        }
        PixelPath braces;
        braces.moveTo(-k_gantryHalfSpan, k_lowerRailY);
        for (int brace = 1; brace <= k_braceCount; ++brace)
        {
            const float x = std::lerp(-k_gantryHalfSpan, k_gantryHalfSpan, static_cast<float>(brace) / k_braceCount);
            braces.lineTo(x, brace % 2 == 0 ? k_lowerRailY : k_top);
        }
        gantry.drawPath(braces, steel, .83f);
        gantry.drawPath(braces, contour, .15f, StrokeCap::Round, Matrix3x2::Translation(0, -.36f));
        drawBeam({ -k_gantryHalfSpan, k_lowerRailY }, { k_gantryHalfSpan, k_lowerRailY }, steel, 1.65f);
        for (const int side : { -1, 1 })
        {
            const float postX = side * k_gantryHalfSpan;
            const SceneFrame post = gantry.within(Matrix3x2::Translation(postX, 0));
            if (!isVisible(post, { -k_postReach, k_top - 1, k_postReach, 2 }))
            {
                continue;
            }
            const CityMaterials& materials = colors.materials();
            const Color windowLight = side < 0 ? materials.petShopWindowLight : materials.iceCreamWindowLight;
            const StreetPole pole = streetPole(post, 1.1f, side, haze, windowLight, poleShadow);
            const StreetPole base = streetPole(post, k_signalBaseHalfWidth, side, haze, windowLight, poleShadow);
            drawPoleBaseShadow(post, base.halfWidth, side, haze);
            const FloatRect shaft{ -pole.halfWidth, k_top, pole.halfWidth, 0 };
            post.fillRectangle(shaft, pole.brush);
            post.fillRectangle(shaft, poleShade(k_top, metal));
            constexpr float k_postEdgeWidth{ .26f };
            const float edgeX = postX - side * (pole.halfWidth - .5f * k_postEdgeWidth);
            const FloatRect footing = {
                -base.halfWidth,
                -2.8f,
                base.halfWidth,
                0
            };
            gantry.drawLine({ edgeX, k_top }, { edgeX, footing.top }, contour, k_postEdgeWidth);
            post.fillRoundedRectangle(footing, .45f, base.brush);
            drawPedestrianSignal(post, side, pedestrianLight, phase, haze);
        }
        // The top rail covers the ends of the posts.
        drawBeam({ -k_gantryHalfSpan, k_top }, { k_gantryHalfSpan, k_top }, rim, 1.45f);
        const SceneFrame sign = gantry.within(Matrix3x2::Translation(0, k_signY));
        if (isVisible(sign, { -6, -6, 6, 6 }))
        {
            drawTwoWayTrafficSign(sign, haze);
        }
        for (const int side : { -1, 1 })
        {
            const float signalX = side * k_signalOffset;
            const float signX = side * .86f * k_roadHalfWidth;
            gantry.drawLine({ signalX, k_lowerRailY }, { signalX, k_signalY }, steel, 1.05f);
            const SceneFrame crosswalk = gantry.within(Matrix3x2::Translation(signX, k_signY));
            if (isVisible(crosswalk, { -6, -6, 6, 6 }))
            {
                drawCrosswalkSign(crosswalk, haze);
            }
        }
        return { gantry, haze, phase, greenStart };
    }
}
