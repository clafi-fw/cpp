module ClaFi.PathArt.HighWire.Railway;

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

    constexpr float k_shadowDepthPerHeight = (8.0f / 17.0f) / k_roadHalfWidth;
    constexpr float k_bridgeGroundShade{ .46f };
    constexpr float k_bridgeWallShade{ .32f };
    constexpr float k_deckY{ -69 };
    constexpr float k_wallTopY = k_deckY - 1.5f;
    constexpr float k_tunnelHalfWidth{ 96 };
    constexpr float k_tunnelCrownY{ -50 };
    constexpr float k_trackTopY{ -6 };
    constexpr float k_railHeight{ -k_deckY - k_trackTopY };
    constexpr float k_coachRoofY{ -26 };
    constexpr float k_coachWidth{ 73 };
    constexpr float k_trainHeight{ -k_deckY - k_coachRoofY };

    float nearestBridgeShadowDepth()
    {
        return k_tunnelDepth * (1 + k_trainHeight * k_shadowDepthPerHeight);
    }

    float bridgeScale(const Avenue& avenue)
    {
        return k_tunnelDepth * avenue.roadHalfWidth / k_roadHalfWidth;
    }

    BridgeShadow::BridgeShadow(const Avenue& avenue)
        :
        scale{ bridgeScale(avenue) },
        distanceToHorizon{ (avenue.height - avenue.horizon) * k_tunnelDepth / scale },
        reachPerHeight{ k_shadowDepthPerHeight * distanceToHorizon }
    {
        const FloatPoint sun = sunPosition(avenue);
        sideways = (sun.x - avenue.roadCenterX(k_tunnelDepth)) / (avenue.horizon - sun.y);
    }

    bool BridgeShadow::reachesBuilding(const float backDepth) const
    {
        const float nearDepth = k_tunnelDepth * (1 + k_railHeight * reachPerHeight / distanceToHorizon);
        return backDepth >= k_tunnelDepth && backDepth < nearDepth;
    }

    float BridgeShadow::castX(const float x, const float reach) const
    {
        return x * (1 + reach / distanceToHorizon) - reach * sideways;
    }

    void forEachCoachOnBridge(const float trainX, const auto& visit)
    {
        for (int coach = 0; coach < k_coachCount; ++coach)
        {
            const float coachX = trainX + k_coachSpacing * coach;
            const float left = std::max(-k_bridgeHalfSpan, coachX);
            const float right = std::min(k_bridgeHalfSpan, coachX + k_coachWidth);
            if (left < right)
            {
                visit(left, right);
            }
        }
    }

    void drawRoadShadow(const Avenue& avenue, const SceneFrame& bridge, const BridgeShadow& projection, const float trainX)
    {
        const float back = avenue.tunnelBackDepth();
        const float backScale = back / k_tunnelDepth;
        const float backX = (avenue.roadCenterX(back) - avenue.roadCenterX(k_tunnelDepth)) / projection.scale;
        const auto cast = [&](const float x, const float height) {
            const float reach = height * projection.reachPerHeight;
            return FloatPoint{ projection.castX(x, reach), reach };
        };
        PixelPath shadow;
        shadow.moveTo(backX - k_bridgeHalfSpan * backScale, k_tunnelDarkY);
        shadow.lineTo(-k_bridgeHalfSpan, 0);
        shadow.lineTo(cast(-k_bridgeHalfSpan, k_railHeight));
        forEachCoachOnBridge(trainX, [&](const float left, const float right) {
            shadow.lineTo(cast(left, k_railHeight));
            shadow.lineTo(cast(left, k_trainHeight));
            shadow.lineTo(cast(right, k_trainHeight));
            shadow.lineTo(cast(right, k_railHeight));
        });
        shadow.lineTo(cast(k_bridgeHalfSpan, k_railHeight));
        shadow.lineTo(k_bridgeHalfSpan, 0);
        shadow.lineTo(backX + k_bridgeHalfSpan * backScale, k_tunnelDarkY);
        shadow.close();
        // The moving shadow falls on cached pavement. With identical haze at every stop,
        // blending the two layers gives the same color as shading the pavement in clear air.
        const Color ink = Color{ 0xFF000000 }.withOpacity(k_bridgeGroundShade);
        LinearGradient shade = avenue.pavementGradient(ink, ink);
        shade.endPoint.y = k_tunnelDarkY + (shade.endPoint.y - shade.startPoint.y) / projection.scale;
        shade.startPoint.y = k_tunnelDarkY;
        bridge.fillPath(shadow, shade);
    }

    void clipWallShadow(std::vector<FloatPoint>& polygon, std::vector<FloatPoint>& clipped, const auto& distance)
    {
        if (polygon.empty())
        {
            return;
        }
        clipped.clear();
        FloatPoint previous = polygon.back();
        float previousDistance = distance(previous);
        for (const FloatPoint point : polygon)
        {
            const float currentDistance = distance(point);
            if ((currentDistance >= 0) != (previousDistance >= 0))
            {
                const float fraction = previousDistance / (previousDistance - currentDistance);
                clipped.push_back(previous + (point - previous) * fraction);
            }
            if (currentDistance >= 0)
            {
                clipped.push_back(point);
            }
            previous = point;
            previousDistance = currentDistance;
        }
        polygon.swap(clipped);
    }

    void drawBuildingShadow(const Avenue& avenue, const SceneFrame& bridge, const BridgeShadow& projection,
        const Building& building)
    {
        const auto foot = [&](const float depth, const float setback) {
            return FloatPoint{
                (building.wallPoint(avenue, depth, 0, setback).x - avenue.roadCenterX(k_tunnelDepth)) / projection.scale,
                (depth / k_tunnelDepth - 1) * projection.distanceToHorizon
            };
        };
        const float wallHeight = (avenue.height - avenue.horizon - building.roof) / projection.scale;
        const FloatPoint back = foot(building.back, 0);
        const FloatPoint corner = foot(building.front, 0);
        const FloatPoint end = foot(building.front, building.faceWidth);
        std::vector<FloatPoint> polygon;
        std::vector<FloatPoint> clipped;
        polygon.reserve(8);
        clipped.reserve(8);
        PixelPath shadow;
        const auto addFace = [&](const FloatPoint a, const FloatPoint b, const float heightA, const float heightB) {
            const auto reachAt = [&](const FloatPoint point) {
                return std::lerp(a.y, b.y, (point.x - a.x) / (b.x - a.x));
            };
            polygon = { a, b, { b.x, b.y - heightB }, { a.x, a.y - heightA } };
            clipWallShadow(polygon, clipped, [&](const FloatPoint p) {
                return p.x - projection.castX(-k_bridgeHalfSpan, reachAt(p));
            });
            clipWallShadow(polygon, clipped, [&](const FloatPoint p) {
                return projection.castX(k_bridgeHalfSpan, reachAt(p)) - p.x;
            });
            clipWallShadow(polygon, clipped, [&](const FloatPoint p) {
                const float reach = reachAt(p);
                const float elevation = reach - p.y;
                return (k_railHeight - elevation) * projection.reachPerHeight - reach;
            });
            if (polygon.size() >= 3)
            {
                shadow.moveTo(polygon.front());
                for (std::size_t i = 1; i < polygon.size(); ++i)
                {
                    shadow.lineTo(polygon[i]);
                }
                shadow.close();
            }
        };
        addFace(back, corner, wallHeight * building.back, wallHeight * building.front);
        addFace(corner, end, wallHeight * building.front, wallHeight * building.front);
        const Color ink = avenue.streetHaze(building.front)(0xFF000000);
        bridge.fillPath(shadow, SolidColor{ ink.withOpacity(k_bridgeWallShade) });
    }

    float bridgeLightExposure(const HighWireTheme theme)
    {
        return std::lerp(.5f, 1.0f, lampExposure(theme)) * cityLighting(theme).artificialLightScale;
    }

    void drawTunnelLights(const Avenue& avenue, const SceneFrame& bridge, const float back)
    {
        const FloatPoint base = avenue.roadPoint(k_tunnelDepth, 0);
        const float scale = bridgeScale(avenue);
        const AtmosphericHaze haze = avenue.streetHaze(k_tunnelDepth);
        const Color amber = haze.colors(0xFFFF8E30);
        const Color lens = haze.glowing(haze.colors(0xFFFFE6AC));
        const float exposure = bridgeLightExposure(avenue.theme);
        bridge.drawGlow({ 0, k_tunnelCrownY }, 18, amber.withOpacity(.28f * exposure), .20f, BlendMode::Additive);
        for (const int side : { -1, 1 })
        {
            const FloatPoint wallFront = {
                side * k_tunnelHalfWidth,
                0
            };
            const FloatPoint wallBack = (avenue.lanePoint(back, side * avenue.roadHalfWidth) - base) / scale;
            PixelPath wall;
            addQuad(wall, wallFront, wallBack, wallBack - FloatPoint{ 0, 10 }, wallFront - FloatPoint{ 0, 28 });
            bridge.fillPath(wall, LinearGradient::Simple(wallFront, wallBack,
                amber.withOpacity(.26f * exposure), amber.withAlpha(0)));
            bridge.drawLine(wallFront, wallBack, LinearGradient::Simple(wallFront, wallBack,
                amber.withOpacity(.54f * exposure), amber.withAlpha(0)), 1.4f);

            const FloatPoint nearLamp = side < 0 ? FloatPoint{ -79, -23 } : FloatPoint{ 72, -31 };
            const float glowReach = side < 0 ? 12.5f : 19.0f;
            FloatPoint farLamp{};
            if (side < 0)
            {
                const FloatPoint roadBack = (avenue.roadPoint(back, 0) - base) / scale;
                const float widthRatio = (wallBack.x - roadBack.x) / wallFront.x;
                const FloatPoint vanishingPoint = roadBack / (1 - widthRatio);
                constexpr float k_rowEndY = k_tunnelCrownY + 11.5f;
                const float reach = (k_rowEndY - nearLamp.y) / (vanishingPoint.y - nearLamp.y);
                farLamp = FloatPoint::between(nearLamp, vanishingPoint, reach);
            }
            else
            {
                farLamp = {
                    .5f * wallBack.x,
                    k_tunnelCrownY + 4
                };
            }
            for (const float depthShare : { .12f, .46f, .71f, .90f })
            {
                const FloatPoint lamp = FloatPoint::between(nearLamp, farLamp, depthShare);
                const FloatPoint pool = {
                    .65f * lamp.x,
                    k_tunnelDarkY * depthShare
                };
                const float size = 1 - .6f * depthShare;
                const float strength = exposure * size;
                bridge.drawGlow(pool, 16 * size, amber.withOpacity(.30f * strength), .26f, BlendMode::Additive);
                bridge.drawGlow(lamp, glowReach * size, amber.withOpacity(.55f * strength), .64f, BlendMode::Additive);
                const FloatPoint halfLength = {
                    4.5f * size,
                    0
                };
                bridge.drawLine(lamp - halfLength, lamp + halfLength,
                    SolidColor{ lens.withOpacity(size) }, 2.6f * size);
            }
        }
    }

    void drawTunnelShade(const Avenue& avenue, const SceneFrame& bridge)
    {
        const FloatRect interior = { -k_tunnelHalfWidth, k_deckY, k_tunnelHalfWidth, 0 };
        if (!isVisible(bridge, interior.inflated(12)))
        {
            return;
        }
        const CityColors colors = { avenue.theme };
        const float back = avenue.tunnelBackDepth();
        const auto shade = [&](const float position, const Color color) {
            const AtmosphericHaze haze = avenue.streetHaze(std::lerp(back, k_tunnelDepth, position));
            return GradientStop{ position, haze(ambientColor(avenue.theme, color)) };
        };
        bridge.fillRectangle(interior, LinearGradient{ { 0, k_tunnelDarkY }, { 0, 0 }, {
            shade(0, colors(0xFF06060D)), shade(k_tunnelShadeSolidShare, colors(0xF81A1724)),
            shade(.72f, colors(0xC3322930)), shade(1, colors(0x00322930))
        } });
        drawTunnelLights(avenue, bridge, back);
    }

    float trackBaseY(const float distanceToHorizon)
    {
        return std::lerp(-distanceToHorizon, k_deckY, .43f);
    }

    void drawCrossStreet(const Avenue& avenue, const SceneFrame& bridge, const float distanceToHorizon,
        const float cycleTime)
    {
        const FloatRect span{ -k_bridgeHalfSpan, trackBaseY(distanceToHorizon), k_bridgeHalfSpan, k_wallTopY };
        if (!isVisible(bridge, span))
        {
            return;
        }
        const ScopedCanvasClip clip{ bridge.canvas, bridge.toCanvas.mapRect(span) };
        const AtmosphericHaze haze = avenue.streetHaze(k_tunnelDepth);
        const auto surface = [&](const Color color) {
            return haze(ambientColor(avenue.theme, color));
        };
        const float top = span.top + 1.5f;
        const float bottom = span.bottom - 1.5f;
        const float middle = std::midpoint(top, bottom);
        const float laneWidth = .70f * (bottom - top) / 4;
        const CityColors colors = { avenue.theme };
        bridge.fillRectangle(span, SolidColor{ surface(colors(0xFFD8AE91)) });
        bridge.fillRectangle({ span.left, top, span.right, bottom }, LinearGradient::Simple(
            { 0, top }, { 0, bottom }, surface(colors(0xFF796066)), surface(colors(0xFF3B3442))));
        bridge.fillRectangle({ span.left, middle - .5f, span.right, middle + .5f }, SolidColor{ surface(colors(0xFFD4A36B)) });
        const SolidColor paint{ surface(colors(0xFFCCAFA1)) };
        for (const float y : { middle - laneWidth, middle + laneWidth })
        {
            for (float x = -150; x < span.right; x += 24)
            {
                bridge.fillRectangle({ x, y - .42f, x + 12, y + .42f }, paint);
            }
        }

        const Color front = haze.glowing(colors(0xFFFFF1CF));
        const Color rear = haze.glowing(colors.materials().trainTailLight);
        // Whole circuits keep the lights moving smoothly across the end of the scene cycle.
        constexpr float k_circuits{ 3 };
        constexpr float k_exposureSeconds{ .095f };
        const float travel = fractionalPart(k_circuits * cycleTime);
        const auto drawLane = [&](const int row, const int count, const float spacing) {
            const float direction = row < 2 ? -1.0f : 1.0f;
            const float y = middle + (row - 1.5f) * laneWidth;
            const float size = .82f + .06f * row;
            const float circuit = direction * count * spacing;
            const float trail = circuit * k_circuits * k_exposureSeconds / k_sceneSeconds;
            const float spread = 3.8f * size;
            const float glowRatio = spread / (spread + .45f * std::abs(trail));
            const auto lamp = [&](const float x, const Color color) {
                const FloatPoint tip{ x, y };
                const FloatPoint tail{ x - trail, y };
                bridge.drawGlow({ x - .35f * trail, y }, spread, color.withOpacity(.44f),
                    glowRatio, BlendMode::Additive);
                bridge.drawLine(tail, tip, LinearGradient::Simple(tail, tip, color.withAlpha(0), color), 1.65f * size);
                bridge.drawGlow(tip, 2.5f * size, color, .36f, BlendMode::Additive);
            };
            for (int i = 0; i < count; ++i)
            {
                const float offset = .58f * pseudoRandom(i, row + 4.5f);
                const float phase = fractionalPart(travel + (i + offset) / count);
                const float x = (phase - .5f) * circuit;
                if (std::abs(x) > k_bridgeHalfSpan + 18 + std::abs(trail))
                {
                    continue;
                }
                const float half = direction * size * (8 + 3 * pseudoRandom(i, row + 11.0f));
                lamp(x + half, front);
                lamp(x - half, rear);
            }
        };
        drawLane(0, 19, 93);
        drawLane(1, 27, 82);
        drawLane(2, 30, 86);
        drawLane(3, 23, 91);
    }

    void drawBridgeSigns(const SceneFrame& bridge, const AtmosphericHaze& haze)
    {
        constexpr float k_signY{ -49 };
        constexpr float k_signSpacing{ 97 };
        constexpr float k_signHalfHeight{ 10 };
        const CityColors colors = haze.colors;
        const SolidColor ink{ haze(colors.sign(0xFF171827)) };
        const SolidColor white{ haze.glowing(colors.sign(0xFFF4EBD5)) };
        const SolidColor shadow{ haze(colors.materials().cityShadow).withOpacity(.65f) };
        const SceneFrame warning = bridge.within(Matrix3x2::Translation(0, k_signY));
        const SceneFrame diamond = warning.within(Matrix3x2::Rotation(k_2Pi / 8));
        diamond.fillRoundedRectangle({ -8, -8, 10, 10 }, 1.4f, shadow);
        diamond.fillRoundedRectangle({ -9, -9, 9, 9 }, 1.4f, ink);
        diamond.fillRoundedRectangle({ -8, -8, 8, 8 }, 1, SolidColor{ haze.glowing(colors.sign(0xFFF3BD53)) });
        PixelPath narrowing;
        for (const int side : { -1, 1 })
        {
            narrowing.moveTo(side * 3.8f, 4.6f);
            narrowing.lineTo(side * 3.8f, 1);
            narrowing.lineTo(side * 1.9f, -2);
            narrowing.lineTo(side * 1.9f, -5.2f);
        }
        warning.drawPath(narrowing, ink, 1.8f);

        const SceneFrame speedLimit = bridge.within(Matrix3x2::Translation(-k_signSpacing, k_signY));
        speedLimit.fillCircle({ 0, 1.5f }, k_signHalfHeight, shadow);
        speedLimit.fillCircle({}, k_signHalfHeight, SolidColor{ haze.glowing(colors.sign(0xFFE34638)) });
        speedLimit.fillCircle({}, 7.5f, white);
        PixelPath forty;
        forty.drawRoundedRect({ 1, -3.4f, 5.1f, 3.4f }, 2, 2);
        forty.moveTo(-2, 3.4f);
        forty.lineTo(-2, -3.4f);
        forty.lineTo(-5.3f, 1.2f);
        forty.lineTo(-.65f, 1.2f);
        speedLimit.drawPath(forty, ink, 1.4f);

        const SceneFrame tunnel = bridge.within(Matrix3x2::Translation(k_signSpacing, k_signY));
        const FloatPoint extent = { k_signHalfHeight, k_signHalfHeight };
        tunnel.fillRoundedRectangle(FloatRect::FromCenter({ 0, 1.5f }, extent), 1.7f, shadow);
        tunnel.fillRoundedRectangle(FloatRect::FromCenter({}, extent), 1.7f, white);
        tunnel.fillRoundedRectangle({ -9, -9, 9, 9 }, 1.2f, SolidColor{ haze.glowing(colors.sign(0xFF32658B)) });
        PixelPath portal;
        portal.moveTo(-7, 6);
        portal.lineTo(-7, 0);
        portal.cubicTo({ -7, -9 }, { 7, -9 }, { 7, 0 });
        portal.lineTo(7, 6);
        portal.close();
        tunnel.fillPath(portal, white);
        tunnel.fillCircle({}, 4.6f, ink);
        tunnel.fillRectangle({ -4.6f, 0, 4.6f, 6 }, ink);
        for (const int side : { -1, 1 })
        {
            tunnel.drawLine({ side * 1.1f, 1 }, { side * 3.5f, 6 }, white, 1.05f);
        }
    }

    void drawRailwayBridge(const Avenue& avenue, const SceneFrame& bridge, const float distanceToHorizon,
        const float trainX)
    {
        constexpr float k_archGlowReach{ 6 };
        const float trackY = trackBaseY(distanceToHorizon);
        if (!isVisible(bridge, { -k_bridgeHalfSpan, trackY - 27, k_bridgeHalfSpan, k_archGlowReach }))
        {
            return;
        }
        const AtmosphericHaze haze = avenue.streetHaze(k_tunnelDepth);
        const auto material = [&](const Color color) {
            return SolidColor{ haze(ambientColor(avenue.theme, color)) };
        };
        const auto addArch = [](PixelPath& path, const float halfOpening, const float crownY) {
            path.lineTo(halfOpening, -9);
            path.cubicTo({ halfOpening, -32 }, { halfOpening * .56f, crownY }, { 0, crownY });
            path.cubicTo({ -halfOpening * .56f, crownY }, { -halfOpening, -32 }, { -halfOpening, -9 });
            path.lineTo(-halfOpening, 0);
        };
        const auto archFace = [&](const float halfOpening, const float crownY) {
            PixelPath face;
            face.moveTo(-k_bridgeHalfSpan, k_deckY);
            face.lineTo(k_bridgeHalfSpan, k_deckY);
            face.lineTo(k_bridgeHalfSpan, 0);
            face.lineTo(halfOpening, 0);
            addArch(face, halfOpening, crownY);
            face.lineTo(-k_bridgeHalfSpan, 0);
            face.close();
            return face;
        };
        const CityColors colors = { avenue.theme };
        bridge.fillPath(archFace(k_tunnelHalfWidth, k_tunnelCrownY), material(colors(0xFF514148)));
        bridge.fillPath(archFace(101, -54), material(colors(0xFF70564F)));
        bridge.fillPath(archFace(107, -60), material(colors(0xFF654D4B)));
        const SolidColor mortar = material(colors(0xFF514043));
        for (int stone = 1; stone < 12; ++stone)
        {
            const float angle = k_2Pi * stone / 24;
            const float x = std::cos(angle);
            const float y = std::sin(angle);
            bridge.drawLine({ 101 * x, -9 - 45 * y }, { 107 * x, -9 - 51 * y }, mortar, 1.4f);
        }
        PixelPath keystone;
        addQuad(keystone, { -5, -62 }, { 5, -62 }, { 3.5f, -53 }, { -3.5f, -53 });
        bridge.fillPath(keystone, material(colors(0xFF785D55)));

        const Color edge = colors(0xFFFFB45C);
        const float exposure = bridgeLightExposure(avenue.theme);
        PixelPath rim;
        rim.moveTo(k_tunnelHalfWidth, 0);
        addArch(rim, k_tunnelHalfWidth, k_tunnelCrownY);
        bridge.drawPath(rim, {
            PathDrawLayer::OuterGlow(edge.withOpacity(.195f * exposure), k_archGlowReach,
                StrokeCap::Round, GlowFalloff::Smooth, BlendMode::Additive),
            PathDrawLayer::Stroke(edge.withOpacity(.375f * exposure), 1.6f, BlendMode::Additive)
        });

        const SceneFrame track = bridge.within(Matrix3x2::Translation(0, trackY));
        const float paintShare = vehiclePaintShare(avenue.theme);
        const SolidColor body = material(Color::between(colors.materials().cityShadow, colors(0xFF694441), paintShare));
        const SolidColor roof = material(Color::between(colors.materials().cityShadow, colors(0xFF876557), paintShare));
        struct CabinLight
        {
            CitySwatch ceiling;
            CitySwatch sill;
            CitySwatch glow;
        };
        static constexpr std::array<CabinLight, k_coachCount> k_cabinLights{ {
            { 0xFFF3C987, 0xFFD5925B, 0x40F3AF67 },
            { 0xFFF9EAC4, 0xFFD9B88F, 0x4EEFCC9C },
            { 0xFFFFE2A2, 0xFFE9A467, 0x49FBBE73 }
        } };
        {
            const ScopedCanvasClip clipScope{ track.canvas,
                track.toCanvas.mapRect({ -k_bridgeHalfSpan, -27, k_bridgeHalfSpan, 0 }) };
            for (int coach = 0; coach < k_coachCount; ++coach)
            {
                const float left = trainX + k_coachSpacing * coach;
                const float right = left + k_coachWidth;
                if (!isVisible(track, { left, k_coachRoofY, right + 3, 0 }))
                {
                    continue;
                }
                track.fillRectangle({ left + 3, -8, right + (coach + 1 < k_coachCount ? 3 : -3), -5 }, material(colors(0xFF514044)));
                for (const float wheel : { left + 11, left + 18, right - 18, right - 11 })
                {
                    track.fillCircle({ wheel, -5 }, 3.5f, material(colors(0xFF433840)));
                }
                track.fillRoundedRectangle({ left, -25, right, -6 }, 3, body);
                track.fillRoundedRectangle({ left + 1, k_coachRoofY, right - 1, -22 }, 2, roof);
                const CabinLight& light = k_cabinLights[coach];
                const LinearGradient cabinLight = LinearGradient::Simple({ 0, -18 }, { 0, -10 },
                    haze.glowing(colors(light.ceiling)), haze.glowing(colors(light.sill)));
                const SolidColor glow{ haze.glowing(colors(light.glow)) };
                for (int window = 0; window < 7; ++window)
                {
                    const float pane = left + 4 + 9.5f * window;
                    track.fillRectangle({ pane - .75f, -18.75f, pane + 7.25f, -9.25f }, glow,
                        BlendMode::Additive);
                    track.fillRectangle({ pane, -18, pane + 6.5f, -10 }, cabinLight);
                }
            }
        }
        bridge.fillRectangle({ -k_bridgeHalfSpan, k_wallTopY, k_bridgeHalfSpan, k_deckY + 1.5f }, material(colors(0xFF4F3F45)));
        bridge.fillRectangle({ -k_bridgeHalfSpan, k_deckY + 1.5f, k_bridgeHalfSpan, k_deckY + 4.5f }, material(colors(0xFF70564F)));
        constexpr float k_fadeY = k_wallTopY + 8;
        bridge.fillRectangle({ -k_bridgeHalfSpan, k_wallTopY, k_bridgeHalfSpan, k_fadeY },
            LinearGradient{ { 0, k_wallTopY }, { 0, k_fadeY }, {
                { 0, edge.withOpacity(.78f * exposure) },
                { .16f, edge.withOpacity(.62f * exposure) },
                { .32f, edge.withOpacity(.18f * exposure) },
                { 1, edge.withAlpha(0) }
            } }, BlendMode::Additive);
        drawBridgeSigns(bridge, haze);
    }
}
