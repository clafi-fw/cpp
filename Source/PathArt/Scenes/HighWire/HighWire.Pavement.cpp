module ClaFi.PathArt.HighWire.Pavement;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.HighWire.Storefronts;
import ClaFi.PathArt.HighWire.StreetLayout;
import ClaFi.PathArt.SceneHelpers;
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

    void drawRoadMarks(const Avenue& avenue, const SceneFrame& ground)
    {
        const float base = avenue.horizon;
        const float height = avenue.height;
        const float road = avenue.roadHalfWidth;
        const float backDepth = avenue.tunnelBackDepth();
        const Color crossingPaint = avenue.theme == HighWireTheme::Night ? Color{ 0xFF8493A8 } : k_crosswalkPaint;
        const Color farPaint = Color::between(ambientColor(avenue.theme, 0xFFCEA88C), crossingPaint, .25f);
        const Color nearPaint = Color::between(ambientColor(avenue.theme, 0xFF786E74), crossingPaint, .25f);
        const Color yellow = avenue.theme == HighWireTheme::Night ? Color{ 0xFF7C7046 } : Color{ 0xFFB9A463 };
        const auto linePaint = [&](const Color farColor, const Color nearColor) {
            return avenue.pavementGradient([&](const float depth, const float position) {
                return avenue.streetHaze(depth).glowing(Color::between(farColor, nearColor, position));
            });
        };
        const Brush lanePaint = linePaint(farPaint, nearPaint);
        const Brush centerPaint = linePaint(Color::between(farPaint, yellow, .65f), yellow);
        const auto addMark = [&](PixelPath& path, const float left, const float right, const float start, const float end) {
            const float firstY = std::lerp(base, height, start);
            const float lastY = std::lerp(base, height, end);
            addQuad(path, { left * start, firstY }, { right * start, firstY },
                { right * end, lastY }, { left * end, lastY });
        };
        const float lineWidth = road * .009f;
        const float centerStripeWidth = .85f * lineWidth;
        const float centerStripeGap = .2506913f * lineWidth;
        const float centerStripeOffset = .5f * (centerStripeWidth + centerStripeGap);
        PixelPath line;
        const auto drawLine = [&](const float x, const float start, const float end, const Brush& paint, const float width) {
            line.clear();
            addMark(line, x - .5f * width, x + .5f * width, start, end);
            ground.fillPath(line, paint);
        };

        constexpr float k_farEdge = k_signalCrossingDepth;
        constexpr float k_nearEdge = k_signalCrossingDepth * (1 + k_crosswalkDepthSpan);
        constexpr float k_stopOffset = .75f * k_vehicleStopGap;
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
            const float stop = depthFromCrosswalk(k_stopOffset);
            const float innerEdge = depthFromCrosswalk(k_stopOffset - .5f * k_stopLineWidth);
            const float outerEdge = depthFromCrosswalk(k_stopOffset + .5f * k_stopLineWidth);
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
                    drawLine(-x, start, end, lanePaint, lineWidth);
                    if (dash >= k_solidLengthInDashes)
                    {
                        drawLine(x, dash == k_solidLengthInDashes ? stop : start, end, lanePaint, lineWidth);
                    }
                }
            }
            line.clear();
            addMark(line, side * 2.5f * lineWidth, side * (road - lineWidth), innerEdge, outerEdge);
            ground.fillPath(line, lanePaint);
        }

        PixelPath stripes;
        constexpr float k_stripeExtension = 1.8419741f * (k_nearEdge - k_farEdge);
        const float stripeWidth = 1.3225f * road / 17;
        for (int stripe = -8; stripe < 8; ++stripe)
        {
            const float center = road * (stripe + .5f) / 8;
            addMark(stripes, center - .5f * stripeWidth, center + .5f * stripeWidth,
                k_farEdge - k_stripeExtension, k_nearEdge + k_stripeExtension);
        }
        const AvenueHaze haze = avenue.streetHaze(k_crosswalkMiddle);
        ground.fillPath(stripes, SolidColor{ haze.glowing(crossingPaint) });
    }

    void drawCurbs(const Avenue& avenue, const SceneFrame& ground)
    {
        const float road = avenue.roadHalfWidth;
        const float curbHeight = k_curbHeightFraction * road;
        const float curbBack = 1.025f * road;
        const float sidewalkBack = 1.45f * road;
        const Brush sidewalkPaint = avenue.pavementGradient(0xFFBE9B84, 0xFF211F2C);
        const Brush facePaint = avenue.pavementGradient(0xFF9B7867, 0xFF12111E);
        const Brush capPaint = avenue.pavementGradient(0xFFCEAB91, 0xFF383138);
        const Brush jointPaint = avenue.pavementGradient(0x50201C26, 0x50201C26);
        // Each curb has its own paths so their raster bounds stop at that side of the road.
        for (const int side : { -1, 1 })
        {
            constexpr float k_jointSpacing{ .24f };
            const float nearDistance = side > 0 ? 1 - 2 * k_jointSpacing : 1;
            const auto point = [&](const float depth, const float offset, const float elevation) {
                return FloatPoint{ side * offset * depth,
                    avenue.horizon + (avenue.height - avenue.horizon - elevation) * depth };
            };
            const auto addStrip = [&](PixelPath& path, const float innerOffset, const float innerHeight,
                const float outerOffset, const float outerHeight) {
                addQuad(path, point(k_tunnelDepth, innerOffset, innerHeight), point(1 / nearDistance, innerOffset, innerHeight),
                    point(1 / nearDistance, outerOffset, outerHeight), point(k_tunnelDepth, outerOffset, outerHeight));
            };
            PixelPath sidewalk;
            PixelPath face;
            PixelPath cap;
            PixelPath joints;
            addStrip(sidewalk, road, curbHeight, sidewalkBack, curbHeight);
            addStrip(face, road, 0, road, curbHeight);
            addStrip(cap, road, curbHeight, curbBack, curbHeight);
            for (float distance = nearDistance; distance < 1 / k_tunnelDepth; distance += k_jointSpacing)
            {
                const float depth = 1 / distance;
                const float farEdge = 1 / (distance + .008f);
                addQuad(joints, point(farEdge, road, curbHeight), point(depth, road, curbHeight),
                    point(depth, sidewalkBack, curbHeight), point(farEdge, sidewalkBack, curbHeight));
            }
            ground.fillPath(sidewalk, sidewalkPaint);
            ground.fillPath(face, facePaint);
            ground.fillPath(cap, capPaint);
            ground.fillPath(joints, jointPaint);
        }
    }

    void drawShopLights(const Avenue& avenue, const SceneFrame& ground)
    {
        const float elevation = avenue.height - avenue.horizon - k_curbHeightFraction * avenue.roadHalfWidth;
        forEachBuilding(avenue, k_crosswalkMiddle, std::numeric_limits<float>::infinity(), [&](const Building& building) {
            if (building.side < 0 && !building.facesSideStreet())
            {
                return;
            }
            const Shop& shop = k_shops[building.index % k_shops.size()];
            const auto base = [&](const float position) {
                return building.wallPoint(avenue, std::lerp(building.back, building.front, position), elevation);
            };
            // Each pool of light follows the pavement along the display glass.
            forEachDisplayBay([&](const float start, const float end) {
                const FloatPoint back = base(start);
                const FloatPoint along = base(end) - back;
                if (along.y <= 0)
                {
                    return;
                }
                const FloatPoint center = back + along * .5f;
                const SceneFrame pool = ground.within({ .a = .25f * center.x, .c = along.x, .d = along.y,
                    .e = center.x, .f = center.y });
                pool.fillRectangle({ -1, -1, 1, 1 }, RadialGradient{
                    .radiusX = 1, .radiusY = 1,
                    .stops = { { 0, shop.windowLight.withOpacity(.28f) }, { 1, shop.windowLight.withOpacity(0) } }
                });
            });
        });
    }

    void drawPavementLights(const Avenue& avenue, const SceneFrame& ground)
    {
        // Place the glow at road depth and measure its two radii in canvas coordinates.
        SceneFrame pixels = ground;
        pixels.toCanvas = Matrix3x2::Identity();
        const float base = avenue.horizon;
        const float height = avenue.height;
        const float road = avenue.roadHalfWidth;
        const auto lightPavement = [&](const float depth, const float offset, const float width, const float length, const Color light) {
            const Color glow = avenue.streetHaze(depth).glowing(light);
            const float radiusX = width * road * depth;
            const float radiusY = length * (height - base) * depth;
            const FloatPoint extent = ground.toCanvas.transformExtent({ radiusX, radiusY });
            const float y = std::lerp(base, height, depth);
            for (const int side : { -1, 1 })
            {
                const FloatPoint center = ground.toCanvas.transform({ side * offset * road * depth, y });
                pixels.drawGlow(center, extent.y, glow, extent.y / extent.x);
            }
        };
        for (const float depth : k_streetLampDepths)
        {
            lightPavement(depth, .90f, .42f, .075f, k_streetLampLight.withOpacity(.29f));
        }
        lightPavement(k_crosswalkMiddle, k_crosswalkLampOffset, k_crosswalkLightHalfWidth, k_crosswalkLightHalfDepth,
            k_crosswalkLight.withOpacity(.36f));
    }

    void drawReflectedRoad(const Avenue& avenue, const SceneFrame& ground, const FloatRect& bounds)
    {
        ground.fillRectangle(bounds, avenue.asphaltGradient());
        drawRoadMarks(avenue, ground);
        drawPavementLights(avenue, ground);
    }

    void drawLampReflections(const Avenue& avenue, const SceneFrame& ground)
    {
        const float reflectance = avenue.theme == HighWireTheme::Night ? .09f : .065f;
        const auto reflectPair = [&](const float depth, const float x, const float height, const Color light) {
            const float scale = depth * avenue.roadHalfWidth / k_roadHalfWidth;
            const float y = std::lerp(avenue.horizon, avenue.height, depth);
            const SceneFrame road = avenue.uprightAt(ground, { 0, y }, scale);
            const AvenueHaze haze = avenue.streetHaze(depth);
            const Color tint = haze.glowing(light).withOpacity(reflectance * (1 - haze.amount));
            // Lamp heights are measured from the curb. The asphalt lies one curb height lower.
            const float drop = height + k_curbHeightFraction * k_roadHalfWidth;
            for (const int side : { -1, 1 })
            {
                road.drawGlow({ side * x, drop }, 1.5f * drop, tint, 6.5f);
            }
        };
        constexpr float k_lampX = k_streetPostOffset * k_roadHalfWidth - k_streetLampReach;
        for (const float depth : k_streetLampDepths)
        {
            reflectPair(depth, k_lampX, k_streetLampHeight, k_streetLampLight);
        }
        reflectPair(k_signalDepth, k_crosswalkLampOffset * k_roadHalfWidth, k_crosswalkLampHeight, k_crosswalkLight);
    }

    void drawStreetDetails(const Avenue& avenue, const SceneFrame& ground)
    {
        drawLampReflections(avenue, ground);
        drawRoadMarks(avenue, ground);
        drawCurbs(avenue, ground);
        drawShopLights(avenue, ground);
        drawPavementLights(avenue, ground);
    }
}
