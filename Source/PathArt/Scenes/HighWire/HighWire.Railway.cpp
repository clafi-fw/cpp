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

    // How far a caster's height throws the shadow in the street camera, which keeps the coach
    // roof's shadow above the gantry there. Every camera keeps that share of its own band.
    constexpr float k_streetShadowReach{ .40f };
    constexpr float k_shadowDepthPerHeight = k_streetShadowReach / (k_streetGroundBand * k_roadHalfWidth);
    constexpr float k_bridgeGroundShade{ .55f };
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
        sideways{ shadowRay(avenue, 0, {}).sideways },
        // The shadow covers the same share of the ground band in every camera, so both views
        // darken the same buildings.
        reachPerHeight{ k_shadowDepthPerHeight * distanceToHorizon }
    {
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

    Color bridgeShade(const Avenue& avenue, const float depth, const float opacity)
    {
        // Black takes light away even on the darkest pavement. Haze softens the shadow with distance.
        return Color{ 0xFF000000 }.withOpacity(opacity * avenue.camera.hazeAt(depth).contrast);
    }

    void drawRoadShadow(const Avenue& avenue, const SceneFrame& bridge, const BridgeShadow& projection, const float trainX)
    {
        const float backScale = avenue.tunnelBackDepth() / k_tunnelDepth;
        const auto cast = [&](const float x, const float height) {
            const float reach = height * projection.reachPerHeight;
            return FloatPoint{ projection.castX(x, reach), reach };
        };
        PixelPath shadow;
        shadow.moveTo(-k_bridgeHalfSpan * backScale, k_tunnelDarkY);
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
        shadow.lineTo(k_bridgeHalfSpan * backScale, k_tunnelDarkY);
        shadow.close();
        const float nearDepth = avenue.camera.worldDepth(nearestBridgeShadowDepth());
        fillShape(bridge, shadow, LinearGradient::Simple({ 0, 0 }, { 0, k_trainHeight * projection.reachPerHeight },
            bridgeShade(avenue, k_tunnelDepth, k_bridgeGroundShade), bridgeShade(avenue, nearDepth, k_bridgeGroundShade)));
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
            return FloatPoint{ building.side * (building.curb + setback) * depth / projection.scale,
                (depth / k_tunnelDepth - 1) * projection.distanceToHorizon };
        };
        const float wallHeight = (avenue.height - avenue.horizon - building.roof) / projection.scale;
        const float backDepth = avenue.camera.projectDepth(building.back);
        const float frontDepth = avenue.camera.projectDepth(building.front);
        const FloatPoint back = foot(backDepth, 0);
        const FloatPoint corner = foot(frontDepth, 0);
        const FloatPoint end = foot(frontDepth, building.faceWidth);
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
        addFace(back, corner, wallHeight * backDepth, wallHeight * frontDepth);
        addFace(corner, end, wallHeight * frontDepth, wallHeight * frontDepth);
        fillShape(bridge, shadow, SolidColor{ bridgeShade(avenue, building.front, k_bridgeWallShade) });
    }

    void drawTunnelShade(const Avenue& avenue, const SceneFrame& bridge)
    {
        const float back = avenue.tunnelBackDepth();
        const Color shadow = ambientColor(avenue.theme, k_cityShadow);
        const auto shade = [&](const float position, const Color color) {
            AvenueHaze haze = avenue.streetHaze(std::lerp(back, k_tunnelDepth, position));
            // The deck shades the air inside the tunnel. Daylight reaches the mouth.
            haze.farColor = Color::between(haze.farColor, shadow, k_bridgeGroundShade * (1 - position));
            return GradientStop{ position, haze(ambientColor(avenue.theme, color)) };
        };
        fillBox(bridge, { -96, k_deckY, 96, 0 }, LinearGradient{ { 0, k_tunnelDarkY }, { 0, 0 }, {
            shade(0, 0xFF0E0E18), shade(k_tunnelShadeSolidShare, 0xF8292431),
            shade(.72f, 0xC3322930), shade(1, 0x00322930)
        } });
    }

    void drawRailwayBridge(const Avenue& avenue, const SceneFrame& bridge, const float trainX)
    {
        const AvenueHaze haze = avenue.streetHaze(k_tunnelDepth);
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
        fillShape(bridge, archFace(96, -50), material(0xFF514148));
        fillShape(bridge, archFace(101, -54), material(0xFF70564F));
        fillShape(bridge, archFace(107, -60), material(0xFF654D4B));
        PixelPath joints;
        for (int stone = 1; stone < 12; ++stone)
        {
            const float angle = k_2Pi * stone / 24;
            const float x = std::cos(angle);
            const float y = std::sin(angle);
            joints.moveTo(101 * x, -9 - 45 * y);
            joints.lineTo(107 * x, -9 - 51 * y);
        }
        strokeShape(bridge, joints, material(0xFF514043), 1.4f);
        PixelPath keystone;
        addQuad(keystone, { -5, -62 }, { 5, -62 }, { 3.5f, -53 }, { -3.5f, -53 });
        fillShape(bridge, keystone, material(0xFF785D55));

        const SceneFrame track = bridge.within(Matrix3x2::Translation(0, k_deckY));
        fillBox(track, { -k_bridgeHalfSpan, -5, k_bridgeHalfSpan, 0 }, material(0xFF654F4C));
        fillBox(track, { -k_bridgeHalfSpan, k_trackTopY, k_bridgeHalfSpan, -4.5f }, material(0xFF5C4A4B));
        struct CabinLight
        {
            Color ceiling;
            Color sill;
            Color glow;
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
                fillBox(track, { left + 3, -8, right + (coach + 1 < k_coachCount ? 3 : -3), -5 }, material(0xFF514044));
                for (const float wheel : { left + 11, left + 18, right - 18, right - 11 })
                {
                    fillDisc(track, { wheel, -5 }, 3.5f, material(0xFF433840));
                }
                fillRoundedBox(track, { left, -25, right, -6 }, 3, material(0xFF694441));
                fillRoundedBox(track, { left + 1, k_coachRoofY, right - 1, -22 }, 2, material(0xFF876557));
                const CabinLight& light = k_cabinLights[coach];
                const LinearGradient cabinLight = LinearGradient::Simple({ 0, -18 }, { 0, -10 },
                    haze.glowing(light.ceiling), haze.glowing(light.sill));
                const SolidColor glow{ haze.glowing(light.glow) };
                for (int window = 0; window < 7; ++window)
                {
                    const float pane = left + 4 + 9.5f * window;
                    fillBox(track, { pane - .75f, -18.75f, pane + 7.25f, -9.25f }, glow);
                    fillBox(track, { pane, -18, pane + 6.5f, -10 }, cabinLight);
                }
            }
        }
        fillBox(track, { -k_bridgeHalfSpan, -1.5f, k_bridgeHalfSpan, 1.5f }, material(0xFF4F3F45));
        fillBox(track, { -k_bridgeHalfSpan, 1.5f, k_bridgeHalfSpan, 4.5f }, material(0xFF70564F));
    }
}
