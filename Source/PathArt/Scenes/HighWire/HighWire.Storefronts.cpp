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

    NeonTubes shopNeonTubes(const CityColors colors, const Shop& shop, const ShopSign& fixture)
    {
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
        tubes.back().emission = colors(k_shopNeonAccent);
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

    void drawShopSignBacking(const SceneFrame& sign, const Shop& shop, const ShopSign& fixture,
        const SolidColor& enamel, const SolidColor& bracket)
    {
        const float wallX = fixture.side * k_shopSignProjection;
        sign.drawLine({ wallX, -4 }, { 0, -4 }, bracket, 1.1f);
        sign.drawLine({ wallX, 1.8f }, { 0, -4 }, bracket, .8f);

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
    }

    void drawNeonShopSign(const Avenue& avenue, const SceneFrame& frame, const Shop& shop, const ShopSign& fixture)
    {
        const SceneFrame sign = frame.within(Matrix3x2::Translation(fixture.center) * Matrix3x2::Scale(fixture.depth));
        if (frame.canvas.backend()->type() == BackendType::Cpu && !isVisible(sign, { -15, -12, 15, 12 }))
        {
            return;
        }
        const AtmosphericHaze haze = avenue.streetHaze(fixture.depth);
        const SolidColor enamel{ haze(haze.colors(0xFF352D39)) };
        const SolidColor bracket{ haze(haze.colors(0xFF52454B)) };
        drawShopSignBacking(sign, shop, fixture, enamel, bracket);
        for (const NeonTube& tube : shopNeonTubes(haze.colors, shop, fixture))
        {
            const Color glass = haze.glowing(tube.emission);
            sign.drawPath(tube.path, {
                PathDrawLayer::OuterGlow(glass.withOpacity(.50f), 2.2f, StrokeCap::Round, GlowFalloff::Smooth),
                PathDrawLayer::Stroke(glass, 1.3f),
                PathDrawLayer::Stroke(haze.glowing(Color::between(tube.emission, haze.colors(0xFFFFF3DE), .65f)), .48f)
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

    constexpr float k_canopyStart = k_shopDoorStart - .025f;
    constexpr float k_canopyEnd = k_shopDoorEnd + .025f;
    constexpr float k_canopyTop = k_shopFacadeFloors + .04f;

    void drawDoorCanopy(const SceneFrame& frame, const auto& wall, const auto& edge, const DisplayPaint& paint)
    {
        constexpr float k_lip = k_canopyTop - .14f;
        constexpr float k_hem = k_lip - .06f;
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

    void drawAvenueCanopy(const Avenue& avenue, const SceneFrame& frame, const Building& building,
        const float ground, const float story, const Shop& shop, const Color paint)
    {
        const auto point = [&](const float along, const float height, const float setback = 0.0f) {
            const float depth = std::lerp(building.back, building.front, along);
            return building.wallPoint(avenue, depth, ground - height * story, setback);
        };
        drawDoorCanopy(frame, point, [&](const float along, const float height) {
            return point(along, height, -.38f * story);
        }, displayPaint(shop, paint, avenue.streetHaze(building.front)));
    }

    constexpr float k_archCrown = k_shopFacadeFloors - k_shopWindowHeadInset;
    constexpr float k_archRise{ .34f };
    constexpr float k_transomHeight{ .028f };
    constexpr float k_sillThickness{ .04f };
    constexpr float k_transom = k_archCrown - k_archRise;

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
        constexpr float k_transomTop = k_transom + k_transomHeight;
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
        frame.fillPath(transoms, SolidColor{ haze(displayPaint(shop, paint, haze).ink) });
        frame.drawPath(windows, { shopWindowGlow(haze.glowing(shop.windowLight), bottom.y - top.y) });
    }

    constexpr float k_sillTop = k_shopWindowSill + .10f;
    constexpr float k_sillBase = k_shopWindowSill - k_sillThickness;
    constexpr float k_glassInset{ .047f };
    constexpr float k_innerEdge{ .135f };
    constexpr float k_jambWidth = (k_shopDoorStart - k_counterBay.end) / (k_shopDoorEnd - k_shopDoorStart);
    constexpr float k_passageLength{ 2 };

    float recessedDepth(const float depth, const float stories)
    {
        // The end wall and both sides of the passage recede toward the avenue's vanishing point.
        constexpr float k_storyDepth{ .037f };
        return depth / (1 + depth * k_storyDepth * stories);
    }

    void drawStorefront(const Avenue& avenue, const SceneFrame& frame, const Building& building,
        const float ground, const float story, const Shop& shop, const Color streetPaint,
        const Color endPaint, const Color endGlass, const bool hasEndStorefront, const float archDrop)
    {
        const AtmosphericHaze haze = avenue.streetHaze(building.front);
        const Color displayLight = haze.glowing(shop.windowLight);
        const float crown = k_archCrown - archDrop;
        const float transom = k_transom - archDrop;
        const float transomTop = transom + k_transomHeight;
        const float transomCenter = std::midpoint(transom, transomTop);
        const auto forEachWindow = [](const bool cornerDisplay, const auto& visit) {
            forEachDisplayBay(visit);
            if (cornerDisplay)
            {
                visit(k_shopDoorStart, k_shopDoorEnd);
            }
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
            // At a glazed end wall the partition meets the first mullion.
            const float corner = nextToPassage && hasEndStorefront
                ? std::max(k_passageLength, building.faceWidth * k_counterBay.end / passageWidth) : k_passageLength;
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
            sidePanel(0, k_shopFacadeFloors, ink.withOpacity(.075f));
            sidePanel(0, k_sillBase, ink.withOpacity(.085f));
            wallPanel(0, corner, 0, k_shopFacadeFloors, ink.withOpacity(nextToPassage ? .18f : .12f));
            wallPanel(0, corner, 0, k_sillBase, ink.withOpacity(.08f));
            if (!nextToPassage)
            {
                return;
            }

            // The passage window is also visible from inside, through the nearer display glass.
            constexpr float k_end = k_passageLength - k_jambWidth;
            wallPanel(k_jambWidth, k_end, k_sillTop, crown, displayLight.withOpacity(.39f));
            wallPanel(k_jambWidth, k_end, k_shopWindowSill, k_sillTop, ink.withOpacity(.30f), k_innerEdge);
            wallPanel(k_jambWidth, k_end, k_sillBase, k_shopWindowSill, ink.withOpacity(.16f), k_innerEdge);
            PixelPath sill;
            addQuad(sill, onWall(k_jambWidth, k_sillTop), onWall(k_end, k_sillTop),
                onWall(k_end, k_sillTop, k_innerEdge), onWall(k_jambWidth, k_sillTop, k_innerEdge));
            frame.fillPath(sill, SolidColor{ ink.withOpacity(.15f) });
            PixelPath post;
            addQuad(post, onWall(k_end, k_sillTop), onWall(k_end, k_sillTop, k_innerEdge),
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
            const auto addPanel = [&](PixelPath& path, const float start, const float end, const float sill, const float head) {
                addQuad(path, atHeight(start, head), atHeight(end, head), atHeight(end, sill), atHeight(start, sill));
            };
            const FloatPoint across = atHeight(1, transom) - atHeight(0, transom);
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
            PixelPath trim;
            PixelPath transoms;
            PixelPath interior;
            PixelPath lips;
            forEachWindow(cornerDisplay, [&](const float start, const float end) {
                addPanel(trim, start, end, k_sillBase, k_shopWindowSill);
                addPanel(sills, start, end, k_shopWindowSill, k_sillTop);
                addArchedWindow(openings, atHeight, start, end, k_sillTop, transomTop, crown);
                addArchedWindow(windows, pane, start, end, k_sillTop, transomTop, crown);
                addQuad(transoms, pane(start, transomTop), pane(end, transomTop), pane(end, transom), pane(start, transom));
                addQuad(ledges, atHeight(start, k_sillTop), atHeight(end, k_sillTop),
                    back(end, k_sillTop), back(start, k_sillTop));
                addQuad(lips, atHeight(start, k_sillTop), atHeight(end, k_sillTop),
                    pane(end, k_sillTop), pane(start, k_sillTop));
                addArchedWindow(interior, back, start, end, k_sillTop, transomTop, crown);
            });
            frame.fillPath(trim, SolidColor{ haze(shop.joineryColor(paint)) });
            frame.fillPath(sills, SolidColor{ ink });
            if (isAvenueFace)
            {
                // The inner wall meets the floor at the depth of the far jamb.
                const auto openingPoint = [&](const float along, const float height) {
                    const FloatPoint point = atHeight(along, height);
                    return FloatPoint{ point.x, std::min(point.y, farJamb.y) };
                };
                PixelPath opening;
                addArchedWindow(opening, openingPoint, k_shopDoorStart, k_shopDoorEnd, 0, transomTop, crown);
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
                const auto innerPanel = [&](const float low, const float high, const Color color) {
                    const FloatRect panel = FloatRect::FromPoints(onWall(k_jambWidth, low), onWall(1, high));
                    frame.fillRectangle(panel, SolidColor{ color });
                };
                const Color innerInk = haze(displayPaint(shop, endPaint, haze).ink);
                innerPanel(k_sillBase, k_shopWindowSill, haze(shop.joineryColor(wall)));
                innerPanel(k_shopWindowSill, k_sillTop, innerInk);
                const FloatPoint top = onWall(k_jambWidth, transom);
                const FloatPoint bottom = onWall(k_jambWidth, k_sillTop);
                PixelPath glass;
                addQuad(glass, onWall(k_jambWidth, crown), onWall(1, crown), onWall(1, k_sillTop), bottom);
                frame.fillPath(glass, shopWindowGradient(top, bottom, shop, endPaint, haze));
                {
                    const ScopedCanvasClip glassClip{ frame.canvas, glass, &frame.toCanvas };
                    drawRoom(false, innerInk);
                }
                const auto sillTop = [&](const float inset, const Color color) {
                    const float depth = recessedDepth(farDepth, inset);
                    const float y = building.wallPoint(avenue, depth, ground - k_sillTop * story).y;
                    frame.fillRectangle(FloatRect::FromPoints(bottom, { nearJamb.x, y }), SolidColor{ color });
                };
                sillTop(k_innerEdge, Color::between(innerInk, displayLight, .40f));
                sillTop(k_glassInset, haze(shop.joineryColor(wall)));
                frame.drawPath(glass, { shopWindowGlow(displayLight, bottom.y - top.y) });
            }
            else if (!cornerDisplay)
            {
                addArchedWindow(openings, atHeight, k_shopDoorStart, k_shopDoorEnd, 0, transomTop, crown);
                addArchedWindow(windows, pane, k_shopDoorStart, k_shopDoorEnd, 0, transomTop, crown);
                addArchedWindow(interior, back, k_shopDoorStart, k_shopDoorEnd, 0, transomTop, crown);
            }

            const FloatPoint top = atHeight(.5f, crown);
            const FloatPoint normal = FloatPoint{ -across.y, across.x } * (1 / across.length());
            const FloatPoint bottom = top + normal * ((atHeight(.5f, k_sillTop).y - top.y) * normal.y);
            frame.drawPath(openings, { shopWindowGlow(displayLight, .82f * std::abs(top.y - bottom.y)) });
            frame.fillPath(openings, SolidColor{ reveal });
            const ScopedCanvasClip outerClip{ frame.canvas, openings, &frame.toCanvas };
            // The wall, glass and inside edge are three projections of the same arch.
            const LinearGradient light = shopWindowGradient(top, bottom, shop, paint, haze);
            frame.fillPath(windows, light);
            frame.fillPath(windows, SolidColor{ ink.withOpacity(.36f) });
            frame.fillPath(interior, light);
            const bool vacant = !isAvenueFace && building.isLastInRow();
            if (vacant)
            {
                frame.fillPath(windows, SolidColor{ ink.withOpacity(.52f) });
                const float doorX = atHeight(k_shopDoorCenter, 0).x;
                forEachDisplayBay([&](const float start, const float end) {
                    const FloatRect glass = FloatRect::FromPoints(pane(start, transom), pane(end, k_sillTop));
                    drawRentalNotice(frame, glass, glass.center().x < doorX, display);
                });
            }
            else
            {
                const ScopedCanvasClip clipScope{ frame.canvas, interior, &frame.toCanvas };
                if (isAvenueFace)
                {
                    PixelPath farWindow;
                    addArchedWindow(farWindow, back, k_counterBay.start, k_counterBay.end, k_sillTop, transomTop, crown);
                    const ScopedCanvasClip farClip{ frame.canvas, farWindow, &frame.toCanvas };
                    drawRoom(false, ink);
                }
                drawRoom(true, ink);
            }
            frame.fillPath(ledges, SolidColor{ Color::between(ink, displayLight, .40f) });
            frame.fillPath(lips, SolidColor{ haze(shop.joineryColor(paint)) });
            frame.drawPath(interior, SolidColor{ haze.glowing(display.ivory).withOpacity(.28f) }, .009f * story * building.front);
            frame.fillPath(transoms, SolidColor{ ink });
            forEachWindow(cornerDisplay, [&](const float start, const float end) {
                windows.moveTo(pane(start, transomCenter));
                windows.lineTo(pane(end, transomCenter));
            });
            frame.drawPath(windows, { shopWindowGlow(displayLight, std::abs(top.y - bottom.y), .19f) });
        };
        if (building.facesSideStreet())
        {
            forEachWindow(true, [&](const float start, const float end) {
                const float center = building.faceWidth * std::midpoint(start, end);
                const FloatPoint base = building.wallPoint(avenue, building.front, ground, center);
                const float spread = .77f * story;
                const float width = building.faceWidth * (end - start);
                frame.drawGlow(base, spread * building.front, displayLight.withOpacity(.46f), spread / width);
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
            }, displayPaint(shop, endPaint, haze));
        }
    }
}
