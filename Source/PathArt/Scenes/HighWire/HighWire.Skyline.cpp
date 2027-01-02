module ClaFi.PathArt.HighWire.Skyline;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.HighWire.RoofSigns;
import ClaFi.PathArt.HighWire.Storefronts;
import ClaFi.PathArt.SceneLayer;
import ClaFi.PathArt.Scene;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.PathArt.StarsEffect;
import ClaFi.PathArt.Types;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi::PathArt::HighWire
{
    using namespace ::ClaFi::Graphics;

    float skylineY(const Avenue& avenue, const float x)
    {
        float y = avenue.horizon - 27;
        forEachBuilding(avenue, 0, std::numeric_limits<float>::infinity(), [&](const Building& building) {
            const float distance = (x - building.vanishingX) * building.side;
            const float slope = building.curb + building.side * building.centerSlope;
            if (distance >= slope * building.back && distance <= (slope + building.faceWidth) * building.front)
            {
                const float depth = std::min(distance / slope, building.front);
                y = std::min(y, avenue.horizon + (building.roof - k_atticHeight) * depth);
            }
        });
        return y;
    }

    namespace
    {
        Color innerHalo(const Color halo)
        {
            return halo.faded(1.30f);
        }

        Color diskPaint(const Color halo, const float brightness = 1)
        {
            // The halo adds the same amount of light over the whole disk, including the lunar shadows.
            return Color::between(halo.fullyOpaque(), 0xFF000000, 1 - brightness + halo.opacity());
        }

        void drawDiskHalo(const SceneFrame& frame, const FloatPoint center, const float radius,
            const float reach, const Color halo)
        {
            const float rim = radius / reach;
            const Color inner = innerHalo(halo);
            frame.fillRectangle(FloatRect::FromCenter(center, FloatPoint{ reach }), RadialGradient{
                .center = center,
                .radiusX = reach,
                .radiusY = reach,
                .stops = {
                    { 0, inner }, { rim, inner },
                    { std::lerp(rim, 1.0f, .10f), halo.faded(.88f) },
                    { std::lerp(rim, 1.0f, .22f), halo.faded(.55f) },
                    { std::lerp(rim, 1.0f, .60f), halo.faded(.16f) },
                    { 1, halo.withAlpha(0) }
                }
            }, BlendMode::Additive);
        }

        std::uint32_t lunarCell(const int x, const int y)
        {
            std::uint32_t bits = static_cast<std::uint32_t>(x) * 0x9E3779B1u
                + static_cast<std::uint32_t>(y) * 0x85EBCA77u;
            bits = (bits ^ (bits >> 16)) * 0x7FEB352Du;
            return (bits ^ (bits >> 15)) * 0x846CA68Bu;
        }

        float lunarNoise(const FloatPoint point)
        {
            const IntPoint cell = point.flooredToInt();
            const FloatPoint offset = point - cell.toFloat();
            const auto corner = [](const int x, const int y) {
                return static_cast<float>(lunarCell(x, y) >> 8) / 8388608.0f - 1;
            };
            const float across = smoothStep(0, 1, offset.x);
            const float down = smoothStep(0, 1, offset.y);
            return std::lerp(
                std::lerp(corner(cell.x, cell.y), corner(cell.x + 1, cell.y), across),
                std::lerp(corner(cell.x, cell.y + 1), corner(cell.x + 1, cell.y + 1), across), down);
        }

        // The near side faces the viewer with north up. Distances are in lunar radii.
        float lunarBasinDistanceSquared(const FloatPoint point)
        {
            struct Basin
            {
                FloatPoint center;
                FloatSize radii;
            };
            constexpr Basin k_basins[] = {
                { { -.23f, -.55f }, { .31f, .25f } }, // Imbrium
                { { -.46f, -.64f }, { .09f, .08f } },
                { { -.09f, -.85f }, { .46f, .047f } }, // Frigoris
                { { -.52f, -.39f }, { .21f, .27f } }, // Procellarum
                { { -.72f, -.27f }, { .135f, .31f } },
                { { -.85f, -.12f }, { .062f, .25f } },
                { { -.87f, .09f }, { .031f, .067f } }, // Grimaldi
                { { -.65f, .02f }, { .225f, .25f } },
                { { -.40f, .09f }, { .18f, .17f } },
                { { -.27f, .33f }, { .202f, .178f } }, // Nubium
                { { -.58f, .40f }, { .12f, .12f } }, // Humorum
                { { -.18f, -.075f }, { .18f, .12f } },
                { { .017f, -.017f }, { .094f, .052f } },
                { { .06f, -.24f }, { .09f, .075f } }, // Vaporum
                { { .26f, -.45f }, { .19f, .175f } }, // Serenitatis
                { { .46f, -.15f }, { .20f, .195f } }, // Tranquillitatis
                { { .39f, -.275f }, { .13f, .12f } },
                { { .64f, -.05f }, { .14f, .092f } },
                { { .71f, .065f }, { .125f, .205f } }, // Fecunditatis
                { { .55f, .255f }, { .11f, .123f } }, // Nectaris
                { { .81f, -.295f }, { .088f, .14f } } // Crisium
            };
            float distanceSquared = 2;
            for (const Basin& basin : k_basins)
            {
                const FloatPoint offset = (point - basin.center) / basin.radii;
                distanceSquared = std::min(distanceSquared, offset.lengthSquared());
            }
            return distanceSquared;
        }

        float craterRelief(const FloatPoint surface)
        {
            const IntPoint cell = surface.flooredToInt();
            const std::uint32_t bits = lunarCell(cell.x, cell.y);
            const FloatPoint center = {
                .25f + (bits & 255) / 512.0f,
                .25f + ((bits >> 8) & 255) / 512.0f
            };
            const float size = ((bits >> 16) & 255) / 255.0f;
            const float radius = .045f + .15f * size * size;
            const FloatPoint offset = (surface - cell.toFloat() - center) / radius;
            const float distance = std::sqrt(offset.lengthSquared());
            const float wall = 1 - smoothStep(0, .34f, std::abs(distance - .88f));
            const float floor = 1 - smoothStep(.55f, .85f, distance);
            const float slope = offset.dot({ .8f, .6f });
            return wall * (.17f - .16f * slope) + floor * (.21f * slope - .12f);
        }

        float craterRays(const FloatPoint point, const float depth, const FloatPoint center,
            const float radius, const float reach)
        {
            // Rays follow great circles across the surface.
            const float centerDepth = std::sqrt(1 - center.lengthSquared());
            const FloatPoint offset = point - center;
            const float distance = std::sqrt(offset.lengthSquared() + (depth - centerDepth) * (depth - centerDepth));
            if (distance >= reach)
            {
                return 0;
            }
            const float rim = distance / radius;
            const FloatPoint tangent = point * centerDepth - center * depth;
            const FloatPoint direction = tangent / std::max(radius, std::sqrt(tangent.lengthSquared()));
            const float streaks = lunarNoise(direction * 13 + center) + .55f * lunarNoise(direction * 38);
            const float rays = smoothStep(.24f, 1.10f, streaks) * (1 - smoothStep(0, reach, distance));
            const float ejecta = 1 - smoothStep(0, 6, rim);
            const float wall = 1 - smoothStep(.88f, 1.32f, rim);
            const float floor = 1 - smoothStep(.44f, .76f, rim);
            return .39f * wall - .43f * floor + .16f * ejecta + .24f * rays;
        }

        float lunarBrightness(const FloatPoint point)
        {
            const float depth = std::sqrt(std::max(0.0f, 1 - point.lengthSquared()));
            // The equal-area projection foreshortens small craters at the limb.
            const FloatPoint surface = point / std::sqrt(.5f + .5f * depth);
            const FloatPoint tilted = {
                .8f * surface.x - .6f * surface.y,
                .6f * surface.x + .8f * surface.y
            };
            const float broad = lunarNoise(surface * 8);
            const float hills = lunarNoise(tilted * 23);
            const float rock = lunarNoise(surface * 64);
            const float grain = lunarNoise(tilted * 135);
            const FloatPoint coast = {
                .048f * broad + .023f * hills + .016f * rock + .009f * grain,
                .046f * lunarNoise(tilted * 10) + .027f * lunarNoise(surface * 32) + .016f * lunarNoise(tilted * 90)
            };
            const float distanceSquared = lunarBasinDistanceSquared(point + coast);
            const float plains = 1 - .8f * smoothStep(.82f, 1.08f, distanceSquared)
                - .2f * smoothStep(.14f, 1.6f, distanceSquared);
            const float elevation = .063f * broad;
            const float relief = elevation + .067f * hills + .078f * rock + .091f * grain
                + craterRelief(surface * 5) + .86f * craterRelief(tilted * 12) + .65f * craterRelief(surface * 31);
            const FloatPoint terrain = point + coast * .079f;
            const float tycho = craterRays(terrain, depth, { -.14f, .685f }, .027f, 1.38f);
            const float copernicus = craterRays(terrain, depth, { -.335f, -.17f }, .029f, .54f);
            const float kepler = craterRays(terrain, depth, { -.61f, -.14f }, .013f, .32f);
            const float aristarchus = craterRays(terrain, depth, { -.696f, -.4f }, .014f, .18f);
            const float basalt = .42f + .13f * lunarNoise(tilted * 4);
            const auto groundAlbedo = [basalt](const float coverage, const float height) {
                return .865f - basalt * coverage + height * (1 - .42f * coverage);
            };
            const float albedo = groundAlbedo(plains, relief)
                + (tycho + copernicus + kepler + aristarchus) * (.89f + .58f * rock);
            const float incidence = depth - .26f * point.x - .085f * point.y + .07f * relief;
            const float light = .78f + .22f * smoothStep(.03f, .89f, incidence)
                - .39f * (1 - smoothStep(-.16f, .15f, incidence));
            const float brightness = std::min(1.0f, light * albedo - .074f * point.y);

            // Set the exposure from the broad terrain so crater rims and shadows share it.
            const float basin = 1 - smoothStep(0, 2, distanceSquared);
            const float ground = groundAlbedo(basin, elevation);
            const float base = light * ground - .074f * point.y;
            const float dimming = std::max(smoothStep(.50f, .87f, base), 2.5f * (brightness - .68f));
            const float surfaceLight = std::clamp(brightness - .18f * dimming, 0.0f, 1.0f);
            return std::lerp(.40f, 1.0f, surfaceLight) * (1 - .0975f * dimming);
        }

        void drawMoonSurface(const SceneFrame& frame, const FloatPoint center, const float radius,
            const Color halo)
        {
            const Matrix3x2 toPixels = frame.canvas.transform() * frame.toCanvas
                * Matrix3x2::Translation(center) * Matrix3x2::Scale(radius);
            const Matrix3x2 toMoon = Matrix3x2::RotationDeg(-22) * toPixels.inverse();
            const Color inner = innerHalo(halo);
            constexpr float k_exposure{ 1.22f };
            const float pixelRadius = toPixels.getScaleFactor();
            const FloatRect bounds = toPixels.mapRect({ -1, -1, 1, 1 });
            const ScopedCanvasTransform pixels{ frame.canvas };
            frame.canvas.stagingDraw(bounds, [&](const PixelView view, const Matrix3x2&) {
                const IntRect area = view.clippedPixels();
                if (area.empty())
                {
                    return;
                }
                constexpr int k_bandHeight{ 32 };
                spreadOverCores((area.height() + k_bandHeight - 1) / k_bandHeight, [&](const int band) {
                    const int top = area.top + band * k_bandHeight;
                    const int bottom = std::min(top + k_bandHeight, area.bottom);
                    for (int y = top; y < bottom; ++y)
                    {
                        Color* pixel = view.scanLineAbs(IntPoint{ area.left, y });
                        for (int x = area.left; x < area.right; ++x, ++pixel)
                        {
                            const FloatPoint point = toMoon.transform({ x + .5f, y + .5f });
                            const float coverage = .5f + pixelRadius * (1 - std::sqrt(point.lengthSquared()));
                            if (coverage > 0)
                            {
                                const Color color = diskPaint(inner, lunarBrightness(point) * k_exposure);
                                *pixel = Color::between(*pixel, color, coverage);
                            }
                        }
                    }
                });
            });
        }

        template<HighWireTheme theme>
        void drawMoonLayer(const SceneFrame& frame)
        {
            const float radius = frame.width * .5f;
            drawMoonSurface(frame, FloatPoint{ radius }, radius, cityPalette(theme).sunGlow);
        }
    }

    struct CloudBank
    {
        float x;
        float heightAboveRoof;
        float speed; // cloud units per second
        float size{ 1 };
    };

    constexpr CloudBank k_cloudBanks[] = {
        { -440, 48, 1.2f }, { -294, 100, 1.2f }, { -207, 60, 1.0f },
        { -126, 174, 1.4f }, { -38, 60, 1.0f }, { 68, 16, .9f },
        { 159, 147, 1.4f }, { 266, 19, 1.0f, .58f }, { 374, 134, 1.4f },
        { 208, 38, .94f, .48f }, { 298, 44, 1.06f, .50f }
    };
    const FloatRect k_cloudBounds{ -153, -12, 153, 22 };

    void drawCloudBank(const SceneFrame& frame, const HighWireTheme theme, const int bank)
    {
        const SceneTheme& palette = cityPalette(theme);
        const CitySky& colors = skyColors(theme);
        const SceneFrame cloud = frame.within(Matrix3x2::Scale(frame.width / k_cloudBounds.width())
            * Matrix3x2::Translation(-k_cloudBounds.topLeft()));
        PixelPath wisp;
        for (int i = 0; i < 15; ++i)
        {
            const int seed = bank * 23 + i;
            const float x = 160 * (pseudoRandom(seed, 1) - 0.5f);
            const float y = 13 * pseudoRandom(seed, 2);
            const float length = 11 + 61 * pseudoRandom(seed, 4.9f);
            const float thickness = 1.0f + 4.3f * pseudoRandom(seed, 9.1f);
            wisp.clear();
            wisp.moveTo(x - length, y);
            wisp.quadTo({ x - length * 0.38f, y }, { x - length * 0.15f, y - thickness });
            wisp.quadTo({ x, y - thickness * 2 }, { x + length * 0.21f, y - thickness * 0.6f });
            wisp.quadTo({ x + length * 0.46f, y - thickness }, { x + length, y });
            wisp.cubicTo({ x + length * 0.32f, y }, { x, y + thickness * 1.5f }, { x - length, y });
            wisp.close();
            cloud.fillPath(wisp, LinearGradient::Simple({ 0, y - thickness * 2 }, { 0, y + thickness },
                palette.cloud, colors.cloudShade));
        }
    }

    template<std::size_t bank>
    SceneLayer cloudLayer(const HighWireTheme theme)
    {
        static constexpr auto k_drawings = cityThemeTable([]<HighWireTheme lighting>() {
            return +[](const SceneFrame& frame) {
                drawCloudBank(frame, lighting, bank);
            };
        });
        return SceneLayer{ k_drawings[static_cast<std::size_t>(theme)], SceneLayer::Sampling::Bilinear };
    }

    template<std::size_t... indices>
    auto cloudLayers(const HighWireTheme theme, std::index_sequence<indices...>)
    {
        return std::array{ cloudLayer<indices>(theme)... };
    }

    constexpr std::array<float, 2> k_skylineSpacing{ 11, 18 };
    // Both rows end at the stepped towers above the pet and ice cream shops.
    constexpr std::array<int, 2> k_eastEnd{ 9, 5 };
    constexpr std::array<float, 2> k_skylineDepths{ .018f, .036f };
    constexpr float k_skylineTowerDepth{ .065f };
    constexpr float k_cupolaX{ -90 };
    constexpr CitySwatch k_farSkylineStone{ 0xFF92645D };
    constexpr CitySwatch k_nearSkylineStone{ 0xFF785353 };
    constexpr CitySwatch k_skylineAmberWindow{ 0xFFD5A783 };
    constexpr CitySwatch k_skylineGoldWindow{ 0xFFE6BE91 };
    constexpr float k_distantRoofLightRadius{ .34f };
    constexpr float k_towerLightRadius{ .54f };
    constexpr int k_skylineTowerLayer{ 1 };
    constexpr int k_skylineTowerLot{ 0 };
    constexpr float k_distantSpireCenter{ .475f };

    float distantRoofLift(const int layer, const int lot)
    {
        const int index = lot + 1500 * (layer + 1);
        return 6 + (17 + 11 * layer) * pseudoRandom(index, 1.8f);
    }

    struct SkylineSpire
    {
        FloatPoint tip;
        FloatRect wall;
    };

    struct SkylineRoofs
    {
        PixelPath silhouette;
        std::vector<SkylineSpire> spires;
        std::vector<FloatRect> facades;

        void addRoofline(const std::span<const FloatPoint> points, const float horizon, const float bottom)
        {
            silhouette.moveTo(points.front().x, bottom);
            FloatPoint previous = points.front();
            for (const FloatPoint point : points)
            {
                silhouette.lineTo(point.x, horizon + point.y);
                if (point.x > previous.x)
                {
                    facades.push_back({ previous.x, horizon + std::max(previous.y, point.y), point.x, bottom });
                }
                previous = point;
            }
            silhouette.lineTo(points.back().x, bottom);
            silhouette.close();
        }
    };

    struct SkylineWall
    {
        FloatRect bounds;
        float cornerX;
        float slope;

        [[nodiscard]] bool covers(const FloatRect& roof, const FloatPoint tip) const
        {
            if (!bounds.containsRect(roof) || tip.y < bounds.top)
            {
                return false;
            }
            // The ridge slopes down toward the avenue. Check the spire separately from the roof corners.
            const float edge = slope < 0 ? roof.left : roof.right;
            return roof.top >= bounds.top + slope * (edge - cornerX)
                && tip.y >= bounds.top + slope * (tip.x - cornerX);
        }
    };

    std::vector<SkylineWall> skylineCover(const Avenue& avenue)
    {
        // Allow for the nearest layer's sway, the roof lights and half a pixel of the quarter-size preview.
        const float travel = maxCameraTravel({ avenue.layoutWidth, avenue.height }) * k_cameraTravelScale;
        const float sway = travel * k_viewFraction * k_cityParallax * k_buildingDepths.back();
        const float margin = sway + 5 * k_distantRoofLightRadius + 2 / avenue.scale;
        std::vector<SkylineWall> walls;
        const float ground = avenue.height - avenue.horizon;
        forEachBuilding(avenue, k_tunnelDepth, std::numeric_limits<float>::infinity(), [&](const Building& building) {
            const float ridge = building.roof - k_atticHeight;
            const FloatPoint back = building.wallPoint(avenue, building.back, ridge, k_atticSetback);
            const FloatPoint front = building.wallPoint(avenue, building.front, ridge, k_atticSetback);
            if (front.y + margin >= avenue.horizon || front.x == back.x)
            {
                return;
            }
            const float outer = building.wallPoint(avenue, building.front, ridge, building.faceWidth - k_atticSetback).x;
            const float bottom = building.wallPoint(avenue, building.back, ground).y;
            const FloatRect bounds = FloatRect::FromPoints({ back.x, front.y }, { outer, bottom });
            const float slope = (front.y - back.y) / (front.x - back.x);
            walls.push_back({ bounds.inflated(-margin), front.x + building.side * margin, slope });
            // Below the attic the end wall reaches the full width of the building.
            const FloatRect end = FloatRect::FromPoints(building.wallPoint(avenue, building.front, building.roof),
                building.wallPoint(avenue, building.front, ground, building.faceWidth));
            walls.push_back({ end.inflated(-margin), 0, 0 });
        });
        return walls;
    }

    void addDistantRoof(SkylineRoofs& row, const int layer, const int lot, const float horizon, const float bottom,
        const bool allowSpire = true, const std::span<const SkylineWall> walls = {})
    {
        PixelPath& roofs = row.silhouette;
        if (layer == 0 && ((lot >= 1 && lot <= 3) || lot == 7))
        {
            return;
        }
        if (layer == 0 && lot == -1)
        {
            constexpr FloatPoint k_roofline[] = { { -13, -23.6f }, { -5.5f, -23.6f }, { -2, -20.8f } };
            row.addRoofline(k_roofline, horizon, bottom);
            return;
        }
        if (layer == 0 && lot == 0)
        {
            // Draw the four lots behind the optician as one silhouette to avoid seams at the setbacks.
            constexpr FloatPoint k_roofline[] = {
                { 0, -12 }, { 6, -12 }, { 6, -20.5f }, { 8.5f, -20.5f }, { 8.5f, -24.5f },
                { 16, -24.5f }, { 16, -20.5f }, { 20, -20.5f }, { 20, -16.5f }, { 25.5f, -16.5f },
                { 25.5f, -12 }, { 33, -12 }, { 33, -18 }, { 44, -18 }
            };
            row.addRoofline(k_roofline, horizon, bottom);
            return;
        }
        constexpr int k_westLot{ -5 };
        const float spacing = k_skylineSpacing[layer];
        const float x = lot * spacing;
        const bool behindCafe = layer == 1 && lot == -4;
        // The west roof stays flat. Its spire belongs to the far skyline between the two stepped roofs.
        const bool behindPetShop = layer == 0 && lot == 8;
        const int roofLot = behindPetShop ? k_westLot : lot;
        const float lift = behindCafe ? 34.0f : distantRoofLift(layer, roofLot);
        const float top = behindPetShop ? horizon - 42 : horizon + layer * 6 - lift;
        const auto at = [&](const float across, const float y) -> FloatPoint {
            return { x + spacing * across, y };
        };
        const bool isFlat = behindCafe || (layer == 0 && lot == k_westLot) || (layer == 1 && lot == 1);
        const int index = roofLot + 1500 * (layer + 1);
        const bool hasSpire = allowSpire && !isFlat && pseudoRandom(index, 4.0f) > 0.62f;
        const FloatPoint tip = at(k_distantSpireCenter, hasSpire ? top - lift * 0.64f : top);
        const FloatRect bounds = { x, top, x + spacing, bottom };
        if (std::ranges::any_of(walls, [&](const SkylineWall& wall) { return wall.covers(bounds, tip); }))
        {
            return;
        }
        addQuad(roofs, at(0, top), at(1, top), at(1, bottom), at(0, bottom));
        row.facades.push_back(bounds);
        if (hasSpire)
        {
            const float shoulderY = top - lift * 0.28f;
            row.spires.push_back({ tip, bounds });
            roofs.moveTo(at(k_distantSpireCenter - 0.285f, top));
            roofs.lineTo(at(k_distantSpireCenter - 0.12f, shoulderY));
            roofs.lineTo(at(k_distantSpireCenter - 0.045f, shoulderY));
            roofs.lineTo(tip);
            roofs.lineTo(at(k_distantSpireCenter + 0.045f, shoulderY));
            roofs.lineTo(at(k_distantSpireCenter + 0.12f, shoulderY));
            roofs.lineTo(at(k_distantSpireCenter + 0.285f, top));
            roofs.close();
        }
    }

    void drawRoofCornerLights(const SceneFrame& frame, const float left, const float right, const float top,
        const Color emission, const float radius = k_distantRoofLightRadius)
    {
        for (const float x : { left + .65f, right - .65f })
        {
            drawRoofLight(frame, { x, top - .6f * radius }, emission, radius);
        }
    }

    void drawSkylineGlass(const SceneFrame& frame, const PixelPath& panes, const Color light, const float reach)
    {
        frame.drawPath(panes, {
            PathDrawLayer::OuterGlow(light.withOpacity(k_windowGlowOpacity), reach, StrokeCap::Round,
                GlowFalloff::Smooth, BlendMode::Additive),
            PathDrawLayer::Fill(light)
        });
    }

    void drawSpireWindow(const SceneFrame& frame, const AtmosphericHaze& haze,
        const int bay, const FloatRect& pane, const float radius = 0)
    {
        const CityMaterials& materials = haze.colors.materials();
        const std::array lights{
            materials.opticianWindowLight, materials.iceCreamWindowLight, materials.petShopWindowLight
        };
        const Color light = lights[bay + 1];
        PixelPath glass;
        glass.drawRoundedRect(pane, radius, radius);
        drawSkylineGlass(frame, glass, haze.glowing(light), .65f * pane.width());
    }

    void drawSkylineCorner(const SceneFrame& frame, const AtmosphericHaze& haze, const FloatRect& wall,
        const float diskX)
    {
        // At skyline distances the edge and its glow fit in a single stroke.
        const bool west = wall.center().x < diskX;
        const float x = west ? wall.right : wall.left;
        constexpr float k_width{ .24f };
        const FloatPoint top{ x, wall.top };
        const FloatPoint foot{ x, wall.bottom };
        const bool moonlit = isMoonlit(haze.colors.theme);
        const Color light = moonlit ? haze.colors.materials().moonRim.withOpacity(.144f * (1 - haze.amount))
            : haze(skyColors(haze.colors.theme).stoneLight).withOpacity(.132f);
        frame.fillRectangle(FloatRect::FromPoints({ x + (west ? -k_width : k_width), wall.top }, foot),
            LinearGradient::Simple(top, foot, light, light.withAlpha(0)),
            moonlit ? BlendMode::Additive : BlendMode::SourceOver);
    }

    void drawSkylineRoofs(const SceneFrame& frame, const AtmosphericHaze& haze, const SkylineRoofs& roofs,
        const SolidColor masonry, const float diskX, const float lightRadius = k_distantRoofLightRadius)
    {
        frame.fillPath(roofs.silhouette, masonry);
        for (const FloatRect& wall : roofs.facades)
            drawSkylineCorner(frame, haze, wall, diskX);
        const Color emission = haze.glowing(haze.colors.materials().roofLightColor);
        for (const auto& [tip, wall] : roofs.spires)
        {
            const float height = wall.top - tip.y;
            if (height < 12)
            {
                drawRoofLight(frame, tip, emission, .8f * lightRadius);
                continue;
            }
            drawRoofLight(frame, tip, emission, lightRadius);
            drawRoofCornerLights(frame, wall.left, wall.right, wall.top, emission, lightRadius);
            const float pitch = .08f * wall.width();
            const float halfPane = .25f * pitch;
            for (int bay = -1; bay <= 1; ++bay)
            {
                const float center = tip.x + bay * pitch;
                const float head = wall.top - (bay == 0 ? .32f : .25f) * height;
                const float sill = wall.top - .08f * height;
                drawSpireWindow(frame, haze, bay, { center - halfPane, head, center + halfPane, sill });
            }
        }
    }

    using SkylinePanes = std::array<PixelPath, k_roomIntensities.size()>;

    void addSkylinePane(SkylinePanes& panes, const FloatRect& pane, const float choice)
    {
        panes[roomIntensityIndex(choice)].addRect(pane);
    }

    void drawSkylineWindows(const SceneFrame& frame, const AtmosphericHaze& haze, const float paneHeight,
        const SkylinePanes& amber, const SkylinePanes& gold)
    {
        const float reach = k_windowGlowShare * paneHeight;
        const auto draw = [&](const SkylinePanes& panes, const Color light) {
            for (std::size_t i = 0; i < panes.size(); ++i)
            {
                if (!panes[i].isEmpty())
                {
                    const Color room = LinearLight::From(light, k_roomIntensities[i]).displayColor();
                    drawSkylineGlass(frame, panes[i], haze.glowing(room), reach);
                }
            }
        };
        draw(amber, haze.colors(k_skylineAmberWindow));
        draw(gold, haze.colors(k_skylineGoldWindow));
    }

    using RoomCenters = std::initializer_list<FloatPoint>;

    void drawSkylineRooms(const SceneFrame& skyline, const AtmosphericHaze& haze,
        const RoomCenters amberRooms, const RoomCenters goldRooms)
    {
        constexpr FloatPoint k_halfPane{ .36f, .5f };
        const auto panes = [&](const RoomCenters rooms) {
            SkylinePanes group;
            for (const FloatPoint center : rooms)
            {
                const float choice = pseudoRandom(static_cast<int>(4 * center.x), center.y);
                addSkylinePane(group, FloatRect::FromCenter(center, k_halfPane), choice);
            }
            return group;
        };
        drawSkylineWindows(skyline, haze, 2 * k_halfPane.y, panes(amberRooms), panes(goldRooms));
    }

    void drawSkylineBlock(const Avenue& avenue, const float trackY)
    {
        constexpr float k_storyHeight{ 3 };
        constexpr int k_bays{ 7 };
        constexpr int k_sideBays{ 5 };
        constexpr float k_width = k_skylineSpacing[k_skylineTowerLayer];
        constexpr float k_left = k_skylineTowerLot * k_width;
        constexpr float k_bayWidth = k_width / (k_bays + 1);
        constexpr float k_sideWidth = (k_sideBays + 1) * k_bayWidth;
        const float lift = distantRoofLift(k_skylineTowerLayer, k_skylineTowerLot);
        const float roofBase = avenue.horizon - 3 * k_storyHeight;
        const float top = roofBase + 6 * k_skylineTowerLayer - lift;
        const int towerFloors = static_cast<int>(std::round((trackY - top) / k_storyHeight));
        const float story = (trackY - top) / towerFloors;
        // The cross street covers the bottom of the walls at the curb.
        const float base = trackY + story;
        const AtmosphericHaze haze = avenue.streetHaze(k_tunnelDepth);
        const float offset = avenue.roadCenterX(k_tunnelDepth) - (k_left + k_distantSpireCenter * k_width);
        const SceneFrame block = avenue.frame.within(Matrix3x2::Translation(offset, 0));
        const auto stone = [&](const Color color) {
            return SolidColor{ haze(ambientColor(avenue.theme, color)) };
        };
        SkylineRoofs roofs;
        addDistantRoof(roofs, k_skylineTowerLayer, k_skylineTowerLot, roofBase, base);
        const CityColors colors = { avenue.theme };
        const float diskX = sunPosition(avenue).x - offset;
        drawSkylineRoofs(block, haze, roofs, stone(colors(k_nearSkylineStone)), diskX, k_towerLightRadius);
        const Color metal = ambientColor(avenue.theme, colors(0xFF423545));
        const SolidColor unlit{ haze(metal) };
        SkylinePanes amber;
        SkylinePanes gold;
        constexpr float k_paneHeightShare{ .45f };
        const float shopTop = trackY - k_shopFacadeFloors * story;
        const float lastHead = shopTop - (.60f + k_paneHeightShare) * story;
        const auto windows = [&](const float left, const int floors, const int bays, const int seed) {
            const float firstHead = trackY - (floors - .60f) * story;
            const int upperFloors = floors - k_shopFacadeFloors;
            for (int floor = 0; floor < upperFloors; ++floor)
            {
                const float head = std::lerp(firstHead, lastHead, static_cast<float>(floor) / (upperFloors - 1));
                for (int bay = 0; bay < bays; ++bay)
                {
                    const float center = left + (bay + 1) * k_bayWidth;
                    const int room = seed + floor * bays + bay;
                    const float light = pseudoRandom(room, 8.0f);
                    const FloatRect pane = { center - .22f * k_bayWidth, head,
                        center + .22f * k_bayWidth, head + k_paneHeightShare * story };
                    if (light < 1 - k_litWindowShare)
                    {
                        block.fillRectangle(pane, unlit);
                    }
                    else
                    {
                        addSkylinePane(light < .80f ? amber : gold, pane, pseudoRandom(room, 9.0f));
                    }
                }
            }
        };
        const auto neighbor = [&](const float left, const int floors, const Color wall, const int seed) {
            const float roof = trackY - floors * story;
            const FloatRect facade{ left, roof, left + k_sideWidth, base };
            block.fillRectangle(facade, stone(wall));
            drawSkylineCorner(block, haze, facade, diskX);
            windows(left, floors, k_sideBays, seed);
            return FloatPoint{ left + k_sideWidth * .5f, roof };
        };
        const FloatPoint leftRoof = neighbor(k_left - k_sideWidth, towerFloors - 3, colors(0xFF674D54), 100);
        const FloatPoint rightRoof = neighbor(k_left + k_width, towerFloors - 4, colors(0xFF8F6557), 200);
        const FloatPoint entrance{ k_left + k_width * .5f, trackY };
        drawSkylineSigns(block, leftRoof, rightRoof, entrance, k_sideWidth * .815f, metal, haze);
        windows(k_left, towerFloors, k_bays, 0);
        drawSkylineWindows(block, haze, k_paneHeightShare * story, amber, gold);

        const auto storefront = [&](const float left, const float width, const int index) {
            const Shop shop = shopAt(avenue.theme, index);
            const Color paint = ambientColor(avenue.theme, shop.lacquer);
            drawDistantStorefront(block, { left, shopTop, left + width, trackY }, shop, paint, haze);
        };
        storefront(k_left - k_sideWidth, k_sideWidth, 0);
        storefront(k_left, k_width * .5f, 2);
        storefront(k_left + k_width * .5f, k_width * .5f, 3);
        storefront(k_left + k_width, k_sideWidth, 1);
    }

    void drawTowerCrane(const SceneFrame& crane, const HighWireTheme theme, const AtmosphericHaze& haze,
        const float trolley, const float drop)
    {
        const CityColors colors = haze.colors;
        const SolidColor steel{ haze(ambientColor(theme, colors(0xFF493C44))) };
        constexpr FloatPoint k_peak{ 0, -10 };
        constexpr float k_counterEnd{ -13 };
        constexpr float k_jibEnd{ 39 };
        constexpr float k_chord{ -1.65f };
        constexpr float k_halfWidth{ 1.1f };
        constexpr float k_bayHeight{ 2.5f };
        constexpr int k_mastBays{ 22 };
        constexpr int k_jibBays{ 26 };

        // The mast continues behind the roof as the foreground moves with the camera.
        PixelPath frame;
        for (const float x : { -k_halfWidth, k_halfWidth })
        {
            frame.moveTo(x, k_mastBays * k_bayHeight);
            frame.lineTo(x, 0);
            frame.lineTo(k_peak);
        }
        frame.moveTo(k_counterEnd, 0);
        frame.lineTo(k_counterEnd, k_chord);
        frame.lineTo(k_jibEnd, k_chord);
        frame.lineTo(k_jibEnd, 0);
        frame.close();
        crane.drawPath(frame, steel, .46f);

        PixelPath braces;
        braces.moveTo(-k_halfWidth, 0);
        for (int bay = 1; bay <= k_mastBays; ++bay)
        {
            braces.lineTo(bay % 2 == 0 ? -k_halfWidth : k_halfWidth, bay * k_bayHeight);
        }
        braces.moveTo(k_counterEnd, 0);
        for (int bay = 1; bay <= k_jibBays; ++bay)
        {
            const float x = std::lerp(k_counterEnd, k_jibEnd, static_cast<float>(bay) / k_jibBays);
            braces.lineTo(x, bay % 2 == 0 ? 0 : k_chord);
        }
        crane.drawPath(braces, steel, .29f);

        PixelPath cables;
        cables.moveTo(-11, k_chord);
        cables.lineTo(k_peak);
        cables.lineTo(16, k_chord);
        cables.moveTo(k_peak);
        cables.lineTo(33, k_chord);
        cables.moveTo(trolley - .32f, 0);
        cables.lineTo(trolley, drop);
        cables.lineTo(trolley + .32f, 0);
        crane.drawPath(cables, steel, .25f);

        crane.fillRectangle({ k_counterEnd, -2.2f, -9.5f, 1.85f }, steel);
        crane.fillRectangle({ -8.7f, -2.6f, -4.5f, 0 }, steel);
        crane.fillRectangle({ -1.85f, -1.8f, 1.85f, 1.25f }, steel);
        crane.fillRectangle({ 1, -.65f, 3.65f, 2.1f }, steel);
        crane.fillRectangle({ trolley - 1, 0, trolley + 1, .7f }, steel);
        crane.fillRectangle({ trolley - .5f, drop - .6f, trolley + .5f, drop + .65f }, steel);
        PixelPath hook;
        hook.moveTo(trolley, drop);
        hook.lineTo(trolley, drop + 1);
        hook.cubicTo({ trolley + 1.1f, drop + 1.7f }, { trolley - .65f, drop + 2.4f },
            { trolley - .65f, drop + 1.5f });
        crane.drawPath(hook, steel, .32f);
        drawRoofLight(crane, k_peak, haze.glowing(colors.materials().roofLightColor), k_distantRoofLightRadius);
    }

    void drawWestCranes(const Avenue& avenue)
    {
        forEachBuilding(avenue, 0, 1, [&](const Building& building) {
            if (building.index != k_westCellTowerBuilding - 1)
            {
                return;
            }
            const FloatPoint corner = building.wallPoint(avenue, building.front, building.roof - k_atticHeight,
                building.faceWidth);
            // In narrow views the antennas take up more of the gap between the west roof and the cupola.
            const float scale = (k_cupolaX - corner.x) / 126;
            const FloatPoint origin = corner + FloatPoint{ 46, -20 } * (1 - scale);
            const SceneFrame site = avenue.frame.within(Matrix3x2::Translation(origin) * Matrix3x2::Scale(scale));
            const SceneFrame far = site.within(Matrix3x2::Translation(84, -17) * Matrix3x2::Scale(-.76f, .76f));
            const SceneFrame near = site.within(Matrix3x2::Translation(14, -27));
            drawTowerCrane(far, avenue.theme, avenue.streetHaze(k_skylineDepths.front()), 24, 12);
            drawTowerCrane(near, avenue.theme, avenue.streetHaze(k_skylineDepths.back()), 31, 16);
        });
    }

    void drawDistantConstruction(const SceneFrame& skyline, const Avenue& avenue)
    {
        // The site is beyond both rows of roofs, in the gap beside the pet shop.
        AtmosphericHaze haze = avenue.streetHaze(.012f);
        haze.air = Color::between(haze.air, skyColors(avenue.theme).horizon, .23f);
        const SceneFrame crane = skyline.within(Matrix3x2::Translation(37, -37) * Matrix3x2::Scale(-.5f, .5f));
        drawTowerCrane(crane, avenue.theme, haze, 25, 16);

        const SolidColor concrete{ haze(ambientColor(avenue.theme, haze.colors(k_farSkylineStone))) };
        const FloatRect shaft{ 29, -26, 31.5f, 0 };
        skyline.fillRectangle(shaft, concrete);
        drawSkylineCorner(skyline, haze, shaft, sunPosition(avenue).x);
        for (const float x : { 20.5f, 23.5f, 26.5f, 32.5f })
        {
            const float top = x < 26 ? -22.0f : -25.0f;
            skyline.fillRectangle({ x, top, x + .48f, 0 }, concrete);
        }
        for (const float y : { -21.25f, -18.5f, -15.75f, -13.0f })
        {
            skyline.fillRectangle({ 20, y, 33.5f, y + .55f }, concrete);
        }
        skyline.fillRectangle({ 26, -24, 33.5f, -23.45f }, concrete);
        const Color workLight = haze.glowing(haze.colors(k_skylineAmberWindow));
        for (const FloatPoint lamp : { FloatPoint{ 28, -23 }, FloatPoint{ 22, -20.25f } })
        {
            skyline.drawGlow(lamp, 1.25f, workLight.withOpacity(.40f), 1, BlendMode::Additive);
            skyline.fillCircle(lamp, .29f, SolidColor{ workLight });
        }
    }

    void drawWestSkyline(const SceneFrame& skyline, const Avenue& avenue)
    {
        constexpr FloatPoint k_farRoofline[] = {
            { -532, -65 }, { -509, -65 }, { -509, -74 }, { -496, -74 }, { -496, -68 },
            { -489, -68 }, { -489, -88 }, { -485, -88 }, { -485, -95 }, { -475, -95 },
            { -475, -88 }, { -471, -88 }, { -471, -61 }, { -454, -61 }, { -454, -72 },
            { -449, -77 }, { -429, -77 }, { -429, -64 }, { -409, -64 }, { -409, -82 },
            { -394, -82 }, { -394, -68 }, { -382, -68 }, { -382, -59 }, { -363, -59 }
        };
        constexpr FloatPoint k_nearRoofline[] = {
            { -532, -53 }, { -508, -53 }, { -508, -62 }, { -489, -62 }, { -489, -54 },
            { -465, -54 }, { -465, -66 }, { -463, -69 }, { -443, -69 }, { -443, -57 },
            { -433, -57 }, { -433, -51 }, { -420, -51 }, { -420, -62 }, { -405, -62 },
            { -405, -55 }, { -387, -55 }, { -387, -60 }, { -363, -60 }
        };
        const FloatPoint disk = avenue.frame.toCanvas.transform(sunPosition(avenue));
        const float diskX = skyline.toCanvas.inverse().transform(disk).x;
        const auto drawRow = [&](const std::span<const FloatPoint> roofline, const Color stone, const AtmosphericHaze& haze) {
            SkylineRoofs row;
            row.addRoofline(roofline, 0, 0);
            drawSkylineRoofs(skyline, haze, row, SolidColor{ haze(ambientColor(avenue.theme, stone)) }, diskX);
        };
        const AtmosphericHaze far = avenue.streetHaze(k_skylineDepths.front());
        const AtmosphericHaze near = avenue.streetHaze(k_skylineDepths.back());
        const CityColors colors = { avenue.theme };
        drawRow(k_farRoofline, colors(k_farSkylineStone), far);
        const Color stone = ambientColor(avenue.theme, Color::between(colors(k_farSkylineStone), colors(k_nearSkylineStone), .5f));
        skyline.fillRectangle({ -478, -88, -471, -60 }, SolidColor{ far(stone) });
        const Color roofLight = far.glowing(colors.materials().roofLightColor);
        drawRoofCornerLights(skyline, -485, -475, -95, roofLight);
        // Inset the right lamp to keep it clear of the mast brace.
        drawRoofCornerLights(skyline, -449, -432, -77, roofLight);
        drawRoofCornerLights(skyline, -409, -394, -82, roofLight);
        drawSkylineRooms(skyline, far, {
            { -483, -92 }, { -481, -92 }, { -475, -82 }, { -485, -74 }, { -439, -74 }, { -399, -76 }
        }, {
            { -479, -85 }, { -475, -79 }, { -483, -74 }, { -437, -74 }, { -405, -79 }, { -399, -73 }
        });
        drawRow(k_nearRoofline, colors(k_nearSkylineStone), near);
        drawSkylineRooms(skyline, near, { { -418, -59 }, { -410, -56 } }, { { -416, -59 } });
        const auto drawWindow = [&](const float lintel, const Color light) {
            skyline.fillRectangle({ -462, lintel, -447, lintel + 1.1f }, SolidColor{ near.glowing(light) });
        };
        drawWindow(-65, colors.materials().opticianWindowLight);
        drawWindow(-60.5f, colors.materials().iceCreamWindowLight);
        drawWindow(-56, colors.materials().petShopWindowLight);
    }

    void drawDistantRoofs(const Avenue& avenue)
    {
        drawWestCranes(avenue);
        const SceneFrame skyline = avenue.frame.within(Matrix3x2::Translation(0, avenue.horizon));
        drawDistantConstruction(skyline, avenue);
        const SceneFrame west = skyline.within(Matrix3x2::Translation(107, -23.32f + avenue.westSkylineOffset())
            * Matrix3x2::Scale(.90f));
        drawWestSkyline(west, avenue);
        const AtmosphericHaze haze = avenue.streetHaze(k_skylineDepths.back());
        const CityColors colors = { avenue.theme };
        const auto surface = [&](const Color color) {
            return SolidColor{ haze(ambientColor(avenue.theme, color)) };
        };
        // The gap behind the ice cream sign exposes the east wall below the horizon.
        constexpr float k_eastWall{ 125 };
        constexpr float k_eastRoof{ -42.5f };
        const float eastWallBase = (avenue.height - avenue.horizon) * k_tunnelDepth;
        const float diskX = sunPosition(avenue).x;
        const FloatRect eastFacade{ 108.2f, k_eastRoof, k_eastWall, eastWallBase };
        skyline.fillRectangle(eastFacade, surface(colors(0xFFC49780)));
        drawSkylineCorner(skyline, haze, eastFacade, diskX);
        skyline.fillRectangle({ 117, k_eastRoof, k_eastWall, eastWallBase }, surface(colors(0xFFB98D79)));
        for (const float x : { 110.0f, 112.5f, 115.0f })
        {
            skyline.fillRectangle({ x, k_eastRoof + 1.5f, x + .60f, eastWallBase }, surface(colors(0xFFBC907C)));
        }
        const FloatRect neighbor{ 98.5f, -36.5f, 111.7f, 0 };
        skyline.fillRectangle(neighbor, surface(colors(0xFFB98C78)));
        drawSkylineCorner(skyline, haze, neighbor, diskX);
        skyline.fillRectangle({ 109.6f, -36.5f, 111.7f, 0 }, surface(colors(0xFFAE8170)));
        for (float lintel = -34.2f; lintel < -1; lintel += 3.6f)
        {
            skyline.fillRectangle({ 99.6f, lintel, 108.8f, lintel + .8f }, surface(colors(0xFFC69981)));
        }
        const Color roofLight = haze.glowing(colors.materials().roofLightColor);
        drawRoofCornerLights(skyline, 108.2f, k_eastWall, k_eastRoof, roofLight);
        drawSkylineRooms(skyline, haze, {
            { 111.55f, -39.5f }, { 119, -36.5f }, { 114.05f, -30.5f }, { 102, -32 }, { 106, -28.4f }
        }, {
            { 114.05f, -39.5f }, { 119, -33.5f }, { 104, -32 }
        });
        const float bridgeX = avenue.roadCenterX(k_tunnelDepth);
        const float opening = k_buildingOffset * avenue.roadHalfWidth * k_tunnelDepth;
        const std::vector<SkylineWall> walls = skylineCover(avenue);
        for (int layer = 0; layer < std::ssize(k_skylineSpacing); ++layer)
        {
            const float spacing = k_skylineSpacing[layer];
            const int count = static_cast<int>(std::floor(avenue.halfWidth / spacing));
            const int first = std::max(-count, static_cast<int>(std::floor(avenue.sceneryBounds.left / spacing)));
            const int pastLast = std::min(k_eastEnd[layer], static_cast<int>(std::ceil(avenue.sceneryBounds.right / spacing)));
            const float base = avenue.horizon + layer * 6;
            const Color stone = ambientColor(avenue.theme, layer == 0 ? colors(k_farSkylineStone) : colors(k_nearSkylineStone));
            const AtmosphericHaze layerHaze = avenue.streetHaze(k_skylineDepths[layer]);
            const SolidColor masonry{ layerHaze(stone) };
            SkylineRoofs roofs;
            for (int i = first; i < pastLast; ++i)
            {
                if (layer == k_skylineTowerLayer && i == k_skylineTowerLot)
                {
                    // Overlap the far wall so the sky cannot show through the joint beside the 24.
                    roofs.silhouette.addRect({ i * spacing - 3, avenue.horizon - 15, (i + 1) * spacing, base + 9 });
                }
                else
                {
                    const float spireX = (i + k_distantSpireCenter) * spacing;
                    const bool allowSpire = std::abs(spireX - bridgeX) > opening;
                    addDistantRoof(roofs, layer, i, avenue.horizon, base + 9, allowSpire, walls);
                }
                // Bounded paths keep the skyline within the rasterizer's scanline edge limit on wide views.
                if (((i - first + 1) % 96 == 0 || i + 1 == pastLast) && !roofs.silhouette.isEmpty())
                {
                    drawSkylineRoofs(avenue.frame, layerHaze, roofs, masonry, diskX);
                    roofs.silhouette.clear();
                    roofs.spires.clear();
                    roofs.facades.clear();
                }
            }
            if (layer == 0)
            {
                drawRoofCornerLights(skyline, 8.5f, 16, -24.5f, layerHaze.glowing(colors.materials().roofLightColor));
                drawSkylineRooms(skyline, layerHaze, {
                    { -47, -20 }, { -11.5f, -17.25f },
                    { 11, -22.25f }, { 7.5f, -18.5f }, { 16.25f, -16.25f }, { 21.5f, -14 },
                    { 36, -15.5f }, { 90.5f, -39.5f }, { 96.5f, -34.5f }, { 92.5f, -29.5f }
                }, {
                    { -51, -20 }, { -7.5f, -17.25f },
                    { 12.75f, -22.25f }, { 16.25f, -18.5f }, { 40, -13 },
                    { 92.5f, -39.5f }, { 96.5f, -37 }, { 90.5f, -32 }
                });
            }
            else
            {
                drawRoofCornerLights(skyline, -72, -54, -28, layerHaze.glowing(colors.materials().roofLightColor));
                drawSkylineRooms(skyline, layerHaze, {
                    { -69, -25.5f }, { -63, -23 }, { -61, -23 }, { -57, -18 }
                }, {
                    { -67, -25.5f }, { -69, -20.5f }, { -57, -15.5f }
                });
            }
        }
        constexpr float k_towerScale{ .70f };
        const SceneFrame tower = avenue.frame.within(Matrix3x2::Translation(k_cupolaX, avenue.horizon)
            * Matrix3x2::Scale(k_towerScale));
        constexpr float k_top{ -65 };
        constexpr FloatPoint k_tip{ 0, k_top - 21 };
        const AtmosphericHaze towerHaze = avenue.streetHaze(k_skylineTowerDepth);
        const SolidColor masonry{ towerHaze(ambientColor(avenue.theme, colors(0xFF875B53))) };
        const FloatRect towerWall{ -8, k_top, 8, 0 };
        tower.fillRectangle(towerWall, masonry);
        drawSkylineCorner(tower, towerHaze, towerWall, (diskX - k_cupolaX) / k_towerScale);
        tower.fillRectangle({ -11, k_top, 11, k_top + 3 }, masonry);
        PixelPath cupola;
        cupola.moveTo(-9, k_top);
        cupola.quadTo({ -9, k_top - 7 }, { -3, k_top - 11 });
        cupola.lineTo(k_tip);
        cupola.lineTo(3, k_top - 11);
        cupola.quadTo({ 9, k_top - 7 }, { 9, k_top });
        cupola.close();
        tower.fillPath(cupola, masonry);
        drawRoofLight(tower, k_tip, towerHaze.glowing(colors.materials().roofLightColor),
            k_towerLightRadius / k_towerScale);
        for (int arch = -1; arch <= 1; ++arch)
        {
            const float center = arch * 4.0f;
            drawSpireWindow(tower, towerHaze, arch, { center - 1, k_top + 4, center + 1, k_top + 11 }, 1);
        }
        constexpr float k_petShopBackdropRoof{ -31.5f };
        const FloatRect backdrop{ 65, k_petShopBackdropRoof, 89, 0 };
        skyline.fillRectangle(backdrop, surface(colors(0xFFA87C6E)));
        drawSkylineCorner(skyline, haze, backdrop, diskX);
        skyline.fillRectangle({ 85.5f, k_petShopBackdropRoof, 89, 0 }, surface(colors(0xFF9F7469)));
        drawSkylineRooms(skyline, haze, {
            { 74, -29 }, { 82, -26.5f }, { 78, -21.5f }
        }, {
            { 76, -29 }, { 82, -24 }
        });
    }

    MoonReflection::MoonReflection(const Avenue& avenue)
        :
        light{ cityPalette(avenue.theme).sunGlow },
        mirrorDepth{ (avenue.horizon - sunPosition(avenue).y) / (avenue.height - avenue.horizon) }
    {
    }

    float reflectedMoonExposure(const float depth, const float offset, const float mirrorDepth)
    {
        constexpr float k_farReach{ .22f };
        constexpr float k_nearReach{ .42f };
        const float across = (offset - .5f) / .48f;
        const float along = (depth - mirrorDepth) / (depth < mirrorDepth ? k_farReach : k_nearReach);
        const float falloff = 1 - across * across - along * along;
        if (falloff <= 0)
        {
            return 0;
        }
        const float sheen = falloff * falloff;
        return sheen * (.82f + .29f * sheen);
    }

    float reflectedSkyExposure(const float depth, const float offset)
    {
        struct Reflection
        {
            FloatPoint center;
            FloatSize radii;
            float strength;
        };
        // Road coordinates keep the patches aligned with the lanes around the bend.
        constexpr Reflection k_reflections[] = {
            { { .43f, .235f }, { .54f, .20f }, .69f },
            { { -.33f, .31f }, { .34f, .23f }, .29f },
            { { -.68f, .55f }, { .23f, .28f }, .18f },
            { { .29f, .79f }, { .26f, .29f }, .36f },
            { { -.16f, .86f }, { .235f, .38f }, .59f },
            { { .57f, 1.02f }, { .18f, .32f }, .25f },
            { { -.34f, 1.14f }, { .16f, .32f }, .21f }
        };
        const FloatPoint point = { offset, depth };
        float exposure = 0;
        for (const Reflection& reflection : k_reflections)
        {
            if (std::abs(depth - reflection.center.y) >= reflection.radii.y)
            {
                continue;
            }
            const FloatPoint delta = (point - reflection.center) / reflection.radii;
            const float falloff = std::max(0.0f, 1 - delta.lengthSquared());
            exposure += reflection.strength * falloff * falloff;
        }
        if (exposure == 0)
        {
            return 0;
        }
        const float distance = 1 / (depth + .25f);
        const float streaks = lunarNoise({ offset * 13, distance * 6 });
        const float breaks = lunarNoise({ offset * 9, distance * 31 });
        const float wetness = std::clamp(.85f + .60f * streaks + .52f * breaks, 0.0f, 1.25f);
        return exposure * wetness * smoothStep(k_tunnelDepth, .16f, depth);
    }

    float MoonReflection::opacity(const float depth, const float offset) const
    {
        const float moon = reflectedMoonExposure(depth, offset, mirrorDepth);
        const float sky = reflectedSkyExposure(depth, offset);
        return light.opacity() * std::max(moon, sky);
    }

    void drawAsphalt(const Avenue& avenue, const SceneFrame& ground, const PixelPath& asphalt,
        const float leftOffset, const float rightOffset)
    {
        ground.fillPath(asphalt, avenue.asphaltGradient());
        const Matrix3x2 toPixels = ground.canvas.transform() * ground.toCanvas;
        const FloatRect bounds = asphalt.controlBounds().value_or(FloatRect{});
        const FloatRect area = FloatRect::intersection(toPixels.mapRect(bounds),
            ground.canvas.backend()->clipBounds());
        if (area.empty())
        {
            return;
        }

        const Matrix3x2 toStreet = toPixels.inverse();
        const float roadHeight = avenue.height - avenue.horizon;
        const Color aggregate = cityLighting(avenue.theme).street.asphaltLight;
        const MoonReflection moon{ avenue };
        const Color moonlight = moon.light.fullyOpaque();
        const bool hasReflection = !moon.light.isTransparent() && rightOffset > 0;
        const ScopedCanvasTransform pixels{ ground.canvas };
        ground.canvas.stagingDraw(area, [&](const PixelView view, const Matrix3x2&) {
            const IntRect clip = view.clippedPixels();
            spreadOverCores(clip.height(), [&](const int row) {
                const int y = clip.top + row;
                Color* pixel = view.scanLineAbs(IntPoint{ clip.left, y });
                for (int x = clip.left; x < clip.right; ++x, ++pixel)
                {
                    const FloatPoint point = toStreet.transform({ x + .5f, y + .5f });
                    if (point.y < bounds.top || point.y >= bounds.bottom)
                    {
                        continue;
                    }
                    const float depth = (point.y - avenue.horizon) / roadHeight;
                    const float offset = (point.x - avenue.roadCenterX(depth)) / (depth * avenue.roadHalfWidth);
                    if (offset < leftOffset || offset >= rightOffset)
                    {
                        continue;
                    }

                    const Color base = *pixel;
                    Color surface = base;
                    if (hasReflection)
                    {
                        const float opacity = moon.opacity(depth, offset);
                        if (opacity > 0)
                        {
                            surface = Color::between(base, moonlight, opacity);
                        }
                    }

                    // Sample the grain on the road so it keeps its position across zoom levels.
                    const float grain = lunarNoise({ offset * 180, 312 / depth });
                    const float patches = lunarNoise({ offset * 28, 76 / depth });
                    const float texture = .16f * grain + .10f * patches;
                    const float contrast = smoothStep(.08f, .40f, depth);
                    const Color tint = Color::between(base, texture > 0 ? aggregate : Color{ 0xFF000000 }, .30f);
                    const float coverage = texture > 0 ? .50f * texture : -2 * texture;
                    *pixel = Color::between(surface, tint, contrast * coverage);
                }
            });
        });
    }

    void drawRoadSurface(const Avenue& avenue)
    {
        PixelPath asphalt;
        avenue.addAsphalt(asphalt);
        drawAsphalt(avenue, avenue.frame, asphalt, -1, 1);
    }

    float skyHalfWidth(const Avenue& avenue)
    {
        // In a wide window the sky extends past the rooftops.
        return std::max(avenue.halfWidth, avenue.layoutWidth * .5f);
    }

    void drawNightStars(const Avenue& avenue, const float cycleTime, const float top)
    {
        const float halfWidth = skyHalfWidth(avenue);
        const FloatRect bounds{ -halfWidth, 0, halfWidth, avenue.height };
        SceneFrame sky = SceneFrame::FromBounds(avenue.frame.canvas, bounds);
        sky.toCanvas = avenue.frame.toCanvas * sky.toCanvas;
        const FloatRect visible = sky.visibleBounds().inflated(3 * sky.unit);
        const FloatPoint moon = sunPosition(avenue) - bounds.topLeft();
        if (top < moon.y && visible.top < moon.y && visible.bottom > top)
        {
            drawStars(sky, cycleTime, StarField{
                .count = 240,
                .top = top,
                .bottom = moon.y,
                .opacity = .42f,
                .bottomBrightness = .15f,
                .occluderCenter = moon,
                .occluderRadius = k_sunRadius
            });
        }
    }

    void drawSky(const Avenue& avenue)
    {
        const SceneFrame& sky = avenue.frame;
        const float height = avenue.height;
        const FloatPoint sun = sunPosition(avenue);
        const SceneTheme& palette = cityPalette(avenue.theme);
        const std::span<const GradientStop> stops = cityLighting(avenue.theme).skyGradient;
        const float halfWidth = skyHalfWidth(avenue);
        const FloatRect skyBounds = { -halfWidth, avenue.sceneryBounds.top, halfWidth, avenue.horizon };
        sky.fillRectangle(skyBounds, LinearGradient{ { 0, 0 }, { 0, height }, { stops.begin(), stops.end() } });
        if (!isMoonlit(avenue.theme))
        {
            sky.fillCircle(sun, k_sunRadius, SolidColor{ diskPaint(innerHalo(palette.sunGlow)) });
        }
    }

    void drawSkyHalo(const Avenue& avenue)
    {
        const float reach = cityLighting(avenue.theme).haloRadius;
        drawDiskHalo(avenue.frame, sunPosition(avenue), k_sunRadius, reach, cityPalette(avenue.theme).sunGlow);
    }

    void drawReflectedDisk(const SceneFrame& sky, const HighWireTheme theme, const FloatPoint center, const float radius)
    {
        const Color halo = cityPalette(theme).sunGlow;
        if (isMoonlit(theme))
        {
            drawMoonSurface(sky, center, radius, halo);
        }
        else
        {
            sky.fillCircle(center, radius, SolidColor{ diskPaint(innerHalo(halo)) });
        }
        drawDiskHalo(sky, center, radius, 42, halo);
    }

    constexpr auto k_moonDrawings = cityThemeTable([]<HighWireTheme theme>() {
        return drawMoonLayer<theme>;
    });

    Moon::Moon(const HighWireTheme theme, const float resolution)
        :
        m_surface{ k_moonDrawings[static_cast<std::size_t>(theme)], SceneLayer::Sampling::Bilinear, resolution }
    {
    }

    void Moon::prepare(const Avenue& avenue)
    {
        const SceneFrame moon = surfaceFrame(avenue);
        (void)m_surface.cacheOnDevice(moon);
    }

    void Moon::draw(const Avenue& avenue)
    {
        const FloatRect disk = FloatRect::FromCenter(sunPosition(avenue), FloatPoint{ k_sunRadius });
        if (isVisible(avenue.frame, disk))
        {
            m_surface.draw(surfaceFrame(avenue), {}, SceneLayer::ZoomDetail::Prepared);
        }
    }

    SceneFrame Moon::surfaceFrame(const Avenue& avenue)
    {
        const SceneFrame& frame = avenue.frame;
        const FloatRect disk = FloatRect::FromCenter(sunPosition(avenue), FloatPoint{ k_sunRadius });
        const float diameter = disk.width() * frame.toCanvas.getScaleFactor();
        const float side = std::exp2(.5f * std::ceil(2 * std::log2(diameter)));
        const FloatSize size = { side, side };
        m_surface.prepare(SceneParams::FromCanvas(frame.canvas, FloatRect::FromSize(size)));
        return {
            frame.canvas,
            side,
            side,
            1,
            frame.toCanvas * Matrix3x2::FromExtent({}, size, disk)
        };
    }

    CloudBanks::CloudBanks(const HighWireTheme theme)
        :
        m_layers{ cloudLayers(theme, std::make_index_sequence<std::size(k_cloudBanks)>{}) }
    {
    }

    void CloudBanks::draw(const Avenue& avenue, const double seconds)
    {
        constexpr float k_halfSpan{ 550 };
        // Leave room for the wisp tips in narrow views.
        const float scale = std::min(1.0f, avenue.halfWidth * .66f / k_halfSpan);
        const SceneFrame& frame = avenue.frame;
        // Keep the same pixels through small changes of camera scale.
        const float density = std::exp2(std::floor(std::log2(frame.toCanvas.getScaleFactor() * scale)));
        const FloatSize size = k_cloudBounds.dimensions() * density;
        const SceneParams params = SceneParams::FromCanvas(frame.canvas, FloatRect::FromSize(size));
        const Matrix3x2 layerToCloud = Matrix3x2::FromExtent({}, size, k_cloudBounds);
        for (std::size_t index = 0; index < m_layers.size(); ++index)
        {
            const CloudBank& bank = k_cloudBanks[index];
            const float across = fractionalPart((bank.x + seconds * bank.speed) / (2 * k_halfSpan) + .5);
            const float x = (2 * across - 1) * k_halfSpan;
            const float opacity = 1 - smoothStep(300, k_halfSpan, std::abs(x));
            // Measure the roof at the starting position so the cloud travels level.
            const float y = skylineY(avenue, bank.x * scale) - bank.heightAboveRoof;
            const SceneFrame cloud = frame.within(Matrix3x2::Translation(x * scale, y) * Matrix3x2::Scale(scale * bank.size));
            if (opacity <= 0 || !isVisible(cloud, k_cloudBounds))
            {
                continue;
            }
            SceneLayer& layer = m_layers[index];
            layer.prepare(params);
            const SceneFrame drawing = {
                frame.canvas,
                size.x,
                size.y,
                1,
                cloud.toCanvas * layerToCloud
            };
            // Limit the opacity layer to the bank as it fades at either end of its path.
            std::optional<ScopedCanvasClip> clip;
            if (opacity < 1)
            {
                clip.emplace(frame.canvas, cloud.toCanvas.mapRect(k_cloudBounds).inflated(2));
            }
            const ScopedCanvasOpacity fade{ frame.canvas, opacity };
            layer.draw(drawing, {}, SceneLayer::ZoomDetail::Prepared);
        }
    }
}
