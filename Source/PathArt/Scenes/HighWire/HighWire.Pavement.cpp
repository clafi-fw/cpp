module ClaFi.PathArt.HighWire.Pavement;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.HighWire.Storefronts;
import ClaFi.PathArt.HighWire.StreetLayout;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt::HighWire
{
    using namespace ::ClaFi::Graphics;

    SceneFrame roadFrame(const Avenue& avenue, const FloatPoint sway)
    {
        const FloatPoint shift = sway * (1 / avenue.scale);
        const float length = avenue.height - avenue.horizon;
        const Matrix3x2 perspective{ .c = shift.x / length, .d = 1 + shift.y / length };
        return avenue.frame.within(Matrix3x2::Translation(shift * k_horizonParallax)
            * Matrix3x2::Translation(0, avenue.horizon) * perspective
            * Matrix3x2::Translation(0, -avenue.horizon));
    }

    SceneFrame streetLayerFrame(const SceneFrame& ground, const HighWireTheme theme,
        const float horizontalCoverage, const float sideMargin)
    {
        // The cached street already includes the avenue's neutral scale and origin.
        SceneFrame local = ground;
        local.toCanvas = Matrix3x2::Identity();
        const Matrix3x2 avenueToLayer = avenueIn(local, theme, horizontalCoverage, sideMargin).frame.toCanvas;
        return ground.within(Matrix3x2::Scale(1 / avenueToLayer.a)
            * Matrix3x2::Translation(-avenueToLayer.e, -avenueToLayer.f));
    }

    void drawVinylReflection(const Avenue& avenue, const SceneFrame& ground)
    {
        constexpr float k_depth = 1.25f * k_crosswalkMiddle;
        const FloatPoint center = avenue.roadPoint(k_depth, -.89f * avenue.roadHalfWidth);
        const float scale = k_depth * avenue.roadHalfWidth / k_roadHalfWidth;
        const AvenueHaze haze = avenue.streetHaze(k_depth);
        const Color rim = haze.glowing(k_vinylNeon);
        ground.drawGlow(center, 16 * scale, rim.withOpacity(.11f), 1.9f);
        for (const int side : { -1, 1 })
        {
            const FloatPoint edge{ center.x + side * 2.2f * scale, center.y };
            ground.drawGlow(edge, 12 * scale, rim.withOpacity(.07f), 3.3f);
        }
        ground.drawGlow(center, 6 * scale, haze.glowing(k_shopNeonAccent).withOpacity(.10f), 2.4f);
    }

    [[nodiscard]] PixelPath drawRoadMarks(const Avenue& avenue, const SceneFrame& ground)
    {
        const float road = avenue.roadHalfWidth;
        const float backDepth = avenue.tunnelBackDepth();
        const bool isNight = avenue.theme == HighWireTheme::Night;
        const Color white = isMoonlit(avenue.theme) ? Color{ 0xFF8493A8 } : k_crosswalkPaint;
        const Color farPaint = Color::between(ambientColor(avenue.theme, 0xFFF9D7B5), white, .50f);
        const Color nearPaint = Color::between(ambientColor(avenue.theme, 0xFF786E74), white, .65f);
        const Color moonlitYellow = isNight ? Color{ 0xFFB8A052 } : Color{ 0xFFB09B58 };
        const Color daylightYellow = avenue.theme == HighWireTheme::Sunset || avenue.theme == HighWireTheme::Snowfall
            ? Color{ 0xFFC5AE62 } : Color{ 0xFFD7BD6A };
        const Color yellow = isMoonlit(avenue.theme) ? moonlitYellow : daylightYellow;
        const auto linePaint = [&](const Color farColor, const Color nearColor) {
            return avenue.pavementGradient([&](const float depth, const float position) {
                return avenue.streetHaze(depth).reflective(Color::between(farColor, nearColor, position));
            });
        };
        const float lightShare = isNight ? .34f : 0.0f;
        const Brush whitePaint = linePaint(Color::between(farPaint, k_crosswalkLight, lightShare),
            Color::between(nearPaint, k_crosswalkLight, lightShare));
        const Brush centerPaint = linePaint(Color::between(farPaint, yellow, .65f), yellow);
        const float lineWidth = road * .009f;
        const float centerStripeWidth = .85f * lineWidth;
        const float centerStripeGap = .2506913f * lineWidth;
        const float centerStripeOffset = .5f * (centerStripeWidth + centerStripeGap);
        PixelPath line;
        const auto drawLine = [&](const float x, const float start, const float end, const Brush& paint, const float width) {
            line.clear();
            avenue.addLaneMark(line, start, end, x, width);
            ground.fillPath(line, paint);
        };

        constexpr float k_farEdge = k_signalCrossingDepth;
        constexpr float k_nearEdge = k_signalCrossingDepth * (1 + k_crosswalkDepthSpan);
        constexpr float k_stopLineWidth = 1.5f;
        constexpr float k_dashSpacing = .030f;
        constexpr float k_dashLength = .015f;
        constexpr int k_solidLengthInDashes = 2;
        const float depthScale = avenue.depthFractionPerRoadUnit();
        for (const int side : { -1, 1 })
        {
            // The left lanes approach from the tunnel. The right lanes approach from the foreground.
            const float edge = side < 0 ? k_farEdge : k_nearEdge;
            const auto depthFromCrosswalk = [&](const float offset) {
                return edge / (1 - side * offset * depthScale);
            };
            const float stop = depthFromCrosswalk(k_stopLineOffset);
            const float innerEdge = depthFromCrosswalk(k_stopLineOffset - .5f * k_stopLineWidth);
            const float outerEdge = depthFromCrosswalk(k_stopLineOffset + .5f * k_stopLineWidth);
            const float roadEnd = side < 0 ? backDepth : roadDepthAtDistance(0);
            drawLine(-centerStripeOffset, innerEdge, roadEnd, centerPaint, centerStripeWidth);
            drawLine(centerStripeOffset, innerEdge, roadEnd, centerPaint, centerStripeWidth);

            for (int dash = 1; ; ++dash)
            {
                const float distance = k_signalCrossingDistance - side * (dash * k_dashSpacing - .5f * k_dashLength);
                const float start = roadDepthAtDistance(std::max(0.0f, distance));
                if (distance <= 0 || start <= backDepth)
                {
                    break;
                }
                const float endDistance = std::max(0.0f, distance - side * k_dashLength);
                const float end = std::max(backDepth, roadDepthAtDistance(endDistance));
                for (int lane = 1; lane < 3; ++lane)
                {
                    const float x = side * road * lane / 3;
                    drawLine(-x, start, end, whitePaint, lineWidth);
                    if (dash >= k_solidLengthInDashes)
                    {
                        drawLine(x, dash == k_solidLengthInDashes ? stop : start, end, whitePaint, lineWidth);
                    }
                }
            }
            line.clear();
            avenue.addRoadStrip(line, innerEdge, outerEdge,
                { side * 2.5f * lineWidth, 0 }, { side * (road - lineWidth), 0 });
            ground.fillPath(line, whitePaint);
        }

        PixelPath stripes;
        constexpr float k_stripeExtension = 1.8419741f * (k_nearEdge - k_farEdge);
        const float stripeWidth = 1.3225f * road / 17;
        for (int stripe = -8; stripe < 8; ++stripe)
        {
            const float center = road * (stripe + .5f) / 8;
            avenue.addRoadStrip(stripes, k_farEdge - k_stripeExtension, k_nearEdge + k_stripeExtension,
                { center - .5f * stripeWidth, 0 }, { center + .5f * stripeWidth, 0 });
        }
        ground.fillPath(stripes, whitePaint);
        return stripes;
    }

    struct SideStreet
    {
        float farCurb;
        float nearCurb;
    };

    struct CurbPaths
    {
        PixelPath sidewalk;
        PixelPath face;
        PixelPath cap;
        PixelPath joints;
    };

    struct CurbEdge
    {
        FloatPoint avenue;
        FloatPoint control;
        FloatPoint sideStreet;
        FloatPoint end;
    };

    constexpr float k_curbWidthFraction{ .025f };
    constexpr float k_sidewalkBack{ 1.45f };
    constexpr float k_sideStreetEnd{ 2.2f }; // behind the nearest block
    constexpr float k_jointSpacing{ .24f };
    constexpr float k_jointWidth{ .008f };

    [[nodiscard]] float addCurbCorner(const Avenue& avenue, CurbPaths& paths, const float depth, const int direction)
    {
        const float road = avenue.roadHalfWidth;
        const float height = k_curbHeightFraction * road;
        const float radius = .10f * road;
        const float depthPerUnit = direction * depth / (avenue.height - avenue.horizon);
        const float tangent = depth - depthPerUnit * radius;
        const auto edge = [&](const float inset, const float elevation) {
            const float turn = depth - depthPerUnit * inset;
            return CurbEdge{
                avenue.roadPoint(tangent, -road - inset, elevation),
                avenue.roadPoint(turn, -road - inset, elevation),
                avenue.roadPoint(turn, -road - radius, elevation),
                avenue.roadPoint(turn, -k_sideStreetEnd * road, elevation)
            };
        };
        const CurbEdge rim = edge(0, height);
        const auto traceRim = [&](PixelPath& path) {
            path.moveTo(rim.avenue);
            path.quadTo(rim.control, rim.sideStreet);
            path.lineTo(rim.end);
        };
        const auto addBand = [&](PixelPath& path, const CurbEdge& other) {
            traceRim(path);
            path.lineTo(other.end);
            path.lineTo(other.sideStreet);
            path.quadTo(other.control, other.avenue);
            path.close();
        };
        addBand(paths.face, edge(0, 0));
        addBand(paths.cap, edge(k_curbWidthFraction * road, height));

        const float back = depth * (1 - direction * .14f);
        traceRim(paths.sidewalk);
        paths.sidewalk.lineTo(avenue.roadPoint(back, -k_sideStreetEnd * road, height));
        paths.sidewalk.lineTo(avenue.roadPoint(back, -k_sidewalkBack * road, height));
        paths.sidewalk.lineTo(avenue.roadPoint(tangent, -k_sidewalkBack * road, height));
        paths.sidewalk.close();
        for (float offset = 1 + k_jointSpacing; offset < k_sideStreetEnd; offset += k_jointSpacing)
        {
            avenue.addRoadStrip(paths.joints, back, depth,
                { -offset * road, height }, { -(offset + k_jointWidth) * road, height });
        }
        return tangent;
    }

    void drawCurbs(const Avenue& avenue, const SceneFrame& ground, const SideStreet street)
    {
        const float road = avenue.roadHalfWidth;
        const float curbHeight = k_curbHeightFraction * road;
        const float curbBack = (1 + k_curbWidthFraction) * road;
        const float sidewalkBack = k_sidewalkBack * road;
        constexpr float k_nearestJointDistance = 1 - 2 * k_jointSpacing;
        const Brush sidewalkPaint = avenue.pavementGradient(0xFFBE9B84, 0xFF211F2C);
        const Brush facePaint = avenue.pavementGradient(0xFF9B7867, 0xFF12111E);
        const Brush capPaint = avenue.pavementGradient(0xFFCEAB91, 0xFF383138);
        const Brush jointPaint = avenue.pavementGradient(0x50201C26, 0x50201C26);
        // Each curb has its own paths so their raster bounds stop at that side of the road.
        for (const int side : { -1, 1 })
        {
            const FloatPoint rim = { side * road, curbHeight };
            const FloatPoint walk = { side * sidewalkBack, curbHeight };
            CurbPaths paths;
            const auto addStraight = [&](const float start, const float end) {
                avenue.addRoadStrip(paths.sidewalk, start, end, rim, walk);
                avenue.addRoadStrip(paths.face, start, end, { side * road, 0 }, rim);
                avenue.addRoadStrip(paths.cap, start, end, rim, { side * curbBack, curbHeight });
                for (float distance = k_nearestJointDistance; distance < 1 / start; distance += k_jointSpacing)
                {
                    if (distance >= 1 / end)
                    {
                        avenue.addRoadStrip(paths.joints, 1 / (distance + k_jointWidth), 1 / distance, rim, walk);
                    }
                }
            };
            if (side < 0)
            {
                const float farTurn = addCurbCorner(avenue, paths, street.farCurb, 1);
                const float nearTurn = addCurbCorner(avenue, paths, street.nearCurb, -1);
                PixelPath asphalt;
                avenue.addRoadStrip(asphalt, farTurn, nearTurn, { -road, 0 }, { -k_sideStreetEnd * road, 0 });
                ground.fillPath(asphalt, avenue.asphaltGradient());
                const float bottom = (avenue.sceneryBounds.bottom - avenue.horizon)
                    / (avenue.height - avenue.horizon - curbHeight);
                addStraight(k_tunnelDepth, farTurn);
                addStraight(nearTurn, bottom);
                // The near sidewalk hides the curb face where it turns away from the viewer.
                ground.fillPath(paths.face, facePaint);
                ground.fillPath(paths.sidewalk, sidewalkPaint);
            }
            else
            {
                addStraight(k_tunnelDepth, 1 / k_nearestJointDistance);
                ground.fillPath(paths.sidewalk, sidewalkPaint);
                ground.fillPath(paths.face, facePaint);
            }
            ground.fillPath(paths.cap, capPaint);
            ground.fillPath(paths.joints, jointPaint);
        }
    }

    void drawTrafficCone(const SceneFrame& cone, const auto& paint)
    {
        cone.fillEllipse({ -.6f, .2f }, 3.1f, 1.05f, SolidColor{ 0x60080714 });
        cone.fillRoundedRectangle({ -2.35f, -.9f, 2.35f, .55f }, .32f, SolidColor{ paint(0xFF151622) });
        cone.fillRoundedRectangle({ -2.35f, -1.2f, 2.35f, .16f }, .32f, SolidColor{ paint(0xFF45414A) });
        const auto band = [](PixelPath& path, const float bottom, const float top) {
            const float wide = 1.8f - .23f * bottom;
            const float narrow = 1.8f - .23f * top;
            path.moveTo(-wide, -bottom);
            path.quadTo({ 0, -bottom + .42f * wide }, { wide, -bottom });
            path.lineTo(narrow, -top);
            path.quadTo({ 0, -top + .42f * narrow }, { -narrow, -top });
            path.close();
        };
        PixelPath body;
        band(body, .6f, 6.5f);
        cone.fillPath(body, LinearGradient{ { -1.5f, -1 }, { 1.5f, -1 }, {
            { 0, paint(0xFF9D372C) }, { .65f, paint(0xFFFF642B) }, { 1, paint(0xFFFF9952) }
        } });
        cone.fillEllipse({ 0, -6.5f }, .31f, .09f, SolidColor{ paint(0xFFFFAB69) });
        PixelPath stripes;
        band(stripes, 2, 3.05f);
        band(stripes, 3.95f, 4.9f);
        cone.fillPath(stripes, LinearGradient{ { -1.4f, -1 }, { .8f, -1 }, {
            { 0, paint(0xFF918693) }, { 1, paint(0xFFFFF3D9) }
        } });
    }

    void drawRoadworkSign(const SceneFrame& base, const FloatPoint along, const auto& paint)
    {
        const SolidColor ink{ paint(0xFF191925) };
        const SolidColor steel{ paint(0xFFA19794) };
        const SceneFrame stand = base.within({ .a = along.x, .b = along.y, .d = 1 });
        base.fillEllipse({ -.6f, .2f }, 4.9f, 1.3f, SolidColor{ 0x60080714 }, std::atan2(along.y, along.x));
        for (const int side : { -1, 1 })
        {
            const FloatPoint foot = along * (side * 3.6f);
            base.drawLine({ 0, -8 }, foot, steel, .75f);
            base.fillRoundedRectangle(FloatRect::FromCenter(foot, { 1.5f, .5f }), .3f, ink);
        }
        const SceneFrame sign = stand.within(Matrix3x2::Translation(0, -10.5f));
        const SceneFrame diamond = sign.within(Matrix3x2::Rotation(std::numbers::pi_v<float> / 4));
        const Brush orange = LinearGradient{ { -5, -5 }, { 5, 5 }, {
            { 0, paint(0xFFFFAC48) }, { 1, paint(0xFFF47624) }
        } };
        const SceneFrame back = diamond.within(Matrix3x2::Translation(-.48f, .13f));
        back.fillRoundedRectangle({ -4.95f, -4.95f, 4.95f, 4.95f }, .6f, SolidColor{ paint(0xFF63463C) });
        diamond.fillRoundedRectangle({ -4.95f, -4.95f, 4.95f, 4.95f }, .6f, orange);
        diamond.fillRoundedRectangle({ -4.65f, -4.65f, 4.65f, 4.65f }, .45f, ink);
        diamond.fillRoundedRectangle({ -4.28f, -4.28f, 4.28f, 4.28f }, .3f, orange);
        sign.fillCircle({ .05f, -3.1f }, .77f, ink);
        sign.drawLine({ -.65f, -1.95f }, { -1.85f, -.1f }, ink, 1.36f);
        PixelPath figure;
        figure.moveTo(-2.95f, 2.25f);
        figure.lineTo(-1.85f, -.1f);
        figure.lineTo(-.5f, .65f);
        figure.lineTo(-.25f, 2.25f);
        figure.moveTo(-2.75f, -.65f);
        figure.lineTo(-2.5f, -1.85f);
        figure.lineTo(-.65f, -1.95f);
        figure.lineTo(.65f, -.9f);
        figure.lineTo(1.05f, .65f);
        sign.drawPath(figure, ink, .73f);
        sign.drawLine({ -3.3f, -.85f }, { 2.7f, 1.45f }, ink, .35f);
        PixelPath earth;
        earth.moveTo(.45f, 2.5f);
        earth.lineTo(1.95f, 1.05f);
        earth.lineTo(2.6f, 1.45f);
        earth.lineTo(2.95f, 2.5f);
        earth.close();
        sign.fillPath(earth, ink);
    }

    void drawRoadworks(const Avenue& avenue, const SceneFrame& ground, const SideStreet street)
    {
        const float road = avenue.roadHalfWidth;
        const float middle = std::midpoint(street.farCurb, street.nearCurb);
        const AvenueHaze haze = avenue.streetHaze(middle);
        const auto paint = [&](const Color color) {
            const Color shaded = Color::between(color, k_cityShadow, .5f * avenueShadeAtDepth(middle));
            return haze(Color::between(shaded, ambientColor(avenue.theme, shaded), .35f));
        };
        const auto place = [&](const float across, const float setback, const float size) {
            const float depth = std::lerp(street.farCurb, street.nearCurb, across);
            const FloatPoint base = avenue.roadPoint(depth, -setback * road);
            const float scale = size * depth * road / k_roadHalfWidth;
            return avenue.uprightAt(ground, base, scale);
        };
        constexpr float k_signSetback{ 1.235f };
        const FloatPoint along = avenue.roadPoint(street.farCurb, -k_signSetback * road)
            - avenue.roadPoint(street.nearCurb, -k_signSetback * road);
        constexpr float k_turnTowardViewer{ .48f };
        const FloatPoint signAxis = FloatPoint::between(along * (1 / along.length()), { 1, 0 }, k_turnTowardViewer);
        drawRoadworkSign(place(.5f, k_signSetback, .90f), signAxis, paint);
        constexpr int k_coneCount{ 5 };
        for (int index = 0; index < k_coneCount; ++index)
        {
            const float across = std::lerp(.13f, .90f, static_cast<float>(index) / (k_coneCount - 1));
            drawTrafficCone(place(across, 1.10f, .81f), paint);
        }
    }

    void drawSideStreetSpill(const Avenue& avenue, const SceneFrame& ground, const float farWall, const float nearWall)
    {
        // The hidden cafe lights the near sidewalk and the road up to the opposite curb.
        const float road = avenue.roadHalfWidth;
        const float curb = k_curbHeightFraction * road;
        const float offset = -(k_buildingOffset + .12f) * road;
        const FloatPoint base = avenue.roadPoint(nearWall, offset, curb);
        const FloatPoint across = avenue.roadPoint(farWall, offset, curb) - base;
        const FloatPoint center = base + across * .37f;
        const FloatPoint reach = across * .51f;
        const SceneFrame spill = ground.within({
            .a = .44f * road * nearWall,
            .c = reach.x,
            .d = reach.y,
            .e = center.x,
            .f = center.y
        });
        const Color light = shopWindowLight(avenue.theme, k_sideStreetCafeWindowLight);
        spill.fillRectangle({ -1, -1, 1, 1 }, RadialGradient{
            .offset = { 0, -.49f },
            .radiusX = 1,
            .radiusY = 1,
            .stops = {
                { 0, light.withOpacity(.40f) },
                { .55f, light.withOpacity(.18f) },
                { 1, light.withOpacity(0) }
            }
        });
    }

    void drawShopLights(const Avenue& avenue, const SceneFrame& ground)
    {
        const float elevation = avenue.height - avenue.horizon - k_curbHeightFraction * avenue.roadHalfWidth;
        forEachBuilding(avenue, k_tunnelDepth, std::numeric_limits<float>::infinity(), [&](const Building& building) {
            const Shop shop = shopAt(avenue.theme, building.index);
            const auto base = [&](const float position) {
                return building.wallPoint(avenue, std::lerp(building.back, building.front, position), elevation);
            };
            if (building.facesSideStreet() && shop.kind == ShopKind::IceCream)
            {
                const FloatPoint center = base(.36f);
                const FloatPoint along = (base(1) - base(0)) * .60f;
                const float reach = .76f * building.curb * std::lerp(building.back, building.front, .36f);
                const SceneFrame spill = ground.within({ .a = reach, .c = along.x, .d = along.y,
                    .e = center.x, .f = center.y });
                spill.fillRectangle({ -1, -1, 1, 1 }, RadialGradient{
                    .radiusX = 1, .radiusY = 1,
                    .stops = { { 0, shop.neon.withOpacity(.23f) }, { .55f, shop.neon.withOpacity(.10f) },
                        { 1, shop.neon.withOpacity(0) } }
                });
            }
            const bool isBeyondCrosswalk = std::midpoint(building.back, building.front) < k_crosswalkMiddle;
            const float reach = isBeyondCrosswalk ? .90f * (building.curb - avenue.roadHalfWidth) : .25f * building.curb;
            const Color light = isBeyondCrosswalk
                ? avenue.streetHaze(building.front).glowing(shop.windowLight).withOpacity(.44f)
                : shop.windowLight.withOpacity(.28f);
            // Each pool of light follows the pavement along the display glass.
            forEachDisplayBay([&](const float start, const float end) {
                const FloatPoint back = base(start);
                const FloatPoint along = base(end) - back;
                if (along.y <= 0)
                {
                    return;
                }
                const FloatPoint center = back + along * .5f;
                const float depth = std::lerp(building.back, building.front, std::midpoint(start, end));
                const float width = reach * building.side * depth;
                const SceneFrame pool = ground.within({ .a = width, .c = along.x, .d = along.y,
                    .e = center.x, .f = center.y });
                pool.fillRectangle({ -1, -1, 1, 1 }, RadialGradient{
                    .radiusX = 1, .radiusY = 1,
                    .stops = { { 0, light }, { 1, light.withOpacity(0) } }
                });
            });
        });
    }

    struct LampPool
    {
        float offset;
        float halfWidth;
        float halfDepth;
        Color light;
    };

    constexpr float k_streetPoolOffset{ .725f };
    constexpr LampPool k_groundPool{ k_streetPoolOffset, .48f, .09f, k_streetLampLight.withOpacity(.16f) };
    constexpr LampPool k_reflectedPool{ k_streetPoolOffset, .42f, .075f, k_streetLampLight.withOpacity(.29f) };
    constexpr LampPool k_crosswalkPool{
        k_crosswalkLampOffset, k_crosswalkLightHalfWidth, k_crosswalkLightHalfDepth, k_crosswalkLight.withOpacity(.25f)
    };

    void lightPavement(const Avenue& avenue, const SceneFrame& ground, const float depth, const LampPool& pool)
    {
        // Place the glow at road depth and measure its two radii in canvas coordinates.
        SceneFrame pixels = ground;
        pixels.toCanvas = Matrix3x2::Identity();
        const Color glow = avenue.streetHaze(depth).glowing(pool.light);
        const float radiusX = pool.halfWidth * avenue.roadHalfWidth * depth;
        const float radiusY = pool.halfDepth * (avenue.height - avenue.horizon) * depth;
        const FloatPoint extent = ground.toCanvas.transformExtent({ radiusX, radiusY });
        for (const int side : { -1, 1 })
        {
            const FloatPoint point = avenue.roadPoint(depth, side * pool.offset * avenue.roadHalfWidth);
            const FloatPoint center = ground.toCanvas.transform(point);
            pixels.drawGlow(center, extent.y, glow, extent.y / extent.x);
        }
    }

    bool overlapsLampPool(const float nearDepth, const float farDepth)
    {
        const auto overlaps = [&](const float depth, const LampPool& pool) {
            return nearDepth >= depth * (1 - pool.halfDepth) && farDepth <= depth * (1 + pool.halfDepth);
        };
        return overlaps(k_crosswalkMiddle, k_crosswalkPool) || std::ranges::any_of(k_streetLampDepths, [&](const float depth) {
            return overlaps(depth, k_reflectedPool);
        });
    }

    Color lampLitPaint(const Avenue& avenue, const float depth, const float lateral, Color paint)
    {
        // Sample both beams where the crosswalk lights overlap.
        const auto illuminate = [&](const float lamp, const LampPool& pool) {
            const float along = (depth - lamp) / (lamp * pool.halfDepth);
            if (std::abs(along) >= 1)
            {
                return;
            }
            const float x = avenue.lanePoint(depth, lateral).x - avenue.roadCenterX(lamp);
            const float offset = x / (lamp * avenue.roadHalfWidth);
            for (const int side : { -1, 1 })
            {
                const float across = (offset - side * pool.offset) / pool.halfWidth;
                const float falloff = std::max(0.0f, 1 - std::sqrt(across * across + along * along));
                paint.blend(pool.light.fullyOpaque(), pool.light.opacity() * falloff);
            }
        };
        for (const float lamp : k_streetLampDepths)
        {
            illuminate(lamp, k_reflectedPool);
        }
        illuminate(k_crosswalkMiddle, k_crosswalkPool);
        return paint;
    }

    void drawStreetLampPools(const Avenue& avenue, const SceneFrame& ground, const LampPool& pool)
    {
        for (const float depth : k_streetLampDepths)
        {
            lightPavement(avenue, ground, depth, pool);
        }
    }

    void drawPaintLighting(const Avenue& avenue, const SceneFrame& ground)
    {
        drawStreetLampPools(avenue, ground, k_reflectedPool);
        lightPavement(avenue, ground, k_crosswalkMiddle, k_crosswalkPool);
    }

    void drawCrosswalkLights(const Avenue& avenue, const SceneFrame& ground, const PixelPath& stripes)
    {
        const float base = avenue.horizon;
        const float height = avenue.height;
        const float road = avenue.roadHalfWidth;
        const FloatPoint crossing = avenue.roadPoint(k_crosswalkMiddle, 0);
        const float radiusY = k_crosswalkLightHalfDepth * (height - base) * k_crosswalkMiddle;
        const FloatRect litArea = FloatRect::FromCenter(crossing, { road, radiusY });
        if (!isVisible(ground, litArea))
        {
            return;
        }
        const auto lightCrosswalk = [&](const PixelPath& surface, const Color light) {
            const ScopedCanvasClip clip{ ground.canvas, surface, &ground.toCanvas };
            LampPool pool = k_crosswalkPool;
            pool.light = light;
            lightPavement(avenue, ground, k_crosswalkMiddle, pool);
        };
        PixelPath asphalt = stripes;
        asphalt.addRect(litArea);
        asphalt.setFillRule(FillRule::EvenOdd);
        lightCrosswalk(asphalt, k_crosswalkPool.light);
        lightCrosswalk(stripes, k_crosswalkLight.withOpacity(.50f));
    }

    void drawReflectedRoad(const Avenue& avenue, const SceneFrame& ground, const FloatRect& bounds)
    {
        ground.fillRectangle(bounds, avenue.asphaltGradient());
        drawVinylReflection(avenue, ground);
        const PixelPath stripes = drawRoadMarks(avenue, ground);
        drawStreetLampPools(avenue, ground, k_reflectedPool);
        drawCrosswalkLights(avenue, ground, stripes);
    }

    void drawStreetDetails(const Avenue& avenue, const SceneFrame& ground)
    {
        drawVinylReflection(avenue, ground);
        const PixelPath stripes = drawRoadMarks(avenue, ground);
        const auto [farWall, nearWall] = sideStreetWallDepths();
        const SideStreet street = {
            std::lerp(farWall, nearWall, .18f),
            std::lerp(farWall, nearWall, .77f)
        };
        drawCurbs(avenue, ground, street);
        drawShopLights(avenue, ground);
        drawSideStreetSpill(avenue, ground, farWall, nearWall);
        drawStreetLampPools(avenue, ground, k_groundPool);
        drawCrosswalkLights(avenue, ground, stripes);
        drawRoadworks(avenue, ground, street);
    }
}
