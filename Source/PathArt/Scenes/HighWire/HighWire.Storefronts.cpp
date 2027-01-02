module ClaFi.PathArt.HighWire.Storefronts;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.HighWire.RoofSigns;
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

    // A storefront's halo, as a share of its display glass height.
    constexpr float k_displayGlowShare{ .04f };

    constexpr float k_pawSignRadius{ 7.4f };
    constexpr float k_saleSignTip{ 38 };
    constexpr float k_saleSignRim{ 1.2f };

    PixelPath saleSignOutline()
    {
        constexpr float k_edge{ k_shopSignHalfWidth };
        PixelPath outline;
        outline.moveTo(-5.5f, k_saleSignTop);
        outline.lineTo(5.5f, k_saleSignTop);
        outline.quadTo({ k_edge, k_saleSignTop }, { k_edge, -29 });
        outline.lineTo(k_edge, 28);
        outline.quadTo({ k_edge, 31 }, { 7.6f, 32 });
        outline.lineTo(.5f, k_saleSignTip - .4f);
        outline.quadTo({ 0, k_saleSignTip }, { -.5f, k_saleSignTip - .4f });
        outline.lineTo(-7.6f, 32);
        outline.quadTo({ -k_edge, 31 }, { -k_edge, 28 });
        outline.lineTo(-k_edge, -29);
        outline.quadTo({ -k_edge, k_saleSignTop }, { -5.5f, k_saleSignTop });
        outline.close();
        return outline;
    }

    NeonTubes shopNeonTubes(const CityColors colors, const Shop& shop, const ShopSign& fixture)
    {
        if (fixture.kind == ShopSignKind::Sale)
        {
            const auto& tint = cityLighting(colors.theme).signTint;
            NeonTubes tubes(2);
            tubes.front().path = saleSignOutline();
            tubes.front().emission = tint.apply(colors.materials().saleRimNeon);
            tubes.front().widthScale = .75f;
            tubes.back().emission = tint.apply(colors.materials().saleLetters);
            PixelPath& letters = tubes.back().path;
            letters.moveTo(3.3f, -25.7f);
            letters.cubicTo({ 1.2f, -28 }, { -3.6f, -27.3f }, { -3.6f, -24.5f });
            letters.cubicTo({ -3.6f, -21 }, { 3.6f, -23 }, { 3.6f, -19.5f });
            letters.cubicTo({ 3.6f, -16.7f }, { -1.2f, -16 }, { -3.6f, -18.3f });

            letters.moveTo(-3.9f, -2.3f);
            letters.lineTo(-.65f, -11.6f);
            letters.quadTo({ 0, -13.1f }, { .65f, -11.6f });
            letters.lineTo(3.9f, -2.3f);
            letters.moveTo(-2.8f, -5.5f);
            letters.lineTo(2.8f, -5.5f);

            letters.moveTo(-3.3f, 2.3f);
            letters.lineTo(-3.3f, 11.5f);
            letters.quadTo({ -3.3f, 12.3f }, { -2.5f, 12.3f });
            letters.lineTo(3.6f, 12.3f);

            letters.moveTo(3.6f, 17);
            letters.lineTo(-2.5f, 17);
            letters.quadTo({ -3.3f, 17 }, { -3.3f, 17.8f });
            letters.lineTo(-3.3f, 26.2f);
            letters.quadTo({ -3.3f, 27 }, { -2.5f, 27 });
            letters.lineTo(3.6f, 27);
            letters.moveTo(-3.3f, 22);
            letters.lineTo(2.5f, 22);
            return tubes;
        }
        if (fixture.kind != ShopSignKind::Emblem)
        {
            // The right wall mirrors the skyline arrow. The digits face the viewer on both sides.
            constexpr FloatPoint k_skylineEntrance{ 75.5f, 114 };
            const bool arrow = fixture.kind == ShopSignKind::DownArrow;
            NeonTubes tubes;
            NeonTube& tube = tubes.emplace_back(arrow ? entranceArrow(colors, k_skylineEntrance) : rooftop24(colors));
            const float across = arrow ? -.31f * fixture.side : .31f;
            tube.path.transform(Matrix3x2::Scale(across, .31f) * Matrix3x2::Translation(0, 19.25f));
            return tubes;
        }

        NeonTubes tubes(2);
        tubes.front().emission = shop.neon;
        tubes.back().emission = colors.sign(k_shopNeonAccent);
        PixelPath& tube = tubes.front().path;
        PixelPath& accent = tubes.back().path;
        switch (shop.kind)
        {
            case ShopKind::Coffee:
            {
                tube.moveTo(-5, -.7f);
                tube.lineTo(2.5f, -.7f);
                tube.quadTo({ 2.3f, 3.2f }, { -.8f, 3.2f });
                tube.quadTo({ -4.5f, 3.2f }, { -5, -.7f });
                tube.moveTo(2.6f, -.4f);
                tube.cubicTo({ 6, -1.7f }, { 6, 2.2f }, { 2, 2 });
                tube.moveTo(-5.4f, 4.7f);
                tube.lineTo(4.4f, 4.7f);
                accent.moveTo(-1, -2.2f);
                accent.cubicTo({ .8f, -3.4f }, { -2.4f, -3.7f }, { -.4f, -5.2f });
                break;
            }
            case ShopKind::Pets:
            {
                addPawPrint(tube, accent, [](const float x, const float y) {
                    return FloatPoint{ x, y };
                });
                break;
            }
            case ShopKind::IceCream:
            {
                tube.moveTo(-4, -.8f);
                tube.cubicTo({ -4.4f, -7.4f }, { 4.6f, -7.4f }, { 4, -.8f });
                tube.quadTo({ 2.2f, 1.1f }, { .7f, -.7f });
                tube.quadTo({ -1.3f, 1.1f }, { -2.4f, -.7f });
                tube.lineTo(-4, -.8f);
                accent.moveTo(-3.6f, 1.1f);
                accent.lineTo(0, 6.2f);
                accent.lineTo(3.6f, 1.1f);
                break;
            }
            case ShopKind::Glasses:
            {
                for (const float x : { -3.5f, 3.5f })
                {
                    tube.addCubicEllipse({ x, .4f }, 2.6f, 2.3f);
                }
                tube.moveTo(-7.5f, -1.6f);
                tube.lineTo(-5.9f, -.4f);
                tube.moveTo(5.9f, -.4f);
                tube.lineTo(7.5f, -1.6f);
                accent.moveTo(-1, -.1f);
                accent.quadTo({ 0, -1.3f }, { 1, -.1f });
                break;
            }
        }
        return tubes;
    }

    [[nodiscard]] SolidColor shopSignMetal(const AtmosphericHaze& haze, const Color emission)
    {
        return { litSignMetal(haze.colors(0xFF52454B), emission, haze) };
    }

    [[nodiscard]] SolidColor shopSignEnamel(const AtmosphericHaze& haze, const Color emission)
    {
        const auto& palette = cityTheme(haze.colors.theme);
        const float intensity = .055f * palette.lighting.artificialLightScale;
        return { haze(addLight(palette.shopSignEnamel, LinearLight::From(emission, intensity))) };
    }

    void drawShopSignBacking(const SceneFrame& sign, const Shop& shop, const ShopSign& fixture,
        const SolidColor& enamel, const SolidColor& bracket)
    {
        const float wallX = fixture.side * k_shopSignProjection;
        const auto drawBracket = [&](const float y) {
            sign.drawLine({ wallX, y }, { 0, y }, bracket, 1.1f);
            sign.drawLine({ wallX, y + 5.8f }, { 0, y }, bracket, .8f);
        };
        if (fixture.kind == ShopSignKind::Sale)
        {
            drawBracket(-26);
            drawBracket(25);
            const PixelPath outline = saleSignOutline();
            sign.fillPath(outline, enamel);
            sign.drawPath(outline, bracket, k_saleSignRim);
            return;
        }
        drawBracket(-4);

        if (fixture.kind == ShopSignKind::Hours)
        {
            sign.fillRoundedRectangle({ -8.7f, -6.3f, 8.7f, 6.3f }, 2.5f, enamel);
        }
        else if (fixture.kind == ShopSignKind::DownArrow)
        {
            sign.fillRoundedRectangle({ -7.35f, -7.2f, 7.35f, 7.2f }, 2.5f, enamel);
        }
        else
        {
            switch (shop.kind)
            {
                case ShopKind::Coffee:
                    sign.fillRoundedRectangle({ -8, -6.5f, 8, 6.5f }, 2.8f, enamel);
                    break;
                case ShopKind::Pets:
                    sign.fillCircle({}, k_pawSignRadius, enamel);
                    break;
                case ShopKind::IceCream:
                    sign.fillRoundedRectangle({ -6.3f, -8, 6.3f, 8 }, 5, enamel);
                    break;
                case ShopKind::Glasses:
                    sign.fillRoundedRectangle({ -9, -4.7f, 9, 4.7f }, 3.5f, enamel);
                    break;
            }
        }
    }

    void drawShopTube(const SceneFrame& sign, const NeonTube& tube, const AtmosphericHaze& haze)
    {
        const float scale = tube.widthScale;
        const Color glass = haze.glowing(tube.emission);
        sign.drawPath(tube.path, {
            PathDrawLayer::OuterGlow(glass.withOpacity(.16f), k_shopTubeGlowReach * scale, StrokeCap::Round,
                GlowFalloff::Smooth, BlendMode::Additive),
            PathDrawLayer::OuterGlow(glass.withOpacity(.27f), 2.85f * scale, StrokeCap::Round,
                GlowFalloff::Smooth, BlendMode::Additive),
            PathDrawLayer::Stroke(glass, 1.3f * scale),
            PathDrawLayer::Stroke(haze.glowing(Color::between(tube.emission, haze.colors(0xFFFFF3DE), .65f)), .48f * scale)
        });
    }

    void drawNeonShopSign(const Avenue& avenue, const SceneFrame& frame, const Shop& shop, const ShopSign& fixture)
    {
        const SceneFrame sign = frame.within(Matrix3x2::Translation(fixture.center) * Matrix3x2::Scale(fixture.depth));
        const FloatRect bounds = fixture.kind == ShopSignKind::Sale
            ? FloatRect{ -k_shopSignHalfWidth, k_saleSignTop, k_shopSignHalfWidth, k_saleSignTip }
            : FloatRect{ -k_shopSignHalfWidth, -8, k_shopSignHalfWidth, 8 };
        if (frame.canvas.backend()->type() == BackendType::Cpu
            && !isVisible(sign, bounds.inflated(k_shopTubeGlowReach)))
        {
            return;
        }
        const AtmosphericHaze haze = avenue.streetHaze(fixture.depth);
        const NeonTubes tubes = shopNeonTubes(haze.colors, shop, fixture);
        const Color enamelLight = fixture.kind == ShopSignKind::Sale ? tubes.back().emission : tubes.front().emission;
        const SolidColor enamel = shopSignEnamel(haze, enamelLight);
        const SolidColor bracket = shopSignMetal(haze, tubes.front().emission);
        drawShopSignBacking(sign, shop, fixture, enamel, bracket);
        for (const NeonTube& tube : tubes)
        {
            drawShopTube(sign, tube, haze);
        }
    }

    [[nodiscard]] PixelPath carmelleLettering()
    {
        PixelPath letters;
        letters.moveTo(17, 7);
        letters.cubicTo({ 23, -2 }, { 11, -2 }, { 4, 6 });
        letters.cubicTo({ -3, 14 }, { 0, 25 }, { 11, 19 });
        letters.quadTo({ 14, 17.5f }, { 17, 14 });

        letters.moveTo(32.8f, 10);
        letters.cubicTo({ 29, 5 }, { 21, 10 }, { 20, 16 });
        letters.cubicTo({ 19, 23 }, { 27, 21 }, { 32, 12.5f });
        letters.moveTo(33.5f, 8);
        letters.lineTo(30.5f, 17);
        letters.quadTo({ 29, 23.5f }, { 37, 16 });

        letters.moveTo(38.5f, 20);
        letters.lineTo(42.5f, 8);
        letters.moveTo(40.5f, 14);
        letters.quadTo({ 46, 6 }, { 51, 8.5f });

        letters.moveTo(51.5f, 20);
        letters.lineTo(55.5f, 8);
        letters.moveTo(53.5f, 14);
        letters.cubicTo({ 59, 6 }, { 66.5f, 6 }, { 64, 13 });
        letters.lineTo(61.5f, 20);
        letters.moveTo(63.5f, 14);
        letters.cubicTo({ 69, 6 }, { 76.5f, 6 }, { 74, 13 });
        letters.lineTo(72.5f, 17);
        letters.quadTo({ 71, 23.5f }, { 79, 16 });

        const auto addLowercaseE = [&](const float x) {
            letters.moveTo(x, 15);
            letters.cubicTo({ x + 7, 15 }, { x + 15, 7 }, { x + 8, 8 });
            letters.cubicTo({ x + 1, 9 }, { x - 4, 21 }, { x + 4, 20 });
            letters.quadTo({ x + 9, 20 }, { x + 14, 14 });
        };
        addLowercaseE(81);
        letters.moveTo(84, 0); // grave accent
        letters.lineTo(88, 4);

        for (const float x : { 97.0f, 109.0f })
        {
            letters.moveTo(x, 14);
            letters.cubicTo({ x + 8, 8 }, { x + 13, -3 }, { x + 6, 1 });
            letters.cubicTo({ x + 1, 4 }, { x - 4, 21 }, { x + 2, 20 });
            letters.quadTo({ x + 5, 20 }, { x + 9, 16 });
        }
        addLowercaseE(121);
        return letters;
    }

    const FloatRect k_carmelleDesign{ -16, -4, 152, 24 };
    constexpr float k_carmelleBorderWidth{ .6f };

    CarmelleSign::CarmelleSign(const SceneFrame& frame, const FloatPoint center, const float width)
        :
        m_sign{ frame.within(Matrix3x2::Translation(center) * Matrix3x2::Scale(width / k_carmelleDesign.width())
            * Matrix3x2::Translation(-k_carmelleDesign.center())) },
        m_panel{ k_carmelleDesign.inflated(4.5f, 3) }
    {
        m_plate.drawRoundedRect(m_panel, 5, 5);
    }

    void CarmelleSign::drawSpill(const AtmosphericHaze& haze) const
    {
        constexpr float k_reach{ 24 };
        if (m_sign.canvas.backend()->type() == BackendType::Cpu && !isVisible(m_sign, m_panel.inflated(k_reach)))
            return;

        const Color light = haze.colors.sign(k_shopNeonAccent).withOpacity(1.44f * neonSpillOpacity(haze));
        m_sign.drawPath(m_plate, {
            PathDrawLayer::Shadow(light, k_reach, GlowFalloff::Smooth, BlendMode::Additive)
        });
    }

    void CarmelleSign::drawReflection(const AtmosphericHaze& haze) const
    {
        constexpr float k_reach{ 4.5f };
        if (!isVisible(m_sign, m_panel.inflated(k_reach)))
            return;

        constexpr float k_backLightShare{ .5f };
        const Color rim = haze.colors.sign(k_shopNeonAccent);
        const SolidColor back{ Color::between(haze(haze.colors(0xFF090910)),
            shopSignEnamel(haze, rim).color, k_backLightShare) };
        const SolidColor edge{ Color::between(haze(haze.colors.materials().cityShadow),
            shopSignMetal(haze, rim).color, k_backLightShare) };
        drawBoard(back, edge);
        const Color gold = haze.glowing(rim);
        m_sign.drawPath(m_plate, {
            PathDrawLayer::OuterGlow(gold.withOpacity(.42f), k_reach, StrokeCap::Round,
                GlowFalloff::Smooth, BlendMode::Additive),
            PathDrawLayer::Stroke(gold, k_carmelleBorderWidth)
        });
    }

    void CarmelleSign::draw(const Shop& shop, const AtmosphericHaze& haze) const
    {
        constexpr float k_tubeScale = 1.75f;
        if (m_sign.canvas.backend()->type() == BackendType::Cpu
            && !isVisible(m_sign, m_panel.inflated(k_shopTubeGlowReach * k_tubeScale)))
        {
            return;
        }

        const Color gold = haze.glowing(haze.colors.sign(k_shopNeonAccent));
        drawBoard(shopSignEnamel(haze, shop.neon), shopSignMetal(haze, shop.neon));
        m_sign.drawPath(m_plate, {
            PathDrawLayer::OuterGlow(gold.withOpacity(.48f), 3.6f, StrokeCap::Round,
                GlowFalloff::Smooth, BlendMode::Additive),
            PathDrawLayer::Stroke(gold, k_carmelleBorderWidth)
        });
        constexpr float k_starInset = 10.5f;
        constexpr float k_starRadius = 4.75f;
        for (const float x : { m_panel.left + k_starInset, m_panel.right - k_starInset })
        {
            const FloatPoint starCenter = { x, 10 };
            m_sign.drawGlow(starCenter, 2 * k_starRadius, gold.withOpacity(.28f), 1, BlendMode::Additive);
            m_sign.drawSparkle(starCenter, k_starRadius, gold);
        }
        drawShopTube(m_sign, { carmelleLettering(), shop.neon, k_tubeScale }, haze);
    }

    void CarmelleSign::drawBoard(const SolidColor& surface, const SolidColor& edge) const
    {
        m_sign.fillPath(m_plate, edge, Matrix3x2::Translation(0, 1));
        m_sign.fillPath(m_plate, surface);
    }

    struct DisplayPaint
    {
        Color ink;
        Color accent;
        Color ivory;
        AtmosphericHaze haze;
    };

    void drawRentalNotice(const SceneFrame& frame, const FloatRect& glass, const bool firstWord, const DisplayPaint& paint)
    {
        PixelPath letters;
        const auto addR = [&](const float x) {
            letters.moveTo(x, 6);
            letters.lineTo(x, 21);
            letters.moveTo(x, 14);
            letters.quadTo({ x, 6 }, { x + 7, 6 });
        };
        if (firstWord)
        {
            // For
            letters.moveTo(13, 0);
            letters.lineTo(0, 0);
            letters.lineTo(0, 21);
            letters.moveTo(0, 10);
            letters.lineTo(10, 10);
            letters.addCubicEllipse({ 23.5f, 13.5f }, 6.5f, 7.5f);
            addR(37);
        }
        else
        {
            // rent
            addR(0);
            letters.moveTo(13.5f, 12.5f);
            letters.lineTo(26.5f, 12.5f);
            letters.cubicTo({ 26.5f, 3.5f }, { 13.5f, 3.5f }, { 13.5f, 13 });
            letters.cubicTo({ 13.5f, 21 }, { 20, 23 }, { 25.5f, 19 });
            letters.moveTo(33, 6);
            letters.lineTo(33, 21);
            letters.moveTo(33, 13);
            letters.cubicTo({ 33, 4 }, { 46, 3 }, { 46, 12 });
            letters.lineTo(46, 21);
            letters.moveTo(57, 1);
            letters.lineTo(57, 16);
            letters.quadTo({ 57, 22 }, { 63, 20.5f });
            letters.moveTo(52.5f, 6);
            letters.lineTo(63, 6);
        }

        // Keep the baselines level across the door even when the panes have different widths.
        const float width = firstWord ? 44.0f : 63.0f;
        const float heightScale = .60f * glass.height() / 26;
        const float widthScale = std::min(.81f * glass.width() / (width + 4), 1.08f * heightScale);
        const SceneFrame sign = frame.within(Matrix3x2::Translation(glass.center())
            * Matrix3x2::Scale(widthScale, heightScale) * Matrix3x2::Translation(-.5f * width, -10.5f));
        const Color enamel = Color::between(paint.ivory, paint.haze.colors(0xFFFFFBF2), .75f);
        sign.drawPath(letters, SolidColor{ paint.haze(paint.ink) }, 4.3f, StrokeCap::Round, Matrix3x2::Translation(.4f, .8f));
        sign.drawPath(letters, SolidColor{ paint.haze(enamel) }, 3.8f);
    }

    DisplayPaint displayPaint(const Shop& shop, const Color paint, const AtmosphericHaze& haze)
    {
        return { Color::between(paint, shop.windowLight, .19f), shop.accentColor(),
            Color::between(shop.windowLight, haze.colors(0xFFFFEED0), .66f), haze };
    }

    DisplayPaint samplePaint(const DisplayPaint& display, const Shop& shop)
    {
        const CityColors colors = display.haze.colors;
        return { colors.emission(Color::between(display.ink, display.accent, .37f)), colors.emission(display.accent),
            colors.emission(Color::between(display.ivory, shop.windowLight, .82f)), display.haze };
    }

    constexpr float k_archCrown = k_shopFacadeFloors - k_shopWindowHeadInset;
    constexpr float k_archRise{ .312f };

    void drawDoorCanopy(const SceneFrame& frame, const auto& wall, const auto& edge, const float crown,
        const DisplayPaint& paint)
    {
        constexpr int k_stripeCount{ 9 };
        constexpr float k_stripeAngle = std::numbers::pi_v<float> / k_stripeCount;
        constexpr float k_halfWidth = (k_shopDoorEnd - k_shopDoorStart) * .5f;
        constexpr float k_lipDrop{ .10f };
        constexpr float k_hemHeight{ .06f };
        constexpr float k_hemDrop = k_lipDrop + k_hemHeight;
        const float spring = crown - k_archRise;
        const auto fabric = [&](const Color color, const float light) {
            return SolidColor{ paint.haze(Color::between(paint.ink, color, light)) };
        };

        struct CanopySection
        {
            FloatPoint mount;
            FloatPoint lip;
            FloatPoint hem;
        };
        const auto section = [&](const float angle, const float radius, const float scallop) -> CanopySection {
            const float along = k_shopDoorCenter - k_halfWidth * radius * std::cos(angle);
            const float height = spring + k_archRise * radius * std::sin(angle);
            return {
                wall(along, height),
                edge(along, height - k_lipDrop),
                edge(along, height - k_hemDrop - scallop)
            };
        };

        PixelPath sides;
        for (const float along : { k_shopDoorStart, k_shopDoorEnd })
        {
            addQuad(sides, wall(along, spring), edge(along, spring - k_lipDrop),
                edge(along, spring - k_hemDrop), wall(along, spring - k_hemHeight));
        }
        frame.fillPath(sides, fabric(paint.accent, .35f));

        // The tangents at each stripe's ends meet outside the ellipse.
        const float controlRadius = 1 / std::cos(.5f * k_stripeAngle);
        CanopySection start = section(0, 1, 0);
        PixelPath panel;
        PixelPath darkHem;
        PixelPath lightHem;
        for (int stripe = 0; stripe < k_stripeCount; ++stripe)
        {
            const float angle = (stripe + .5f) * k_stripeAngle;
            const CanopySection control = section(angle, controlRadius, .065f);
            const CanopySection end = section((stripe + 1) * k_stripeAngle, 1, 0);
            const bool isLight = stripe % 2 == 1;
            const float exposure = .5f + .5f * std::sin(angle);
            // The hem overlaps the cover so the lit glass cannot show through the seam.
            panel.clear();
            panel.moveTo(start.mount);
            panel.quadTo(control.mount, end.mount);
            panel.lineTo(end.lip);
            panel.lineTo(end.hem);
            panel.quadTo(control.hem, start.hem);
            panel.lineTo(start.lip);
            panel.close();
            const Color cloth = isLight ? paint.ivory : paint.accent;
            frame.fillPath(panel, fabric(cloth, (isLight ? .80f : .94f) * exposure));

            PixelPath& hem = isLight ? lightHem : darkHem;
            hem.moveTo(start.lip);
            hem.quadTo(control.lip, end.lip);
            hem.lineTo(end.hem);
            hem.quadTo(control.hem, start.hem);
            hem.close();
            start = end;
        }
        frame.fillPath(darkHem, fabric(paint.accent, .54f));
        frame.fillPath(lightHem, fabric(paint.ivory, .55f));
    }

    void drawAvenueCanopy(const Avenue& avenue, const SceneFrame& frame, const Building& building,
        const float ground, const float story, const Shop& shop, const Color paint)
    {
        const auto point = [&](const float along, const float height, const float setback = 0.0f) {
            const float depth = std::lerp(building.back, building.front, along);
            return building.wallPoint(avenue, depth, ground - height * story, setback);
        };
        drawDoorCanopy(frame, point, [&](const float along, const float height) {
            return point(along, height, -.38f * story);
        }, k_archCrown, displayPaint(shop, paint, avenue.streetHaze(building.front)));
    }

    LinearGradient shopWindowGradient(const FloatPoint top, const FloatPoint bottom,
        const Shop& shop, const Color paint, const AtmosphericHaze& haze)
    {
        return { top, bottom, {
            { 0, haze.glowing(Color::between(shop.windowLight, paint, .51f)) },
            { .64f, haze.glowing(shop.windowLight) },
            { 1, haze.glowing(Color::between(shop.windowLight, shop.accentColor(), .58f)) }
        } };
    }

    PathDrawLayer shopWindowGlow(const Color light, const float height, const float opacity = k_shopWindowGlowOpacity)
    {
        return PathDrawLayer::OuterGlow(light.withOpacity(opacity),
            k_displayGlowShare * height, StrokeCap::Round, GlowFalloff::Smooth, BlendMode::Additive);
    }

    void drawDistantStorefront(const SceneFrame& frame, const FloatRect& face, const Shop& shop,
        const Color paint, const AtmosphericHaze& haze)
    {
        const float story = face.height() / k_shopFacadeFloors;
        const auto atHeight = [&](const float along, const float height) -> FloatPoint {
            return { std::lerp(face.left, face.right, along), face.bottom - height * story };
        };
        frame.fillRectangle(face, SolidColor{ haze(paint) });
        constexpr float k_spring = k_archCrown - k_archRise;
        PixelPath windows;
        addArchedWindow(windows, atHeight, .05f, .48f, k_shopWindowSill, k_spring, k_archCrown);
        addArchedWindow(windows, atHeight, .52f, .95f, k_shopWindowSill, k_spring, k_archCrown);
        const FloatPoint top = atHeight(.5f, k_archCrown);
        const FloatPoint bottom = atHeight(.5f, k_shopWindowSill);
        frame.drawPath(windows, { shopWindowGlow(haze.glowing(shop.windowLight), bottom.y - top.y) });
        frame.fillPath(windows, shopWindowGradient(top, bottom, shop, paint, haze));
    }

    constexpr float k_displayBase{ .25f };
    constexpr float k_glassInset{ .047f };
    constexpr float k_innerEdge{ .135f };
    constexpr float k_jambWidth = (k_shopDoorStart - k_counterBay.end) / (k_shopDoorEnd - k_shopDoorStart);
    constexpr float k_passageLength{ 2 };
    constexpr float k_showroomScale{ .88f };
    constexpr DisplayBay k_middleDisplay{ .36f, .64f };

    float recessedDepth(const float depth, const float stories)
    {
        // The end wall and both sides of the passage recede toward the avenue's vanishing point.
        constexpr float k_storyDepth{ .037f };
        return depth / (1 + depth * k_storyDepth * stories);
    }

    Color displayColor(const DisplayPaint& paint, const Color material)
    {
        const Color tone = Color::between(paint.ink, paint.ivory, std::sqrt(material.luminance()));
        return paint.haze(Color::between(paint.haze.colors.emission(material), tone, .59f));
    }

    Color sampleColor(const DisplayPaint& paint, const CitySwatch color)
    {
        return displayColor(paint, paint.haze.colors(color));
    }

    RadialGradient roundFinish(const DisplayPaint& paint, const Color color, const FloatPoint center,
        const float radiusX, const float radiusY)
    {
        return { .center = center, .offset = { -.36f * radiusX, -.48f * radiusY },
            .radiusX = radiusX, .radiusY = radiusY, .stops = {
                { 0, Color::between(color, paint.ivory, .42f) }, { .43f, color },
                { .93f, Color::between(color, paint.ink, .51f) }, { 1, Color::between(color, paint.ink, .36f) }
            } };
    }

    LinearGradient turnedFinish(const DisplayPaint& paint, const Color color, const float left, const float right)
    {
        const Color shade = Color::between(color, paint.ink, .64f);
        return { { left, 0 }, { right, 0 }, {
            { 0, Color::between(color, paint.ink, .30f) }, { .23f, Color::between(color, paint.ivory, .48f) },
            { .47f, color }, { .91f, shade }, { 1, Color::between(color, paint.ivory, .16f) }
        } };
    }

    struct DisplaySize
    {
        float width;
        float rise;
        float overhang;
        float foot;
        float counterRadius;
    };

    constexpr DisplaySize k_mugSize{ 104, 93, 47, 31, 54 };
    constexpr DisplaySize k_takeawaySize{ 74, 103, 44, 45, 33 };
    constexpr DisplaySize k_kittenSize{ 94, 103, 62, 45, 36 };
    constexpr DisplaySize k_puppySize{ 94, 103, 40, 45, 36 };
    constexpr DisplaySize k_spectaclesSize{ 104, 85, 43, 37, 30 };
    constexpr float k_counterHeight{ 18 };
    constexpr float k_counterDepth{ .25f };

    void drawDisplayCounter(const SceneFrame& frame, const DisplayPaint& paint, const DisplaySize& size,
        const bool isReflection = false)
    {
        const float top = size.foot;
        const float radius = size.counterRadius;
        const float floor = top + k_counterHeight;
        const float depth = k_counterDepth * radius;
        const auto shadow = [&](const float y, const float width, const float height) {
            frame.fillEllipse({ 2, y }, width, height, RadialGradient{
                .radiusX = width, .radiusY = height, .stops = {
                    { 0, paint.ink.withOpacity(.72f) }, { .54f, paint.ink.withOpacity(.46f) }, { 1, paint.ink.withOpacity(0) }
                }
            });
        };
        if (!isReflection)
        {
            shadow(floor, 1.32f * radius, 1.46f * depth);
        }

        const auto drum = [&](const float width, const float bottom, const Color color) {
            const LinearGradient finish = turnedFinish(paint, color, -width, width);
            frame.fillRectangle({ -width, top, width, bottom }, finish);
            frame.fillEllipse({ 0, bottom }, width, k_counterDepth * width, finish);
        };
        const Color body = Color::between(paint.accent, paint.ivory, .55f);
        drum(.81f * radius, floor, paint.accent);
        drum(.94f * radius, floor - 2, body);
        drum(radius, top + 2, Color::between(body, paint.ivory, .52f));
        frame.fillEllipse({ 0, top }, radius, depth, SolidColor{ paint.ivory });
        shadow(top, .82f * radius, .86f * depth);
    }

    void drawCherry(const SceneFrame& frame, const DisplayPaint& paint)
    {
        PixelPath stem;
        stem.moveTo(0, .5f);
        stem.quadTo({ 1, -11 }, { 11, -14 });
        frame.drawPath(stem, SolidColor{ sampleColor(paint, 0xFF532937) }, 2.2f);
        const Color red = displayColor(paint, paint.haze.colors.materials().cherry);
        frame.fillCircle({}, 9.2f, roundFinish(paint, red, {}, 9.2f, 9.2f));
        frame.fillEllipse({ -3, -3.4f }, 2.7f, 1.9f, SolidColor{ paint.ivory }, -.48f);
    }

    void drawIceCreamCone(const SceneFrame& frame, const DisplayPaint& paint, const bool mint)
    {
        const Color wafer = sampleColor(paint, 0xFFE29943);
        const Color crust = sampleColor(paint, 0xFF873D23);
        PixelPath cone;
        cone.moveTo(-26, -5);
        cone.lineTo(26, -5);
        cone.lineTo(1.6f, 48);
        cone.quadTo({ 0, 51 }, { -1.6f, 48 });
        cone.close();
        frame.fillPath(cone, turnedFinish(paint, wafer, -24, 24));
        {
            const ScopedCanvasClip clip{ frame.canvas, cone, &frame.toCanvas };
            PixelPath lattice;
            for (const int side : { -1, 1 })
            {
                for (int row = -3; row <= 5; ++row)
                {
                    const float y = row * 10.0f;
                    lattice.moveTo(-26.0f * side, y);
                    lattice.quadTo({ 0, y + 34 }, { 26.0f * side, y + 42 });
                }
            }
            frame.drawPath(lattice, SolidColor{ paint.ivory.withOpacity(.50f) }, 1.9f, StrokeCap::Round,
                Matrix3x2::Translation(0, 1.4f));
            frame.drawPath(lattice, SolidColor{ crust.withOpacity(.67f) }, 1.9f);
            frame.fillEllipse({ 0, -4 }, 30, 14, SolidColor{ crust.withOpacity(.56f) });
        }
        const Color cream = sampleColor(paint, 0xFFFFE6A6);
        const Color flavor = mint ? sampleColor(paint, 0xFF5BEAC2) : sampleColor(paint, 0xFFFF5786);
        frame.fillEllipse({ 0, -5 }, 30, 13, roundFinish(paint, cream, {}, 30, 13));
        PixelPath scoop;
        scoop.moveTo(-31, -8);
        scoop.cubicTo({ -29, -44 }, { 26, -50 }, { 31, -10 });
        scoop.cubicTo({ 35, -1 }, { 27, 3 }, { 21, -1 });
        scoop.cubicTo({ 17, -3 }, { 21, 12 }, { 14, 11 });
        scoop.cubicTo({ 8, 10 }, { 14, 1 }, { 7, 2 });
        scoop.cubicTo({ 0, 5 }, { -7, 4 }, { -12, 0 });
        scoop.cubicTo({ -17, -3 }, { -17, 7 }, { -24, 4 });
        scoop.cubicTo({ -28, 2 }, { -34, 1 }, { -31, -8 });
        scoop.close();
        frame.fillPath(scoop, roundFinish(paint, flavor, { 0, -13 }, 32, 24));
        PixelPath syrup;
        syrup.moveTo(-28, -19);
        syrup.cubicTo({ -18, -42 }, { 13, -43 }, { 25, -24 });
        syrup.cubicTo({ 13, -29 }, { 16, -16 }, { 9, -17 });
        syrup.cubicTo({ 4, -18 }, { 7, -23 }, { 1, -22 });
        syrup.cubicTo({ -6, -21 }, { -2, -10 }, { -9, -11 });
        syrup.cubicTo({ -15, -12 }, { -9, -25 }, { -21, -20 });
        syrup.quadTo({ -25, -18 }, { -28, -19 });
        syrup.close();
        frame.fillPath(syrup, turnedFinish(paint, sampleColor(paint, 0xFF58212C), -28, 25));
        PixelPath shine;
        shine.moveTo(-20, -24);
        shine.quadTo({ -17, -29 }, { -11, -30 });
        frame.drawPath(shine, SolidColor{ paint.ivory.withOpacity(.55f) }, 2.4f);
        frame.drawLine({ -20, -12 }, { -17, -9 }, SolidColor{ paint.ivory }, 2.3f);
        frame.drawLine({ 0, -7 }, { 3, -9 }, SolidColor{ cream }, 2.3f);
        frame.drawLine({ 20, -15 }, { 19, -12 }, SolidColor{ cream }, 2.3f);
        drawCherry(frame.within(Matrix3x2::Translation(-2, -39)), paint);
    }

    void drawSundae(const SceneFrame& frame, const DisplayPaint& paint)
    {
        const Color glass = sampleColor(paint, 0xFF64B9BD);
        const Color rim = Color::between(glass, paint.ivory, .69f);
        frame.fillEllipse({ 0, 43 }, 24, 5, turnedFinish(paint, glass, -24, 24));
        frame.fillEllipse({ 0, 41 }, 22, 4, SolidColor{ rim });
        frame.fillRoundedRectangle({ -6, 14, 6, 43 }, 3, turnedFinish(paint, glass, -6, 6));
        frame.fillEllipse({ 0, -6 }, 45, 11, SolidColor{ Color::between(glass, paint.ink, .65f) });
        const auto scoop = [&](const FloatPoint center, const CitySwatch flavor) {
            frame.fillCircle(center, 20, roundFinish(paint, sampleColor(paint, flavor), center, 20, 20));
        };
        scoop({ -22, -13 }, 0xFF713536);
        scoop({ 22, -13 }, 0xFFEE6981);
        scoop({ 0, -22 }, 0xFFFFE5A8);
        drawCherry(frame.within(Matrix3x2::Translation(0, -40)), paint);
        PixelPath bowl;
        bowl.moveTo(-45, -6);
        bowl.cubicTo({ -34, 34 }, { 34, 34 }, { 45, -6 });
        bowl.cubicTo({ 36, 6 }, { -36, 6 }, { -45, -6 });
        bowl.close();
        frame.fillPath(bowl, turnedFinish(paint, glass, -45, 45));
        PixelPath lip;
        lip.moveTo(-45, -6);
        lip.cubicTo({ -36, 6 }, { 36, 6 }, { 45, -6 });
        frame.drawPath(lip, SolidColor{ rim }, 4);
        frame.drawLine({ -31, 4 }, { -24, 11 }, SolidColor{ paint.ivory.withOpacity(.85f) }, 3.2f);
    }

    void drawIcePop(const SceneFrame& frame, const DisplayPaint& paint)
    {
        frame.fillRoundedRectangle({ -6, 14, 6, 48 }, 5, turnedFinish(paint, sampleColor(paint, 0xFFEDB773), -6, 6));
        frame.fillRoundedRectangle({ -25, -48, 25, 27 }, 15, turnedFinish(paint, sampleColor(paint, 0xFFF34D67), -25, 25));
        PixelPath dip;
        dip.moveTo(-25, -25);
        dip.lineTo(-25, -33);
        dip.cubicTo({ -25, -51 }, { -9, -49 }, { 0, -49 });
        dip.cubicTo({ 12, -49 }, { 25, -50 }, { 25, -33 });
        dip.lineTo(25, -25);
        dip.cubicTo({ 18, -36 }, { 18, -19 }, { 12, -20 });
        dip.cubicTo({ 6, -21 }, { 7, -33 }, { -1, -27 });
        dip.cubicTo({ -9, -23 }, { -8, -31 }, { -14, -25 });
        dip.quadTo({ -19, -20 }, { -25, -25 });
        dip.close();
        frame.fillPath(dip, turnedFinish(paint, sampleColor(paint, 0xFF612434), -25, 25));
        for (const float x : { -9.0f, 8.0f })
        {
            frame.fillRoundedRectangle({ x - 4, -19, x + 4, 17 }, 4, SolidColor{ paint.ivory.withOpacity(.35f) });
            frame.fillRoundedRectangle({ x - 4, -20, x + 4, 15 }, 4, SolidColor{ paint.ink.withOpacity(.28f) });
        }
        frame.drawLine({ -18, -37 }, { -18, -32 }, SolidColor{ paint.ivory.withOpacity(.60f) }, 3);
    }

    void drawCoffeeCup(const SceneFrame& frame, const DisplayPaint& paint)
    {
        const Color glaze = sampleColor(paint, 0xFFA52D34);
        const Color china = sampleColor(paint, 0xFFFFF1CF);
        const Color espresso = sampleColor(paint, 0xFF4D211D);
        drawDisplayCounter(frame.within(Matrix3x2::Translation(-6, 0)), paint, k_mugSize);
        frame.fillEllipse({ -6, 30 }, 44, 11, turnedFinish(paint, glaze, -44, 44));
        frame.fillEllipse({ -6, 27 }, 44, 11, turnedFinish(paint, china, -44, 44));
        frame.fillEllipse({ -6, 27 }, 32, 7, SolidColor{ paint.ink.withOpacity(.55f) });

        PixelPath handle;
        handle.moveTo(24, -10);
        handle.cubicTo({ 70, -26 }, { 62, 18 }, { 18, 15 });
        frame.drawPath(handle, SolidColor{ Color::between(glaze, paint.ink, .58f) }, 10);
        frame.drawPath(handle, SolidColor{ glaze }, 7, StrokeCap::Round, Matrix3x2::Translation(0, -1.5f));
        frame.drawPath(handle, SolidColor{ china.withOpacity(.63f) }, 2, StrokeCap::Round, Matrix3x2::Translation(0, -3.4f));

        PixelPath cup;
        cup.moveTo(-41, -15);
        cup.cubicTo({ -41, 12 }, { -29, 28 }, { -6, 28 });
        cup.cubicTo({ 17, 28 }, { 29, 12 }, { 29, -15 });
        cup.close();
        frame.fillPath(cup, roundFinish(paint, glaze, { -6, -8 }, 36, 36));
        frame.fillEllipse({ -6, -15 }, 35, 13, SolidColor{ china });
        frame.fillEllipse({ -6, -15 }, 31.5f, 10.1f, turnedFinish(paint, espresso, -32, 32));
        frame.fillEllipse({ -6, -14 }, 29, 8.8f, SolidColor{ espresso });
        PixelPath foam;
        foam.moveTo(-6, -8);
        foam.cubicTo({ -36, -16 }, { -16, -24 }, { -6, -17 });
        foam.cubicTo({ 4, -24 }, { 24, -16 }, { -6, -8 });
        frame.fillPath(foam, SolidColor{ china });
        PixelPath shine;
        shine.moveTo(-34, -4);
        shine.quadTo({ -33, 4 }, { -28, 9 });
        frame.drawPath(shine, SolidColor{ china.withOpacity(.74f) }, 3.8f);
        PixelPath steam;
        steam.moveTo(-13, -32);
        steam.cubicTo({ -6, -40 }, { -21, -43 }, { -12, -54 });
        steam.moveTo(1, -32);
        steam.cubicTo({ 7, -39 }, { -4, -41 }, { 2, -48 });
        frame.drawPath(steam, SolidColor{ china.withOpacity(.80f) }, 4.5f);
    }

    void drawTakeawayCup(const SceneFrame& frame, const DisplayPaint& paint)
    {
        const Color lid = sampleColor(paint, 0xFF372236);
        const Color paper = sampleColor(paint, 0xFFFFEAC4);
        const Color sleeve = sampleColor(paint, 0xFFAD3032);
        drawDisplayCounter(frame, paint, k_takeawaySize);
        PixelPath cup;
        cup.moveTo(-31, -30);
        cup.lineTo(31, -30);
        cup.lineTo(22, 43);
        cup.cubicTo({ 17, 49 }, { -17, 49 }, { -22, 43 });
        cup.close();
        frame.fillPath(cup, turnedFinish(paint, paper, -28, 28));
        PixelPath wrap;
        wrap.moveTo(-30, -14);
        wrap.cubicTo({ -16, -8 }, { 16, -8 }, { 30, -14 });
        wrap.lineTo(25, 26);
        wrap.cubicTo({ 16, 32 }, { -16, 32 }, { -25, 26 });
        wrap.close();
        frame.fillPath(wrap, turnedFinish(paint, sleeve, -28, 28));
        frame.fillEllipse({ 0, 9 }, 10, 15, SolidColor{ paper }, .57f);
        PixelPath seam;
        seam.moveTo(7, -4);
        seam.cubicTo({ -7, 5 }, { 6, 12 }, { -8, 22 });
        frame.drawPath(seam, SolidColor{ sleeve }, 2.4f);
        frame.fillRoundedRectangle({ -30, -44, 30, -29 }, 4, turnedFinish(paint, lid, -30, 30));
        frame.fillEllipse({ 0, -43 }, 29, 6, SolidColor{ lid });
        frame.fillEllipse({ 0, -43 }, 23, 3.5f, SolidColor{ paper.withOpacity(.15f) });
        frame.fillEllipse({ 0, -30 }, 34, 7, SolidColor{ lid });
        frame.fillRoundedRectangle({ -34, -35, 34, -28 }, 3, turnedFinish(paint, lid, -34, 34));
    }

    struct PuppyPose
    {
        float blink{};
        float earLift{};
    };

    PuppyPose puppyPose(const float seconds)
    {
        PuppyPose pose;
        for (const float start : { 2.4f, 8.7f, 14.2f, 14.65f, 22.8f, 29.1f, 36.3f })
        {
            const float elapsed = seconds - start;
            if (elapsed >= 0 && elapsed < .30f)
            {
                pose.blink = smoothStep(0, .09f, elapsed) - smoothStep(.15f, .30f, elapsed);
                break;
            }
        }
        for (const float start : { 4.1f, 17.6f, 28.5f, 37.8f })
        {
            const float elapsed = seconds - start;
            if (elapsed >= 0 && elapsed < .44f)
            {
                pose.earLift = .22f * smoothStep(0, .09f, elapsed) - .27f * smoothStep(.10f, .25f, elapsed)
                    + .05f * smoothStep(.25f, .44f, elapsed);
                break;
            }
        }
        return pose;
    }

    void drawPetExpression(const SceneFrame& frame, const DisplayPaint& paint, const bool kitten,
        const PuppyPose pose, const float shade)
    {
        const auto tinted = [&](const Color color) {
            return Color::between(color, 0xFF000000, shade);
        };
        const Color biscuit = tinted(sampleColor(paint, 0xFFFFF1D6));
        const Color black = sampleColor(paint, 0xFF221421);
        const auto oval = [&](const FloatPoint center, const float x, const float y, const Color color,
            const float tilt = 0.0f) {
            RadialGradient finish = roundFinish(paint, color, {}, x, y);
            for (GradientStop& stop : finish.stops)
            {
                stop.color = tinted(stop.color);
            }
            frame.fillEllipse(center, x, y, finish, tilt);
        };
        if (!kitten)
        {
            const Color spot = sampleColor(paint, 0xFF824027);
            constexpr FloatPoint k_pivot{ -14, -27 };
            const FloatPoint center = k_pivot + Matrix3x2::Rotation(pose.earLift).transform({ -18, 6 });
            oval(center, 12, 24, spot, .45f + pose.earLift);
        }
        for (const float side : { -1.0f, 1.0f })
        {
            const float x = 14 * side;
            const auto eye = [&] {
                oval({ x, -13 }, 6, 7, black);
                frame.fillCircle({ x - 1.6f, -15.5f }, 2.2f, SolidColor{ biscuit });
            };
            if (pose.blink == 0)
            {
                eye();
            }
            else
            {
                PixelPath lids;
                const float top = std::lerp(-22.0f, -13.0f, pose.blink);
                lids.moveTo(x - 6, top);
                lids.quadTo({ x, top + 3 }, { x + 6, top });
                frame.drawPath(lids, SolidColor{ tinted(black).withOpacity(pose.blink) }, 2.3f, StrokeCap::Round);
                if (pose.blink < 1)
                {
                    const float bottom = std::lerp(-6.0f, -13.0f, pose.blink);
                    lids.lineTo(x + 6, bottom);
                    lids.quadTo({ x, bottom + 3 }, { x - 6, bottom });
                    lids.close();
                    const ScopedCanvasClip clip{ frame.canvas, lids, &frame.toCanvas };
                    eye();
                }
            }
        }
    }

    void drawPetFigure(const SceneFrame& frame, const DisplayPaint& paint, const bool kitten, const bool hasAnimatedFace = false)
    {
        const Color fur = kitten ? sampleColor(paint, 0xFFFF9A37) : sampleColor(paint, 0xFFFFD894);
        const Color spot = kitten ? sampleColor(paint, 0xFFB34325) : sampleColor(paint, 0xFF824027);
        const Color biscuit = sampleColor(paint, 0xFFFFF1D6);
        const Color black = sampleColor(paint, 0xFF221421);
        const auto oval = [&](const FloatPoint center, const float x, const float y, const Color color,
            const float tilt = 0.0f) {
            frame.fillEllipse(center, x, y, roundFinish(paint, color, {}, x, y), tilt);
        };
        drawDisplayCounter(frame, paint, kitten ? k_kittenSize : k_puppySize);
        if (kitten)
        {
            PixelPath tail;
            tail.moveTo(12, 38);
            tail.cubicTo({ 45, 46 }, { 46, 22 }, { 37, 13 });
            frame.drawPath(tail, SolidColor{ spot }, 13);
            frame.drawPath(tail, SolidColor{ fur }, 9, StrokeCap::Round, Matrix3x2::Translation(0, -2));
            oval({ 37, 13 }, 6.5f, 8, biscuit, -.53f);
        }
        oval({ 3, 23 }, 25, 23, fur);
        oval({ 0, 27 }, 15, 18, biscuit);
        for (const float side : { -1.0f, 1.0f })
        {
            oval({ 13 * side, 41 }, 11, 8, biscuit);
        }
        const Color collar = kitten ? sampleColor(paint, 0xFF13988B) : sampleColor(paint, 0xFFCF263F);
        oval({ 0, 11 }, 22, 8, collar);
        oval({ 0, 19 }, 5, 5, sampleColor(paint, 0xFFFFB322));
        frame.fillCircle({ -1, 17 }, 1.4f, SolidColor{ biscuit });

        if (kitten)
        {
            for (const float side : { -1.0f, 1.0f })
            {
                PixelPath ear;
                ear.moveTo(7 * side, -32);
                ear.quadTo({ 28 * side, -56 }, { 29 * side, -47 });
                ear.lineTo(31 * side, -12);
                ear.close();
                frame.fillPath(ear, turnedFinish(paint, fur, 7 * side, 30 * side));
                PixelPath pink;
                pink.moveTo(16 * side, -30);
                pink.lineTo(25 * side, -42);
                pink.lineTo(26 * side, -21);
                pink.close();
                frame.fillPath(pink, SolidColor{ sampleColor(paint, 0xFFDB6053) });
            }
        }
        oval({ 0, -12 }, 33, kitten ? 26.0f : 30.0f, fur);
        if (kitten)
        {
            for (const float x : { -9.0f, 0.0f, 9.0f })
            {
                oval({ x, -31 }, 2.7f, 6, spot, x * .027f);
            }
        }
        else
        {
            oval({ 14, -17 }, 14, 18, spot, -.38f);
            oval({ 32, -21 }, 12, 24, spot, -.45f);
        }
        if (!hasAnimatedFace)
        {
            drawPetExpression(frame, paint, kitten, {}, 0);
        }
        for (const float side : { -1.0f, 1.0f })
        {
            oval({ 5 * side, 1 }, 9, 8, biscuit);
        }
        if (kitten)
        {
            oval({ 0, -4 }, 4, 3, spot);
            for (const float side : { -1.0f, 1.0f })
            {
                frame.drawLine({ 19 * side, -2 }, { 37 * side, -5 }, SolidColor{ black }, 1.6f);
                frame.drawLine({ 18 * side, 1 }, { 34 * side, 6 }, SolidColor{ black }, 1.6f);
            }
        }
        else
        {
            oval({ 0, -5 }, 8, 6, black);
            oval({ 0, 7 }, 4, 5, sampleColor(paint, 0xFFEF6072));
        }
    }

    void drawSpectacles(const SceneFrame& frame, const DisplayPaint& paint, const bool shades, const float slope)
    {
        const Color gold = sampleColor(paint, 0xFFE7A13F);
        const Color black = sampleColor(paint, 0xFF171529);
        const Color rim = shades ? black : sampleColor(paint, 0xFF952B28);
        const Color glass = sampleColor(paint, 0xFF468FBA);
        const Color glint = Color::between(glass, paint.ivory, .84f);
        drawDisplayCounter(frame, paint, k_spectaclesSize);
        frame.fillEllipse({ 0, 37 }, 19, 5, turnedFinish(paint, gold, -19, 19));
        frame.fillEllipse({ 0, 35 }, 19, 4, SolidColor{ gold });
        frame.fillRoundedRectangle({ -2.5f, -7, 2.5f, 35 }, 2, turnedFinish(paint, gold, -2.5f, 2.5f));

        const SceneFrame pair = frame.within(Matrix3x2::Translation(0, -1) * Matrix3x2::Rotation(.63f * std::atan(slope)));
        PixelPath arms;
        PixelPath lenses;
        PixelPath reflections;
        for (const float side : { -1.0f, 1.0f })
        {
            arms.moveTo(44 * side, -9);
            arms.lineTo(30 * side, -26);
            arms.quadTo({ 27 * side, -30 }, { 19 * side, -24 });
            const float x = 24 * side;
            if (shades)
            {
                lenses.moveTo(5 * side, -10);
                lenses.cubicTo({ 7 * side, -18 }, { 41 * side, -18 }, { 44 * side, -14 });
                lenses.cubicTo({ 46 * side, 3 }, { 41 * side, 16 }, { 29 * side, 16 });
                lenses.cubicTo({ 12 * side, 17 }, { 7 * side, 9 }, { 5 * side, -10 });
                lenses.close();
            }
            else
            {
                lenses.addCubicEllipse({ x, 1 }, 19, 20);
            }
            reflections.moveTo(x - 12, 3);
            reflections.lineTo(x - 3, -9);
            reflections.moveTo(x - 5, 6);
            reflections.lineTo(x - 1, 1);
        }
        pair.drawPath(arms, SolidColor{ rim }, 5);
        pair.drawPath(arms, SolidColor{ gold }, 1.5f, StrokeCap::Round, Matrix3x2::Translation(0, -1.6f));
        PixelPath bridge;
        bridge.moveTo(-7, -4);
        bridge.quadTo({ 0, -10 }, { 7, -4 });
        pair.drawPath(bridge, SolidColor{ shades ? black : gold }, 6);
        pair.drawPath(lenses, SolidColor{ black }, 6, StrokeCap::Round, Matrix3x2::Translation(1, 2));
        pair.fillPath(lenses, LinearGradient{ { 0, -16 }, { 0, 18 }, {
            { 0, shades ? glass : glint }, { .46f, shades ? black : glass },
            { 1, shades ? Color::between(black, glass, .61f) : glint }
        } });
        pair.drawPath(lenses, SolidColor{ rim }, 5);
        pair.drawPath(reflections, SolidColor{ glint }, 3.5f);
        for (const float side : { -1.0f, 1.0f })
        {
            pair.fillCircle({ 44 * side, -9 }, 2.7f, SolidColor{ gold });
        }
    }

    struct DisplaySpace
    {
        FloatPoint base;
        float width;
        float height;
        float slope;
        float sillY;

        Matrix3x2 model(const DisplaySize& size, const float drop = 0) const
        {
            const float scale = std::min(width / size.width, height / (size.rise + std::abs(slope) * size.overhang));
            // Leave floor between the sloping sill and the nearest point of the counter's elliptical footprint.
            const float edge = size.counterRadius * std::hypot(slope, k_counterDepth);
            const float limit = sillY - (size.foot + k_counterHeight + edge + 5) * scale;
            const float y = std::min(base.y - .48f * height + drop * scale, limit);
            return Matrix3x2::Translation(base.x, y) * Matrix3x2::Scale(scale);
        }

        Matrix3x2 mug() const
        {
            const float towardAvenue = slope > 0 ? -1.0f : 1.0f;
            return model(k_mugSize, 31) * Matrix3x2::Scale(towardAvenue, 1);
        }
    };

    // The cached cup and its animated steam share the same position in the window.
    DisplaySpace cafeWindow(const Avenue& avenue, const Building& building, const float ground,
        const float story, const float crown, const DisplayBay bay)
    {
        const float first = std::lerp(building.back, building.front, bay.start);
        const float last = std::lerp(building.back, building.front, bay.end);
        // Depth is reciprocal distance. Bisect the bay on the shop floor.
        const float depth = 1 / std::midpoint(1 / first, 1 / last);
        const auto sill = [&](const float position, const float inset) {
            return building.wallPoint(avenue, position, ground - k_shopWindowSill * story, inset * story);
        };
        const FloatPoint far = sill(first, k_innerEdge);
        const FloatPoint near = sill(last, k_innerEdge);
        const float x = sill(depth, k_innerEdge).x;
        const float width = 2 * std::min((x - far.x) * building.side, (sill(last, 0).x - x) * building.side);
        const float inset = bay.start == k_shelfBay.start ? k_glassInset : k_innerEdge;
        const FloatPoint base = building.wallPoint(avenue, depth, ground - k_displayBase * story, inset * story);
        const float slope = (near.y - far.y) / (near.x - far.x);
        const float sillY = far.y + (base.x - far.x) * slope;
        return { base, width, (crown - k_displayBase) * story * depth, slope, sillY };
    }

    PixelPath displayArch(const Avenue& avenue, const Building& building, const DisplayBay bay, const float inset)
    {
        const float ground = avenue.height - avenue.horizon;
        const float story = (ground - building.roof) / building.heightInStories;
        PixelPath arch;
        addArchedWindow(arch, [&](const float along, const float height) {
            const float depth = std::lerp(building.back, building.front, along);
            return building.wallPoint(avenue, depth, ground - story * height, story * inset);
        }, bay.start, bay.end, k_shopWindowSill, k_archCrown - k_archRise, k_archCrown);
        return arch;
    }

    void drawCoffeeSteam(const Avenue& avenue, const Building& building, const FloatPoint layerShift, const float cycle)
    {
        const float ground = avenue.height - avenue.horizon;
        const float story = (ground - building.roof) / building.heightInStories;
        const DisplaySpace window = cafeWindow(avenue, building, ground, story, k_archCrown, k_shelfBay);
        if (window.width <= 0)
        {
            return;
        }
        const SceneFrame wall = avenue.frame.within(Matrix3x2::Translation(layerShift * (1 / avenue.scale)));
        const SceneFrame cup = wall.within(window.mug());
        if (!isVisible(cup, { -54, -114, 42, -12 }))
        {
            return;
        }

        const PixelPath arch = displayArch(avenue, building, k_shelfBay, k_glassInset);
        const ScopedCanvasClip clip{ wall.canvas, arch, &wall.toCanvas };
        const AtmosphericHaze haze = avenue.streetHaze(building.front);
        const Color light = shopAt(avenue.theme, building.index).windowLight;
        const Color vapor = haze(Color::between(haze.colors(0xFFFFF8E9), light, .21f));
        const float phase = k_2Pi * cycle;
        const float offset = building.index * 1.73f;

        // Carry the bends and changes in density upward. The vapor spreads as it cools.
        Brush brush = RadialGradient{
            .stops = { { 0, vapor }, { .20f, vapor }, { .54f, vapor }, { 1, vapor.withOpacity(0) } }
        };
        auto& mist = std::get<RadialGradient>(brush);
        for (const float side : { -1.0f, 1.0f })
        {
            const auto plume = [&](const float t) -> FloatPoint {
                const float drift = std::sin(5 * t - 7 * phase + offset);
                const float curl = std::sin(10 * t - 23 * phase + side * 1.2f + offset);
                const float ripple = std::sin(18 * t - 41 * phase + side * 2.8f);
                const float x = -6 + 6 * side + t * (12 * drift + 10 * curl + 3.8f * ripple);
                return { x, -18 - 83 * t };
            };
            constexpr int k_samples{ 36 };
            FloatPoint previous = plume(0);
            for (int i = 1; i < k_samples; ++i)
            {
                const float t = static_cast<float>(i) / k_samples;
                const FloatPoint center = plume(t);
                const float tilt = std::atan2(center.x - previous.x, previous.y - center.y);
                previous = center;
                const float eddy = .5f + .5f * std::sin(13 * t - 29 * phase + side + offset);
                const float density = smoothStep(0, .13f, t) * (1 - smoothStep(.43f, 1, t));
                const float opacity = density * (.15f + .20f * eddy);
                mist.stops[0].color = vapor.withOpacity(opacity);
                if (mist.stops[0].color.isTransparent())
                {
                    continue;
                }
                mist.radiusX = 3.5f + t * (4 + 8 * eddy);
                mist.radiusY = 7 + 4 * t;
                mist.stops[1].color = vapor.withOpacity(.67f * opacity);
                mist.stops[2].color = vapor.withOpacity(.18f * opacity);
                cup.fillEllipse(center, mist.radiusX, mist.radiusY, brush, tilt);
            }
        }
    }

    Matrix3x2 puppyModel(const Avenue& avenue, const Building& building)
    {
        const float ground = avenue.height - avenue.horizon;
        const float story = (ground - building.roof) / building.heightInStories;
        const auto sill = [&](const float depth, const float inset) {
            return building.wallPoint(avenue, depth, ground - k_shopWindowSill * story, inset * story);
        };
        const float first = std::lerp(building.back, building.front, k_counterBay.start);
        const float last = std::lerp(building.back, building.front, k_counterBay.end);
        const FloatPoint far = sill(first, k_innerEdge);
        const FloatPoint near = sill(last, k_innerEdge);
        const float right = sill(last, 0).x;
        // Set the puppy back so its paws meet the lower edge of the opening shot.
        const float x = std::lerp(far.x, right, .35f);
        const float depth = std::lerp(first, last, (x - far.x) / (near.x - far.x));
        const float width = (right - far.x) * building.side;
        const float height = (k_archCrown - k_displayBase) * story * depth;
        const float sillY = sill(depth, k_innerEdge).y;
        const float base = sillY - (k_displayBase - k_shopWindowSill) * story * depth;
        const DisplaySpace window{ { x, base - .12f * height }, .88f * width, .88f * height,
            (near.y - far.y) / (near.x - far.x), sillY };
        return window.model(k_puppySize);
    }

    float vignetteShade(const Avenue& avenue, const RadialGradient& vignette, const FloatPoint point)
    {
        const FloatPoint size{ avenue.frame.width, avenue.frame.height };
        const FloatPoint position = size * .5f + (point - avenue.sceneryBounds.center()) * avenue.scale;
        const float radius = ((position - vignette.center) / FloatPoint{ vignette.radiusX, vignette.radiusY }).length();
        for (std::size_t i = 1; i < vignette.stops.size(); ++i)
        {
            const GradientStop& inner = vignette.stops[i - 1];
            const GradientStop& outer = vignette.stops[i];
            if (radius <= outer.position)
            {
                return std::lerp(inner.color.opacity(), outer.color.opacity(),
                    (radius - inner.position) / (outer.position - inner.position));
            }
        }
        return vignette.stops.back().color.opacity();
    }

    void drawPuppyExpression(const Avenue& avenue, const Building& building, const FloatPoint layerShift,
        const Color streetPaint, const float cycle, const RadialGradient& vignette)
    {
        const Matrix3x2 model = puppyModel(avenue, building);
        const SceneFrame wall = avenue.frame.within(Matrix3x2::Translation(layerShift * (1 / avenue.scale)));
        const SceneFrame puppy = wall.within(model);
        if (model.a <= 0 || !isVisible(puppy, { -55, -46, 22, -4 }))
        {
            return;
        }
        // The facade cache already carries the vignette. Sample it at the eyes for the moving parts.
        const float shade = vignetteShade(avenue, vignette, model.transform({ 0, -13 }));
        const PixelPath arch = displayArch(avenue, building, k_counterBay, k_innerEdge);
        const ScopedCanvasClip clip{ wall.canvas, arch, &wall.toCanvas };
        const Shop shop = shopAt(avenue.theme, building.index);
        const DisplayPaint display = displayPaint(shop, streetPaint, avenue.streetHaze(building.front));
        drawPetExpression(puppy, samplePaint(display, shop), false, puppyPose(cycle * k_sceneSeconds), shade);
    }

    enum class Dessert
    {
        Sundae,
        IcePop,
        BerryCone,
        MintCone
    };

    void drawDessert(const DisplayPaint& paint, const Dessert dessert, const bool isReflection, const auto& place)
    {
        const auto model = [&](const DisplaySize& size) {
            const SceneFrame placed = place(size);
            const SceneFrame item = isReflection ? placed.mirroredAbout(size.foot + k_counterHeight) : placed;
            drawDisplayCounter(item, paint, size, isReflection);
            return item;
        };
        switch (dessert)
        {
            case Dessert::Sundae:
                drawSundae(model({ 96, 114, 42, 44, 37 }), paint);
                break;
            case Dessert::IcePop:
                drawIcePop(model({ 55, 108, 0, 47, 25 }), paint);
                break;
            case Dessert::BerryCone:
            case Dessert::MintCone:
                drawIceCreamCone(model({ 68, 111, 35, 49, 30 }), paint, dessert == Dessert::MintCone);
                break;
        }
    }

    void drawBackRow(const SceneFrame& frame, const DisplayPaint& paint, const FloatPoint jamb,
        const FloatPoint displayFront, const float backStory, const float frontStory, const float crown, LinearGradient light)
    {
        const auto row = [&](const bool isReflection, const float offset, const float opacity) {
            const ScopedCanvasOpacity layer{ frame.canvas, opacity };
            const auto exhibit = [&](const float along, const float depth, const Dessert dessert) {
                const float story = std::lerp(backStory, frontStory, depth);
                const float height = k_showroomScale * (crown - k_displayBase) * story;
                const float x = std::lerp(jamb.x, displayFront.x, along);
                const float y = std::lerp(jamb.y, displayFront.y, depth) + offset * height;
                drawDessert(paint, dessert, isReflection, [&](const DisplaySize& size) {
                    return frame.within(Matrix3x2::Translation(x, y) * Matrix3x2::Scale(height / size.rise)
                        * Matrix3x2::Translation(0, -size.foot));
                });
            };
            exhibit(.68f, .10f, Dessert::MintCone);
            exhibit(.44f, .23f, Dessert::Sundae);
            exhibit(.26f, .16f, Dessert::IcePop);
        };

        // Three offset images soften the reflection as it fades toward the glass.
        {
            const FloatRect floor = FloatRect::FromPoints(jamb, { displayFront.x, light.endPoint.y });
            PixelPath surface;
            surface.addRect(floor);
            const ScopedCanvasClip floorClip{ frame.canvas, surface, &frame.toCanvas };
            row(true, -.012f, .10f);
            row(true, .012f, .10f);
            row(true, 0, .14f);
            for (GradientStop& stop : light.stops)
            {
                stop.color = stop.color.withOpacity(.79f * stop.position);
            }
            frame.fillRectangle(floor, light);
        }
        row(false, 0, .68f);
    }

    void drawShopSample(const SceneFrame& frame, const DisplayPaint& paint, const ShopKind kind,
        const bool isAvenueFace, const float bayStart, const DisplaySpace& space)
    {
        const bool primary = bayStart == (isAvenueFace ? k_shelfBay.start : k_counterBay.start);
        const auto model = [&](const DisplaySize& size) {
            return frame.within(space.model(size));
        };
        switch (kind)
        {
            case ShopKind::IceCream:
            {
                const Dessert cone = isAvenueFace ? Dessert::MintCone : Dessert::BerryCone;
                const Dessert dessert = bayStart == k_middleDisplay.start ? Dessert::IcePop : primary ? cone : Dessert::Sundae;
                if (!isAvenueFace)
                {
                    const ScopedCanvasOpacity reflection{ frame.canvas, .34f };
                    drawDessert(paint, dessert, true, model);
                }
                drawDessert(paint, dessert, false, model);
                break;
            }
            case ShopKind::Coffee:
                if (primary)
                {
                    drawCoffeeCup(frame.within(space.mug()), paint);
                }
                else
                {
                    drawTakeawayCup(model(k_takeawaySize), paint);
                }
                break;
            case ShopKind::Pets:
                drawPetFigure(model(primary ? k_kittenSize : k_puppySize), paint, primary);
                break;
            case ShopKind::Glasses:
                drawSpectacles(model(k_spectaclesSize), paint, primary, space.slope);
                break;
        }
    }

    void drawStorefront(const Avenue& avenue, const SceneFrame& frame, const Building& building,
        const float ground, const float story, const Shop& shop, const Color streetPaint,
        const Color endPaint, const Color endGlass, const bool hasEndStorefront, const float archDrop)
    {
        const AtmosphericHaze haze = avenue.streetHaze(building.front);
        const Color displayLight = haze.glowing(shop.windowLight);
        const float crown = k_archCrown - archDrop;
        const float spring = crown - k_archRise;
        const auto forEachWindow = [](const bool cornerDisplay, const auto& visit) {
            if (!cornerDisplay)
            {
                forEachDisplayBay(visit);
                return;
            }
            constexpr float k_width = k_middleDisplay.end - k_middleDisplay.start;
            visit(k_counterBay.start, k_counterBay.start + k_width);
            visit(k_middleDisplay.start, k_middleDisplay.end);
            visit(k_shelfBay.end - k_width, k_shelfBay.end);
        };
        const float farDepth = std::lerp(building.back, building.front, k_shopDoorStart);
        const float nearDepth = std::lerp(building.back, building.front, k_shopDoorEnd);
        const FloatPoint farJamb = building.wallPoint(avenue, farDepth, ground);
        const FloatPoint nearJamb = building.wallPoint(avenue, nearDepth, ground);
        const float passageWidth = std::abs(nearJamb.x - farJamb.x) / farDepth;
        const auto drawRoom = [&](const bool nextToPassage, const Color ink) {
            if (passageWidth == 0)
            {
                return;
            }
            const float depth = nextToPassage ? nearDepth : building.back;
            const float front = nextToPassage ? building.front : farDepth;
            const bool isShowroom = nextToPassage && building.facesSideStreet();
            float corner = k_passageLength;
            if (isShowroom)
            {
                // The back wall spans the full view through all three side-street windows.
                const FloatPoint outer = building.wallPoint(avenue, front, ground, building.faceWidth);
                corner = std::abs(outer.x - nearJamb.x) / (nearDepth * passageWidth);
            }
            else if (nextToPassage && hasEndStorefront)
            {
                corner = std::max(k_passageLength, building.faceWidth * k_counterBay.end / passageWidth);
            }
            const auto onWall = [&](const float along, const float height, const float inset = 0.0f) {
                return building.wallPoint(avenue, recessedDepth(depth, -inset), ground - height * story, along * passageWidth);
            };
            const auto wallPanel = [&](const float start, const float end, const float low, const float high,
                const Color color, const float inset = 0.0f) {
                const FloatRect panel = FloatRect::FromPoints(onWall(start, low, inset), onWall(end, high, inset));
                frame.fillRectangle(panel, SolidColor{ color });
            };
            // Both views of the room share the corner where the skirting turns along the avenue.
            const auto atBack = [&](const float height) {
                return building.wallPoint(avenue, front, ground - height * story, passageWidth * corner);
            };
            const auto sidePanel = [&](const float low, const float high, const Color color) {
                PixelPath side;
                addQuad(side, onWall(corner, low), onWall(corner, high), atBack(high), atBack(low));
                frame.fillPath(side, SolidColor{ color });
            };
            if (!isShowroom)
            {
                sidePanel(0, k_shopFacadeFloors, ink.withOpacity(.075f));
                sidePanel(0, k_shopWindowSill, ink.withOpacity(.085f));
            }
            wallPanel(0, corner, 0, k_shopFacadeFloors, ink.withOpacity(nextToPassage ? .18f : .12f));
            wallPanel(0, corner, 0, k_shopWindowSill, ink.withOpacity(.08f));
            if (!nextToPassage)
            {
                return;
            }

            // The passage window is also visible from inside, through the nearer display glass.
            constexpr float k_end = k_passageLength - k_jambWidth;
            wallPanel(k_jambWidth, k_end, k_shopWindowSill, crown, displayLight.withOpacity(.39f));
            wallPanel(k_jambWidth, k_end, 0, k_shopWindowSill, ink.withOpacity(.30f), k_innerEdge);
            PixelPath sill;
            addQuad(sill, onWall(k_jambWidth, k_shopWindowSill), onWall(k_end, k_shopWindowSill),
                onWall(k_end, k_shopWindowSill, k_innerEdge), onWall(k_jambWidth, k_shopWindowSill, k_innerEdge));
            frame.fillPath(sill, SolidColor{ ink.withOpacity(.15f) });
            PixelPath post;
            addQuad(post, onWall(k_end, k_shopWindowSill), onWall(k_end, k_shopWindowSill, k_innerEdge),
                onWall(k_end, crown, k_innerEdge), onWall(k_end, crown));
            frame.fillPath(post, SolidColor{ ink.withOpacity(.14f) });
        };
        const auto drawFace = [&](const auto& atHeight, const Color paint, const bool cornerDisplay) {
            if (frame.canvas.backend()->type() == BackendType::Cpu)
            {
                FloatRect face = FloatRect::FromPoints(atHeight(0, 0), atHeight(1, k_shopFacadeFloors));
                face.unionWith(FloatRect::FromPoints(atHeight(1, 0), atHeight(0, k_shopFacadeFloors)));
                if (!isVisible(frame, face.inflated(2 * k_displayGlowShare * face.height())))
                {
                    return;
                }
            }
            const FloatPoint across = atHeight(1, spring) - atHeight(0, spring);
            if (across.x == 0)
            {
                return;
            }
            const bool isAvenueFace = across.y != 0;
            if (isAvenueFace)
            {
                PixelPath facade;
                facade.moveTo(atHeight(0, k_shopFacadeFloors));
                facade.lineTo(atHeight(1, k_shopFacadeFloors));
                addShopBase(facade, [&](const float along) {
                    return atHeight(along, 0);
                });
                facade.close();
                frame.fillPath(facade, SolidColor{ haze(paint) });
            }
            else
            {
                const FloatRect face = FloatRect::FromPoints(atHeight(0, 0), atHeight(1, k_shopFacadeFloors));
                frame.fillRectangle(face, SolidColor{ haze(paint) });
            }
            const DisplayPaint display = displayPaint(shop, paint, haze);
            const Color ink = haze(display.ink);
            const Color wall = Color::between(endPaint, shop.windowLight, .13f);
            const Color reveal = haze(isAvenueFace ? wall : Color::between(streetPaint, shop.windowLight, .13f));
            const auto inside = [&](const float along, const float height, const float inset) {
                const FloatPoint point = atHeight(along, height);
                if (!isAvenueFace)
                {
                    return building.wallPoint(avenue, recessedDepth(building.front, inset), ground - height * story,
                        building.faceWidth * along);
                }
                const float depth = std::lerp(building.back, building.front, along);
                return FloatPoint{ point.x + building.side * story * depth * inset, point.y };
            };
            const auto pane = [&](const float along, const float height) {
                return inside(along, height, k_glassInset);
            };
            const auto back = [&](const float along, const float height) {
                return inside(along, height, k_innerEdge);
            };

            PixelPath openings;
            PixelPath windows;
            PixelPath sills;
            PixelPath ledges;
            PixelPath interior;
            PixelPath lips;
            forEachWindow(cornerDisplay, [&](const float start, const float end) {
                const FloatPoint first = atHeight(start, k_shopWindowSill);
                const FloatPoint last = atHeight(end, k_shopWindowSill);
                addQuad(sills, first, last, atHeight(end, 0), atHeight(start, 0));
                addArchedWindow(openings, atHeight, start, end, k_shopWindowSill, spring, crown);
                addArchedWindow(windows, pane, start, end, k_shopWindowSill, spring, crown);
                addQuad(ledges, first, last, back(end, k_shopWindowSill), back(start, k_shopWindowSill));
                addQuad(lips, first, last, pane(end, k_shopWindowSill), pane(start, k_shopWindowSill));
                addArchedWindow(interior, back, start, end, k_shopWindowSill, spring, crown);
            });
            frame.fillPath(sills, SolidColor{ ink });
            if (isAvenueFace)
            {
                // The inner wall meets the floor at the depth of the far jamb.
                const auto openingPoint = [&](const float along, const float height) {
                    const FloatPoint point = atHeight(along, height);
                    return FloatPoint{ point.x, std::min(point.y, farJamb.y) };
                };
                PixelPath opening;
                addArchedWindow(opening, openingPoint, k_shopDoorStart, k_shopDoorEnd, 0, spring, crown);
                const FloatPoint corner{ nearJamb.x, farJamb.y };
                const FloatPoint shadowEnd{ nearJamb.x, std::lerp(farJamb.y, nearJamb.y, .12f) };
                const Color shade = haze(Color::between(endGlass, haze.colors(0xFF040511), .65f));
                frame.fillRectangle(FloatRect::FromPoints(farJamb, shadowEnd), LinearGradient{ corner, shadowEnd, {
                    { 0, shade.withOpacity(.50f) }, { 1, shade.withOpacity(0) }
                } });

                // The awning hides the head of the inner window. Only the outer arch clips the glass.
                const ScopedCanvasClip clip{ frame.canvas, opening, &frame.toCanvas };
                const auto onWall = [&](const float along, const float height) {
                    return FloatPoint{ std::lerp(farJamb.x, nearJamb.x, along), atHeight(k_shopDoorStart, height).y };
                };
                frame.fillRectangle(FloatRect::FromPoints(farJamb, onWall(1, crown)), SolidColor{ haze(wall) });
                const Color innerInk = haze(displayPaint(shop, endPaint, haze).ink);
                const FloatPoint top = onWall(k_jambWidth, spring);
                const FloatPoint bottom = onWall(k_jambWidth, k_shopWindowSill);
                frame.fillRectangle(FloatRect::FromPoints(bottom, onWall(1, 0)), SolidColor{ innerInk });
                PixelPath glass;
                addQuad(glass, onWall(k_jambWidth, crown), onWall(1, crown), onWall(1, k_shopWindowSill), bottom);
                frame.drawPath(glass, { shopWindowGlow(displayLight, bottom.y - top.y) });
                frame.fillPath(glass, shopWindowGradient(top, bottom, shop, endPaint, haze));
                {
                    const ScopedCanvasClip glassClip{ frame.canvas, glass, &frame.toCanvas };
                    drawRoom(false, innerInk);
                }
                const auto sillTop = [&](const float inset, const Color color) {
                    const float depth = recessedDepth(farDepth, inset);
                    const float y = building.wallPoint(avenue, depth, ground - k_shopWindowSill * story).y;
                    frame.fillRectangle(FloatRect::FromPoints(bottom, { nearJamb.x, y }), SolidColor{ color });
                };
                sillTop(k_innerEdge, Color::between(innerInk, displayLight, .40f));
                sillTop(k_glassInset, haze(shop.joineryColor(wall)));
            }
            else if (!cornerDisplay)
            {
                addArchedWindow(openings, atHeight, k_shopDoorStart, k_shopDoorEnd, 0, spring, crown);
                addArchedWindow(windows, pane, k_shopDoorStart, k_shopDoorEnd, 0, spring, crown);
                addArchedWindow(interior, back, k_shopDoorStart, k_shopDoorEnd, 0, spring, crown);
            }

            const FloatPoint top = atHeight(.5f, crown);
            const FloatPoint normal = FloatPoint{ -across.y, across.x } * (1 / across.length());
            const FloatPoint bottom = top + normal * ((atHeight(.5f, k_shopWindowSill).y - top.y) * normal.y);
            // The reveal covers the inward half of the glow along the outer arch and sill.
            const float glassHeight = std::abs(top.y - bottom.y);
            frame.drawPath(openings, {
                shopWindowGlow(displayLight, .82f * glassHeight),
                shopWindowGlow(displayLight, glassHeight, .19f)
            });
            frame.fillPath(openings, SolidColor{ reveal });
            const ScopedCanvasClip outerClip{ frame.canvas, openings, &frame.toCanvas };
            // The wall, glass and inside edge are three projections of the same arch.
            const LinearGradient light = shopWindowGradient(top, bottom, shop, paint, haze);
            frame.fillPath(windows, light);
            frame.fillPath(windows, SolidColor{ ink.withOpacity(.36f) });
            frame.fillPath(interior, light);
            const auto drawInnerFrame = [&] {
                frame.fillPath(ledges, SolidColor{ Color::between(ink, displayLight, .40f) });
                frame.fillPath(lips, SolidColor{ haze(shop.joineryColor(paint)) });
                frame.drawPath(interior, SolidColor{ haze.glowing(display.ivory).withOpacity(.28f) }, .009f * story * building.front);
            };
            const bool cafe = isAvenueFace && shop.kind == ShopKind::Coffee;
            const bool vacant = !isAvenueFace && building.isLastInRow();
            if (vacant)
            {
                frame.fillPath(windows, SolidColor{ ink.withOpacity(.52f) });
                const float doorX = atHeight(k_shopDoorCenter, 0).x;
                forEachDisplayBay([&](const float start, const float end) {
                    const FloatRect glass = FloatRect::FromPoints(pane(start, spring), pane(end, k_shopWindowSill));
                    drawRentalNotice(frame, glass, glass.center().x < doorX, display);
                });
            }
            else
            {
                std::optional<ScopedCanvasClip> roomClip{ std::in_place, frame.canvas, interior, &frame.toCanvas };
                if (isAvenueFace)
                {
                    PixelPath farWindow;
                    addArchedWindow(farWindow, back, k_counterBay.start, k_counterBay.end, k_shopWindowSill, spring, crown);
                    const ScopedCanvasClip farClip{ frame.canvas, farWindow, &frame.toCanvas };
                    drawRoom(false, ink);
                }
                drawRoom(true, ink);
                if (cafe)
                {
                    roomClip.reset();
                    drawInnerFrame();
                }

                const DisplayPaint samples = samplePaint(display, shop);
                const bool sideDisplay = cornerDisplay && shop.kind == ShopKind::IceCream;
                if (sideDisplay)
                {
                    drawBackRow(frame, samples, nearJamb, atHeight(1, k_displayBase),
                        story * nearDepth, story * building.front, crown, light);
                }
                const bool hasAnimatedPuppy = shop.kind == ShopKind::Pets && building.isLastInRow();
                // Only the strip visible through both faces of the jamb can frame the display.
                forEachWindow(cornerDisplay, [&](const float start, const float end) {
                    if (hasAnimatedPuppy && start == k_counterBay.start)
                    {
                        const Matrix3x2 model = puppyModel(avenue, building);
                        if (model.a > 0)
                        {
                            drawPetFigure(frame.within(model), samples, false, true);
                        }
                        return;
                    }
                    if (cafe)
                    {
                        const DisplaySpace window = cafeWindow(avenue, building, ground, story, crown, { start, end });
                        if (window.width > 0)
                        {
                            drawShopSample(frame, samples, shop.kind, isAvenueFace, start, window);
                        }
                        return;
                    }
                    const FloatPoint far = back(start, k_shopWindowSill);
                    const FloatPoint near = back(end, k_shopWindowSill);
                    const float left = isAvenueFace ? far.x : atHeight(start, k_shopWindowSill).x;
                    const float right = isAvenueFace ? atHeight(end, k_shopWindowSill).x : near.x;
                    const bool isSideSundae = sideDisplay && end == k_shelfBay.end;
                    const float x = isSideSundae ? std::lerp(left, right, .26f) : std::midpoint(left, right);
                    const float width = (right - left) * building.side;
                    if (width <= 0)
                    {
                        return;
                    }
                    const float along = std::lerp(start, end, (x - far.x) / (near.x - far.x));
                    float inset = k_innerEdge;
                    float size = 1.0f;
                    if (isSideSundae)
                    {
                        inset += 1.0f;
                        size = .77f;
                    }
                    else if (sideDisplay)
                    {
                        inset += start == k_middleDisplay.start ? .17f : .36f;
                        size = k_showroomScale;
                    }
                    const float base = inside(along, k_displayBase, inset).y;
                    const float height = base - inside(along, crown, inset).y;
                    const float slope = (near.y - far.y) / (near.x - far.x);
                    drawShopSample(frame, samples, shop.kind, isAvenueFace, start,
                        { { x, base }, size * width, size * height, slope, back(along, k_shopWindowSill).y });
                });
            }
            if (!cafe)
            {
                drawInnerFrame();
            }
        };
        if (building.facesSideStreet())
        {
            forEachWindow(true, [&](const float start, const float end) {
                const float center = building.faceWidth * std::midpoint(start, end);
                const FloatPoint base = building.wallPoint(avenue, building.front, ground, center);
                const float spread = .77f * story;
                const float width = building.faceWidth * (end - start);
                frame.drawGlow(base, spread * building.front, displayLight.withOpacity(.46f),
                    spread / width, BlendMode::Additive);
            });
        }
        drawFace([&](const float along, const float height) {
            const float depth = std::lerp(building.back, building.front, along);
            return building.wallPoint(avenue, depth, ground - height * story);
        }, streetPaint, false);
        if (!hasEndStorefront)
        {
            return;
        }
        const auto endWall = [&](const float along, const float height) {
            return building.wallPoint(avenue, building.front, ground - height * story, building.faceWidth * along);
        };
        drawFace(endWall, endPaint, building.facesSideStreet());
        if (!building.facesSideStreet() && !building.isLastInRow())
        {
            // The end canopy extends toward the camera. Depth is the reciprocal of distance.
            const float edgeDepth = 1 / (1 / building.front - .014f);
            drawDoorCanopy(frame, endWall, [&](const float along, const float height) {
                return building.wallPoint(avenue, edgeDepth, ground - height * story, building.faceWidth * along);
            }, crown, displayPaint(shop, endPaint, haze));
        }
    }
}
