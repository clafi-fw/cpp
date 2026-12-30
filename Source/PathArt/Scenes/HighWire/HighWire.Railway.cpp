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
    constexpr float k_trackTopY{ -6 };
    constexpr float k_railHeight{ -k_deckY - k_trackTopY };
    constexpr float k_coachRoofY{ -26 };
    constexpr float k_coachWidth{ 73 };
    constexpr float k_trainHeight{ -k_deckY - k_coachRoofY };

    float nearestBridgeShadowDepth()
    {
        return k_tunnelDepth * (1 + k_trainHeight * k_shadowDepthPerHeight);
    }

    BridgeShadow::BridgeShadow(const Avenue& avenue)
        :
        scale{ k_tunnelDepth * avenue.roadHalfWidth / k_roadHalfWidth },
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

    void drawTunnelShade(const Avenue& avenue, const SceneFrame& bridge)
    {
        const CityColors colors = { avenue.theme };
        const float back = avenue.tunnelBackDepth();
        const auto shade = [&](const float position, const Color color) {
            const AtmosphericHaze haze = avenue.streetHaze(std::lerp(back, k_tunnelDepth, position));
            return GradientStop{ position, haze(ambientColor(avenue.theme, color)) };
        };
        bridge.fillRectangle({ -96, k_deckY, 96, 0 }, LinearGradient{ { 0, k_tunnelDarkY }, { 0, 0 }, {
            shade(0, colors(0xFF06060D)), shade(k_tunnelShadeSolidShare, colors(0xF81A1724)),
            shade(.72f, colors(0xC3322930)), shade(1, colors(0x00322930))
        } });
    }

    float trackBaseY(const float distanceToHorizon)
    {
        return std::lerp(-distanceToHorizon, k_deckY, .43f);
    }

    void drawCrossStreet(const Avenue& avenue, const SceneFrame& bridge, const float distanceToHorizon,
        const float cycleTime)
    {
        const FloatRect span{ -k_bridgeHalfSpan, trackBaseY(distanceToHorizon), k_bridgeHalfSpan, k_deckY - 1.5f };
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
        const Color rear = haze.glowing(colors({ 0xFFFF4631, 0xFFEE3033, 0xFF937E41 }));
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

    void drawRailwayBridge(const Avenue& avenue, const SceneFrame& bridge, const float distanceToHorizon,
        const float trainX)
    {
        const float trackY = trackBaseY(distanceToHorizon);
        if (!isVisible(bridge, { -k_bridgeHalfSpan, trackY - 27, k_bridgeHalfSpan, 0 }))
        {
            return;
        }
        const AtmosphericHaze haze = avenue.streetHaze(k_tunnelDepth);
        const auto material = [&](const Color color) {
            return SolidColor{ haze(ambientColor(avenue.theme, color)) };
        };
        const auto archFace = [&](const float halfOpening, const float crownY) {
            PixelPath face;
            face.moveTo(-k_bridgeHalfSpan, k_deckY);
            face.lineTo(k_bridgeHalfSpan, k_deckY);
            face.lineTo(k_bridgeHalfSpan, 0);
            face.lineTo(halfOpening, 0);
            face.lineTo(halfOpening, -9);
            face.cubicTo({ halfOpening, -32 }, { halfOpening * .56f, crownY }, { 0, crownY });
            face.cubicTo({ -halfOpening * .56f, crownY }, { -halfOpening, -32 }, { -halfOpening, -9 });
            face.lineTo(-halfOpening, 0);
            face.lineTo(-k_bridgeHalfSpan, 0);
            face.close();
            return face;
        };
        const CityColors colors = { avenue.theme };
        bridge.fillPath(archFace(96, -50), material(colors(0xFF514148)));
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

        const SceneFrame track = bridge.within(Matrix3x2::Translation(0, trackY));
        const float paintShare = vehiclePaintShare(avenue.theme);
        const SolidColor body = material(Color::between(colors(k_cityShadow), colors(0xFF694441), paintShare));
        const SolidColor roof = material(Color::between(colors(k_cityShadow), colors(0xFF876557), paintShare));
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
        bridge.fillRectangle({ -k_bridgeHalfSpan, k_deckY - 1.5f, k_bridgeHalfSpan, k_deckY + 1.5f }, material(colors(0xFF4F3F45)));
        bridge.fillRectangle({ -k_bridgeHalfSpan, k_deckY + 1.5f, k_bridgeHalfSpan, k_deckY + 4.5f }, material(colors(0xFF70564F)));
    }
}
