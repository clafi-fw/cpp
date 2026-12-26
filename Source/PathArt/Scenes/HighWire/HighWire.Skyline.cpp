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
            return { 0xFFC3A0D4, 0xFFFFD6AF, 0xFFEDB5B1, 0xFF9B7596, 0xFFFFD1AE, 0xFFFFE5B6, 0x37CD75A6 };
        case HighWireTheme::Midday:
            return { 0xFF3EB5E3, 0xFFD8F6F5, 0xFFFFF2CC, 0xFF819EB0, 0xFFFFFCD9, 0xD0FFFFEF, 0x42CBEAFF };
        case HighWireTheme::Twilight:
            return { 0xFF563685, 0xFFB6559E, 0xFFFF927B, 0xFF512C66, 0xFFFCC7D4, 0xBDFFC0CF, 0x352D256D };
        case HighWireTheme::Snowfall:
            return { 0xFF819FBA, 0xFFDAE4E7, 0xFFCEDDE1, 0xFF78899D, 0xBEE8F8FF, 0x88F9FFFF, 0x3891A6C3 };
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
    };

    constexpr CloudBank k_cloudBanks[] = {
        { -440, 48, 1.2f }, { -294, 100, 1.2f }, { -207, 60, 1.0f },
        { -126, 174, 1.4f }, { -38, 60, 1.0f }, { 68, 16, .9f },
        { 159, 147, 1.4f }, { 266, 20, 1.0f }, { 374, 134, 1.4f }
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
    constexpr std::array<float, 2> k_skylineDepths{ .018f, .036f };
    constexpr Color k_farSkylineStone{ 0xFF92645D };
    constexpr Color k_nearSkylineStone{ 0xFF785353 };
    constexpr Color k_skylineAmberWindow{ 0xFFD5A783 };
    constexpr Color k_skylineGoldWindow{ 0xFFE6BE91 };
    constexpr int k_skylineTowerLayer{ 1 };
    constexpr int k_skylineTowerLot{ 0 };
    constexpr float k_distantSpireCenter{ .475f };

    float distantRoofLift(const int layer, const int lot)
    {
        const int index = lot + 1500 * (layer + 1);
        return 6 + (17 + 11 * layer) * pseudoRandom(index, 1.8f);
    }

    void addDistantRoof(PixelPath& roofs, const int layer, const int lot, const float horizon, const float bottom,
        const bool allowSpire = true)
    {
        if (layer == 0 && ((lot >= 1 && lot <= 3) || lot == 7 || lot == 9))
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
        addQuad(roofs, at(0, top), at(1, top), at(1, bottom), at(0, bottom));
        const bool isFlat = behindCafe || (layer == 0 && lot == k_westLot) || (layer == 1 && lot == 1);
        const int index = roofLot + 1500 * (layer + 1);
        if (allowSpire && !isFlat && pseudoRandom(index, 4.0f) > 0.62f)
        {
            const float shoulderY = top - lift * 0.28f;
            roofs.moveTo(at(k_distantSpireCenter - 0.285f, top));
            roofs.lineTo(at(k_distantSpireCenter - 0.12f, shoulderY));
            roofs.lineTo(at(k_distantSpireCenter - 0.045f, shoulderY));
            roofs.lineTo(at(k_distantSpireCenter, top - lift * 0.64f));
            roofs.lineTo(at(k_distantSpireCenter + 0.045f, shoulderY));
            roofs.lineTo(at(k_distantSpireCenter + 0.12f, shoulderY));
            roofs.lineTo(at(k_distantSpireCenter + 0.285f, top));
            roofs.close();
        }
    }

    void drawSkylineWindows(const SceneFrame& frame, const AvenueHaze& haze, const float paneHeight,
        const PixelPath& amber, const PixelPath& gold)
    {
        const float reach = k_windowGlowShare * paneHeight;
        const auto draw = [&](const PixelPath& panes, const Color light) {
            const PathDrawLayer spill = PathDrawLayer::OuterGlow(light.withOpacity(k_windowGlowOpacity),
                reach, StrokeCap::Round, GlowFalloff::Smooth);
            frame.drawPath(panes, { spill, PathDrawLayer::Fill(light) });
        };
        draw(amber, haze.glowing(k_skylineAmberWindow));
        draw(gold, haze.glowing(k_skylineGoldWindow));
    }

    void drawSteppedBuildingWindows(const SceneFrame& skyline, const AvenueHaze& haze)
    {
        constexpr FloatPoint k_halfPane{ .36f, .5f };
        PixelPath amber;
        PixelPath gold;
        amber.addRect(FloatRect::FromCenter({ 11, -22.25f }, k_halfPane));
        gold.addRect(FloatRect::FromCenter({ 12.75f, -22.25f }, k_halfPane));
        amber.addRect(FloatRect::FromCenter({ 7.5f, -18.5f }, k_halfPane));
        gold.addRect(FloatRect::FromCenter({ 16.25f, -18.5f }, k_halfPane));
        amber.addRect(FloatRect::FromCenter({ 16.25f, -16.25f }, k_halfPane));
        amber.addRect(FloatRect::FromCenter({ 21.5f, -14 }, k_halfPane));
        drawSkylineWindows(skyline, haze, 2 * k_halfPane.y, amber, gold);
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
        const AvenueHaze haze = avenue.streetHaze(k_skylineDepths[k_skylineTowerLayer]);
        const float offset = avenue.roadCenterX(k_tunnelDepth) - (k_left + k_distantSpireCenter * k_width);
        const SceneFrame block = avenue.frame.within(Matrix3x2::Translation(offset, 0));
        const auto stone = [&](const Color color) {
            return SolidColor{ haze(ambientColor(avenue.theme, color)) };
        };
        PixelPath silhouette;
        addDistantRoof(silhouette, k_skylineTowerLayer, k_skylineTowerLot, roofBase, base);
        block.fillPath(silhouette, stone(k_nearSkylineStone));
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
        for (int bay = -1; bay <= 1; ++bay)
        {
            const float center = k_left + (k_distantSpireCenter + .065f * bay) * k_width;
            const float head = top - (bay == 0 ? .20f : .15f) * lift;
            const float sill = top - .055f * lift;
            amber.addRect({ center - .21f, head, center + .21f, sill });
        }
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
        const auto drawRow = [&](const std::span<const FloatPoint> roofline, const Color stone, const AvenueHaze& haze) {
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
        const AvenueHaze far = avenue.streetHaze(k_skylineDepths.front());
        const AvenueHaze near = avenue.streetHaze(k_skylineDepths.back());
        drawRow(k_farRoofline, k_farSkylineStone, far);
        const Color stone = ambientColor(avenue.theme, Color::between(k_farSkylineStone, k_nearSkylineStone, .5f));
        skyline.fillRectangle({ -478, -88, -471, -60 }, SolidColor{ far(stone) });
        drawRow(k_nearRoofline, k_nearSkylineStone, near);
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
        const SceneFrame skyline = avenue.frame.within(Matrix3x2::Translation(0, avenue.horizon));
        const SceneFrame west = skyline.within(Matrix3x2::Translation(107, -23.32f + avenue.westSkylineOffset())
            * Matrix3x2::Scale(.90f));
        drawWestSkyline(west, avenue);
        const AvenueHaze haze = avenue.streetHaze(k_skylineDepths.back());
        const auto surface = [&](const Color color) {
            return SolidColor{ haze(ambientColor(avenue.theme, color)) };
        };
        // Carry the east wall behind the avenue eaves above the ice cream sign.
        constexpr float k_eastRoof{ -42.5f };
        skyline.fillRectangle({ 108.2f, k_eastRoof, 125, 0 }, surface(0xFFC49780));
        skyline.fillRectangle({ 117, k_eastRoof, 125, 0 }, surface(0xFFB98D79));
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
        const float bridgeX = avenue.roadCenterX(k_tunnelDepth);
        const float opening = k_buildingOffset * avenue.roadHalfWidth * k_tunnelDepth;
        for (int layer = 0; layer < std::ssize(k_skylineSpacing); ++layer)
        {
            const float spacing = k_skylineSpacing[layer];
            const int count = static_cast<int>(std::floor(avenue.halfWidth / spacing));
            const int first = std::max(-count, static_cast<int>(std::floor(avenue.sceneryBounds.left / spacing)));
            const int pastLast = std::min(count, static_cast<int>(std::ceil(avenue.sceneryBounds.right / spacing)));
            const float base = avenue.horizon + layer * 6;
            const Color stone = ambientColor(avenue.theme, layer == 0 ? k_farSkylineStone : k_nearSkylineStone);
            const AvenueHaze layerHaze = avenue.streetHaze(k_skylineDepths[layer]);
            const SolidColor masonry{ layerHaze(stone) };
            PixelPath roofs;
            for (int i = first; i < pastLast; ++i)
            {
                if (layer == k_skylineTowerLayer && i == k_skylineTowerLot)
                {
                    // Overlap the far wall so the sky cannot show through the joint beside the 24.
                    roofs.addRect({ i * spacing - 2, avenue.horizon - 15, (i + 1) * spacing, base + 9 });
                }
                else
                {
                    const float spireX = (i + k_distantSpireCenter) * spacing;
                    addDistantRoof(roofs, layer, i, avenue.horizon, base + 9, std::abs(spireX - bridgeX) > opening);
                }
                // Bounded paths keep the skyline within the rasterizer's scanline edge limit on wide views.
                if ((i - first + 1) % 96 == 0 || i + 1 == pastLast)
                {
                    avenue.frame.fillPath(roofs, masonry);
                    roofs.clear();
                }
            }
            if (layer == 0)
            {
                drawSteppedBuildingWindows(skyline, layerHaze);
            }
        }
        const SceneFrame tower = avenue.frame.within(Matrix3x2::Translation(-90, avenue.horizon)
            * Matrix3x2::Scale(.70f));
        constexpr float k_top{ -65 };
        const SolidColor masonry = surface(0xFF875B53);
        tower.fillRectangle({ -8, k_top, 8, 0 }, masonry);
        tower.fillRectangle({ -11, k_top, 11, k_top + 3 }, masonry);
        PixelPath cupola;
        cupola.moveTo(-9, k_top);
        cupola.quadTo({ -9, k_top - 7 }, { -3, k_top - 11 });
        cupola.lineTo(0, k_top - 21);
        cupola.lineTo(3, k_top - 11);
        cupola.quadTo({ 9, k_top - 7 }, { 9, k_top });
        cupola.close();
        tower.fillPath(cupola, masonry);
        for (int arch = -1; arch <= 1; ++arch)
        {
            tower.fillRoundedRectangle({ arch * 4.0f - 1, k_top + 4, arch * 4.0f + 1, k_top + 11 },
                1, surface(0xFFA37D71));
        }
        constexpr float k_musicBackdropRoof{ -31.5f };
        skyline.fillRectangle({ 65, k_musicBackdropRoof, 89, 0 }, surface(0xFFA87C6E));
        skyline.fillRectangle({ 85.5f, k_musicBackdropRoof, 89, 0 }, surface(0xFF9F7469));
    }

    void drawRoadSurface(const Avenue& avenue)
    {
        const float base = avenue.horizon;
        const float height = avenue.height;
        const float road = avenue.roadHalfWidth;
        const float padding = maxCameraTravel({ 2 * avenue.halfWidth, height }) * k_viewFraction;
        const float bottom = std::max(height, avenue.sceneryBounds.bottom) + padding;
        const float bottomDepth = (bottom - base) / (height - base);
        const float halfAsphalt = road + padding + road * padding / (height - base);
        avenue.frame.fillRectangle({ -avenue.halfWidth, base, avenue.halfWidth, bottom },
            avenue.pavementGradient(0xFFB98B76, 0xFF201D2A));
        const float backDepth = avenue.tunnelBackDepth();
        PixelPath asphalt;
        avenue.addRoadStrip(asphalt, backDepth, bottomDepth, { -halfAsphalt, 0 }, { halfAsphalt, 0 });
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

    void drawSky(const Avenue& avenue)
    {
        const SceneFrame& sky = avenue.frame;
        const float height = avenue.height;
        const FloatPoint sun = sunPosition(avenue);
        const SceneTheme& palette = cityPalette(avenue.theme);
        const CitySky colors = skyColors(avenue.theme);
        if (isMoonlit(avenue.theme))
        {
            sky.fillRectangle(avenue.sceneryBounds, LinearGradient{ { 0, 0 }, { 0, height }, {
                { 0, palette.skyTop }, { k_nightSkyTop, palette.skyTop },
                { .32f, colors.upper }, { .50f, colors.lower },
                { .65f, colors.horizon }, { 1, colors.base }
            } });
            sky.drawGlow(sun, k_moonHaloRadius, palette.sunGlow);
            sky.drawGlow(sun, 61, colors.innerGlow);
        }
        else
        {
            sky.fillRectangle(avenue.sceneryBounds, LinearGradient{ { 0, 0 }, { 0, height }, {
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
            const SceneFrame cloud = frame.within(Matrix3x2::Translation(x * scale, y) * Matrix3x2::Scale(scale));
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
