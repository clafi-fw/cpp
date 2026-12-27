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

    CitySky skyColors(const HighWireTheme theme)
    {
        switch (theme)
        {
        case HighWireTheme::Sunset:
            return { 0xFFEAA289, 0xFFF8A665, 0xFFC98A79, 0xFF665261, 0xFFFFE4A1, 0xD8FFEBAB, 0x1ABC8491 };
        case HighWireTheme::Night:
            return { 0xFF172346, 0xFF334972, 0xFF667493, 0xFF252E49, 0xFFB7CCE2, 0x9DB9D9F0, 0x201A2444 };
        case HighWireTheme::Dawn:
            return { 0xFF9D78B6, 0xFFEFB292, 0xFFD7989F, 0xFF9B7596, 0xFFFFD1AE, 0xFFFFE5B6, 0x37CD75A6 };
        case HighWireTheme::Midday:
            return { 0xFF238EC2, 0xFFAFDDE7, 0xFFF4E7C6, 0xFF819EB0, 0xFFFFFCD9, 0xD0FFFFEF, 0x42CBEAFF };
        case HighWireTheme::Twilight:
            return { k_twilightUpperSky, 0xFF943F84, 0xFFE3726C, 0xFF512C66,
                0xFFEBBAC6, 0xBDFFC0CF, 0x352D256D };
        case HighWireTheme::Snowfall:
            return { 0xFF5D7999, 0xFFB6CBD6, 0xFFB0C7D3, 0xFF78899D, 0xBEE8F8FF, 0x88F9FFFF, 0x3891A6C3 };
        }
        noReach("Unknown city sky");
    }

    void drawSunOrMoon(const Avenue& avenue)
    {
        const SceneFrame& frame = avenue.frame;
        const FloatPoint sun = sunPosition(avenue);
        const SceneTheme& palette = cityPalette(avenue.theme);
        const CitySky colors = skyColors(avenue.theme);
        frame.fillCircle(sun, k_sunRadius, LinearGradient::Simple(
            { 0, sun.y - k_sunRadius }, { 0, sun.y + k_sunRadius },
            palette.sunDisk, colors.diskBottom));
        if (isMoonlit(avenue.theme) && isVisible(frame, FloatRect::FromCenter(sun, FloatPoint{ k_sunRadius })))
        {
            constexpr float k_moonDrawingRadius{ 34 };
            const SceneFrame moon = frame.within(Matrix3x2::Translation(sun)
                * Matrix3x2::Scale(k_sunRadius / k_moonDrawingRadius));
            PixelPath maria;
            maria.moveTo(-26, -8);
            maria.cubicTo({ -26, -16 }, { -17, -23 }, { -12, -20 });
            maria.quadTo({ -9, -23 }, { -5, -17 });
            maria.cubicTo({ -5, -12 }, { -9, -9 }, { -7, -5 });
            maria.quadTo({ -2, -2 }, { -5, 3 });
            maria.cubicTo({ -9, 6 }, { -9, 14 }, { -16, 13 });
            maria.quadTo({ -23, 9 }, { -22, 3 });
            maria.quadTo({ -29, -1 }, { -26, -8 });
            maria.close();
            maria.moveTo(1, -14);
            maria.cubicTo({ 2, -19 }, { 10, -20 }, { 12, -16 });
            maria.quadTo({ 13, -11 }, { 18, -9 });
            maria.cubicTo({ 23, -5 }, { 18, 1 }, { 13, -2 });
            maria.quadTo({ 8, -3 }, { 8, -7 });
            maria.quadTo({ 0, -6 }, { 1, -14 });
            maria.close();
            moon.fillPath(maria, LinearGradient::Simple({ -22, -18 }, { 10, 15 }, 0x327B92AA, 0x127B92AA));
            for (int crater = 0; crater < 24; ++crater)
            {
                const float angle = k_2Pi * pseudoRandom(crater, 74);
                const float distance = 31 * std::sqrt(pseudoRandom(crater, 57));
                const float radius = .55f + 1.65f * pseudoRandom(crater, 36);
                const FloatPoint center = pointOnCircle({}, distance, angle);
                moon.fillEllipse(center, radius, .78f * radius, SolidColor{ 0x2574839E });
            }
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
        const CitySky colors = skyColors(theme);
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
    // Both rows end at the stepped towers above the music and ice cream shops.
    constexpr std::array<int, 2> k_eastEnd{ 9, 5 };
    constexpr float k_eastWall{ 125 };
    constexpr std::array<float, 2> k_skylineDepths{ .018f, .036f };
    constexpr float k_skylineTowerDepth{ .065f };
    constexpr float k_cupolaX{ -90 };
    constexpr Color k_farSkylineStone{ 0xFF92645D };
    constexpr Color k_nearSkylineStone{ 0xFF785353 };
    constexpr Color k_skylineAmberWindow{ 0xFFD5A783 };
    constexpr Color k_skylineGoldWindow{ 0xFFE6BE91 };
    constexpr float k_distantRoofLightRadius{ .34f };
    constexpr float k_towerLightRadius{ .54f };
    constexpr std::array k_spireWindowLights{ k_opticianWindowLight, k_iceCreamWindowLight, k_recordShopWindowLight };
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
        if (layer == 0 && lot == 0)
        {
            // Draw the four lots behind the optician as one silhouette to avoid seams at the setbacks.
            constexpr FloatPoint k_roofline[] = {
                { 0, -12 }, { 6, -12 }, { 6, -20.5f }, { 8.5f, -20.5f }, { 8.5f, -24.5f },
                { 16, -24.5f }, { 16, -20.5f }, { 20, -20.5f }, { 20, -16.5f }, { 25.5f, -16.5f },
                { 25.5f, -12 }, { 33, -12 }, { 33, -18 }, { 44, -18 }
            };
            roofs.moveTo(0, bottom);
            for (const FloatPoint corner : k_roofline)
            {
                roofs.lineTo(corner.x, horizon + corner.y);
            }
            roofs.lineTo(4 * k_skylineSpacing[0], bottom);
            roofs.close();
            return;
        }
        constexpr int k_westLot{ -5 };
        const float spacing = k_skylineSpacing[layer];
        const float x = lot * spacing;
        const bool behindCafe = layer == 1 && lot == -4;
        // The west roof stays flat. Its spire belongs to the far skyline between the two stepped roofs.
        const bool behindMusic = layer == 0 && lot == 8;
        const int roofLot = behindMusic ? k_westLot : lot;
        const float lift = behindCafe ? 34.0f : distantRoofLift(layer, roofLot);
        const float top = behindMusic ? horizon - 42 : horizon + layer * 6 - lift;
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
            PathDrawLayer::OuterGlow(light.withOpacity(k_windowGlowOpacity), reach, StrokeCap::Round, GlowFalloff::Smooth),
            PathDrawLayer::Fill(light)
        });
    }

    void drawSpireWindow(const SceneFrame& frame, const HighWireTheme theme, const AtmosphericHaze& haze,
        const int bay, const FloatRect& pane, const float radius = 0)
    {
        const Color light = shopWindowLight(theme, k_spireWindowLights[bay + 1]);
        PixelPath glass;
        glass.drawRoundedRect(pane, radius, radius);
        drawSkylineGlass(frame, glass, haze.glowing(light), .65f * pane.width());
    }

    void drawSkylineRoofs(const SceneFrame& frame, const HighWireTheme theme, const AtmosphericHaze& haze,
        const SkylineRoofs& roofs, const SolidColor masonry, const float lightRadius = k_distantRoofLightRadius)
    {
        frame.fillPath(roofs.silhouette, masonry);
        const Color emission = haze.glowing(k_roofLightColor);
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
                drawSpireWindow(frame, theme, haze, bay, { center - halfPane, head, center + halfPane, sill });
            }
        }
    }

    void drawSkylineWindows(const SceneFrame& frame, const AtmosphericHaze& haze, const float paneHeight,
        const PixelPath& amber, const PixelPath& gold)
    {
        const float reach = k_windowGlowShare * paneHeight;
        drawSkylineGlass(frame, amber, haze.glowing(k_skylineAmberWindow), reach);
        drawSkylineGlass(frame, gold, haze.glowing(k_skylineGoldWindow), reach);
    }

    using RoomCenters = std::initializer_list<FloatPoint>;

    void drawSkylineRooms(const SceneFrame& skyline, const AtmosphericHaze& haze,
        const RoomCenters amberRooms, const RoomCenters goldRooms)
    {
        constexpr FloatPoint k_halfPane{ .36f, .5f };
        const auto panes = [&](const RoomCenters rooms) {
            PixelPath path;
            for (const FloatPoint center : rooms)
            {
                path.addRect(FloatRect::FromCenter(center, k_halfPane));
            }
            return path;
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
        // Extend the walls under the cross street so camera sway cannot open a gap at the curb.
        const float base = trackY + story;
        const AtmosphericHaze haze = avenue.streetHaze(k_skylineTowerDepth);
        const float offset = avenue.roadCenterX(k_tunnelDepth) - (k_left + k_distantSpireCenter * k_width);
        const SceneFrame block = avenue.frame.within(Matrix3x2::Translation(offset, 0));
        const auto stone = [&](const Color color) {
            return SolidColor{ haze(ambientColor(avenue.theme, color)) };
        };
        SkylineRoofs roofs;
        addDistantRoof(roofs, k_skylineTowerLayer, k_skylineTowerLot, roofBase, base);
        drawSkylineRoofs(block, avenue.theme, haze, roofs, stone(k_nearSkylineStone), k_towerLightRadius);
        const SolidColor unlit = stone(0xFF423545);
        PixelPath amber;
        PixelPath gold;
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
                    const float light = pseudoRandom(seed + floor * bays + bay, 8.0f);
                    const FloatRect pane = { center - .22f * k_bayWidth, head,
                        center + .22f * k_bayWidth, head + k_paneHeightShare * story };
                    if (light < .45f)
                    {
                        block.fillRectangle(pane, unlit);
                    }
                    else
                    {
                        PixelPath& panes = light < .80f ? amber : gold;
                        panes.addRect(pane);
                    }
                }
            }
        };
        const auto neighbor = [&](const float left, const int floors, const Color wall, const int seed) {
            const float roof = trackY - floors * story;
            block.fillRectangle({ left, roof, left + k_sideWidth, base }, stone(wall));
            windows(left, floors, k_sideBays, seed);
            return FloatPoint{ left + k_sideWidth * .5f, roof };
        };
        const FloatPoint leftRoof = neighbor(k_left - k_sideWidth, towerFloors - 3, 0xFF674D54, 100);
        const FloatPoint rightRoof = neighbor(k_left + k_width, towerFloors - 4, 0xFF8F6557, 200);
        const FloatPoint entrance{ k_left + k_width * .5f, trackY };
        drawSkylineSigns(block, leftRoof, rightRoof, entrance, k_sideWidth * .68f, unlit.color, haze);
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
        const SolidColor steel{ haze(ambientColor(theme, 0xFF493C44)) };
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
        drawRoofLight(crane, k_peak, haze.glowing(k_roofLightColor), k_distantRoofLightRadius);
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
        // The site is beyond both rows of roofs, in the gap beside the music shop.
        AtmosphericHaze haze = avenue.streetHaze(.012f);
        haze.air = Color::between(haze.air, skyColors(avenue.theme).horizon, .23f);
        const SceneFrame crane = skyline.within(Matrix3x2::Translation(37, -37) * Matrix3x2::Scale(-.5f, .5f));
        drawTowerCrane(crane, avenue.theme, haze, 25, 16);

        const SolidColor concrete{ haze(ambientColor(avenue.theme, k_farSkylineStone)) };
        skyline.fillRectangle({ 29, -26, 31.5f, 0 }, concrete);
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
        const Color workLight = haze.glowing(k_skylineAmberWindow);
        for (const FloatPoint lamp : { FloatPoint{ 28, -23 }, FloatPoint{ 22, -20.25f } })
        {
            skyline.drawGlow(lamp, 1.25f, workLight.withOpacity(.40f));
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
        const auto drawRow = [&](const std::span<const FloatPoint> roofline, const Color stone, const AtmosphericHaze& haze) {
            PixelPath row;
            row.moveTo(roofline.front().x, 0);
            for (const FloatPoint corner : roofline)
            {
                row.lineTo(corner);
            }
            row.lineTo(roofline.back().x, 0);
            row.close();
            skyline.fillPath(row, SolidColor{ haze(ambientColor(avenue.theme, stone)) });
        };
        const AtmosphericHaze far = avenue.streetHaze(k_skylineDepths.front());
        const AtmosphericHaze near = avenue.streetHaze(k_skylineDepths.back());
        drawRow(k_farRoofline, k_farSkylineStone, far);
        const Color stone = ambientColor(avenue.theme, Color::between(k_farSkylineStone, k_nearSkylineStone, .5f));
        skyline.fillRectangle({ -478, -88, -471, -60 }, SolidColor{ far(stone) });
        const Color roofLight = far.glowing(k_roofLightColor);
        drawRoofCornerLights(skyline, -485, -475, -95, roofLight);
        // Inset the right lamp to keep it clear of the mast brace.
        drawRoofCornerLights(skyline, -449, -432, -77, roofLight);
        drawRoofCornerLights(skyline, -409, -394, -82, roofLight);
        drawSkylineRooms(skyline, far, {
            { -483, -92 }, { -481, -92 }, { -475, -82 }, { -485, -74 }, { -439, -74 }, { -399, -76 }
        }, {
            { -479, -85 }, { -475, -79 }, { -483, -74 }, { -437, -74 }, { -405, -79 }, { -399, -73 }
        });
        drawRow(k_nearRoofline, k_nearSkylineStone, near);
        drawSkylineRooms(skyline, near, { { -418, -59 }, { -410, -56 } }, { { -416, -59 } });
        const auto drawWindow = [&](const float lintel, const Color light) {
            const Color glass = shopWindowLight(avenue.theme, light);
            skyline.fillRectangle({ -462, lintel, -447, lintel + 1.1f }, SolidColor{ near.glowing(glass) });
        };
        drawWindow(-65, k_opticianWindowLight);
        drawWindow(-60.5f, k_iceCreamWindowLight);
        drawWindow(-56, k_recordShopWindowLight);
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
        const auto surface = [&](const Color color) {
            return SolidColor{ haze(ambientColor(avenue.theme, color)) };
        };
        // Carry the east wall behind the avenue eaves above the ice cream sign.
        constexpr float k_eastRoof{ -42.5f };
        skyline.fillRectangle({ 108.2f, k_eastRoof, k_eastWall, 0 }, surface(0xFFC49780));
        skyline.fillRectangle({ 117, k_eastRoof, k_eastWall, 0 }, surface(0xFFB98D79));
        for (const float x : { 110.0f, 112.5f, 115.0f })
        {
            skyline.fillRectangle({ x, k_eastRoof + 1.5f, x + .60f, 0 }, surface(0xFFBC907C));
        }
        skyline.fillRectangle({ 98.5f, -36.5f, 111.7f, 0 }, surface(0xFFB98C78));
        skyline.fillRectangle({ 109.6f, -36.5f, 111.7f, 0 }, surface(0xFFAE8170));
        for (float lintel = -34.2f; lintel < -1; lintel += 3.6f)
        {
            skyline.fillRectangle({ 99.6f, lintel, 108.8f, lintel + .8f }, surface(0xFFC69981));
        }
        const Color roofLight = haze.glowing(k_roofLightColor);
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
            const Color stone = ambientColor(avenue.theme, layer == 0 ? k_farSkylineStone : k_nearSkylineStone);
            const AtmosphericHaze layerHaze = avenue.streetHaze(k_skylineDepths[layer]);
            const SolidColor masonry{ layerHaze(stone) };
            SkylineRoofs roofs;
            for (int i = first; i < pastLast; ++i)
            {
                if (layer == k_skylineTowerLayer && i == k_skylineTowerLot)
                {
                    // Overlap the far wall so the sky cannot show through the joint beside the 24.
                    roofs.silhouette.addRect({ i * spacing - 2, avenue.horizon - 15, (i + 1) * spacing, base + 9 });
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
                    drawSkylineRoofs(avenue.frame, avenue.theme, layerHaze, roofs, masonry);
                    roofs.silhouette.clear();
                    roofs.spires.clear();
                }
            }
            if (layer == 0)
            {
                drawRoofCornerLights(skyline, 8.5f, 16, -24.5f, layerHaze.glowing(k_roofLightColor));
                drawSkylineRooms(skyline, layerHaze, {
                    { 11, -22.25f }, { 7.5f, -18.5f }, { 16.25f, -16.25f }, { 21.5f, -14 },
                    { 36, -15.5f }, { 90.5f, -39.5f }, { 96.5f, -34.5f }, { 92.5f, -29.5f }
                }, {
                    { 12.75f, -22.25f }, { 16.25f, -18.5f }, { 40, -13 },
                    { 92.5f, -39.5f }, { 96.5f, -37 }, { 90.5f, -32 }
                });
            }
            else
            {
                drawRoofCornerLights(skyline, -72, -54, -28, layerHaze.glowing(k_roofLightColor));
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
        const SolidColor masonry{ towerHaze(ambientColor(avenue.theme, 0xFF875B53)) };
        tower.fillRectangle({ -8, k_top, 8, 0 }, masonry);
        tower.fillRectangle({ -11, k_top, 11, k_top + 3 }, masonry);
        PixelPath cupola;
        cupola.moveTo(-9, k_top);
        cupola.quadTo({ -9, k_top - 7 }, { -3, k_top - 11 });
        cupola.lineTo(k_tip);
        cupola.lineTo(3, k_top - 11);
        cupola.quadTo({ 9, k_top - 7 }, { 9, k_top });
        cupola.close();
        tower.fillPath(cupola, masonry);
        drawRoofLight(tower, k_tip, towerHaze.glowing(k_roofLightColor), k_towerLightRadius / k_towerScale);
        for (int arch = -1; arch <= 1; ++arch)
        {
            const float center = arch * 4.0f;
            drawSpireWindow(tower, avenue.theme, towerHaze, arch, { center - 1, k_top + 4, center + 1, k_top + 11 }, 1);
        }
        constexpr float k_musicBackdropRoof{ -31.5f };
        skyline.fillRectangle({ 65, k_musicBackdropRoof, 89, 0 }, surface(0xFFA87C6E));
        skyline.fillRectangle({ 85.5f, k_musicBackdropRoof, 89, 0 }, surface(0xFF9F7469));
        drawSkylineRooms(skyline, haze, {
            { 74, -29 }, { 82, -26.5f }, { 78, -21.5f }
        }, {
            { 76, -29 }, { 82, -24 }
        });
    }

    void drawRoadSurface(const Avenue& avenue, const float nearDepth)
    {
        // The narrow strip between the skyline and the tunnel is visible through the bridge.
        const float tunnelY = avenue.roadPoint(k_tunnelDepth, 0).y + 4 / avenue.scale;
        const Color pavement = avenue.streetHaze(avenue.tunnelBackDepth())(ambientColor(avenue.theme, 0xFFB98B76));
        avenue.frame.fillRectangle({ k_cupolaX, avenue.horizon, k_eastWall, tunnelY }, SolidColor{ pavement });
        PixelPath asphalt;
        avenue.addAsphalt(asphalt, nearDepth);
        avenue.frame.fillPath(asphalt, avenue.asphaltGradient());
    }

    // The opening view starts about 15% down the avenue. Keep the sky fixed there through pans and zooms.
    constexpr float k_nightSkyTop{ .15f };

    void drawNightStars(const Avenue& avenue, const float cycleTime)
    {
        const FloatRect bounds{ -avenue.halfWidth, 0, avenue.halfWidth, avenue.height };
        SceneFrame sky = SceneFrame::FromBounds(avenue.frame.canvas, bounds);
        sky.toCanvas = avenue.frame.toCanvas * sky.toCanvas;
        const FloatRect visible = sky.visibleBounds().inflated(3 * sky.unit);
        const float top = k_nightSkyTop * avenue.height;
        const float bottom = .63f * avenue.height;
        // Continue the field above the opening view at the same density.
        if (visible.top < top && visible.bottom > 0)
        {
            drawStars(sky, cycleTime, StarField{
                .count = 75,
                .bottom = top,
                .drift = { .5f, .5f }
            });
        }
        if (visible.top < bottom && visible.bottom > top)
        {
            drawStars(sky, cycleTime, StarField{
                .count = 240,
                .top = top,
                .bottom = bottom,
                .bottomBrightness = .15f,
                .occluderCenter = sunPosition(avenue) - bounds.topLeft(),
                .occluderRadius = k_sunRadius
            });
        }
    }

    float skyBottom(const Avenue& avenue)
    {
        // Overlap the moving horizon by one pixel of the sky preview.
        const float travel = maxCameraTravel({ avenue.layoutWidth, avenue.height }) * k_cameraTravelScale;
        return avenue.horizon + travel * k_viewFraction * k_cityParallax * k_horizonParallax + 8 / avenue.scale;
    }

    void drawSky(const Avenue& avenue)
    {
        const SceneFrame& sky = avenue.frame;
        const float height = avenue.height;
        const FloatPoint sun = sunPosition(avenue);
        const SceneTheme& palette = cityPalette(avenue.theme);
        const CitySky colors = skyColors(avenue.theme);
        const auto fillSky = [&](const LinearGradient& paint) {
            FloatRect upper = avenue.sceneryBounds;
            upper.bottom = skyBottom(avenue);
            sky.fillRectangle(upper, paint);
            // A wide view can look past the outside walls on either side of the city.
            const float margin = 8 / avenue.scale + maxCameraTravel({ avenue.layoutWidth, height }) * k_viewFraction;
            forEachBuilding(avenue, k_buildingLayerEdges[k_buildingDepths.size() - 1],
                std::numeric_limits<float>::infinity(), [&](const Building& building) {
                    if (!building.isLastInRow())
                    {
                        return;
                    }
                    const float edge = building.wallPoint(avenue, building.front, 0, building.faceWidth).x;
                    FloatRect side = avenue.sceneryBounds;
                    side.top = upper.bottom - 8 / avenue.scale;
                    if (building.side < 0)
                    {
                        side.right = edge + margin;
                    }
                    else
                    {
                        side.left = edge - margin;
                    }
                    if (!side.empty() && isVisible(sky, side))
                    {
                        sky.fillRectangle(side, paint);
                    }
                });
        };
        if (isMoonlit(avenue.theme))
        {
            fillSky(LinearGradient{ { 0, 0 }, { 0, height }, {
                { 0, palette.skyTop }, { k_nightSkyTop, palette.skyTop },
                { .32f, colors.upper }, { .50f, colors.lower },
                { .65f, colors.horizon }, { 1, colors.base }
            } });
            sky.drawGlow(sun, k_moonHaloRadius, palette.sunGlow);
            sky.drawGlow(sun, 61, colors.innerGlow);
        }
        else
        {
            fillSky(LinearGradient{ { 0, 0 }, { 0, height }, {
                { 0, palette.skyTop }, { .19f, colors.upper }, { .405f, palette.skyBottom },
                { .55f, colors.lower }, { .70f, colors.horizon }, { 1, colors.base }
            } });
            sky.drawGlow(sun, 205, palette.sunGlow, 0.78f);
            sky.drawGlow(sun, 96, colors.innerGlow);
        }
        drawSunOrMoon(avenue);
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
