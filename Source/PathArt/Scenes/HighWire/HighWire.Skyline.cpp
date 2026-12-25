module ClaFi.PathArt.HighWire.Skyline;

import ClaFi.PathArt.HighWire.Avenue;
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

    constexpr float k_groundShadowSampleRadius{ .8f * k_sunRadius };

    // Paired samples cover the sun's disc from its lower rim to its upper rim.
    constexpr std::array<FloatPoint, 12> k_sunDiscSamples{ {
        { .20f, .89f }, { -.54f, .66f }, { .67f, .51f }, { -.13f, .38f },
        { -.86f, .24f }, { .38f, .10f }, { -.38f, -.10f }, { .86f, -.24f },
        { .13f, -.38f }, { -.67f, -.51f }, { .54f, -.66f }, { -.20f, -.89f }
    } };

    constexpr Color k_farBankWater{ 0xFFBC9583 };
    constexpr Color k_nearBankWater{ 0xFF988479 };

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

    void drawSkyDetails(const Avenue& avenue)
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

        struct CloudBank
        {
            float x;
            float heightAboveRoof;
        };
        constexpr CloudBank k_cloudBanks[] = {
            { -440, 48 }, { -294, 100 }, { -207, 60 }, { -126, 174 }, { -38, 60 },
            { 68, 16 }, { 159, 147 }, { 266, 20 }, { 374, 134 }
        };
        // Leave room for the wisp tips in narrow views.
        const float cloudScale = std::min(1.0f, avenue.halfWidth * .66f / 550);
        PixelPath wisp;
        for (int bank = 0; bank < std::ssize(k_cloudBanks); ++bank)
        {
            const CloudBank& placement = k_cloudBanks[bank];
            const float center = placement.x * cloudScale;
            const float cloudY = skylineY(avenue, center) - placement.heightAboveRoof;
            const SceneFrame cloud = frame.within(Matrix3x2::Translation(center, cloudY)
                * Matrix3x2::Scale(cloudScale));
            if (!isVisible(cloud, { -153, -12, 153, 22 }))
            {
                continue;
            }
            for (int i = 0; i < 15; ++i)
            {
                const int seed = bank * 23 + i;
                const float x = 160 * (pseudoRandom(seed, 1) - 0.5f);
                const float y = 13 * pseudoRandom(seed, 2);
                const float length = 11 + 61 * pseudoRandom(seed, 4.9f);
                const float thickness = 1.0f + 4.3f * pseudoRandom(seed, 9.1f);
                if (!isVisible(cloud, { x - length, y - 2 * thickness, x + length, y + 1.5f * thickness }))
                {
                    continue;
                }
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
    }

    constexpr std::array<float, 2> k_skylineSpacing{ 11, 18 };
    constexpr std::array<float, 2> k_skylineDepths{ .018f, .036f };
    constexpr Color k_farSkylineStone{ 0xFF92645D };
    constexpr Color k_nearSkylineStone{ 0xFF785353 };
    constexpr Color k_skylineAmberWindow{ 0xFFD5A783 };
    constexpr Color k_skylineGoldWindow{ 0xFFE6BE91 };
    constexpr int k_riverTowerLayer{ 1 };
    constexpr int k_riverTowerLot{ 0 };
    constexpr float k_distantSpireCenter{ .475f };

    float distantRoofLift(const int layer, const int lot)
    {
        const int index = lot + 1500 * (layer + 1);
        return 6 + (17 + 11 * layer) * pseudoRandom(index, 1.8f);
    }

    void addDistantRoof(PixelPath& roofs, const int layer, const int lot, const float horizon, const float bottom,
        const auto& project, const bool allowSpire = true)
    {
        if (layer == 0 && (lot == 7 || lot == 9))
        {
            return;
        }
        const float spacing = k_skylineSpacing[layer];
        const int index = lot + 1500 * (layer + 1);
        const float x = lot * spacing;
        const bool behindCafe = layer == 1 && lot == -4;
        const float lift = behindCafe ? 34.0f : distantRoofLift(layer, lot);
        const float top = horizon + layer * 6 - lift;
        const auto at = [&](const float across, const float y) -> FloatPoint {
            return project(FloatPoint{ x + spacing * across, y });
        };
        addQuad(roofs, at(0, top), at(1, top), at(1, bottom), at(0, bottom));
        if (allowSpire && !behindCafe && pseudoRandom(index, 4.0f) > 0.62f)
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

    float riverTowerOffset(const Avenue& avenue)
    {
        constexpr float k_spireX = (k_riverTowerLot + k_distantSpireCenter) * k_skylineSpacing[k_riverTowerLayer];
        return avenue.roadCenterX(k_tunnelDepth) - k_spireX;
    }

    void drawRiverTower(const Avenue& avenue)
    {
        constexpr int k_floors{ 6 };
        constexpr int k_bays{ 7 };
        constexpr float k_width = k_skylineSpacing[k_riverTowerLayer];
        constexpr float k_left = k_riverTowerLot * k_width;
        const float lift = distantRoofLift(k_riverTowerLayer, k_riverTowerLot);
        const float top = avenue.horizon + 6 * k_riverTowerLayer - lift;
        const float story = (avenue.horizon - top) / k_floors;
        const float bayWidth = k_width / (k_bays + 1);
        const AvenueHaze haze = avenue.streetHaze(k_skylineDepths[k_riverTowerLayer]);
        const SceneFrame tower = avenue.frame.within(Matrix3x2::Translation(riverTowerOffset(avenue), 0));
        PixelPath silhouette;
        addDistantRoof(silhouette, k_riverTowerLayer, k_riverTowerLot, avenue.horizon, avenue.horizon, std::identity{});
        tower.fillPath(silhouette, SolidColor{ haze(ambientColor(avenue.theme, k_nearSkylineStone)) });
        const SolidColor unlit = { haze(ambientColor(avenue.theme, 0xFF423545)) };
        PixelPath amber;
        PixelPath gold;
        constexpr float k_paneHeightShare{ .45f };
        for (int floor = 0; floor < k_floors; ++floor)
        {
            const float head = top + (floor + .29f) * story;
            for (int bay = 0; bay < k_bays; ++bay)
            {
                const float center = k_left + (bay + 1) * bayWidth;
                const float light = pseudoRandom(floor * k_bays + bay, 8.0f);
                const float left = center - .22f * bayWidth;
                const float right = center + .22f * bayWidth;
                const float sill = head + k_paneHeightShare * story;
                const FloatRect pane = { left, head, right, sill };
                if (light < .45f)
                {
                    tower.fillRectangle(pane, unlit);
                }
                else
                {
                    PixelPath& panes = light < .80f ? amber : gold;
                    panes.addRect(pane);
                }
            }
        }
        for (int bay = -1; bay <= 1; ++bay)
        {
            const float center = k_left + (k_distantSpireCenter + .065f * bay) * k_width;
            const float head = top - (bay == 0 ? .20f : .15f) * lift;
            const float sill = top - .055f * lift;
            amber.addRect({ center - .21f, head, center + .21f, sill });
        }
        const float paneReach = k_windowGlowShare * k_paneHeightShare * story;
        const auto drawSkylineWindows = [&](const PixelPath& panes, const Color paneLight) {
            const PathDrawLayer spill = PathDrawLayer::OuterGlow(paneLight.withOpacity(k_windowGlowOpacity),
                paneReach, StrokeCap::Round, GlowFalloff::Smooth);
            tower.drawPath(panes, { spill, PathDrawLayer::Fill(paneLight) });
        };
        drawSkylineWindows(amber, haze.glowing(k_skylineAmberWindow));
        drawSkylineWindows(gold, haze.glowing(k_skylineGoldWindow));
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
        for (const float lintel : { -65.0f, -60.5f, -56.0f })
        {
            skyline.fillRectangle({ -462, lintel, -447, lintel + 1.1f }, SolidColor{ near.glowing(k_skylineAmberWindow) });
        }
    }

    void drawDistantRoofs(const Avenue& avenue)
    {
        const SceneFrame skyline = avenue.frame.within(Matrix3x2::Translation(0, avenue.horizon));
        const SceneFrame west = skyline.within(Matrix3x2::Translation(107, -23.32f) * Matrix3x2::Scale(.90f));
        drawWestSkyline(west, avenue);
        const AvenueHaze haze = avenue.streetHaze(k_skylineDepths.back());
        const auto surface = [&](const Color color) {
            return SolidColor{ haze(ambientColor(avenue.theme, color)) };
        };
        skyline.fillRectangle({ 108.2f, -46, 119.5f, 0 }, surface(0xFFC49780));
        skyline.fillRectangle({ 117, -46, 119.5f, 0 }, surface(0xFFB98D79));
        for (const float x : { 110.0f, 112.5f, 115.0f })
        {
            skyline.fillRectangle({ x, -44.5f, x + .60f, 0 }, surface(0xFFBC907C));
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
            const SolidColor masonry{ avenue.streetHaze(k_skylineDepths[layer])(stone) };
            PixelPath roofs;
            for (int i = first; i < pastLast; ++i)
            {
                const bool isTowerLot = layer == k_riverTowerLayer && i == k_riverTowerLot;
                const float spireX = (i + k_distantSpireCenter) * spacing;
                const bool allowSpire = !isTowerLot && std::abs(spireX - bridgeX) > opening;
                addDistantRoof(roofs, layer, i, avenue.horizon, base + 9, std::identity{}, allowSpire);
                // Bounded paths keep the skyline within the rasterizer's scanline edge limit on wide views.
                if ((i - first + 1) % 96 == 0 || i + 1 == pastLast)
                {
                    avenue.frame.fillPath(roofs, masonry);
                    roofs.clear();
                }
            }
        }
        drawRiverTower(avenue);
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

    LinearGradient riverGradient(const HighWireTheme theme, const AvenueHaze& haze, const float farBankY, const float nearBankY)
    {
        return LinearGradient::Simple({ 0, farBankY }, { 0, nearBankY },
            haze(ambientColor(theme, k_farBankWater)), haze(ambientColor(theme, k_nearBankWater)));
    }

    struct RiverShadowPaint
    {
        float opacity;
        Color farBankSample;
        Color nearBankSample;
    };

    const RiverShadowPaint& riverShadowPaint(const SceneFrame& frame)
    {
        static constexpr RiverShadowPaint k_cpu{ 1, 0x0864535C, 0x046D5D68 };
        // Direct2D rounds each faint sample to a premultiplied byte. Accumulate stronger samples
        // in a translucent layer and keep river sample alpha constant across the gradient.
        static constexpr RiverShadowPaint k_direct2D{ .4f, 0x38685359, 0x38786459 };
        return frame.canvas.backend()->type() == BackendType::Direct2D ? k_direct2D : k_cpu;
    }

    void drawRiverTowerShadow(const SceneFrame& river, const Avenue& avenue, const AvenueHaze& haze, const float riverDepth)
    {
        constexpr float k_leftSlope{ -1.0f / 8 };
        constexpr float k_rightSlope{ 2.0f / 7 };
        const FloatPoint sun = sunPosition(avenue);
        const float rayOriginX = sun.x + k_leftSlope * (avenue.horizon - sun.y);
        const RiverShadowPaint& paint = riverShadowPaint(river);
        const ScopedCanvasOpacity shadowLayer{ river.canvas, paint.opacity };
        const LinearGradient shade = LinearGradient::Simple({ 0, 0 }, { 0, riverDepth },
            haze(ambientColor(avenue.theme, paint.farBankSample)), haze(ambientColor(avenue.theme, paint.nearBankSample)));
        PixelPath shadow;
        for (const FloatPoint sample : k_sunDiscSamples)
        {
            const ShadowRay ray = shadowRay(avenue, rayOriginX, sample * k_groundShadowSampleRadius);
            shadow.clear();
            addDistantRoof(shadow, k_riverTowerLayer, k_riverTowerLot, 0, 0, [&](const FloatPoint point) -> FloatPoint {
                const float reach = -point.y * ray.reachPerHeight;
                const float across = point.x / k_skylineSpacing[k_riverTowerLayer] - k_riverTowerLot;
                const float spread = across * (k_rightSlope - k_leftSlope);
                return { point.x + reach * (spread - ray.sideways), reach };
            });
            river.fillPath(shadow, shade);
        }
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
        const float bankY = std::lerp(base, height, backDepth);
        const AvenueHaze haze = avenue.streetHaze(backDepth);
        avenue.frame.fillRectangle({ -avenue.halfWidth, base, avenue.halfWidth, bankY },
            riverGradient(avenue.theme, haze, base, bankY));
        const SceneFrame river = avenue.frame.within(Matrix3x2::Translation(0, base));
        const float riverDepth = bankY - base;
        {
            const FloatRect water = { avenue.sceneryBounds.left, 0, avenue.sceneryBounds.right, riverDepth };
            const ScopedCanvasClip clipScope{ river.canvas, river.toCanvas.mapRect(water) };
            const SceneFrame shadow = river.within(Matrix3x2::Translation(riverTowerOffset(avenue), 0));
            drawRiverTowerShadow(shadow, avenue, haze, riverDepth);
        }
        PixelPath asphalt;
        avenue.addRoadStrip(asphalt, backDepth, bottomDepth, { -halfAsphalt, 0 }, { halfAsphalt, 0 });
        avenue.frame.fillPath(asphalt, avenue.asphaltGradient());
    }

    void drawNightSky(const Avenue& avenue, const float cycleTime)
    {
        const FloatRect bounds{ -avenue.halfWidth, 0, avenue.halfWidth, avenue.height };
        const CitySky colors = skyColors(avenue.theme);
        avenue.frame.fillRectangle(avenue.sceneryBounds, LinearGradient{ { 0, 0 }, { 0, avenue.height }, {
            { 0, cityPalette(avenue.theme).skyTop }, { .22f, colors.upper }, { .45f, colors.lower },
            { .65f, colors.horizon }, { 1, colors.base }
        } });

        const float bottom = .63f * avenue.height;
        if (avenue.sceneryBounds.top < bottom)
        {
            SceneFrame sky = SceneFrame::FromBounds(avenue.frame.canvas, bounds);
            sky.toCanvas = avenue.frame.toCanvas * sky.toCanvas;
            drawStars(sky, cycleTime, StarField{
                .count = 240,
                .bottom = bottom,
                .bottomBrightness = .15f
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
            sky.drawGlow(sun, 132, palette.sunGlow);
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
        drawSkyDetails(avenue);
    }
}
