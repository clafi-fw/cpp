module ClaFi.PathArt.HighWire.Storefronts;

import ClaFi.PathArt.HighWire.Avenue;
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

    void drawNeonShopSign(const Avenue& avenue, const SceneFrame& frame, const Shop& shop, const int side,
        const float depth, const FloatPoint center)
    {
        const float scale = avenue.camera.projectDepth(depth);
        const SceneFrame sign = frame.within(Matrix3x2::Translation(center) * Matrix3x2::Scale(scale));
        const float wallX = side * k_shopSignProjection;
        const AvenueHaze haze = avenue.streetHaze(depth);
        const SolidColor enamel{ haze(0xFF352D39) };
        const SolidColor bracket{ haze(0xFF52454B) };
        sign.drawLine({ wallX, -4 }, { 0, -4 }, bracket, 1.1f);
        sign.drawLine({ wallX, 1.8f }, { 0, -4 }, bracket, .8f);

        PixelPath tube;
        PixelPath accent;
        switch (shop.kind)
        {
            case ShopKind::Coffee:
            {
                sign.fillRoundedRectangle({ -8, -6.5f, 8, 6.5f }, 2.8f, enamel);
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
                sign.fillCircle({}, 7.4f, enamel);
                tube.addCubicEllipse({}, 5.6f, 5.6f);
                tube.moveTo(-3.9f, -.5f);
                tube.quadTo({ -3.5f, -3.0f }, { -1.4f, -3.6f });
                accent.addCubicEllipse({}, 1.5f, 1.5f);
                break;
            }
            case ShopKind::IceCream:
            {
                sign.fillRoundedRectangle({ -6.3f, -8, 6.3f, 8 }, 5, enamel);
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
                sign.fillRoundedRectangle({ -9, -4.7f, 9, 4.7f }, 3.5f, enamel);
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
        const auto lightTube = [&](const PixelPath& path, const Color emission) {
            const Color glass = haze.glowing(emission);
            sign.drawPath(path, {
                PathDrawLayer::OuterGlow(glass.withOpacity(.50f), 2.2f, StrokeCap::Round, GlowFalloff::Smooth),
                PathDrawLayer::Stroke(glass, 1.3f),
                PathDrawLayer::Stroke(haze.glowing(Color::between(emission, 0xFFFFF3DE, .65f)), .48f)
            });
        };
        lightTube(tube, shop.neon);
        lightTube(accent, 0xFFFFCA7B);
    }

    struct DisplayPaint
    {
        Color ink;
        Color accent;
        Color ivory;
        AvenueHaze haze;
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
                shelf.fillRectangle({ 5, -1.1f, 25, 0 }, accent);
                shelf.fillRectangle({ 14.5f, -4.8f, 15.5f, -.8f }, accent);
                PixelPath spectacles;
                for (const float x : { 10.1f, 19.9f })
                {
                    spectacles.addCubicEllipse({ x, -5.7f }, 3.8f, 2.7f);
                }
                spectacles.moveTo(13.9f, -6);
                spectacles.quadTo({ 15, -7.4f }, { 16.1f, -6 });
                spectacles.moveTo(6.4f, -6.5f);
                spectacles.lineTo(4, -7.7f);
                spectacles.moveTo(23.6f, -6.5f);
                spectacles.lineTo(26, -7.7f);
                shelf.drawPath(spectacles, ink, 1.15f);
                break;
            }
        }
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

    void drawStorefront(const Avenue& avenue, const SceneFrame& frame, const Building& building,
        const float ground, const float story, const int shopFloors, const Shop& shop, const Color streetPaint,
        const Color endPaint, const Color endGlass)
    {
        const auto depthAt = [&](const float along) {
            return std::lerp(building.back, building.front, along);
        };
        const AvenueHaze haze = avenue.streetHaze(building.front);
        const Color displayLight = haze.glowing(shop.windowLight);
        const Color accent = Color::between(shop.windowLight, shop.lacquer, .60f);
        const Color ivory = Color::between(shop.windowLight, 0xFFFFEED0, .66f);
        const bool cafe = shop.kind == ShopKind::Coffee;
        const bool archedStorefront = cafe || shopFloors == k_shopFacadeFloors;
        constexpr float k_doorHeight{ .72f };
        const float windowHead = shopFloors - k_shopWindowHeadInset;
        const float archCrown = shopFloors - .17f;
        const float transom = windowHead - (shopFloors == 2 ? .34f : .12f);
        const float transomTop = transom + .028f;
        const auto drawFace = [&](const auto& point, const Color paint, const bool cornerDisplay) {
            const auto atHeight = [&](const float along, const float height) {
                return point(along, ground - height * story);
            };
            const auto addPanel = [&](PixelPath& path, const float start, const float end, const float sill, const float head) {
                addQuad(path, atHeight(start, head), atHeight(end, head), atHeight(end, sill), atHeight(start, sill));
            };
            const FloatPoint across = atHeight(1, transom) - atHeight(0, transom);
            if (across.x == 0)
            {
                return;
            }
            const auto fillPanel = [&](const float start, const float end, const float sill, const float head,
                const Brush& brush) {
                if (across.y == 0)
                {
                    frame.fillRectangle(FloatRect::FromPoints(atHeight(start, head), atHeight(end, sill)), brush);
                    return;
                }
                PixelPath panel;
                addPanel(panel, start, end, sill, head);
                frame.fillPath(panel, brush);
            };
            fillPanel(0, 1, 0, k_shopFacadeFloors - .03f, SolidColor{ haze(paint) });
            const SolidColor joinery = { haze(Color::between(paint, accent, .37f)) };
            const Color ink = Color::between(paint, shop.windowLight, .19f);
            fillPanel(0, 1, shopFloors - .12f, shopFloors - .07f, joinery);
            const float windowSill = cornerDisplay ? .045f : k_shopWindowSill;
            fillPanel(.035f, .37f, windowSill - .04f, windowSill, joinery);
            fillPanel(.56f, .965f, windowSill - .04f, windowSill, joinery);

            PixelPath displayWindows;
            const auto addWindow = [&](const float start, const float end, const float sill) {
                if (!archedStorefront)
                {
                    addPanel(displayWindows, start, end, sill, windowHead);
                    return;
                }
                const float spring = std::max(transomTop, sill);
                addArchedWindow(displayWindows, atHeight, start, end, sill, spring, archCrown);
            };
            forEachDisplayBay([&](const float start, const float end) {
                addWindow(start, end, windowSill);
            });
            if (shopFloors == 2 || cafe)
            {
                addWindow(k_shopDoorStart, k_shopDoorEnd, shopFloors == 2 ? .78f : k_doorHeight);
            }

            const FloatPoint top = atHeight(.5f, archedStorefront ? archCrown : windowHead);
            const FloatPoint normal = FloatPoint{ -across.y, across.x } * (1 / across.length());
            const FloatPoint bottom = top + normal * ((atHeight(.5f, windowSill).y - top.y) * normal.y);
            frame.fillPath(displayWindows, LinearGradient{ top, bottom, {
                { 0, haze.glowing(Color::between(shop.windowLight, paint, .51f)) }, { .64f, displayLight },
                { 1, haze.glowing(Color::between(shop.windowLight, accent, .58f)) }
            } });

            constexpr float k_doorGlassHead{ k_doorHeight - .035f };
            constexpr float k_glassStart{ k_shopDoorStart + .013f };
            constexpr float k_glassEnd{ k_shopDoorEnd - .013f };
            fillPanel(k_shopDoorStart, k_shopDoorEnd, 0, k_doorHeight,
                SolidColor{ haze(Color::between(paint, endGlass, .5f)) });
            const float doorSill = cornerDisplay ? windowSill : .16f;
            fillPanel(k_glassStart, k_glassEnd, doorSill, k_doorGlassHead, LinearGradient::Simple(
                atHeight(k_shopDoorCenter, k_doorHeight), atHeight(k_shopDoorCenter, doorSill),
                haze.glowing(Color::between(shop.windowLight, paint, .38f)), haze(cornerDisplay ? accent : ink)));
            if (cafe && shopFloors == 1)
            {
                addPanel(displayWindows, k_glassStart, k_glassEnd, .16f, k_doorGlassHead);
            }

            const float counterHeight = cornerDisplay ? .46f : .25f;
            const FloatPoint farCounter = atHeight(.57f, counterHeight);
            const FloatPoint nearCounter = atHeight(.95f, counterHeight);
            const FloatPoint shelfAxis = (nearCounter - farCounter) * (1.0f / 30);
            const float upright = (atHeight(.76f, 0).y - atHeight(.76f, 1).y) / 25;
            const SceneFrame shelf = frame.within({ .a = shelfAxis.x, .b = shelfAxis.y, .d = upright,
                .e = farCounter.x, .f = farCounter.y });
            PixelPath fittings;
            PixelPath brass;
            {
                const ScopedCanvasClip clipScope{ frame.canvas, displayWindows, &frame.toCanvas };
                const auto addPendant = [&](const float x, const float lampHeight, const float cordTop) {
                    addPanel(fittings, x - .002f, x + .002f, lampHeight, cordTop);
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
                    const float lampHeight = transom - (shopFloors == 2 ? .20f : .06f);
                    const float entranceHead = shopFloors == 2 ? archCrown : k_doorGlassHead;
                    for (int offset = -2; offset <= 2; ++offset)
                    {
                        addPendant(k_shopDoorCenter + offset * .18f, lampHeight, offset == 0 ? entranceHead : transom);
                    }
                }
                else if (shop.kind != ShopKind::Records)
                {
                    const float lampHeight = transom - (shopFloors == 2 ? .30f : .10f);
                    for (const float x : { .14f, .27f })
                    {
                        addPendant(x, lampHeight, transom);
                    }
                }
                const DisplayPaint display{ ink, accent, ivory, haze };
                drawShopMerchandise(shelf, shop.kind, display);

                const FloatPoint counterCenter = atHeight(.205f, counterHeight);
                const float counterUpright = (atHeight(.205f, 0).y - atHeight(.205f, 1).y) / 25;
                const float counterWidth = std::min(std::abs(atHeight(.30f, 0).x - atHeight(.11f, 0).x), 23 * counterUpright);
                FloatPoint counterAxis{ counterWidth / 23, 0 };
                if (cafe)
                {
                    // Tilt the whole cafГ© silhouette along the street-facing windowsill.
                    const FloatPoint alongStreet = counterCenter - FloatPoint{ 0, avenue.horizon };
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

            forEachDisplayBay([&](const float start, const float end) {
                if (cornerDisplay)
                {
                    fillPanel(start, end, windowSill, counterHeight, SolidColor{ haze(ink).withOpacity(.22f) });
                }
                addPanel(fittings, start, end, cornerDisplay ? counterHeight - .05f : windowSill, counterHeight);
            });
            if (shop.kind != ShopKind::Records || shopFloors == 2)
            {
                const float middle = std::midpoint(transom, transomTop);
                forEachDisplayBay([&](const float start, const float end) {
                    addPanel(fittings, start, end, transom, transomTop);
                    displayWindows.moveTo(atHeight(start, middle));
                    displayWindows.lineTo(atHeight(end, middle));
                });
            }
            frame.fillPath(fittings, SolidColor{ haze(ink) });
            frame.drawPath(displayWindows, { PathDrawLayer::OuterGlow(
                displayLight.withOpacity(k_shopWindowGlowOpacity),
                k_displayGlowShare * std::abs(top.y - bottom.y), StrokeCap::Round, GlowFalloff::Smooth) });

            addPanel(brass, k_shopDoorEnd - .032f, k_shopDoorEnd - .022f, .25f, .40f);
            frame.fillPath(brass, SolidColor{ haze.glowing(ivory) });
        };
        if (building.facesSideStreet())
        {
            const float scale = avenue.camera.projectDepth(building.front);
            forEachDisplayBay([&](const float start, const float end) {
                const float center = building.faceWidth * std::midpoint(start, end);
                const FloatPoint base = building.wallPoint(avenue, building.front, ground, center);
                const float spread = .77f * story;
                const float width = building.faceWidth * (end - start);
                frame.drawGlow(base, spread * scale, displayLight.withOpacity(.46f), spread / width);
            });
        }
        drawFace([&](float along, float elevation) {
            return building.wallPoint(avenue, depthAt(along), elevation);
        }, streetPaint, false);
        drawFace([&](float along, float elevation) {
            return building.wallPoint(avenue, building.front, elevation, building.faceWidth * along);
        }, endPaint, building.facesSideStreet());

        if (shopFloors == 1 && building.index % 4 != 0)
        {
            const bool records = shop.kind == ShopKind::Records;
            const float top = ground - (records ? .99f : .78f) * story;
            const float lip = ground - (records ? .90f : .62f) * story;
            const float overhang = records ? -2.0f : -4.0f;
            const auto addAwning = [&](PixelPath& path, const float start, const float end) {
                const float farEdge = depthAt(start);
                const float nearEdge = depthAt(end);
                addQuad(path, building.wallPoint(avenue, farEdge, top), building.wallPoint(avenue, nearEdge, top),
                    building.wallPoint(avenue, nearEdge, lip, overhang), building.wallPoint(avenue, farEdge, lip, overhang));
            };
            PixelPath awning;
            addAwning(awning, .025f, .975f);
            frame.fillPath(awning, SolidColor{ haze(Color::between(streetPaint, accent, .52f)) });
            PixelPath stripes;
            for (int stripe = 0; stripe < 7; stripe += 2)
            {
                addAwning(stripes, .025f + .95f * stripe / 7, .025f + .95f * (stripe + 1) / 7);
            }
            frame.fillPath(stripes, SolidColor{ haze(Color::between(streetPaint, shop.windowLight, .55f)) });
            PixelPath hem;
            const float hemBottom = ground - (records ? .85f : .57f) * story;
            addQuad(hem, building.wallPoint(avenue, depthAt(.025f), lip, overhang), building.wallPoint(avenue, depthAt(.975f), lip, overhang),
                building.wallPoint(avenue, depthAt(.975f), hemBottom, overhang), building.wallPoint(avenue, depthAt(.025f), hemBottom, overhang));
            frame.fillPath(hem, SolidColor{ haze(Color::between(streetPaint, accent, .36f)) });
        }
    }
}
