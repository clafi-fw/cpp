module ClaFi.PathArt.HighWire.Pavement;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.HighWire.Skyline;
import ClaFi.PathArt.HighWire.Storefronts;
import ClaFi.PathArt.HighWire.StreetLayout;
import ClaFi.PathArt.Scene;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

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

    void drawPetShopReflection(const Avenue& avenue, const SceneFrame& ground)
    {
        constexpr float k_depth = 1.25f * k_crosswalkMiddle;
        const FloatPoint center = avenue.roadPoint(k_depth, -.89f * avenue.roadHalfWidth);
        const float scale = k_depth * avenue.roadHalfWidth / k_roadHalfWidth;
        const AtmosphericHaze haze = avenue.streetHaze(k_depth);
        const Color pad = haze.glowing(haze.colors.sign(k_petShopNeon));
        const Color toes = haze.glowing(haze.colors.sign(k_shopNeonAccent));
        ground.drawGlow(center, 16 * scale, pad.withOpacity(.11f), 1.9f, BlendMode::Additive);
        ground.drawGlow(center, 11 * scale, pad.withOpacity(.09f), 2.8f, BlendMode::Additive);
        for (const int side : { -1, 1 })
        {
            const FloatPoint edge{ center.x + side * 3.1f * scale, center.y + 3 * scale };
            ground.drawGlow(edge, 7 * scale, toes.withOpacity(.065f), 2.8f, BlendMode::Additive);
        }
    }

    struct RoadPaint
    {
        Brush white;
        Brush yellow;
    };

    RoadPaint roadPaint(const Avenue& avenue, const float opacity)
    {
        const CityColors colors = { avenue.theme };
        const StreetLighting& lighting = cityLighting(avenue.theme).street;
        const Color white = lighting.lanePaint;
        const auto lanePaint = [&](const Color base, const float share) {
            return lighting.roadTint.apply(Color::between(ambientColor(avenue.theme, base), white, share));
        };
        const Color farPaint = lanePaint(colors(0xFFF9D7B5), .50f);
        const Color nearPaint = lanePaint(colors(0xFF786E74), .65f);
        const Color yellow = lighting.roadTint.apply(lighting.centerPaint);
        const auto linePaint = [&](const Color farColor, const Color nearColor) {
            return avenue.pavementGradient([&](const float depth, const float position) {
                const Color paint = avenue.streetHaze(depth).reflective(Color::between(farColor, nearColor, position));
                return paint.withOpacity(opacity);
            });
        };
        const float lightShare = lighting.laneLightShare;
        return {
            linePaint(Color::between(farPaint, colors(k_crosswalkLight), lightShare),
                Color::between(nearPaint, colors(k_crosswalkLight), lightShare)),
            linePaint(Color::between(farPaint, yellow, .65f), yellow)
        };
    }

    enum class RoadMark
    {
        Lane,
        Center,
        Stop,
        Crosswalk
    };

    void forEachRoadMark(const Avenue& avenue, const auto& visit)
    {
        const float road = avenue.roadHalfWidth;
        const float backDepth = avenue.tunnelBackDepth();
        const float lineWidth = road * .009f;
        const float centerStripeWidth = .85f * lineWidth;
        const float centerStripeGap = .2506913f * lineWidth;
        const float centerStripeOffset = .5f * (centerStripeWidth + centerStripeGap);
        const auto line = [&](const RoadMark mark, const float x, const float start, const float end, const float width) {
            visit(mark, start, end, x - .5f * width, x + .5f * width);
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
            line(RoadMark::Center, -centerStripeOffset, innerEdge, roadEnd, centerStripeWidth);
            line(RoadMark::Center, centerStripeOffset, innerEdge, roadEnd, centerStripeWidth);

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
                    line(RoadMark::Lane, -x, start, end, lineWidth);
                    if (dash >= k_solidLengthInDashes)
                    {
                        line(RoadMark::Lane, x, dash == k_solidLengthInDashes ? stop : start, end, lineWidth);
                    }
                }
            }
            visit(RoadMark::Stop, innerEdge, outerEdge, side * 2.5f * lineWidth, side * (road - lineWidth));
        }

        constexpr float k_stripeExtension = 1.8419741f * (k_nearEdge - k_farEdge);
        const float stripeWidth = 1.3225f * road / 17;
        for (int stripe = -8; stripe < 8; ++stripe)
        {
            const float center = road * (stripe + .5f) / 8;
            line(RoadMark::Crosswalk, center, k_farEdge - k_stripeExtension, k_nearEdge + k_stripeExtension, stripeWidth);
        }
    }

    [[nodiscard]] PixelPath drawRoadMarks(const Avenue& avenue, const SceneFrame& ground)
    {
        const RoadPaint paint = roadPaint(avenue, 1);
        const LaneProjection lanes{ avenue };
        PixelPath line;
        PixelPath stripes;
        forEachRoadMark(avenue, [&](const RoadMark mark, const float start, const float end,
            const float inner, const float outer) {
            if (mark == RoadMark::Crosswalk)
            {
                avenue.addRoadStrip(stripes, start, end, { inner, 0 }, { outer, 0 });
                return;
            }
            line.clear();
            if (mark == RoadMark::Stop)
            {
                avenue.addRoadStrip(line, start, end, { inner, 0 }, { outer, 0 });
            }
            else
            {
                lanes.addStrip(line, start, end, inner, outer);
            }
            ground.fillPath(line, mark == RoadMark::Center ? paint.yellow : paint.white);
        });
        ground.fillPath(stripes, paint.white);
        return stripes;
    }

    struct SideStreet
    {
        float farCurb;
        float nearCurb;
    };

    struct SidewalkSlabs
    {
        PixelPath joints;
        PixelPath bevels;
        PixelPath faded;
        PixelPath stains;
        PixelPath flecks;
        PixelPath cracks;
    };

    struct CurbPaths
    {
        PixelPath sidewalk;
        PixelPath face;
        PixelPath cap;
        SidewalkSlabs slabs;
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
    constexpr float k_jointWidth{ .0065f };
    constexpr float k_sideStreetJointWidth{ .011f };
    constexpr float k_jointFadeDepth{ .16f };

    // A worn patch leaves a few loose specks of aggregate around its edge.
    void addPavementPatch(PixelPath& path, const int seed, const auto& mark)
    {
        path.moveTo(mark(.76f, 0));
        for (int j = 1; j < 11; ++j)
        {
            const float angle = j * (k_2Pi / 11);
            const float r = .32f + .68f * pseudoRandom(seed, 24.0f + j);
            path.lineTo(mark(r * std::cos(angle), r * std::sin(angle)));
        }
        path.close();
        for (int j = 0; j < 3; ++j)
        {
            const float u = 2.6f * pseudoRandom(seed, 35.0f + j) - 1.3f;
            const float v = 2.4f * pseudoRandom(seed, 38.0f + j) - 1.2f;
            const float size = .08f + .12f * pseudoRandom(seed, 41.0f + j);
            addQuad(path, mark(u - size, v), mark(u, v - size), mark(u + size, v), mark(u, v + size));
        }
    }

    void addAsphaltCrack(PixelPath& cracks, const int seed, const FloatPoint center, const auto& project)
    {
        const float angle = k_2Pi * pseudoRandom(seed, 3);
        const float length = .055f + .085f * pseudoRandom(seed, 4);
        const auto branch = [&](const float heading, const float reach, const float width, const int steps) {
            const FloatPoint along{ std::cos(heading), std::sin(heading) };
            const FloatPoint across{ -along.y, along.x };
            FloatPoint left = project(center - across * width);
            FloatPoint right = project(center + across * width);
            for (int step = 1; step <= steps; ++step)
            {
                const float t = static_cast<float>(step) / steps;
                const float offset = .14f * (pseudoRandom(seed, heading + step) - .5f);
                const FloatPoint p = center + (along * t + across * offset) * reach;
                const FloatPoint edge = across * (width * (1 - t));
                const FloatPoint nextLeft = project(p - edge);
                const FloatPoint nextRight = project(p + edge);
                addQuad(cracks, left, nextLeft, nextRight, right);
                left = nextLeft;
                right = nextRight;
            }
        };
        branch(angle, length, .0017f, 12);
        branch(angle + .47f * k_2Pi, .78f * length, .0017f, 9);
        if (pseudoRandom(seed, 5) < .57f)
        {
            branch(angle + .68f * k_2Pi, .44f * length, .0011f, 6);
        }
    }

    // The surface runs across the road in half-widths and along it in inverse depth.
    void drawAsphaltWear(const Avenue& avenue, const SceneFrame& ground, const FloatRect surface,
        const int firstSeed)
    {
        const auto project = [&](const FloatPoint p) {
            return avenue.roadPoint(1 / p.y, p.x * avenue.roadHalfWidth);
        };
        const auto location = [&](const int seed, const float margin) {
            return FloatPoint{
                std::lerp(surface.left + margin, surface.right - margin, pseudoRandom(seed, 1)),
                std::lerp(surface.top + margin, surface.bottom - margin, pseudoRandom(seed, 2))
            };
        };
        PixelPath stains;
        PixelPath flecks;
        PixelPath cracks;
        const float area = surface.width() * surface.height();
        const int patchCount = static_cast<int>(68 * area);
        for (int i = 0; i < patchCount; ++i)
        {
            const int seed = firstSeed + i;
            const FloatPoint center = location(seed, .04f);
            const float size = pseudoRandom(seed, 3);
            const float radius = .004f + .022f * size * size;
            const float stretch = .25f + .55f * pseudoRandom(seed, 4);
            PixelPath& patch = pseudoRandom(seed, 5) < .56f ? stains : flecks;
            addPavementPatch(patch, seed, [&](const float u, const float v) {
                return project({ center.x + u * radius, center.y + v * radius * stretch });
            });
        }
        const int crackCount = static_cast<int>(3 * area);
        for (int i = 0; i < crackCount; ++i)
        {
            const int seed = firstSeed + patchCount + i;
            addAsphaltCrack(cracks, seed, location(seed, .15f), project);
        }

        const CityColors colors{ avenue.theme };
        const Color shade = colors(0xFF010208);
        const StreetLighting& lighting = cityLighting(avenue.theme).street;
        const Color light = lighting.asphaltLight;
        const auto paint = [&](const Color color, const float opacity) {
            return avenue.pavementGradient([&](const float depth, float) {
                return color.withOpacity(opacity * smoothStep(.30f, .66f, depth));
            });
        };
        ground.fillPath(stains, paint(shade, lighting.stainOpacity));
        ground.fillPath(flecks, paint(light, lighting.fleckOpacity));
        ground.fillPath(cracks, paint(light, lighting.crackRimOpacity), Matrix3x2::Translation(0, .42f));
        ground.fillPath(cracks, paint(shade, lighting.crackOpacity));
    }

    void addSlabWear(SidewalkSlabs& slabs, const int seed, const auto& point)
    {
        if (pseudoRandom(seed, 5) < .50f)
        {
            addQuad(slabs.faded, point(.06f, 0), point(1, 0), point(1, 1), point(.06f, 1));
        }
        constexpr int k_patchCount{ 10 };
        for (int i = 0; i < k_patchCount; ++i)
        {
            const int patch = k_patchCount * seed + i;
            const float x = .15f + .66f * pseudoRandom(patch, 20);
            const float y = .14f + .74f * pseudoRandom(patch, 21);
            const float radius = .005f + .031f * pseudoRandom(patch, 22);
            const float stretch = .55f + .95f * pseudoRandom(patch, 23);
            const auto mark = [&](const float u, const float v) {
                return point(x + radius * u, y + radius * stretch * v);
            };
            PixelPath& path = pseudoRandom(patch, 24) < .57f ? slabs.stains : slabs.flecks;
            addPavementPatch(path, patch, mark);
        }

        if (pseudoRandom(seed, 46) < .27f)
        {
            const float start = .15f + .54f * pseudoRandom(seed, 10);
            const float run = start < .40f ? .22f : -.22f;
            const float length = .20f + .32f * pseudoRandom(seed, 11);
            FloatPoint left = point(start, 0);
            FloatPoint right = point(start + .006f, 0);
            for (int step = 1; step <= 8; ++step)
            {
                const float t = step / 8.0f;
                const float x = start + run * t + .074f * (pseudoRandom(seed, 11.0f + step) - .5f);
                const float y = length * t;
                const FloatPoint nextLeft = point(x, y);
                const FloatPoint nextRight = point(x + .006f * (1 - t), y);
                addQuad(slabs.cracks, left, nextLeft, nextRight, right);
                left = nextLeft;
                right = nextRight;
            }
        }
    }

    // The local coordinates run from the curb to the wall and from this joint to the next.
    void addSidewalkSlab(SidewalkSlabs& slabs, const int seed, const float depth, const float width, const auto& point)
    {
        const float recess = .64f * width;
        const float nick = .12f + .54f * pseudoRandom(seed, 1);
        const float span = .012f + .026f * pseudoRandom(seed, 2);
        const float chip = .017f * pseudoRandom(seed, 3);
        const std::array<FloatPoint, 5> chipEdge{
            FloatPoint{ nick - span, 0 }, { nick - .35f * span, chip * .38f }, { nick, chip },
            { nick + .41f * span, chip * .87f }, { nick + span, 0 }
        };
        slabs.joints.moveTo(point(0, 0));
        slabs.joints.lineTo(point(0, recess));
        slabs.bevels.moveTo(point(0, width));
        for (const FloatPoint p : chipEdge)
        {
            slabs.joints.lineTo(point(p.x, recess + p.y));
            slabs.bevels.lineTo(point(p.x, width + p.y));
        }
        slabs.joints.lineTo(point(1, recess));
        slabs.joints.lineTo(point(1, 0));
        slabs.joints.close();
        slabs.bevels.lineTo(point(1, width));
        slabs.bevels.lineTo(point(1, recess));
        for (const FloatPoint p : std::views::reverse(chipEdge))
        {
            slabs.bevels.lineTo(point(p.x, recess + p.y));
        }
        slabs.bevels.lineTo(point(0, recess));
        slabs.bevels.close();
        if (depth > .28f)
        {
            addSlabWear(slabs, seed, point);
        }
    }

    void drawSidewalkDetails(const Avenue& avenue, const SceneFrame& ground, const std::array<CurbPaths, 2>& curbs)
    {
        const CityColors colors{ avenue.theme };
        const Color shade = colors(0xFF040511);
        const Color light = cityLighting(avenue.theme).street.sidewalkLight;
        const auto paint = [&](const Color color, const float opacity) {
            return avenue.pavementGradient([&](const float depth, float) {
                return color.withOpacity(opacity * smoothStep(k_jointFadeDepth, .55f, depth));
            });
        };
        for (const CurbPaths& paths : curbs)
        {
            const SidewalkSlabs& slabs = paths.slabs;
            ground.fillPath(slabs.faded, paint(light, .038f));
            ground.fillPath(slabs.stains, paint(shade, .20f));
            ground.fillPath(slabs.flecks, paint(light, .065f));
            ground.fillPath(slabs.bevels, paint(light, .085f));
            ground.fillPath(slabs.joints, paint(shade, .26f));
            ground.fillPath(slabs.cracks, paint(shade, .48f));
        }
    }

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
        constexpr int k_sideStreetSeed{ 101 };
        // The first side street seam meets the corner of the shop.
        for (int i = 0; k_buildingOffset + i * k_jointSpacing < k_sideStreetEnd; ++i)
        {
            const float offset = k_buildingOffset + i * k_jointSpacing;
            const float length = std::min(k_jointSpacing, k_sideStreetEnd - offset);
            const float width = k_sideStreetJointWidth / k_jointSpacing;
            addSidewalkSlab(paths.slabs, direction * (k_sideStreetSeed + i), depth, width,
                [&](const float across, const float along) {
                    return avenue.roadPoint(std::lerp(depth, back, across), -(offset + along * length) * road, height);
                });
        }
        return tangent;
    }

    [[nodiscard]] std::array<CurbPaths, 2> drawCurbs(const Avenue& avenue, const SceneFrame& ground,
        const SideStreet street)
    {
        std::array<CurbPaths, 2> curbs;
        const float road = avenue.roadHalfWidth;
        const float curbHeight = k_curbHeightFraction * road;
        const float curbBack = (1 + k_curbWidthFraction) * road;
        const float sidewalkBack = k_sidewalkBack * road;
        constexpr float k_nearestJointDistance = 1 - 2 * k_jointSpacing;
        const CityColors colors = { avenue.theme };
        const Brush sidewalkPaint = avenue.pavementGradient(colors(0xFFBE9B84), colors(0xFF211F2C));
        const Brush facePaint = avenue.pavementGradient(colors(0xFF9B7867), colors(0xFF12111E));
        const Brush capPaint = avenue.pavementGradient(colors(0xFFCEAB91), colors(0xFF383138));
        // Each curb has its own paths so their raster bounds stop at that side of the road.
        for (const int side : { -1, 1 })
        {
            const FloatPoint rim = { side * road, curbHeight };
            const FloatPoint walk = { side * sidewalkBack, curbHeight };
            CurbPaths& paths = curbs[side < 0 ? 0 : 1];
            const auto addStraight = [&](const float start, const float end) {
                avenue.addRoadStrip(paths.sidewalk, start, end, rim, walk);
                avenue.addRoadStrip(paths.face, start, end, { side * road, 0 }, rim);
                avenue.addRoadStrip(paths.cap, start, end, rim, { side * curbBack, curbHeight });
                // Space the slabs in street distance so the same joint keeps its wear when the camera moves.
                const float farDistance = 1 / std::max(start, k_jointFadeDepth);
                for (int i = 0; k_nearestJointDistance + i * k_jointSpacing < farDistance; ++i)
                {
                    const float distance = k_nearestJointDistance + i * k_jointSpacing;
                    if (distance < 1 / end)
                    {
                        continue;
                    }
                    const float length = std::min(k_jointSpacing, farDistance - distance);
                    // Compensate for foreshortening until the joints start to fade.
                    const float width = k_jointWidth * std::min(distance, 2.0f) / k_jointSpacing;
                    addSidewalkSlab(paths.slabs, side * (i + 1), 1 / distance, width,
                        [&](const float across, const float along) {
                            return avenue.roadPoint(1 / (distance + along * length),
                                std::lerp(rim.x, walk.x, across), curbHeight);
                        });
                }
            };
            if (side < 0)
            {
                const float farTurn = addCurbCorner(avenue, paths, street.farCurb, 1);
                const float nearTurn = addCurbCorner(avenue, paths, street.nearCurb, -1);
                PixelPath asphalt;
                avenue.addRoadStrip(asphalt, farTurn, nearTurn, { -road, 0 }, { -k_sideStreetEnd * road, 0 });
                drawAsphalt(avenue, ground, asphalt, -k_sideStreetEnd, -1);
                const FloatRect surface{ -k_sideStreetEnd, 1 / street.nearCurb, -1, 1 / street.farCurb };
                drawAsphaltWear(avenue, ground, surface, 700);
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
        }
        return curbs;
    }

    Color roadworkLight(const CityColors colors)
    {
        const Color light = Color::between(colors.materials().sideStreetCafeWindowLight, colors(0xFF00A191), .5f);
        return colors.emission(cityLighting(colors.theme).storefrontTint.apply(light));
    }

    void drawTrafficCone(const CityColors colors, const SceneFrame& cone, const auto& paint)
    {
        const Color lightColor = roadworkLight(colors);
        cone.fillEllipse({ -.6f, .2f }, 3.1f, 1.05f, SolidColor{ colors(0x60080714) });
        // The left side faces the cafe and the right side faces the avenue.
        const auto base = [&](const Color rubber, const float light) {
            const Color back = Color::between(rubber, lightColor, light);
            return LinearGradient::Simple({ -2.35f, 0 }, { .65f, 0 }, paint(back), paint(rubber));
        };
        cone.fillRoundedRectangle({ -2.35f, -.9f, 2.35f, .55f }, .32f, base(colors(0xFF151622), .10f));
        cone.fillRoundedRectangle({ -2.35f, -1.2f, 2.35f, .16f }, .32f, base(colors(0xFF45414A), .28f));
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
            { 0, paint(Color::between(colors(0xFF9D372C), lightColor, .62f)) },
            { .65f, paint(colors(0xFFFF642B)) },
            { 1, paint(colors(0xFFFF9952)) }
        } });
        cone.fillEllipse({ 0, -6.5f }, .31f, .09f,
            LinearGradient::Simple({ -.31f, 0 }, { .31f, 0 }, paint(lightColor), paint(colors(0xFFFFAB69))));
        PixelPath stripes;
        band(stripes, 2, 3.05f);
        band(stripes, 3.95f, 4.9f);
        cone.fillPath(stripes, LinearGradient{ { -1.0f, -1 }, { .8f, -1 }, {
            { 0, paint(lightColor) }, { 1, paint(colors(0xFFFFF3D9)) }
        } });
    }

    void drawRoadworkSign(const CityColors colors, const SceneFrame& base, const FloatPoint along, const auto& paint)
    {
        const SolidColor ink{ paint(colors.sign(0xFF191925)) };
        const SolidColor steel{ paint(colors(0xFFA19794)) };
        const SceneFrame stand = base.within({ .a = along.x, .b = along.y, .d = 1 });
        base.fillEllipse({ -.6f, .2f }, 4.9f, 1.3f, SolidColor{ colors(0x60080714) }, std::atan2(along.y, along.x));
        for (const int side : { -1, 1 })
        {
            const FloatPoint foot = along * (side * 3.6f);
            base.drawLine({ 0, -8 }, foot, steel, .75f);
            base.fillRoundedRectangle(FloatRect::FromCenter(foot, { 1.5f, .5f }), .3f, ink);
        }
        const SceneFrame sign = stand.within(Matrix3x2::Translation(0, -10.5f));
        const SceneFrame diamond = sign.within(Matrix3x2::Rotation(std::numbers::pi_v<float> / 4));
        const Brush orange = LinearGradient{ { -5, -5 }, { 5, 5 }, {
            { 0, paint(colors.sign(0xFFFFAC48)) }, { 1, paint(colors.sign(0xFFF47624)) }
        } };
        const SceneFrame back = diamond.within(Matrix3x2::Translation(-.48f, .13f));
        back.fillRoundedRectangle({ -4.95f, -4.95f, 4.95f, 4.95f }, .6f, SolidColor{ paint(colors.sign(0xFF63463C)) });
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

    struct DrillSite
    {
        FloatPoint tip;
        float scale;
        float depth;
    };

    [[nodiscard]] DrillSite drillSite(const Avenue& avenue)
    {
        const auto [farWall, nearWall] = sideStreetWallDepths();
        const float depth = std::lerp(farWall, nearWall, .40f);
        return {
            .tip = avenue.roadPoint(depth, -1.47f * avenue.roadHalfWidth),
            .scale = .52f * depth * avenue.roadHalfWidth / k_roadHalfWidth,
            .depth = depth
        };
    }

    [[nodiscard]] Color roadworkColor(const CityColors colors, const Color color)
    {
        // The orange vest reflects less light from the cafe than its pale stripes.
        const float reflectance = std::min(color.green, color.blue) / 255.0f;
        const Color reflected = Color::between(0xFF000000, roadworkLight(colors), reflectance);
        return Color::between(color, reflected, .25f);
    }

    void drawCrackedAsphalt(const CityColors colors, const SceneFrame& surface, const auto& paint)
    {
        const SolidColor shadow = { colors(0x80060916) };
        surface.fillEllipse({ -7, -.5f }, 7.3f, 1.65f, shadow, -.08f);
        surface.fillEllipse({ -.4f, 0 }, 3.2f, .9f, shadow);

        const SolidColor edge = { roadworkColor(colors, paint(colors(0xFFA0CECB))).withOpacity(.74f) };
        const auto fissure = [&](const FloatPoint start, const std::initializer_list<FloatPoint> outline) {
            PixelPath crack;
            crack.moveTo(start);
            for (const FloatPoint point : outline)
            {
                crack.lineTo(point);
            }
            crack.close();
            surface.fillPath(crack, edge, Matrix3x2::Translation(0, .37f));
            surface.fillPath(crack, SolidColor{ colors(0xF5070914) });
        };
        fissure({ -30, 7 }, {
            { -21, 5.6f }, { -17, 3 }, { -10, 3.6f }, { -5, .95f }, { -3.4f, 1.2f }, { -1.4f, -.85f },
            { 4, -1.1f }, { 6, -3.4f }, { 12, -2.7f }, { 15, -5 }, { 23, -6.5f }, { 15.4f, -4.6f },
            { 12, -2 }, { 7, -2.3f }, { 4.5f, -.24f }, { 1, .9f }, { -4.9f, 2.15f }, { -9.7f, 4.55f },
            { -17, 3.6f }, { -20.5f, 6 }
        });
        fissure({ -10, 4 }, {
            { -7, 5.4f }, { -8, 6.8f }, { -3, 10.2f }, { -8.8f, 7 }, { -8.1f, 5.8f }
        });
        fissure({ 2, .15f }, {
            { 4, -.35f }, { 8, 1.8f }, { 13, 1.65f }, { 17, 4 }, { 12.9f, 2.2f }, { 7, 2.5f }
        });
        for (const FloatPoint chip : { FloatPoint{ -3, .25f }, { -2, 2.4f }, { .6f, 1.4f },
            { 2.3f, -1.8f }, { 3.6f, .5f }, { 5.7f, 1.6f } })
        {
            surface.fillEllipse(chip, .82f, .42f, shadow);
            surface.drawLine(chip + FloatPoint{ -.4f, -.14f }, chip + FloatPoint{ .15f, -.44f }, edge, .48f);
        }
    }

    void drawRoadworks(const Avenue& avenue, const SceneFrame& ground, const SideStreet street)
    {
        const float road = avenue.roadHalfWidth;
        const float middle = std::midpoint(street.farCurb, street.nearCurb);
        const AtmosphericHaze haze = avenue.streetHaze(middle);
        const auto paint = [&](const Color color) {
            const Color shaded = Color::between(color, haze.colors.materials().cityShadow,
                .5f * avenueShadeAtDepth(middle));
            return haze(Color::between(shaded, ambientColor(avenue.theme, shaded), .35f));
        };
        const auto place = [&](const float across, const float setback, const float size) {
            const float depth = std::lerp(street.farCurb, street.nearCurb, across);
            const FloatPoint base = avenue.roadPoint(depth, -setback * road);
            const float scale = size * depth * road / k_roadHalfWidth;
            return avenue.uprightAt(ground, base, scale);
        };
        const DrillSite site = drillSite(avenue);
        const SceneFrame surface = ground.within(Matrix3x2::Translation(site.tip) * Matrix3x2::Scale(site.scale));
        drawCrackedAsphalt(haze.colors, surface, paint);
        constexpr float k_signSetback{ 1.235f };
        const FloatPoint along = avenue.roadPoint(street.farCurb, -k_signSetback * road)
            - avenue.roadPoint(street.nearCurb, -k_signSetback * road);
        constexpr float k_turnTowardViewer{ .48f };
        const FloatPoint signAxis = FloatPoint::between(along * (1 / along.length()), { 1, 0 }, k_turnTowardViewer);
        drawRoadworkSign(haze.colors, place(.5f, k_signSetback, .90f), signAxis, paint);
        constexpr int k_coneCount{ 5 };
        for (int index = 0; index < k_coneCount; ++index)
        {
            const float across = std::lerp(.13f, .90f, static_cast<float>(index) / (k_coneCount - 1));
            drawTrafficCone(haze.colors, place(across, 1.10f, .81f), paint);
        }
    }

    void drawWorkBoot(const SceneFrame& figure, const FloatPoint heel, const auto& paint)
    {
        const SceneFrame shoe = figure.within(Matrix3x2::Translation(heel));
        const SolidColor leather = { paint(0xFF86604B) };
        shoe.fillRoundedRectangle({ -.9f, -2.35f, 1, -.4f }, .32f, leather);
        shoe.fillRoundedRectangle({ -.9f, -1.32f, 2.45f, 0 }, .58f, leather);
        shoe.drawLine({ -.75f, -.16f }, { 2.3f, -.16f }, SolidColor{ paint(0xFF211E2A) }, .54f);
    }

    void drawWorkBootsAndLegs(const SceneFrame& worker, const auto& paint)
    {
        const SolidColor denim = { paint(0xFF455672) };
        const SolidColor shade = { paint(0xFF293650) };
        drawWorkBoot(worker, { -4.4f, -1 }, paint);
        worker.drawLine({ -6, -9.5f }, { -3.75f, -6.3f }, shade, 3.2f);
        worker.drawLine({ -3.75f, -6.3f }, { -4.4f, -3.3f }, shade, 2.6f);
        drawWorkBoot(worker, { -10, .45f }, paint);
        worker.drawLine({ -7, -9.5f }, { -8, -5.8f }, denim, 3.55f);
        worker.drawLine({ -8, -5.8f }, { -9.8f, -2 }, denim, 2.9f);
        worker.drawLine({ -9.3f, -6.2f }, { -10.9f, -2.6f }, SolidColor{ paint(0xFF629094) }, .4f);
        worker.fillRoundedRectangle({ -9.6f, -8.7f, -7, -6.4f }, .32f, shade);
    }

    void drawHardHat(const SceneFrame& head, const Color crown, const Color shade, const Color brim, const SolidColor ridge)
    {
        PixelPath helmet;
        helmet.moveTo(-2.1f, -.16f);
        helmet.cubicTo({ -2.15f, -3.15f }, { 1.9f, -3.15f }, { 2.15f, -.16f });
        helmet.close();
        head.fillPath(helmet, LinearGradient::Simple({ -1.7f, -2 }, { 1.5f, .2f }, crown, shade));
        head.drawLine({ -2.15f, -.16f }, { 2.8f, -.16f }, SolidColor{ brim }, .65f);
        head.drawLine({ -.45f, -2.28f }, { -.7f, -1 }, ridge, .45f);
    }

    void drawSafetyVestAndHelmet(const SceneFrame& body, const float lean, const float lift, const auto& paint)
    {
        const SolidColor collar = { paint(0xFF24304A) };
        const SolidColor tape = { paint(0xFFFFF2AE) };
        PixelPath vest;
        vest.moveTo(-9.4f, -9.4f);
        vest.quadTo({ -8.7f, -14.1f }, { -6.2f, -16.3f });
        vest.quadTo({ -4.4f, -17.8f }, { -2.4f, -15.85f });
        vest.lineTo(-2.95f, -13.1f);
        vest.lineTo(-4.8f, -8.6f);
        vest.quadTo({ -7.4f, -8.5f }, { -9.4f, -9.4f });
        vest.close();
        body.fillPath(vest, LinearGradient::Simple({ -9, -13 }, { -3, -11 }, paint(0xFFFF923F), paint(0xFFC94323)));
        body.drawLine({ -8.8f, -10.9f }, { -4.45f, -10.1f }, tape, .89f);
        body.drawLine({ -7.55f, -10.8f }, { -5.45f, -16.15f }, tape, .75f);
        body.drawLine({ -4.55f, -16.1f }, { -3, -17.35f }, collar, 2.6f);

        // Keep the foreman in sight as the worker leans back into the drill.
        const float tilt = std::lerp(.38f, -.44f - lean, lift);
        const FloatPoint origin = { -2.05f - .55f * lift, -17.9f - .95f * lift };
        const SceneFrame head = body.within(Matrix3x2::Translation(origin) * Matrix3x2::Rotation(tilt));
        const SolidColor skin = { paint(0xFFDB9166) };
        head.fillRoundedRectangle({ -1.6f, -1, 1.65f, 2.12f }, .84f, skin);
        head.fillCircle({ 1.55f, .98f }, .37f, skin);
        head.fillRoundedRectangle({ .1f, .13f, 1.9f, .86f }, .25f, collar);
        head.fillCircle({ -.9f, .67f }, .93f, collar);
        head.fillCircle({ -.9f, .67f }, .58f, SolidColor{ paint(0xFFC94827) });
        drawHardHat(head, paint(0xFFFFE984), paint(0xFFE88B12), paint(0xFFFFBE32), tape);
    }

    constexpr int k_drillingRunsPerCycle{ 10 };

    [[nodiscard]] int drillingSeed(const SceneTime time, const int run)
    {
        constexpr int k_cycleCount{ 4096 };
        const int cycle = static_cast<int>(time.cyclesPassed % k_cycleCount);
        return (cycle * k_drillingRunsPerCycle + run) % (k_cycleCount * k_drillingRunsPerCycle);
    }

    struct CrewGlances
    {
        float leftForeman{};
        float rightForeman{};
        float workerLift{};
    };

    [[nodiscard]] CrewGlances crewGlancesAt(const SceneTime time)
    {
        const float runs = k_drillingRunsPerCycle * time.cycleTime;
        const int pause = static_cast<int>(runs + .5f);
        const float seconds = (runs - pause) * k_sceneSeconds / k_drillingRunsPerCycle;
        const int pauseInGroup = pause % 5;
        if (pauseInGroup == 1 || pauseInGroup == 3)
        {
            // The foremen take turns looking up first. Zero seconds marks the drill restarting.
            const auto glance = [](const float elapsed) {
                return smoothStep(-.52f, -.32f, elapsed) * (1 - smoothStep(.60f, .84f, elapsed));
            };
            const float first = glance(seconds);
            const float second = glance(seconds - .12f);
            return pauseInGroup == 1 ? CrewGlances{ first, second } : CrewGlances{ second, first };
        }

        const float lift = smoothStep(-.65f, -.35f, seconds) * (1 - smoothStep(.85f, 1.15f, seconds));
        if (lift == 0)
        {
            return {};
        }

        // Both sides of the scene boundary belong to the same pause.
        const float choice = pseudoRandom(drillingSeed(time, pause), 67);
        return { .workerLift = choice > .80f ? lift : 0 };
    }

    [[nodiscard]] float foremanNod(const SceneTime time, const float facing)
    {
        const float runs = k_drillingRunsPerCycle * time.cycleTime;
        const int run = drillingSeed(time, static_cast<int>(runs));
        const int seed = 2 * run + (facing > 0 ? 0 : 1);
        if (pseudoRandom(seed, 31) >= .35f)
        {
            return 0;
        }

        // Separate the two chances to nod while both foremen are watching the drill.
        const float firstFacing = pseudoRandom(run, 41) < .5f ? 1.0f : -1.0f;
        const float start = (facing == firstFacing ? 1.05f : 2.15f) + .55f * pseudoRandom(seed, 37);
        const float duration = std::lerp(.22f, .26f, pseudoRandom(seed, 43));
        const float seconds = fractionalPart(runs) * k_sceneSeconds / k_drillingRunsPerCycle;
        const float phase = (seconds - start) / duration;
        if (phase <= 0 || phase >= 2)
        {
            return 0;
        }
        const float dip = std::sin(std::numbers::pi_v<float> * phase);
        return (phase < 1 ? 1.0f : .8f) * dip * dip;
    }

    void drawForeman(const SceneFrame& figure, const SceneTime time, const float facing, const float glance,
        const CityColors colors, const auto& paint)
    {
        const SolidColor navy = { paint(0xFF29344C) };
        const SolidColor trousers = { paint(0xFF415370) };
        const SolidColor shirt = { paint(0xFF6386A5) };
        const SolidColor tape = { paint(0xFFF9F7DE) };
        const SolidColor skin = { paint(0xFFD69264) };
        figure.fillEllipse({ 0, -.2f }, 5.9f, 1.22f, SolidColor{ colors(0x80060916) }, -.08f);
        drawWorkBoot(figure, { 1.95f, -.55f }, paint);
        figure.drawLine({ .8f, -10.2f }, { 2.35f, -6.2f }, navy, 3.1f);
        figure.drawLine({ 2.35f, -6.2f }, { 1.95f, -2.8f }, navy, 2.65f);
        drawWorkBoot(figure, { -2.25f, .35f }, paint);
        figure.drawLine({ -1.35f, -9.85f }, { -2.25f, -2.05f }, trousers, 3.15f);
        figure.fillRoundedRectangle({ -3.3f, -9.35f, -.7f, -7.1f }, .32f, navy);
        figure.drawLine({ -3, -8.7f }, { -1, -8.7f }, shirt, .29f);

        figure.drawLine({ 0, -18.9f }, { 0, -16.8f }, navy, 2.5f);
        figure.fillRoundedRectangle({ -3.3f, -17.8f, 2.9f, -9.65f }, .95f,
            LinearGradient::Simple({ -3, -14 }, { 3, -14 }, paint(0xFF8DA145), paint(0xFFE4EC59)));
        figure.drawLine({ -2.92f, -10.95f }, { 2.55f, -10.95f }, tape, .85f);
        figure.drawLine({ -.83f, -17.3f }, { -.83f, -11.1f }, tape, .7f);
        figure.drawLine({ 1.67f, -17.32f }, { 1.67f, -11.1f }, tape, .7f);
        figure.drawLine({ 2.6f, -16.55f }, { 3.53f, -13.6f }, trousers, 2.14f);
        figure.drawLine({ 3.54f, -12.64f }, { -1.6f, -14.1f }, SolidColor{ paint(0xFF9C5C48) }, 1.65f);
        figure.drawLine({ -2.36f, -16.53f }, { -2.59f, -13.54f }, shirt, 2.45f);
        figure.drawLine({ -2.69f, -12.46f }, { 2.87f, -14.11f }, skin, 1.7f);
        figure.fillRoundedRectangle({ 2.3f, -15.08f, 4.12f, -13.6f }, .52f, skin);

        const float nod = foremanNod(time, facing);
        const float tilt = std::lerp(.34f, -.075f * facing, glance) + .30f * nod;
        const FloatPoint origin = {
            .92f - .42f * glance + .28f * nod,
            -19.65f - .6f * glance + .34f * nod
        };
        const SceneFrame head = figure.within(Matrix3x2::Translation(origin) * Matrix3x2::Rotation(tilt));
        head.fillRoundedRectangle({ -1.7f, -1, 1.66f, 2.24f }, .76f, skin);
        head.fillCircle({ 1.63f, .99f }, .38f, skin);
        head.fillRoundedRectangle({ -.12f, .15f, 1.96f, .94f }, .3f, navy);
        head.fillRoundedRectangle({ -1.98f, -.3f, -.47f, 1.32f }, .48f, navy);
        head.fillCircle({ -.7f, .79f }, .44f, skin);
        drawHardHat(head, paint(0xFFFFFFFF), paint(0xFFB2C7D9), paint(0xFFE6F0F7), tape);
    }

    [[nodiscard]] constexpr FloatPoint jackhammerGrip(const int side)
    {
        return {
            2.45f * side,
            -10.55f - .3f * side
        };
    }

    void drawJackhammer(const SceneFrame& worker, const float recoil, const auto& paint)
    {
        const SolidColor steel = { paint(0xFFB2C7CE) };
        const SolidColor rubber = { paint(0xFF202338) };
        worker.drawLine({ 0, 0 }, { 0, -3.5f }, steel, .62f);
        const SceneFrame tool = worker.within(Matrix3x2::Translation(0, -recoil));
        tool.fillRoundedRectangle({ -.82f, -6, .82f, -2.3f }, .27f, rubber);
        tool.drawLine({ -.73f, -2.85f }, { .73f, -2.85f }, steel, .48f);
        tool.fillRoundedRectangle({ -1.23f, -9.9f, 1.23f, -4.3f }, .55f,
            LinearGradient::Simple({ -1.23f, -7 }, { 1.23f, -7 }, paint(0xFFFFD35A), paint(0xFFCB6614)));
        for (const float height : { -8.6f, -7.8f, -7.0f })
        {
            tool.drawLine({ -.35f, height }, { .95f, height }, rubber, .36f);
        }
        tool.fillRoundedRectangle({ -1.4f, -11.1f, 1.4f, -9.35f }, .42f, rubber);
        tool.drawLine({ -3.3f, -10.15f }, { 3.3f, -10.95f }, steel, .8f);
        for (const int side : { -1, 1 })
        {
            const FloatPoint grip = jackhammerGrip(side);
            tool.fillRoundedRectangle(FloatRect::FromCenter(grip, { 1.25f, .56f }), .27f, rubber);
            tool.fillRoundedRectangle(FloatRect::FromCenter(grip, { .83f, .83f }), .39f, SolidColor{ paint(0xFFDDAB6D) });
        }
    }

    constexpr int k_strikesPerCycle{ 9 * k_sceneSeconds };

    [[nodiscard]] float jackhammerPressure(const float cycle)
    {
        const float phase = fractionalPart(k_drillingRunsPerCycle * cycle);
        return smoothStep(0, .13f, phase) * (1 - smoothStep(.72f, .9f, phase));
    }

    void drawJackhammerDust(const SceneFrame& worker, const float strikes, const Color dust)
    {
        const auto puff = [&](const FloatPoint center, const float radius, const float opacity) {
            const float height = .89f * radius;
            worker.fillEllipse(center, radius, height, RadialGradient{
                .radiusX = radius,
                .radiusY = height,
                .stops = {
                    { 0, dust.withOpacity(opacity) },
                    { .45f, dust.withOpacity(.84f * opacity) },
                    { .74f, dust.withOpacity(.30f * opacity) },
                    { 1, dust.withOpacity(0) }
                }
            });
        };

        // Carry the last strikes across the scene loop while their dust is still aloft.
        constexpr int k_puffLifetime{ 5 };
        constexpr int k_cloudLifetime{ 33 };
        for (int previous = 0; previous < k_cloudLifetime; ++previous)
        {
            const int impact = (static_cast<int>(strikes) - previous + k_strikesPerCycle) % k_strikesPerCycle;
            const bool feedsCloud = impact % 3 == 2;
            if (previous >= k_puffLifetime && !feedsCloud)
            {
                continue;
            }
            const float elapsed = previous + fractionalPart(strikes);
            const float pressure = jackhammerPressure(static_cast<float>(impact) / k_strikesPerCycle);
            if (pressure == 0)
            {
                continue;
            }

            if (previous < k_puffLifetime)
            {
                const float age = elapsed / k_puffLifetime;
                const float spread = age * (2 - age);
                const float opacity = pressure * smoothStep(0, .22f, age) * (1 - smoothStep(.22f, 1, age));
                const float drift = spread * (impact % 3 == 0 ? -4.2f : 6.2f);
                const float rise = spread * std::lerp(7.5f, 11.5f, pseudoRandom(impact, 11));
                puff({ drift, -rise }, 1.5f + 4.6f * spread, .29f * opacity);
            }

            // One billow takes over as each group of three fresh puffs disperses.
            if (feedsCloud)
            {
                const float age = elapsed / k_cloudLifetime;
                const float spread = age * (2 - age);
                const float opacity = pressure * smoothStep(0, .14f, age) * (1 - smoothStep(.31f, 1, age));
                const float side = impact % 2 == 0 ? -1.0f : 1.0f;
                const float curl = side * spread * std::lerp(5.0f, 12.0f, pseudoRandom(impact, 15));
                const float drift = 2 + 5 * age + curl;
                const float rise = 3 + spread * std::lerp(14.0f, 23.0f, pseudoRandom(impact, 19));
                const float radius = 3.5f + 9 * spread;
                puff({ drift, -rise }, radius, .31f * opacity);
                puff({ drift - side * .84f * radius, -.81f * rise }, .88f * radius, .19f * opacity);
                puff({ drift + side * .68f * radius, -.77f * rise }, .63f * radius, .18f * opacity);
                if (side < 0)
                {
                    puff({ drift - 20 * spread, -.86f * rise }, 1.08f * radius, .30f * opacity);
                }
            }
        }
    }

    void drawRoadCrew(const Avenue& avenue, const SceneFrame& ground, const SceneTime time)
    {
        const DrillSite site = drillSite(avenue);
        const AtmosphericHaze haze = avenue.streetHaze(site.depth);
        const StreetLighting& lighting = cityLighting(avenue.theme).street;
        const auto paint = [&](const CitySwatch& swatch) {
            const Color color = lighting.roadTint.apply(haze.colors(swatch));
            const Color shaded = Color::between(color, haze.colors.materials().cityShadow,
                .24f * avenueShadeAtDepth(site.depth));
            const Color lit = Color::between(shaded, ambientColor(avenue.theme, shaded), .25f);
            return haze(roadworkColor(haze.colors, lit));
        };
        const CrewGlances glances = crewGlancesAt(time);
        const auto placeForeman = [&](const FloatPoint offset, const float scale, const float glance) {
            const FloatPoint feet = site.tip + offset * site.scale;
            const float facing = offset.x < 0 ? 1.0f : -1.0f;
            const SceneFrame foreman = avenue.uprightAt(ground, feet, scale * site.scale)
                .within(Matrix3x2::Scale(facing, 1));
            if (isVisible(foreman, { -6, -23, 6, 2 }))
            {
                drawForeman(foreman, time, facing, glance, haze.colors, paint);
            }
        };
        placeForeman({ 13.35f, -7.05f }, .95f, glances.rightForeman);
        placeForeman({ -17.5f, -4.5f }, .97f, glances.leftForeman);

        const SceneFrame worker = avenue.uprightAt(ground, site.tip, site.scale);
        if (!isVisible(worker, { -40, -38, 41, 5 }))
        {
            return;
        }
        const float cycle = time.cycleTime;
        const float pressure = jackhammerPressure(cycle);
        const float strikes = k_strikesPerCycle * cycle;
        const float stroke = fractionalPart(strikes);
        const float recoil = pressure * .42f * std::sin(std::numbers::pi_v<float> * stroke);
        // The worker leans at the hips while the chisel stays in the crack.
        const FloatPoint hips = { -6.8f, -9.4f };
        const float lean = -.16f * (1 - pressure) - .035f * recoil;
        const Matrix3x2 pose = Matrix3x2::Translation(hips) * Matrix3x2::Rotation(lean)
            * Matrix3x2::Translation(-hips.x, -hips.y);
        const auto drawSleeve = [&](const int side, const FloatPoint shoulder, const float length, const CitySwatch& cloth) {
            const SolidColor sleeve = { paint(cloth) };
            const FloatPoint joint = pose.transform(shoulder);
            const FloatPoint hand = jackhammerGrip(side) - FloatPoint{ 0, recoil };
            const FloatPoint span = hand - joint;
            const FloatPoint normal = { span.y, -span.x };
            const float bend = std::sqrt(std::max(0.0f, length * length / span.lengthSquared() - .25f));
            const FloatPoint elbow = joint + span * .5f + normal * (side * bend);
            worker.drawLine(joint, elbow, sleeve, 1.9f);
            worker.drawLine(elbow, hand, sleeve, 1.53f);
        };
        drawWorkBootsAndLegs(worker, paint);
        drawSleeve(1, { -3.65f, -15.1f }, 4.46f, 0xFF354360);
        drawSafetyVestAndHelmet(worker.within(pose), lean, glances.workerLift, paint);
        drawSleeve(-1, { -5.4f, -15.2f }, 3.83f, 0xFF576682);
        drawJackhammer(worker, recoil, paint);
        drawJackhammerDust(worker, strikes, paint(0xFFB8E8D9));
        const Color spark = addLight(haze.colors(0xFFFFF6D6), haze.scatteredLight());
        for (int index = 0; index < 5; ++index)
        {
            const float flight = fractionalPart(3 * k_sceneSeconds * cycle + (index % 3) / 3.0f);
            const float lift = pressure * 4 * flight * (1 - flight);
            const FloatPoint chip = {
                (index % 2 == 0 ? 1 : -1) * (1 + index) * flight,
                -(1.25f + .46f * index) * lift
            };
            worker.drawGlow(chip, 1.25f * lift, haze.colors(0xFFFFB960).withOpacity(.65f * lift),
                1, BlendMode::Additive);
            worker.fillCircle(chip, .36f * lift, SolidColor{ spark });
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
        const Color light = roadworkLight({ avenue.theme });
        spill.fillRectangle({ -1, -1, 1, 1 }, RadialGradient{
            .offset = { 0, -.49f },
            .radiusX = 1,
            .radiusY = 1,
            .stops = {
                { 0, light.withOpacity(.40f) },
                { .55f, light.withOpacity(.18f) },
                { 1, light.withOpacity(0) }
            }
        }, BlendMode::Additive);
    }

    void drawShopLights(const Avenue& avenue, const SceneFrame& ground)
    {
        const CityColors colors = { avenue.theme };
        const float elevation = avenue.height - avenue.horizon - k_curbHeightFraction * avenue.roadHalfWidth;
        forEachBuilding(avenue, k_tunnelDepth, std::numeric_limits<float>::infinity(), [&](const Building& building) {
            const Shop shop = shopAt(avenue.theme, building.index);
            const auto base = [&](const float position) {
                return building.wallPoint(avenue, std::lerp(building.back, building.front, position), elevation);
            };
            if (building.facesSideStreet() && shop.kind == ShopKind::IceCream)
            {
                // Backlight the walkers between the two signal reflections.
                constexpr float k_depth = 1.20f * k_crosswalkMiddle;
                const FloatPoint center = avenue.roadPoint(k_depth, .95f * building.side * avenue.roadHalfWidth);
                const FloatPoint along = (base(1) - base(0)) * .50f;
                const float reach = .90f * avenue.roadHalfWidth * k_depth;
                const SceneFrame spill = ground.within({ .a = reach, .c = along.x, .d = along.y,
                    .e = center.x, .f = center.y });
                const Color neon = colors.emission(shop.neon);
                spill.fillRectangle({ -1, -1, 1, 1 }, RadialGradient{
                    .radiusX = 1, .radiusY = 1,
                    .stops = { { 0, neon.withOpacity(.23f) }, { .55f, neon.withOpacity(.125f) },
                        { 1, neon.withOpacity(0) } }
                }, BlendMode::Additive);
            }
            const float sidewalkWidth = building.curb - avenue.roadHalfWidth;
            const float poolOffset = .35f * sidewalkWidth;
            const auto drawPool = [&](const float start, const float end, const float reach, const Color light) {
                const FloatPoint along = base(end) - base(start);
                if (along.y <= 0)
                {
                    return;
                }
                const float depth = std::lerp(building.back, building.front, std::midpoint(start, end));
                const FloatPoint center = building.wallPoint(avenue, depth, elevation, -poolOffset);
                const float width = reach * building.side * depth;
                const SceneFrame pool = ground.within({ .a = width, .c = along.x, .d = along.y,
                    .e = center.x, .f = center.y });
                pool.fillRectangle({ -1, -1, 1, 1 }, RadialGradient{
                    .radiusX = 1, .radiusY = 1,
                    .stops = { { 0, light }, { 1, light.withOpacity(0) } }
                }, BlendMode::Additive);
            };

            const bool isBeyondCrosswalk = std::midpoint(building.back, building.front) < k_crosswalkMiddle;
            const float windowReach = isBeyondCrosswalk ? .90f * sidewalkWidth : .25f * building.curb;
            const Color light = isBeyondCrosswalk
                ? avenue.streetHaze(building.front).glowing(shop.windowLight).withOpacity(.44f)
                : colors.emission(shop.windowLight).withOpacity(.28f);
            forEachDisplayBay([&](const float start, const float end) {
                drawPool(start, end, windowReach, light);
            });
            constexpr float k_overlap = .25f * (k_shopDoorEnd - k_shopDoorStart);
            drawPool(k_shopDoorStart - k_overlap, k_shopDoorEnd + k_overlap, 1.20f * sidewalkWidth, light.faded(.65f));
        });
    }

    struct LampPool
    {
        float offset;
        float halfWidth;
        float halfDepth;
        CitySwatch light;
        float opacity;
    };

    constexpr LampPool k_streetLampPool{ .725f, .42f, .075f, k_streetLampLight, .29f };
    constexpr LampPool k_crosswalkPool{
        k_crosswalkLampOffset, k_crosswalkLightHalfWidth, k_crosswalkLightHalfDepth, k_crosswalkLight, .25f
    };

    void lightPavement(const Avenue& avenue, const SceneFrame& ground, const float depth, const LampPool& pool)
    {
        // Place the glow at road depth and measure its two radii in canvas coordinates.
        SceneFrame pixels = ground;
        pixels.toCanvas = Matrix3x2::Identity();
        const AtmosphericHaze haze = avenue.streetHaze(depth);
        const Color glow = haze.glowing(haze.colors(pool.light).withOpacity(pool.opacity));
        const float radiusX = pool.halfWidth * avenue.roadHalfWidth * depth;
        const float radiusY = pool.halfDepth * (avenue.height - avenue.horizon) * depth;
        const FloatPoint extent = ground.toCanvas.transformExtent({ radiusX, radiusY });
        for (const int side : { -1, 1 })
        {
            const FloatPoint point = avenue.roadPoint(depth, side * pool.offset * avenue.roadHalfWidth);
            const FloatPoint center = ground.toCanvas.transform(point);
            pixels.drawGlow(center, extent.y, glow, extent.y / extent.x, BlendMode::Additive);
        }
    }

    bool overlapsLampPool(const float nearDepth, const float farDepth)
    {
        const auto overlaps = [&](const float depth, const LampPool& pool) {
            return nearDepth >= depth * (1 - pool.halfDepth) && farDepth <= depth * (1 + pool.halfDepth);
        };
        return overlaps(k_crosswalkMiddle, k_crosswalkPool) || std::ranges::any_of(k_streetLampDepths, [&](const float depth) {
            return overlaps(depth, k_streetLampPool);
        });
    }

    Color lampLitPaint(const Avenue& avenue, const float depth, const float lateral, Color paint)
    {
        const float exposure = cityLighting(avenue.theme).artificialLightScale;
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
                paint.blend(CityColors{ avenue.theme }(pool.light), pool.opacity * falloff * exposure);
            }
        };
        for (const float lamp : k_streetLampDepths)
        {
            illuminate(lamp, k_streetLampPool);
        }
        illuminate(k_crosswalkMiddle, k_crosswalkPool);
        return paint;
    }

    void drawStreetLampPools(const Avenue& avenue, const SceneFrame& ground)
    {
        for (const float depth : k_streetLampDepths)
        {
            lightPavement(avenue, ground, depth, k_streetLampPool);
        }
    }

    void drawPaintLighting(const Avenue& avenue, const SceneFrame& ground)
    {
        drawStreetLampPools(avenue, ground);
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
        const auto lightCrosswalk = [&](const PixelPath& surface, const float opacity) {
            const ScopedCanvasClip clip{ ground.canvas, surface, &ground.toCanvas };
            LampPool pool = k_crosswalkPool;
            pool.opacity = opacity;
            lightPavement(avenue, ground, k_crosswalkMiddle, pool);
        };
        PixelPath asphalt = stripes;
        asphalt.addRect(litArea);
        asphalt.setFillRule(FillRule::EvenOdd);
        lightCrosswalk(asphalt, k_crosswalkPool.opacity);
        lightCrosswalk(stripes, .17f);
    }

    ReflectedRoadMarks reflectRoadMarks(const Avenue& avenue, const int side)
    {
        ReflectedRoadMarks marks;
        const LaneProjection lanes{ avenue, side };
        forEachRoadMark(avenue, [&](const RoadMark mark, const float start, const float end,
            const float inner, const float outer) {
            PixelPath& path = mark == RoadMark::Center ? marks.center
                : mark == RoadMark::Crosswalk ? marks.crossing : marks.lanes;
            lanes.addStrip(path, start, end, inner, outer);
        });
        return marks;
    }

    void drawReflectedRoadMarks(const Avenue& avenue, const SceneFrame& frame, const ReflectedRoadMarks& marks)
    {
        constexpr float k_opacity = .65f;
        const RoadPaint paint = roadPaint(avenue, k_opacity);
        frame.fillPath(marks.center, paint.yellow);
        frame.fillPath(marks.lanes, paint.white);
        const StreetLighting& lighting = cityLighting(avenue.theme).street;
        const CityColors colors = { avenue.theme };
        const Color white = lighting.roadTint.apply(colors.materials().crosswalkPaint);
        const Color crossing = Color::between(white, colors(k_crosswalkLight), lighting.crossingLightShare);
        const Color stripes = avenue.streetHaze(k_crosswalkMiddle).reflective(crossing);
        frame.fillPath(marks.crossing, SolidColor{ stripes.withOpacity(k_opacity) });
    }

    [[nodiscard]] PixelPath drawPaintedAsphalt(const Avenue& avenue, const SceneFrame& ground)
    {
        drawAsphaltWear(avenue, ground, { -1, 1 / roadDepthAtDistance(0), 1, 3.5f }, 1);
        drawPetShopReflection(avenue, ground);
        return drawRoadMarks(avenue, ground);
    }

    void drawReflectedRoad(const Avenue& avenue, const SceneFrame& ground, const FloatRect& bounds)
    {
        ground.fillRectangle(bounds, avenue.asphaltGradient());
        const PixelPath stripes = drawPaintedAsphalt(avenue, ground);
        drawStreetLampPools(avenue, ground);
        drawCrosswalkLights(avenue, ground, stripes);
    }

    void drawStreetDetails(const Avenue& avenue, const SceneFrame& ground)
    {
        const PixelPath stripes = drawPaintedAsphalt(avenue, ground);
        const auto [farWall, nearWall] = sideStreetWallDepths();
        const SideStreet street = {
            std::lerp(farWall, nearWall, .18f),
            std::lerp(farWall, nearWall, .77f)
        };
        const auto curbs = drawCurbs(avenue, ground, street);
        drawShopLights(avenue, ground);
        drawSideStreetSpill(avenue, ground, farWall, nearWall);
        drawStreetLampPools(avenue, ground);
        drawCrosswalkLights(avenue, ground, stripes);
        drawSidewalkDetails(avenue, ground, curbs);
        drawRoadworks(avenue, ground, street);
    }
}
