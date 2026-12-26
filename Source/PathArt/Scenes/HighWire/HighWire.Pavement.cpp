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
            const FloatPoint rim = { side * road, curbHeight };
            const FloatPoint walk = { side * sidewalkBack, curbHeight };
            PixelPath sidewalk;
            PixelPath face;
            PixelPath cap;
            PixelPath joints;
            avenue.addRoadStrip(sidewalk, k_tunnelDepth, 1 / nearDistance, rim, walk);
            avenue.addRoadStrip(face, k_tunnelDepth, 1 / nearDistance, { side * road, 0 }, rim);
            avenue.addRoadStrip(cap, k_tunnelDepth, 1 / nearDistance, rim, { side * curbBack, curbHeight });
            for (float distance = nearDistance; distance < 1 / k_tunnelDepth; distance += k_jointSpacing)
            {
                const float depth = 1 / distance;
                const float farEdge = 1 / (distance + .008f);
                avenue.addRoadStrip(joints, farEdge, depth, rim, walk);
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
        constexpr float k_lampBeyondCrosswalk = k_streetLampDepths[k_streetLampDepths.size() - 2];
        forEachBuilding(avenue, k_lampBeyondCrosswalk, std::numeric_limits<float>::infinity(), [&](const Building& building) {
            const bool isBeyondCrosswalk = std::midpoint(building.back, building.front) < k_crosswalkMiddle;
            if (!isBeyondCrosswalk && building.side < 0 && !building.facesSideStreet())
            {
                return;
            }
            const Shop shop = shopAt(avenue.theme, building.index);
            const auto base = [&](const float position) {
                return building.wallPoint(avenue, std::lerp(building.back, building.front, position), elevation);
            };
            if (building.side < 0 && shop.kind == ShopKind::IceCream)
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

    constexpr LampPool k_streetPool{ .725f, .42f, .075f, k_streetLampLight.withOpacity(.29f) };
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
            return overlaps(depth, k_streetPool);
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
            illuminate(lamp, k_streetPool);
        }
        illuminate(k_crosswalkMiddle, k_crosswalkPool);
        return paint;
    }

    void drawStreetLampPools(const Avenue& avenue, const SceneFrame& ground)
    {
        for (const float depth : k_streetLampDepths)
        {
            lightPavement(avenue, ground, depth, k_streetPool);
        }
    }

    void drawPaintLighting(const Avenue& avenue, const SceneFrame& ground)
    {
        drawStreetLampPools(avenue, ground);
        lightPavement(avenue, ground, k_crosswalkMiddle, k_crosswalkPool);
    }

    void drawPavementLights(const Avenue& avenue, const SceneFrame& ground, const PixelPath& stripes)
    {
        drawStreetLampPools(avenue, ground);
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
        drawPavementLights(avenue, ground, stripes);
    }

    void drawStreetDetails(const Avenue& avenue, const SceneFrame& ground)
    {
        drawVinylReflection(avenue, ground);
        const PixelPath stripes = drawRoadMarks(avenue, ground);
        drawCurbs(avenue, ground);
        drawShopLights(avenue, ground);
        drawPavementLights(avenue, ground, stripes);
    }
}
