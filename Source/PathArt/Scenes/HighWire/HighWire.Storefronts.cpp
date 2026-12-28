module ClaFi.PathArt.HighWire.Storefronts;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.HighWire.RoofSigns;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt::HighWire
{
    using namespace ::ClaFi::Graphics;

    // A storefront's halo, as a share of its display glass height.
    constexpr float k_displayGlowShare{ .04f };

    NeonTubes shopNeonTubes(const Shop& shop, const ShopSign& fixture)
    {
        if (fixture.kind != ShopSignKind::Emblem)
        {
            // The right wall mirrors the skyline arrow. The digits face the viewer on both sides.
            constexpr FloatPoint k_skylineEntrance{ 75.5f, 114 };
            const bool arrow = fixture.kind == ShopSignKind::DownArrow;
            NeonTubes tubes;
            NeonTube& tube = tubes.emplace_back(arrow ? entranceArrow(k_skylineEntrance) : rooftop24());
            const float across = arrow ? -.31f * fixture.side : .31f;
            tube.path.transform(Matrix3x2::Scale(across, .31f) * Matrix3x2::Translation(0, 19.25f));
            return tubes;
        }

        NeonTubes tubes(2);
        tubes.front().emission = shop.neon;
        tubes.back().emission = k_shopNeonAccent;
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
            case ShopKind::Records:
            {
                tube.addCubicEllipse({}, 5.6f, 5.6f);
                tube.moveTo(-3.9f, -.5f);
                tube.quadTo({ -3.5f, -3.0f }, { -1.4f, -3.6f });
                accent.addCubicEllipse({}, 1.5f, 1.5f);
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

    void drawNeonShopSign(const Avenue& avenue, const SceneFrame& frame, const Shop& shop, const ShopSign& fixture)
    {
        const auto& [kind, side, depth, center] = fixture;
        const SceneFrame sign = frame.within(Matrix3x2::Translation(center) * Matrix3x2::Scale(depth));
        if (frame.canvas.backend()->type() == BackendType::Cpu && !isVisible(sign, { -15, -12, 15, 12 }))
        {
            return;
        }
        const float wallX = side * k_shopSignProjection;
        const AtmosphericHaze haze = avenue.streetHaze(depth);
        const SolidColor enamel{ haze(0xFF352D39) };
        const SolidColor bracket{ haze(0xFF52454B) };
        sign.drawLine({ wallX, -4 }, { 0, -4 }, bracket, 1.1f);
        sign.drawLine({ wallX, 1.8f }, { 0, -4 }, bracket, .8f);

        if (kind == ShopSignKind::Hours)
        {
            sign.fillRoundedRectangle({ -8.7f, -6.3f, 8.7f, 6.3f }, 2.5f, enamel);
        }
        else if (kind == ShopSignKind::DownArrow)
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
                case ShopKind::Records:
                    sign.fillCircle({}, 7.4f, enamel);
                    break;
                case ShopKind::IceCream:
                    sign.fillRoundedRectangle({ -6.3f, -8, 6.3f, 8 }, 5, enamel);
                    break;
                case ShopKind::Glasses:
                    sign.fillRoundedRectangle({ -9, -4.7f, 9, 4.7f }, 3.5f, enamel);
                    break;
            }
        }
        for (const NeonTube& tube : shopNeonTubes(shop, fixture))
        {
            const Color glass = haze.glowing(tube.emission);
            sign.drawPath(tube.path, {
                PathDrawLayer::OuterGlow(glass.withOpacity(.50f), 2.2f, StrokeCap::Round, GlowFalloff::Smooth),
                PathDrawLayer::Stroke(glass, 1.3f),
                PathDrawLayer::Stroke(haze.glowing(Color::between(tube.emission, 0xFFFFF3DE, .65f)), .48f)
            });
        }
    }

    struct DisplayPaint
    {
        Color ink;
        Color accent;
        Color ivory;
        AtmosphericHaze haze;
    };

    void drawVinylRecord(const SceneFrame& display, const FloatPoint center, const float radius, const DisplayPaint& paint)
    {
        const SceneFrame record = display.within(Matrix3x2::Translation(center) * Matrix3x2::Scale(radius));
        const Color vinyl = Color::between(paint.ink, 0xFF24222D, .84f);
        record.fillCircle({}, 1, SolidColor{ paint.haze(vinyl) });
        PixelPath grooves;
        grooves.moveTo(.22f, -.80f);
        grooves.quadTo({ .67f, -.69f }, { .81f, -.23f });
        grooves.moveTo(.17f, -.64f);
        grooves.quadTo({ .52f, -.55f }, { .65f, -.18f });
        grooves.moveTo(.73f, .26f);
        grooves.quadTo({ .59f, .66f }, { .23f, .75f });
        record.drawPath(grooves, SolidColor{ paint.haze(Color::between(vinyl, paint.ivory, .49f)) }, .06f);
        record.fillCircle({}, .35f, SolidColor{ paint.haze(Color::between(paint.ivory, 0xFFF5AC59, .85f)) });
        record.fillCircle({}, .095f, SolidColor{ paint.haze(vinyl) });
    }

    void drawShopMerchandise(const SceneFrame& shelf, const ShopKind kind, const DisplayPaint& paint)
    {
        const SolidColor ink{ paint.haze(paint.ink) };
        const SolidColor accent{ paint.haze(paint.accent) };
        const SolidColor ivory{ paint.haze(paint.ivory) };
        switch (kind)
        {
            case ShopKind::Coffee:
            {
                // Espresso machine and a grinder with a glass hopper.
                shelf.fillRectangle({ 3, -5.4f, 5, 0 }, ink);
                shelf.fillRoundedRectangle({ 2.4f, -7.5f, 16, -3.9f }, 1.0f, accent);
                shelf.fillRectangle({ 3, -1, 16, 0 }, ink);
                for (const float x : { 7.0f, 12.0f })
                {
                    shelf.fillRectangle({ x, -4, x + 1, -2.9f }, ink);
                    shelf.fillRoundedRectangle({ x - 1, -2.7f, x + 1.8f, -.9f }, .6f, ivory);
                }
                PixelPath hopper;
                addQuad(hopper, { 20, -8 }, { 26, -8 }, { 24.2f, -4 }, { 21.8f, -4 });
                shelf.fillPath(hopper, accent);
                shelf.fillRoundedRectangle({ 20.8f, -4.4f, 25.2f, 0 }, .6f, ink);
                break;
            }
            case ShopKind::Records:
            {
                const SceneFrame sleeve = shelf.within(Matrix3x2::Translation(6, -.8f) * Matrix3x2::Rotation(-.08f));
                drawVinylRecord(shelf, { 19, -5.5f }, 5.6f, paint);
                sleeve.fillRectangle({ 0, -10.8f, 11.4f, 0 }, ivory);
                PixelPath cover;
                addQuad(cover, { 0, -3.7f }, { 11.4f, -9.5f }, { 11.4f, -6.6f }, { 0, -.8f });
                sleeve.fillPath(cover, accent);
                break;
            }
            case ShopKind::IceCream:
            {
                // The scoops sit behind the curved glass of the freezer.
                PixelPath caseGlass;
                caseGlass.moveTo(2, 0);
                caseGlass.lineTo(2, -3.5f);
                caseGlass.quadTo({ 2, -7.5f }, { 6, -7.5f });
                caseGlass.lineTo(19, -7.5f);
                caseGlass.lineTo(19, 0);
                shelf.drawPath(caseGlass, ink, .65f);
                shelf.fillEllipse({ 5.8f, -2.6f }, 2.5f, 1.9f, accent);
                shelf.fillEllipse({ 10.7f, -2.6f }, 2.6f, 2.6f, ivory);
                shelf.fillEllipse({ 15.8f, -2.6f }, 2.5f, 2.1f, accent);
                shelf.fillRectangle({ 1.6f, -2.8f, 19.4f, 0 }, ink);
                PixelPath cones;
                for (const float x : { 23.0f, 26.5f })
                {
                    cones.moveTo(x - 1.7f, -6.2f);
                    cones.lineTo(x, 0);
                    cones.lineTo(x + 1.7f, -6.2f);
                    cones.close();
                }
                shelf.fillPath(cones, accent);
                break;
            }
            case ShopKind::Glasses:
            {
                constexpr float k_lensY{ -11 };
                shelf.fillRectangle({ 5, -1.1f, 25, 0 }, accent);
                shelf.fillRectangle({ 14.5f, k_lensY - 1, 15.5f, -.8f }, accent);
                PixelPath spectacles;
                for (const float x : { 10.1f, 19.9f })
                {
                    spectacles.addCubicEllipse({ x, k_lensY }, 3.8f, 2.7f);
                }
                spectacles.moveTo(13.9f, k_lensY - .3f);
                spectacles.quadTo({ 15, k_lensY - 1.7f }, { 16.1f, k_lensY - .3f });
                spectacles.moveTo(6.4f, k_lensY - .8f);
                spectacles.lineTo(4, k_lensY - 2);
                spectacles.moveTo(23.6f, k_lensY - .8f);
                spectacles.lineTo(26, k_lensY - 2);
                shelf.drawPath(spectacles, ink, 1.15f);
                break;
            }
        }
    }

    void drawIceCreamCone(const SceneFrame& display, const DisplayPaint& paint)
    {
        const SolidColor ink{ paint.haze(paint.ink) };
        const SolidColor berry{ paint.haze(Color::between(paint.accent, 0xFFBD496C, .70f)) };
        const SolidColor wafer{ paint.haze(0xFFE5A560) };
        const SolidColor ivory{ paint.haze.glowing(paint.ivory) };

        display.fillEllipse({}, 3.8f, .52f, ink);
        display.fillRectangle({ -.48f, -3.8f, .48f, 0 }, ink);
        PixelPath cone;
        cone.moveTo(-4.4f, -12);
        cone.lineTo(0, -1.6f);
        cone.lineTo(4.4f, -12);
        cone.close();
        display.fillPath(cone, wafer);
        PixelPath waffle;
        for (const float side : { -1.0f, 1.0f })
        {
            waffle.moveTo(side * 3.6f, -11);
            waffle.lineTo(-side * 1.6f, -5.8f);
            waffle.moveTo(side * .4f, -11);
            waffle.lineTo(-side * 2.6f, -8);
        }
        display.drawPath(waffle, SolidColor{ paint.haze(0xFFB97448) }, .46f);
        display.fillRoundedRectangle({ -2.4f, -4.8f, 2.4f, -3.9f }, .44f, ink);
        display.fillRoundedRectangle({ -4.6f, -12, 4.6f, -10.6f }, .55f, wafer);

        display.fillCircle({ -2.15f, -13.6f }, 3.25f, berry);
        display.fillCircle({ 2.15f, -13.6f }, 3.25f, ink);
        display.fillCircle({ 0, -17.5f }, 3.6f, ivory);
        PixelPath stem;
        stem.moveTo(0, -21);
        stem.quadTo({ .2f, -22.6f }, { 1.7f, -23.2f });
        display.drawPath(stem, ink, .42f);
        display.fillCircle({ 0, -21 }, 1.15f, berry);
    }

    void drawCounterDisplay(const SceneFrame& counter, const ShopKind kind, const DisplayPaint& paint)
    {
        const SolidColor ink{ paint.haze(paint.ink) };
        const SolidColor accent{ paint.haze(paint.accent) };
        const SolidColor ivory{ paint.haze(paint.ivory) };
        switch (kind)
        {
            case ShopKind::Coffee:
            {
                counter.fillEllipse({}, 3.7f, .7f, ink);
                counter.fillRectangle({ -.55f, -6.5f, .55f, 0 }, ink);
                counter.fillEllipse({ 0, -6.6f }, 7, 1, accent);
                counter.fillRoundedRectangle({ -2.7f, -9.3f, 0, -7.3f }, .7f, ivory);
                for (const float x : { -8.5f, 8.5f })
                {
                    const float outerLeg = x + std::copysign(2.3f, x);
                    const float innerLeg = x - std::copysign(1.8f, x);
                    counter.drawLine({ outerLeg, -6.7f }, { outerLeg, 0 }, ink, .58f);
                    counter.drawLine({ innerLeg, -3.7f }, { innerLeg, 0 }, ink, .58f);
                    counter.fillRoundedRectangle({ outerLeg - .8f, -7.4f, outerLeg + .8f, -5.3f }, .5f, accent);
                    counter.fillEllipse({ x, -3.5f }, 2.9f, .9f, ink);
                }
                break;
            }
            case ShopKind::Records:
            {
                drawVinylRecord(counter, { 3.5f, -5.2f }, 6, paint);
                const SceneFrame sleeve = counter.within(Matrix3x2::Translation(-9.4f, 0) * Matrix3x2::Rotation(-.06f));
                const Color coverPaint = Color::between(paint.accent, 0xFFB75E4E, .85f);
                sleeve.fillRectangle({ 0, -10.5f, 10.8f, 0 }, SolidColor{ paint.haze(coverPaint) });
                PixelPath cover;
                cover.moveTo(0, -.8f);
                cover.lineTo(4.6f, -7.5f);
                cover.lineTo(8.4f, -.8f);
                cover.close();
                sleeve.fillPath(cover, ivory);
                break;
            }
            case ShopKind::IceCream:
            {
                counter.drawLine({ 1, -6 }, { 4.6f, -11 }, accent, 1.3f);
                counter.fillCircle({ -2.2f, -6 }, 2.2f, accent);
                counter.fillCircle({ 1.4f, -6.6f }, 2.5f, ivory);
                PixelPath bowl;
                bowl.moveTo(-5.5f, -6);
                bowl.lineTo(5.5f, -6);
                bowl.quadTo({ 4, -2.4f }, { .7f, -2 });
                bowl.lineTo(.7f, -.9f);
                bowl.lineTo(3.2f, 0);
                bowl.lineTo(-3.2f, 0);
                bowl.lineTo(-.7f, -.9f);
                bowl.lineTo(-.7f, -2);
                bowl.quadTo({ -4, -2.4f }, { -5.5f, -6 });
                bowl.close();
                counter.fillPath(bowl, ink);
                break;
            }
            case ShopKind::Glasses:
            {
                counter.fillRectangle({ -3.5f, -5, -2.5f, -.7f }, ink);
                counter.fillEllipse({ -3, -.6f }, 3.8f, .7f, ink);
                counter.fillEllipse({ -3, -7.2f }, 3.4f, 4.1f, ink, -.18f);
                counter.fillEllipse({ -3, -7.3f }, 2.7f, 3.4f, ivory, -.18f);
                counter.fillRoundedRectangle({ 2.5f, -2.4f, 9.4f, 0 }, 1.1f, accent);
                break;
            }
        }
    }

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
        const Color enamel = Color::between(paint.ivory, 0xFFFFFBF2, .75f);
        sign.drawPath(letters, SolidColor{ paint.haze(paint.ink) }, 4.3f, StrokeCap::Round, Matrix3x2::Translation(.4f, .8f));
        sign.drawPath(letters, SolidColor{ paint.haze(enamel) }, 3.8f);
    }

    constexpr float k_canopyStart = k_shopDoorStart - .025f;
    constexpr float k_canopyEnd = k_shopDoorEnd + .025f;
    constexpr float k_canopyTop{ 1.04f };

    void drawDoorCanopy(const SceneFrame& frame, const auto& wall, const auto& edge, const DisplayPaint& paint)
    {
        constexpr float k_lip{ .90f };
        constexpr float k_hem{ .84f };
        constexpr int k_stripes{ 5 };
        const auto fabric = [&](const Color color, const float light) {
            return SolidColor{ paint.haze(Color::between(paint.ink, color, light)) };
        };
        PixelPath sides;
        for (const float along : { k_canopyStart, k_canopyEnd })
        {
            addQuad(sides, wall(along, k_canopyTop), edge(along, k_lip), edge(along, k_hem), wall(along, k_hem));
        }
        frame.fillPath(sides, fabric(paint.accent, .35f));

        const auto addStripe = [&](PixelPath& path, const float start, const float end) {
            addQuad(path, wall(start, k_canopyTop), wall(end, k_canopyTop), edge(end, k_lip), edge(start, k_lip));
        };
        PixelPath cover;
        addStripe(cover, k_canopyStart, k_canopyEnd);
        frame.fillPath(cover, fabric(paint.accent, .94f));
        PixelPath stripes;
        PixelPath darkHem;
        PixelPath lightHem;
        for (int stripe = 0; stripe < k_stripes; ++stripe)
        {
            const float start = std::lerp(k_canopyStart, k_canopyEnd, static_cast<float>(stripe) / k_stripes);
            const float end = std::lerp(k_canopyStart, k_canopyEnd, static_cast<float>(stripe + 1) / k_stripes);
            const bool light = stripe % 2 == 1;
            if (light)
            {
                addStripe(stripes, start, end);
            }
            PixelPath& hem = light ? lightHem : darkHem;
            hem.moveTo(edge(start, k_lip));
            hem.lineTo(edge(end, k_lip));
            hem.lineTo(edge(end, k_hem));
            hem.quadTo(edge(std::midpoint(start, end), k_hem - .065f), edge(start, k_hem));
            hem.close();
        }
        frame.fillPath(stripes, fabric(paint.ivory, .80f));
        frame.fillPath(darkHem, fabric(paint.accent, .54f));
        frame.fillPath(lightHem, fabric(paint.ivory, .55f));
    }

    constexpr float k_archCrown = k_shopFacadeFloors - k_shopWindowHeadInset;
    constexpr float k_transom = k_archCrown - .34f;
    constexpr float k_transomTop = k_transom + .028f;

    LinearGradient shopWindowGradient(const FloatPoint top, const FloatPoint bottom,
        const Shop& shop, const Color paint, const AtmosphericHaze& haze)
    {
        return { top, bottom, {
            { 0, haze.glowing(Color::between(shop.windowLight, paint, .51f)) },
            { .64f, haze.glowing(shop.windowLight) },
            { 1, haze.glowing(Color::between(shop.windowLight, shop.accentColor(), .58f)) }
        } };
    }

    PathDrawLayer shopWindowGlow(const Color light, const float height)
    {
        return PathDrawLayer::OuterGlow(light.withOpacity(k_shopWindowGlowOpacity),
            k_displayGlowShare * height, StrokeCap::Round, GlowFalloff::Smooth);
    }

    void drawDistantStorefront(const SceneFrame& frame, const FloatRect& face, const Shop& shop,
        const Color paint, const AtmosphericHaze& haze)
    {
        const float story = face.height() / k_shopFacadeFloors;
        const auto atHeight = [&](const float along, const float height) -> FloatPoint {
            return { std::lerp(face.left, face.right, along), face.bottom - height * story };
        };
        frame.fillRectangle(face, SolidColor{ haze(paint) });
        PixelPath windows;
        PixelPath transoms;
        const auto addWindow = [&](const float start, const float end) {
            addArchedWindow(windows, atHeight, start, end, k_shopWindowSill, k_transomTop, k_archCrown);
            addQuad(transoms, atHeight(start, k_transomTop), atHeight(end, k_transomTop),
                atHeight(end, k_transom), atHeight(start, k_transom));
        };
        addWindow(.05f, .48f);
        addWindow(.52f, .95f);
        const FloatPoint top = atHeight(.5f, k_archCrown);
        const FloatPoint bottom = atHeight(.5f, k_shopWindowSill);
        frame.fillPath(windows, shopWindowGradient(top, bottom, shop, paint, haze));
        frame.fillPath(transoms, SolidColor{ haze(Color::between(paint, shop.windowLight, .19f)) });
        frame.drawPath(windows, { shopWindowGlow(haze.glowing(shop.windowLight), bottom.y - top.y) });
    }

    void drawStorefront(const Avenue& avenue, const SceneFrame& frame, const Building& building,
        const float ground, const float story, const Shop& shop, const Color streetPaint,
        const Color endPaint, const Color endGlass, const FloatRect& coveredEndWall, const float archDrop)
    {
        const auto depthAt = [&](const float along) {
            return std::lerp(building.back, building.front, along);
        };
        const AtmosphericHaze haze = avenue.streetHaze(building.front);
        const Color displayLight = haze.glowing(shop.windowLight);
        const Color accent = shop.accentColor();
        const Color ivory = Color::between(shop.windowLight, 0xFFFFEED0, .66f);
        const bool cafe = shop.kind == ShopKind::Coffee;
        constexpr float k_doorHeight{ .72f };
        const float crown = k_archCrown - archDrop;
        const float transom = k_transom - archDrop;
        const float transomTop = k_transomTop - archDrop;
        const float transomCenter = std::midpoint(transom, transomTop);
        const auto drawFace = [&](const auto& atHeight, const auto& canopyEdge, const Color paint, const bool cornerDisplay) {
            if (frame.canvas.backend()->type() == BackendType::Cpu)
            {
                const auto faceBounds = [&](const auto& point) {
                    FloatRect bounds = FloatRect::FromPoints(point(0, 0), point(1, k_shopFacadeFloors));
                    bounds.unionWith(FloatRect::FromPoints(point(1, 0), point(0, k_shopFacadeFloors)));
                    return bounds;
                };
                FloatRect face = faceBounds(atHeight);
                face.unionWith(faceBounds(canopyEdge));
                if (!isVisible(frame, face.inflated(2 * k_displayGlowShare * face.height())))
                {
                    return;
                }
            }
            const auto addPanel = [&](PixelPath& path, const float start, const float end, const float sill, const float head) {
                addQuad(path, atHeight(start, head), atHeight(end, head), atHeight(end, sill), atHeight(start, sill));
            };
            const FloatPoint across = atHeight(1, transom) - atHeight(0, transom);
            if (across.x == 0)
            {
                return;
            }
            const bool isAvenueFace = across.y != 0;
            const auto fillPanel = [&](const float start, const float end, const float sill, const float head,
                const Brush& brush) {
                if (!isAvenueFace)
                {
                    frame.fillRectangle(FloatRect::FromPoints(atHeight(start, head), atHeight(end, sill)), brush);
                    return;
                }
                PixelPath panel;
                addPanel(panel, start, end, sill, head);
                frame.fillPath(panel, brush);
            };
            fillPanel(0, 1, 0, k_shopFacadeFloors, SolidColor{ haze(paint) });
            const float windowSill = cornerDisplay ? .045f : k_shopWindowSill;
            const float glow = 2 * k_displayGlowShare * (crown - windowSill) * story * building.front;
            const auto shouldDrawBay = [&](const float start, const float end) {
                if (isAvenueFace || coveredEndWall.empty())
                {
                    return true;
                }
                const FloatRect glass = FloatRect::FromPoints(atHeight(start, crown), atHeight(end, windowSill));
                FloatRect bounds = glass.inflated(glow);
                bounds.unionWith(FloatRect::FromPoints(atHeight(start - .015f, windowSill - .04f),
                    atHeight(end + .015f, windowSill)));
                return !coveredEndWall.containsRect(bounds);
            };
            const bool shouldDrawCounter = shouldDrawBay(k_counterBay.start, k_counterBay.end);
            const bool shouldDrawShelf = shouldDrawBay(k_shelfBay.start, k_shelfBay.end);
            const bool shouldDrawDoor = !cornerDisplay && (shouldDrawBay(k_shopDoorStart, k_shopDoorEnd)
                || !coveredEndWall.containsRect(FloatRect::FromPoints(atHeight(k_canopyStart, 0),
                    canopyEdge(k_canopyEnd, k_canopyTop))));
            if (!shouldDrawCounter && !shouldDrawShelf && !shouldDrawDoor)
            {
                return;
            }
            const auto forEachVisibleWindow = [&](const auto& visit) {
                if (shouldDrawCounter)
                {
                    visit(k_counterBay.start, k_counterBay.end);
                }
                if (shouldDrawShelf)
                {
                    visit(k_shelfBay.start, k_shelfBay.end);
                }
                if (cornerDisplay)
                {
                    visit(k_shopDoorStart, k_shopDoorEnd);
                }
            };
            const SolidColor joinery = { haze(shop.joineryColor(paint)) };
            const Color ink = Color::between(paint, shop.windowLight, .19f);
            const DisplayPaint display{ ink, accent, ivory, haze };
            if (shouldDrawCounter)
            {
                fillPanel(.035f, .37f, windowSill - .04f, windowSill, joinery);
            }
            if (shouldDrawShelf)
            {
                fillPanel(.56f, .965f, windowSill - .04f, windowSill, joinery);
            }
            if (cornerDisplay)
            {
                fillPanel(k_shopDoorStart, k_shopDoorEnd, windowSill - .04f, windowSill, joinery);
            }

            PixelPath displayWindows;
            forEachVisibleWindow([&](const float start, const float end) {
                addArchedWindow(displayWindows, atHeight, start, end, windowSill, transomTop, crown);
            });
            if (shouldDrawDoor)
            {
                addArchedWindow(displayWindows, atHeight, k_shopDoorStart, k_shopDoorEnd, .78f, transomTop, crown);
            }

            const FloatPoint top = atHeight(.5f, k_archCrown);
            const FloatPoint normal = FloatPoint{ -across.y, across.x } * (1 / across.length());
            const FloatPoint bottom = top + normal * ((atHeight(.5f, windowSill).y - top.y) * normal.y);
            frame.fillPath(displayWindows, shopWindowGradient(top, bottom, shop, paint, haze));

            if (shouldDrawDoor)
            {
                constexpr float k_doorGlassHead{ k_doorHeight - .035f };
                fillPanel(k_shopDoorStart, k_shopDoorEnd, 0, k_doorHeight,
                    SolidColor{ haze(Color::between(paint, endGlass, .5f)) });
                constexpr float k_doorSill{ .16f };
                const Color doorLight = haze.glowing(Color::between(shop.windowLight, paint, .38f));
                fillPanel(k_shopDoorStart, k_shopDoorEnd, k_doorSill, k_doorGlassHead, LinearGradient{
                    atHeight(k_shopDoorCenter, k_doorGlassHead), atHeight(k_shopDoorCenter, k_doorSill), {
                        { 0, Color::between(doorLight, haze(ink), .65f) }, { .26f, doorLight },
                        { 1, haze(ink) }
                    } });
            }

            PixelPath fittings;
            const auto finishWindows = [&] {
                forEachVisibleWindow([&](const float start, const float end) {
                    addPanel(fittings, start, end, transom, transomTop);
                    displayWindows.moveTo(atHeight(start, transomCenter));
                    displayWindows.lineTo(atHeight(end, transomCenter));
                });
                frame.fillPath(fittings, SolidColor{ haze(ink) });
                frame.drawPath(displayWindows, { shopWindowGlow(displayLight, std::abs(top.y - bottom.y)) });
            };
            if (!isAvenueFace && building.isLastInRow())
            {
                frame.fillPath(displayWindows, SolidColor{ haze(ink).withOpacity(.52f) });
                const float doorX = atHeight(k_shopDoorCenter, 0).x;
                forEachDisplayBay([&](const float start, const float end) {
                    const FloatRect glass = FloatRect::FromPoints(atHeight(start, transom), atHeight(end, windowSill));
                    drawRentalNotice(frame, glass, glass.center().x < doorX, display);
                });
                finishWindows();
                return;
            }

            const bool hasRaisedCounter = cornerDisplay || shop.kind == ShopKind::Glasses;
            const float counterHeight = hasRaisedCounter ? .46f : .25f;
            PixelPath brass;
            {
                const ScopedCanvasClip clipScope{ frame.canvas, displayWindows, &frame.toCanvas };
                const auto addPendant = [&](const float x, const float lampHeight) {
                    if (x < k_shopDoorCenter ? !shouldDrawCounter : !shouldDrawShelf)
                    {
                        return;
                    }
                    addPanel(fittings, x - .002f, x + .002f, lampHeight, transom);
                    addQuad(fittings, atHeight(x - .012f, lampHeight), atHeight(x + .012f, lampHeight),
                        atHeight(x + .038f, lampHeight - .075f), atHeight(x - .038f, lampHeight - .075f));
                    addPanel(brass, x - .033f, x + .033f, lampHeight - .087f, lampHeight - .075f);
                    if (cafe || cornerDisplay)
                    {
                        const float lightHeight = lampHeight - .33f;
                        const FloatPoint center = atHeight(x, lightHeight);
                        const FloatPoint acrossLight = atHeight(x + .10f, lightHeight) - center;
                        const float reach = atHeight(x, lightHeight - .42f).y - center.y;
                        const SceneFrame pendant = frame.within({ .a = acrossLight.x, .b = acrossLight.y,
                            .d = reach, .e = center.x, .f = center.y });
                        pendant.fillRectangle({ -1, -1, 1, 1 }, RadialGradient{
                            .offset = { 0, -.55f }, .radiusX = 1, .radiusY = 1,
                            .stops = { { 0, haze.glowing(ivory).withOpacity(.72f) }, { .48f, displayLight.withOpacity(.32f) },
                                { 1, displayLight.withOpacity(0) } }
                        });
                    }
                };
                if (cafe || cornerDisplay)
                {
                    for (const int offset : { -2, -1, 1, 2 })
                    {
                        addPendant(k_shopDoorCenter + offset * .18f, k_transom - .20f);
                    }
                }
                else if (shop.kind != ShopKind::Records)
                {
                    for (const float x : { .14f, .27f })
                    {
                        addPendant(x, k_transom - .30f);
                    }
                }
                if (shouldDrawShelf)
                {
                    const FloatPoint farCounter = atHeight(k_shelfBay.start, counterHeight);
                    const FloatPoint nearCounter = atHeight(k_shelfBay.end, counterHeight);
                    const FloatPoint shelfAxis = (nearCounter - farCounter) * (1.0f / 30);
                    const float upright = (atHeight(.76f, 0).y - atHeight(.76f, 1).y) / 25;
                    const SceneFrame shelf = frame.within({ .a = shelfAxis.x, .b = shelfAxis.y, .d = upright,
                        .e = farCounter.x, .f = farCounter.y });
                    drawShopMerchandise(shelf, shop.kind, display);
                }

                if (shouldDrawCounter)
                {
                    const FloatPoint counterCenter = atHeight(.205f, counterHeight);
                    const float counterUpright = (atHeight(.205f, 0).y - atHeight(.205f, 1).y) / 25;
                    const float counterWidth = std::min(std::abs(atHeight(.30f, 0).x - atHeight(.11f, 0).x), 23 * counterUpright);
                    FloatPoint counterAxis{ counterWidth / 23, 0 };
                    if (isAvenueFace || cafe)
                    {
                        const FloatPoint alongStreet = counterCenter - FloatPoint{ building.vanishingX, avenue.horizon };
                        counterAxis = alongStreet * (counterAxis.x / alongStreet.length());
                    }
                    else if (shop.kind == ShopKind::Records)
                    {
                        counterAxis.x *= building.side;
                    }
                    const SceneFrame counter = frame.within({ .a = counterAxis.x, .b = counterAxis.y, .d = counterUpright,
                        .e = counterCenter.x, .f = counterCenter.y });
                    drawCounterDisplay(counter, shop.kind, display);
                }
                if (cornerDisplay)
                {
                    const FloatPoint base = atHeight(k_shopDoorCenter, counterHeight);
                    const float width = std::abs(across.x) * (k_shopDoorEnd - k_shopDoorStart);
                    const float scale = std::min(width / 15, (base.y - atHeight(k_shopDoorCenter, transom).y) / 26);
                    drawIceCreamCone(frame.within(Matrix3x2::Translation(base) * Matrix3x2::Scale(scale)), display);
                }
            }

            forEachVisibleWindow([&](const float start, const float end) {
                if (hasRaisedCounter)
                {
                    fillPanel(start, end, windowSill, counterHeight, SolidColor{ haze(ink).withOpacity(.22f) });
                }
                addPanel(fittings, start, end, hasRaisedCounter ? counterHeight - .05f : windowSill, counterHeight);
            });
            finishWindows();
            frame.fillPath(brass, SolidColor{ haze.glowing(ivory) });
            if (shouldDrawDoor)
            {
                drawDoorCanopy(frame, atHeight, canopyEdge, display);
            }
        };
        if (building.facesSideStreet())
        {
            const auto drawWindowGlow = [&](const float start, const float end) {
                const float center = building.faceWidth * std::midpoint(start, end);
                const FloatPoint base = building.wallPoint(avenue, building.front, ground, center);
                const float spread = .77f * story;
                const float width = building.faceWidth * (end - start);
                frame.drawGlow(base, spread * building.front, displayLight.withOpacity(.46f), spread / width);
            };
            forEachDisplayBay(drawWindowGlow);
            drawWindowGlow(k_shopDoorStart, k_shopDoorEnd);
        }
        drawFace([&](const float along, const float height) {
            return building.wallPoint(avenue, depthAt(along), ground - height * story);
        }, [&](const float along, const float height) {
            return building.wallPoint(avenue, depthAt(along), ground - height * story, -.38f * story);
        }, streetPaint, false);
        // The end canopy extends toward the camera. Depth is the reciprocal of distance.
        const float edgeDepth = 1 / (1 / building.front - .014f);
        drawFace([&](const float along, const float height) {
            return building.wallPoint(avenue, building.front, ground - height * story, building.faceWidth * along);
        }, [&](const float along, const float height) {
            return building.wallPoint(avenue, edgeDepth, ground - height * story, building.faceWidth * along);
        }, endPaint, building.facesSideStreet());
    }
}
