module ClaFi.PathArt.HighWireScene;

import ClaFi.PathArt.SceneLayer;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.PathArt.Scene;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    using namespace ::ClaFi::Graphics;

    namespace
    {
        constexpr float k_turn{ 2 * std::numbers::pi_v<float> };

        constexpr float k_cameraMargin{ 1.0f / 32 };
        constexpr float k_viewFraction{ .70f };

        constexpr std::array<float, 5> k_buildingDepths{ 0.0f, 0.16f, 0.36f, 0.67f, 1.12f };
        constexpr float k_horizonParallax{ 0.36f };

        FloatPoint cameraTravel(const FloatPoint size)
        {
            return { std::min(.009f * size.x, .018f * size.y), .006f * std::min(size.x, size.y) };
        }

        FloatRect cameraBounds(const FloatRect& viewport)
        {
            return viewport.inflated(viewport.width() * k_cameraMargin, viewport.height() * k_cameraMargin);
        }

        struct CameraPose
        {
            FloatPoint aim;
            FloatPoint travel;
            float roll;
        };

        CameraPose cameraPose(const FloatRect& viewport, const float cycle)
        {
            const float phase = k_turn * cycle;
            const float width = viewport.width();
            const float height = viewport.height();
            const float shorter = std::min(width, height);
            const float focalLength = 1.25f * shorter;
            const float yaw = .009f * (.72f * std::sin(3 * phase + .25f) + .28f * std::sin(phase - .55f));
            const float pitch = .005f * (.72f * std::sin(2 * phase - .55f) + .28f * std::sin(3 * phase + .8f));
            const float maxRoll = std::min(.005f, .015f * shorter / std::max(width, height));
            const FloatPoint travel = cameraTravel({ width, height }) * .65f;
            return {
                { focalLength * std::tan(yaw), focalLength * std::tan(pitch) },
                { travel.x * (.76f * std::sin(3 * phase) + .24f * std::sin(5 * phase)),
                  travel.y * (.74f * std::sin(2 * phase - .6f) + .26f * std::sin(4 * phase + .4f)) },
                maxRoll * (.72f * std::sin(2 * phase + .18f) + .28f * std::sin(5 * phase - .65f))
            };
        }

        struct Avenue
        {
            SceneFrame frame;
            float halfWidth;
            float height;
            float horizon;
            float roadHalfWidth;
            float scale;

            [[nodiscard]] FloatPoint wireAnchor(int side) const;
        };

        FloatPoint Avenue::wireAnchor(const int side) const
        {
            const float along = side < 0 ? -0.91f : 0.94f;
            return { along * halfWidth, height * (0.465f - 0.045f * along * along) };
        }

        Avenue avenueIn(const SceneFrame& frame)
        {
            constexpr float k_viewLeft{ 0.17f };
            constexpr float k_viewTop{ 0.08f };
            // The layer includes spare scenery on all sides. Compose the avenue in the visible viewport.
            const float viewportWidth = frame.width / (1 + 2 * k_cameraMargin);
            const float viewportHeight = frame.height / (1 + 2 * k_cameraMargin);
            const float scale = std::min(viewportWidth / 510, viewportHeight / 670);
            const float width = viewportWidth / scale;
            const float height = viewportHeight / scale;
            const Matrix3x2 view = Matrix3x2::Translation(viewportWidth * k_cameraMargin, viewportHeight * k_cameraMargin)
                * Matrix3x2::Scale(scale / k_viewFraction)
                * Matrix3x2::Translation(width * (0.5f - k_viewLeft), -height * k_viewTop);
            return {
                frame.within(view), width * 0.5f, height, height * 0.645f, std::min(width * 0.205f, 174.0f), scale / k_viewFraction
            };
        }

        void addQuad(PixelPath& path, const FloatPoint a, const FloatPoint b, const FloatPoint c,
            const FloatPoint d)
        {
            path.moveTo(a);
            path.lineTo(b);
            path.lineTo(c);
            path.lineTo(d);
            path.close();
        }

        FloatPoint sunPosition(const Avenue& avenue)
        {
            return { 15, avenue.height * .465f - 30 };
        }

        void drawSkyDetails(const Avenue& avenue)
        {
            const SceneFrame& frame = avenue.frame;
            const float width = avenue.halfWidth;
            const float height = avenue.height;
            const FloatPoint sun = sunPosition(avenue);
            fillDisc(frame, sun, 34, LinearGradient::Simple({ 0, sun.y - 34 }, { 0, sun.y + 34 },
                0xFFFFF7C8, 0xFFFFE4A1));
            for (int bank = 0; bank < 9; ++bank)
            {
                const float center = width * (2.3f * pseudoRandom(bank, 11) - 1.15f);
                const float cloudY = height * (0.06f + 0.5f * pseudoRandom(bank, 31));
                for (int i = 0; i < 15; ++i)
                {
                    const int seed = bank * 23 + i;
                    const float offset = 160 * (pseudoRandom(seed, 1) - 0.5f);
                    const float x = center + offset;
                    const float y = cloudY - offset * 0.12f + 13 * pseudoRandom(seed, 2);
                    const float length = 11 + 61 * pseudoRandom(seed, 4.9f);
                    const float thickness = 1.0f + 4.3f * pseudoRandom(seed, 9.1f);
                    PixelPath wisp;
                    wisp.moveTo(x - length, y + thickness);
                    wisp.quadTo({ x - length * 0.38f, y }, { x - length * 0.15f, y - thickness });
                    wisp.quadTo({ x, y - thickness * 2.5f }, { x + length * 0.21f, y - thickness * 1.4f });
                    wisp.quadTo({ x + length * 0.46f, y - thickness * 2.3f }, { x + length, y - thickness * 2 });
                    wisp.cubicTo({ x + length * 0.32f, y - thickness }, { x, y + thickness },
                        { x - length, y + thickness });
                    wisp.close();
                    fillShape(frame, wisp, LinearGradient::Simple({ 0, y - thickness * 2 }, { 0, y + thickness },
                        0x48FFE2B3, 0x1ABC8491));
                }
            }
        }

        void drawDistantRoofs(const Avenue& avenue)
        {
            for (int layer = 0; layer < 2; ++layer)
            {
                const float spacing = 11.0f + 7 * layer;
                const int count = static_cast<int>(std::ceil(avenue.halfWidth / spacing));
                const float base = avenue.horizon + layer * 6;
                PixelPath roofs;
                for (int i = -count; i <= count; ++i)
                {
                    const int index = i + 1500 * (layer + 1);
                    const float x = i * spacing;
                    const float lift = 6 + (17 + 11 * layer) * pseudoRandom(index, 1.8f);
                    const float top = base - lift;
                    addQuad(roofs, { x, top }, { x + spacing, top }, { x + spacing, base + 9 }, { x, base + 9 });
                    if (pseudoRandom(index, 4.0f) > 0.62f)
                    {
                        roofs.moveTo(x + spacing * 0.19f, top);
                        roofs.lineTo(x + spacing * 0.33f, top - lift * 0.28f);
                        roofs.lineTo(x + spacing * 0.48f, top - lift * 0.28f);
                        roofs.lineTo(x + spacing * 0.52f, top - lift * 0.64f);
                        roofs.lineTo(x + spacing * 0.57f, top - lift * 0.28f);
                        roofs.lineTo(x + spacing * 0.76f, top);
                        roofs.close();
                    }
                }
                fillShape(avenue.frame, roofs, SolidColor{ layer == 0 ? 0xFFDA9D7Fu : 0xFFCA8E74u });
            }
            for (const float x : { -55.0f, 73.0f })
            {
                const float base = avenue.horizon;
                const float top = base - (x < 0 ? 56.0f : 42.0f);
                const SolidColor masonry{ x < 0 ? 0xFFC58C77u : 0xFFBC8575u };
                fillBox(avenue.frame, { x - 8, top, x + 8, base }, masonry);
                fillBox(avenue.frame, { x - 11, top, x + 11, top + 3 }, masonry);
                PixelPath cupola;
                cupola.moveTo(x - 9, top);
                cupola.quadTo({ x - 9, top - 7 }, { x - 3, top - 11 });
                cupola.lineTo(x, top - 21);
                cupola.lineTo(x + 3, top - 11);
                cupola.quadTo({ x + 9, top - 7 }, { x + 9, top });
                cupola.close();
                fillShape(avenue.frame, cupola, masonry);
                for (int arch = -1; arch <= 1; ++arch)
                {
                    fillRoundedBox(avenue.frame, { x + arch * 4 - 1, top + 4, x + arch * 4 + 1, top + 11 },
                        1, SolidColor{ 0xFFC09380 });
                }
            }
        }

        void drawRoadSurface(const Avenue& avenue)
        {
            const float base = avenue.horizon;
            const float height = avenue.height;
            const float road = avenue.roadHalfWidth;
            const FloatPoint padding = cameraTravel({ 2 * avenue.halfWidth, height }) * k_viewFraction;
            const float bottom = height + padding.y;
            const float bottomDepth = (bottom - base) / (height - base);
            const float halfAsphalt = bottomDepth * (road + padding.x + road * padding.y / (height - base));
            fillBox(avenue.frame, { -avenue.halfWidth - padding.x, base, avenue.halfWidth + padding.x, bottom },
                LinearGradient::Simple({ 0, base }, { 0, height }, 0xFFE5A77F, 0xFF9B766E));
            PixelPath asphalt;
            addQuad(asphalt, { -2, base }, { 2, base }, { halfAsphalt, bottom }, { -halfAsphalt, bottom });
            fillShape(avenue.frame, asphalt, LinearGradient{ { 0, base }, { 0, height }, {
                { 0, 0xFFE3AB80 }, { 0.35f, 0xFFCB9377 }, { 1, 0xFF8D706C }
            } });
        }

        // Ground depth grows linearly from the horizon. The same shear carries each lane and its traffic.
        SceneFrame roadFrame(const Avenue& avenue, const FloatPoint sway)
        {
            const FloatPoint shift = sway * (1 / avenue.scale);
            const float length = avenue.height - avenue.horizon;
            const Matrix3x2 perspective{ .c = shift.x / length, .d = 1 + shift.y / length };
            return avenue.frame.within(Matrix3x2::Translation(shift * k_horizonParallax)
                * Matrix3x2::Translation(0, avenue.horizon) * perspective
                * Matrix3x2::Translation(0, -avenue.horizon));
        }

        void drawRoadMarks(const Avenue& avenue, const SceneFrame& ground)
        {
            const float base = avenue.horizon;
            const float height = avenue.height;
            const float road = avenue.roadHalfWidth;
            PixelPath sunlitPaving;
            for (int i = 0; i < 380; ++i)
            {
                const float depth = pseudoRandom(i, 44);
                const float x = (0.16f + 1.5f * (pseudoRandom(i, 13) - 0.5f)) * road * depth;
                const float y = base + (height - base) * depth;
                const float length = (0.6f + 11 * pseudoRandom(i, 4)) * depth;
                addQuad(sunlitPaving, { x - length, y }, { x, y - depth * 0.49f }, { x + length, y },
                    { x - length * 0.4f, y + depth * 0.6f });
            }
            fillShape(ground, sunlitPaving, SolidColor{ 0x49FFE0A9 });
            PixelPath markings;
            for (int lane = -2; lane <= 2; ++lane)
            {
                const float edge = road * lane / 3;
                for (float depth = 0.06f; depth < 1.12f; depth *= 1.19f)
                {
                    const float nearDepth = lane == 0 ? depth * 1.19f : depth * 1.07f;
                    const float farY = base + (height - base) * depth;
                    const float nearY = base + (height - base) * nearDepth;
                    addQuad(markings, { edge * depth, farY }, { (edge + 1.6f) * depth, farY },
                        { (edge + 1.6f) * nearDepth, nearY }, { edge * nearDepth, nearY });
                }
            }
            for (const float depth : { 0.26f, 0.52f, 0.89f })
            {
                for (int stripe = -8; stripe < 8; ++stripe)
                {
                    const float x = road * stripe / 8;
                    const float farY = base + (height - base) * depth;
                    const float nearDepth = depth * 1.035f;
                    const float nearY = base + (height - base) * nearDepth;
                    addQuad(markings, { x * depth, farY }, { (x + road / 17) * depth, farY },
                        { (x + road / 17) * nearDepth, nearY }, { x * nearDepth, nearY });
                }
            }
            fillShape(ground, markings, SolidColor{ 0x98F8CE9C });
        }

        void drawBuilding(const Avenue& avenue, const int side, const int index,
            const float back, const float front)
        {
            const float curb = avenue.roadHalfWidth * (1.24f + 0.15f * pseudoRandom(index, 6));
            const float ground = avenue.height - avenue.horizon;
            const float roof = 67 - 183 * pseudoRandom(index, 8.7f);
            const auto wall = [&](const float depth, const float elevation, const float setback = 0.0f) {
                return FloatPoint{ side * (curb + setback) * depth, avenue.horizon + elevation * depth };
            };
            const float faceWidth = 125 + 80 * pseudoRandom(index, 11);
            const float shade = std::min(front * 0.92f, 1.0f);
            const Color stone = Color::between(0xFF8E6568, 0xFFD8A17D, pseudoRandom(index, 2.5f));
            const auto inAir = [shade](const Color color) {
                return Color::between(0xFFDB9C7C, color, shade);
            };
            const Color faceColor = inAir(stone);
            const Color sideColor = inAir(Color::between(stone, 0xFF3F3A50, side < 0 ? 0.37f : 0.58f));
            const Color ledgeColor = inAir(side < 0 ? 0xFFCE956F : 0xFFB58372);
            const Color glass = inAir(0xFF443B4C);
            const Color light = inAir(0xFFE6B07F);
            const float eaves = roof + 3.5f;
            PixelPath sideWall;
            addQuad(sideWall, wall(back, roof), wall(front, roof), wall(front, ground), wall(back, ground));
            fillShape(avenue.frame, sideWall, SolidColor{ sideColor });
            PixelPath frontWall;
            addQuad(frontWall, wall(front, roof), wall(front, roof, faceWidth),
                wall(front, ground, faceWidth), wall(front, ground));
            fillShape(avenue.frame, frontWall, SolidColor{ faceColor });
            PixelPath ledges;
            PixelPath windows;
            PixelPath glints;
            PixelPath rails;
            const int floors = std::max(4, static_cast<int>((ground - roof) / 25));
            const float story = (ground - roof) / floors;
            for (int floor = 0; floor < floors; ++floor)
            {
                const float sill = roof + (floor + 0.80f) * story;
                const float lintel = sill - 0.51f * story;
                for (int bay = 0; bay < 5; ++bay)
                {
                    const float farEdge = std::lerp(back, front, (bay + 0.21f) / 5);
                    const float nearEdge = std::lerp(back, front, (bay + 0.72f) / 5);
                    const float left = faceWidth * (bay + 0.23f) / 5;
                    const float right = faceWidth * (bay + 0.69f) / 5;
                    PixelPath& pane = (index + bay + floor * 3) % 11 == 0 ? glints : windows;
                    addQuad(pane, wall(farEdge, lintel), wall(nearEdge, lintel),
                        wall(nearEdge, sill), wall(farEdge, sill));
                    addQuad(windows, wall(front, lintel, left), wall(front, lintel, right),
                        wall(front, sill, right), wall(front, sill, left));
                    const float mullion = std::lerp(farEdge, nearEdge, 0.5f);
                    addQuad(ledges, wall(mullion, lintel), wall(mullion + (nearEdge - farEdge) * 0.075f, lintel),
                        wall(mullion + (nearEdge - farEdge) * 0.075f, sill), wall(mullion, sill));
                    if (floor % 3 == 1)
                    {
                        addQuad(rails, wall(farEdge, sill - 3, -1.5f), wall(nearEdge, sill - 3, -1.5f),
                            wall(nearEdge, sill - 2, -1.5f), wall(farEdge, sill - 2, -1.5f));
                        addQuad(ledges, wall(farEdge, sill, -2), wall(nearEdge, sill, -2),
                            wall(nearEdge, sill + 2.4f, -2), wall(farEdge, sill + 2.4f, -2));
                    }
                    if ((floor + bay) % 3 == 0)
                    {
                        addQuad(glints, wall(front, lintel, left), wall(front, lintel, left + 2),
                            wall(front, sill, left + 2), wall(front, sill, left));
                    }
                }
                if (floor % 3 == 0)
                {
                    addQuad(ledges, wall(back, sill + 2), wall(front, sill + 2),
                        wall(front, sill + 3.5f), wall(back, sill + 3.5f));
                    addQuad(ledges, wall(front, sill + 2), wall(front, sill + 2, faceWidth),
                        wall(front, sill + 3.5f, faceWidth), wall(front, sill + 3.5f));
                }
            }
            fillShape(avenue.frame, windows, SolidColor{ glass });
            fillShape(avenue.frame, glints, SolidColor{ light });
            addQuad(ledges, wall(back, roof, -2), wall(front, roof, -2),
                wall(front, eaves, -2), wall(back, eaves, -2));
            addQuad(ledges, wall(front, roof, -2), wall(front, roof, faceWidth),
                wall(front, eaves, faceWidth), wall(front, eaves, -2));
            fillShape(avenue.frame, ledges, SolidColor{ ledgeColor });
            PixelPath attic;
            addQuad(attic, wall(back, roof), wall(front, roof), wall(front, roof - 9, 5), wall(back, roof - 9, 5));
            addQuad(attic, wall(front, roof), wall(front, roof, faceWidth), wall(front, roof - 9, faceWidth - 5),
                wall(front, roof - 9, 5));
            addQuad(attic, wall(front, roof - 8, 17), wall(front, roof - 8, 22),
                wall(front, roof - 17, 22), wall(front, roof - 17, 17));
            fillShape(avenue.frame, attic, SolidColor{ inAir(0xFF544655) });
            fillShape(avenue.frame, rails, SolidColor{ glass });
            for (int bay = 0; bay < 3; ++bay)
            {
                const float depth = std::lerp(back, front, (bay + 0.5f) / 3);
                const FloatPoint at = wall(depth, roof - 4, 1);
                const SceneFrame dormer = avenue.frame.within(Matrix3x2::Translation(at)
                    * Matrix3x2::Scale(depth));
                fillBox(dormer, { -2.8f, -5, 2.8f, 0 }, SolidColor{ faceColor });
                fillBox(dormer, { -1.5f, -4, 1.5f, 0 }, SolidColor{ glass });
                PixelPath cap;
                cap.moveTo(-4, -5);
                cap.lineTo(0, -8.2f);
                cap.lineTo(4, -5);
                cap.close();
                fillShape(dormer, cap, SolidColor{ ledgeColor });
            }
        }

        void drawCar(const SceneFrame& car, const Color paint, const bool bus, const bool approaching,
            const float depth)
        {
            const float halfWidth = bus ? 7.2f : 5.9f;
            const float length = (bus ? 12.0f : 5.5f) + (bus ? 23.0f : 13.0f) * std::min(depth, 1.15f);
            const float glassTop = -length * (bus ? 0.36f : 0.58f);
            const float glassBottom = -length * (bus ? 0.16f : (approaching ? 0.30f : 0.19f));
            const Color body = Color::between(0xFFDAAB89, paint, std::min(0.55f + depth, 1.0f));
            const Color glass = Color::between(body, 0xFF3F4251, 0.80f);
            const Color roof = Color::between(body, 0xFFFFE1AC, bus ? 0.65f : 0.43f);
            fillOval(car, { 1.1f, -1 }, halfWidth + 1, 2.4f, SolidColor{ 0x65604C57 });
            fillRoundedBox(car, { -halfWidth, -length, halfWidth, 0 }, 1.9f, SolidColor{ body });
            fillRoundedBox(car, { 0.65f - halfWidth, -length, halfWidth - 0.65f, glassTop + 0.4f },
                1.5f, SolidColor{ roof });
            PixelPath pane;
            addQuad(pane, { 1.3f - halfWidth, glassTop }, { halfWidth - 1.3f, glassTop },
                { halfWidth - 0.75f, glassBottom }, { 0.75f - halfWidth, glassBottom });
            fillShape(car, pane, SolidColor{ glass });
            if (bus)
            {
                fillBox(car, { -3.1f, -length * 0.79f, 3.1f, -length * 0.67f },
                    SolidColor{ Color::between(body, roof, 0.45f) });
            }
            else
            {
                fillRoundedBox(car, { 1.6f - halfWidth, -length + 1, halfWidth - 1.6f, -length * 0.83f },
                    0.8f, SolidColor{ Color::between(glass, roof, 0.28f) });
            }
            const Color lamps = approaching ? Color{ 0xFFFFE8B6 } : Color{ 0xFFEA775F };
            for (const float side : { -1.0f, 1.0f })
            {
                fillBox(car, { side * (halfWidth - 1.8f) - 1.15f, -2.45f,
                    side * (halfWidth - 1.8f) + 1.15f, -1.3f }, SolidColor{ lamps });
            }
        }

        void drawTraffic(const Avenue& avenue, const SceneFrame& ground, const float cycleTime)
        {
            constexpr std::array<Color, 7> k_paint{ 0xFFAE5C50, 0xFFDCA566, 0xFF665E6A,
                0xFFE0B19B, 0xFF89909A, 0xFFAA726B, 0xFFCF8A59 };
            for (int lane = 0; lane < 6; ++lane)
            {
                const bool approaching = lane < 3;
                const float direction = approaching ? -1.0f : 1.0f;
                const float laneX = (lane - 2.5f) * avenue.roadHalfWidth / 3;
                const Matrix3x2 lanePerspective{ .c = 0.65f * laneX / (avenue.height - avenue.horizon) };
                constexpr int k_carsPerLane{ 27 };
                const float progress = lane * 0.39f + direction * cycleTime * k_carsPerLane
                    * (lane == 2 || lane == 3 ? 2 : 1);
                const int passed = static_cast<int>(std::floor(progress));
                for (int slot = k_carsPerLane - 1; slot >= 0; --slot)
                {
                    const int vehicle = (slot - passed + k_carsPerLane * 3) % k_carsPerLane;
                    const int index = lane * k_carsPerLane + vehicle;
                    const float distance = (slot + fractionalPart(progress) + 0.67f * pseudoRandom(index, 3))
                        / k_carsPerLane;
                    const float depth = 1 / (0.48f + 7.8f * distance + 28 * distance * distance * distance);
                    const float y = avenue.horizon + (avenue.height - avenue.horizon) * depth;
                    const float x = (laneX + 5 * (pseudoRandom(index, 6) - 0.5f)) * depth;
                    const float scale = depth * avenue.roadHalfWidth / 95;
                    const SceneFrame car = ground.within(Matrix3x2::Translation(x, y)
                        * Matrix3x2::Scale(scale) * lanePerspective);
                    const bool bus = (lane == 0 || lane == 5) && vehicle % 6 == 1;
                    drawCar(car, k_paint[index % k_paint.size()], bus, approaching, depth);
                }
            }
        }

        void drawBalcony(const Avenue& avenue, const int side)
        {
            const FloatPoint anchor = avenue.wireAnchor(side);
            const SceneFrame stone = avenue.frame.within(Matrix3x2::Translation(anchor)
                * Matrix3x2::Scale(static_cast<float>(side), 1));
            const float width = avenue.halfWidth * 0.12f + 12;
            fillBox(stone, { 0, 0, width, avenue.height - anchor.y }, SolidColor{ 0xFF544352 });
            fillBox(stone, { 4, 18, 9, avenue.height - anchor.y }, SolidColor{ 0xFF926855 });
            fillBox(stone, { 11, 18, 17, avenue.height - anchor.y }, SolidColor{ 0xFF604955 });
            fillBox(stone, { -3, -2, width, 5 }, SolidColor{ 0xFFDAA378 });
            fillBox(stone, { -5, 2, width, 8 }, SolidColor{ 0xFF78565A });
            fillBox(stone, { -2, 8, width, 13 }, SolidColor{ 0xFFAD795F });
            for (float post = 1; post < width; post += 12)
            {
                fillBox(stone, { post, -22, post + 2, -2 }, SolidColor{ 0xFF5B4750 });
                fillOval(stone, { post + 1, -13 }, 2.1f, 4.6f, SolidColor{ 0xFF73544F });
                fillBox(stone, { post, 13, post + 6, 17 }, SolidColor{ 0xFF825E58 });
            }
            fillBox(stone, { -2, -24, width, -21 }, SolidColor{ 0xFF654C51 });
            fillBox(stone, { -2, -24.5f, width, -23.6f }, SolidColor{ 0xFFF1C08B });
        }

        constexpr float k_strideLength{ 88 };
        constexpr float k_standingHeelGap{ 31.5f };
        constexpr float k_hipHeight{ 68 };
        constexpr float k_waistY{ -87 };
        constexpr float k_ankleHeight{ 3 };
        constexpr float k_legSegmentLength{ 35 };
        constexpr float k_footClearance{ 6 };
        constexpr float k_soleLength{ 8.6f };

        struct WireSpan
        {
            FloatPoint leftAnchor;
            FloatPoint rightAnchor;
            float sag;
            float thickness;
            float leftDeflection{};
            float rightDeflection{};
        };

        float windTremor(const float cycle, const int vibrationsPerCycle)
        {
            const float gustAge = fractionalPart(7 * cycle);
            const float remaining = 1 - gustAge;
            const float gust = smoothStep(0, 0.07f, gustAge) * remaining * remaining;
            const float angle = k_turn * cycle;
            const float amplitude = 0.3f + gust * (1.35f + 0.3f * std::sin(2 * angle));
            return amplitude * std::sin(vibrationsPerCycle * angle + 0.55f * std::sin(3 * angle));
        }

        // A point load changes the wire's slope at the contact and leaves both anchors fixed.
        float pointLoadSag(const float along, const float contact)
        {
            return std::min(along, contact) * (1 - std::max(along, contact));
        }

        struct WalkerFoot
        {
            float ballX{};
            float lift{};
            float yaw{};
            float load{};
            float rock{};
        };

        struct WalkerPose
        {
            WalkerFoot farFoot;
            WalkerFoot nearFoot;
            float bodyX{};
            float headYaw{};
            float chestYaw{};
            float hipYaw{};
            float opening{};
            float lean{};
            float standing{};
        };

        constexpr float k_passSeconds{ 20 };
        constexpr float k_pivotSeconds{ 3.6f };

        enum class WalkAction
        {
            Walk,
            Pose,
            Spin,
            TurnStepTurn
        };

        struct WalkBeat
        {
            int fromStep{};
            int toStep{};
            float duration{};
            WalkAction action{ WalkAction::Walk };
        };

        struct WirePass
        {
            float startX{};
            float endX{};
            float walkSeconds{};
            int strides{};
            int heldStep{ -1 };
            std::array<WalkBeat, 5> beats{};
            int beatCount{};

            [[nodiscard]] float distanceAt(float stride) const;
            [[nodiscard]] WalkerPose poseAt(float seconds) const;
        };

        float passVariation(std::uint32_t number)
        {
            number ^= number >> 16;
            number *= 0x7feb352du;
            number ^= number >> 15;
            number *= 0x846ca68bu;
            number ^= number >> 16;
            return static_cast<float>(number >> 8) / 16777216.0f;
        }

        // Adjacent passes share a turn point, including when the scene clock runs backward.
        float turningDistance(const std::uint32_t passNumber, const float reach)
        {
            return reach * std::lerp(.47f, 1.0f, passVariation(passNumber + 43u));
        }

        float startDelay(const std::uint32_t passNumber)
        {
            return 2.8f * passVariation(passNumber);
        }

        WirePass walkingPass(const std::uint32_t passNumber, const float reach)
        {
            WirePass pass;
            pass.walkSeconds = k_passSeconds + startDelay(passNumber + 1u) - startDelay(passNumber) - k_pivotSeconds;
            pass.startX = -turningDistance(passNumber - 1u, reach);
            pass.endX = turningDistance(passNumber, reach);
            pass.strides = std::max(2, static_cast<int>(std::round((pass.endX - pass.startX) / k_strideLength)));
            const int steps = 2 * pass.strides;
            std::minstd_rand random{ 4101u + 2246822519u * passNumber };
            const auto pick = [&](int low, int high) {
                return low + static_cast<int>(random() % static_cast<unsigned>(high - low + 1));
            };
            const int first = pick(1, std::max(1, steps / 2 - 1));
            const int second = pick(steps / 2, steps - 1);
            const bool retreatFirst = pick(0, 1) == 1;
            const int retreatAt = retreatFirst ? first : second;
            const int retreatSteps = std::min(retreatAt, pick(0, 2));
            const float poseSeconds = pick(0, 4) == 0 ? 0.0f : 1.8f + 0.4f * pick(0, 5);
            WalkAction flourish = WalkAction::Pose;
            float flourishSeconds = poseSeconds;
            if (poseSeconds > 0)
            {
                const float choice = passVariation(passNumber + 11u);
                if (choice < .11f)
                {
                    flourish = WalkAction::TurnStepTurn;
                    flourishSeconds = 5.6f;
                }
                else if (choice < .22f)
                {
                    flourish = WalkAction::Spin;
                    flourishSeconds = 4.2f;
                }
                pass.heldStep = std::clamp(retreatFirst ? second : first, 2, steps - 2);
            }
            const int returnStep = flourish == WalkAction::TurnStepTurn ? 1 : 0;
            const float stepSeconds = (pass.walkSeconds - flourishSeconds) / (steps + 2 * retreatSteps + returnStep);
            int currentStep = 0;
            const auto walkTo = [&](int target) {
                if (target != currentStep)
                {
                    pass.beats[pass.beatCount++] = { currentStep, target,
                                                     stepSeconds * std::abs(target - currentStep) };
                    currentStep = target;
                }
            };
            for (int stop = 0; stop < 2; ++stop)
            {
                const bool retreat = (stop == 0) == retreatFirst;
                if (retreat && retreatSteps > 0)
                {
                    walkTo(retreatAt);
                    walkTo(retreatAt - retreatSteps);
                }
                if (!retreat && flourishSeconds > 0)
                {
                    walkTo(pass.heldStep);
                    pass.beats[pass.beatCount++] = { currentStep, currentStep - returnStep, flourishSeconds, flourish };
                    currentStep -= returnStep;
                }
            }
            walkTo(steps);
            return pass;
        }

        float WirePass::distanceAt(const float stride) const
        {
            // Keep the usual stance at each pivot even when the last step falls between stride lengths.
            const float correction = endX - startX - strides * k_strideLength;
            const float along = smoothStep(.25f, strides - .25f, stride);
            float x = startX + stride * k_strideLength + correction * along;
            if (heldStep >= 0)
            {
                const float heldStride = .5f * heldStep;
                const float fromPose = stride - heldStride;
                if (std::abs(fromPose) < .5f)
                {
                    const float heldAlong = smoothStep(.25f, strides - .25f, heldStride);
                    const float narrowing = .25f * (k_strideLength - 2 * k_standingHeelGap) * std::sin(k_turn * fromPose);
                    x += (correction * (heldAlong - along) - narrowing) * (1 - smoothStep(.25f, .5f, std::abs(fromPose)));
                }
            }
            return x;
        }

        WalkerPose pivotPose(const float center, const float time, const bool reflected)
        {
            constexpr float pi = std::numbers::pi_v<float>;
            const auto ease = [&](float start, float end) {
                return smoothStep(start, end, time);
            };
            const auto lift = [&](float start, float end) {
                const float arch = std::sin(pi * std::clamp((time - start) / (end - start), 0.0f, 1.0f));
                return arch * arch;
            };
            const float side = reflected ? -1.0f : 1.0f;
            const auto yaw = [&](float fraction) {
                return pi * (reflected ? 1 - fraction : fraction);
            };
            const float farToe = k_soleLength - .25f * k_strideLength;
            const float nearToe = k_soleLength + .25f * k_strideLength;
            const float load = .5f - .5f * ease(0, .48f) + ease(1.52f, 1.92f) - .5f * ease(3.02f, 3.48f);
            return {
                .farFoot = { center + side * std::lerp(farToe, -farToe, ease(.48f, 1.52f)), 6.8f * lift(.48f, 1.52f),
                             yaw(ease(.48f, 1.52f)), load, 0 },
                .nearFoot = { center + side * std::lerp(nearToe, -nearToe, ease(1.92f, 3.02f)),
                              6.2f * lift(1.92f, 3.02f), yaw(ease(.62f, 2.58f)), 1 - load, 1.4f * lift(.56f, 1.9f) },
                .bodyX = center + side * 14 * (ease(0, 1.35f) - ease(1.74f, 3.23f)),
                .headYaw = yaw(ease(.02f, 1.64f)),
                .chestYaw = yaw(ease(.32f, 2.10f)),
                .hipYaw = yaw(ease(.56f, 2.42f)),
                .opening = ease(.16f, 1.38f) * (1 - ease(2.07f, 3.18f)),
                .lean = side * (std::lerp(1.6f, -1.6f, ease(.53f, 2.87f)) + .9f * lift(.32f, 1.34f)),
            };
        }

        WalkerPose fullTurn(WalkerPose pose, const float phase)
        {
            const bool onNearFoot = pose.nearFoot.ballX > pose.farFoot.ballX;
            WalkerFoot& support = onNearFoot ? pose.nearFoot : pose.farFoot;
            WalkerFoot& freeFoot = onNearFoot ? pose.farFoot : pose.nearFoot;
            const float transfer = smoothStep(0, .12f, phase) * (1 - smoothStep(.89f, 1, phase));
            const float gather = smoothStep(.12f, .30f, phase) * (1 - smoothStep(.73f, .89f, phase));
            pose.headYaw = k_turn * smoothStep(.08f, .79f, phase);
            pose.chestYaw = k_turn * smoothStep(.13f, .82f, phase);
            pose.hipYaw = k_turn * smoothStep(.17f, .85f, phase);
            const float heading = std::cos(pose.hipYaw);
            support.yaw = pose.hipYaw;
            support.load = std::lerp(support.load, 1.0f, transfer);
            support.rock = 3.5f * gather;
            freeFoot.load = 1 - support.load;
            freeFoot.yaw = k_turn * smoothStep(.14f, .83f, phase);
            freeFoot.lift = 8 * gather;
            // The ball of the supporting foot stays on the wire as the other foot circles it.
            freeFoot.ballX = std::lerp(freeFoot.ballX, support.ballX - 11 * heading, gather);
            pose.bodyX = std::lerp(pose.bodyX, support.ballX - 3 * heading, gather);
            pose.lean = std::lerp(pose.lean, 2 * std::sin(pose.chestYaw), gather);
            pose.opening = transfer * (.7f - .45f * gather);
            return pose;
        }

        constexpr float k_turnedStepStart{ .31f };
        constexpr float k_turnedStepEnd{ .67f };

        WalkerPose turnStepTurn(WalkerPose pose, const float phase)
        {
            constexpr float pi = std::numbers::pi_v<float>;
            // Each joint holds its opposite profile for the whole intervening footfall.
            const auto yaw = [&](float lead, float finish) {
                return pi * (smoothStep(lead, k_turnedStepStart - finish, phase)
                    + smoothStep(k_turnedStepEnd + lead, 1 - finish, phase));
            };
            pose.headYaw = yaw(.005f, .055f);
            pose.chestYaw = yaw(.02f, .025f);
            pose.hipYaw = yaw(.038f, .01f);
            pose.farFoot.yaw = yaw(.03f, .015f);
            pose.nearFoot.yaw = yaw(.04f, .005f);

            const float heading = std::cos(pose.hipYaw);
            const float rotation = std::sin(pose.hipYaw);
            const float pivotWeight = rotation * rotation;
            WalkerFoot& leading = pose.farFoot.ballX < pose.nearFoot.ballX ? pose.farFoot : pose.nearFoot;
            WalkerFoot& trailing = pose.farFoot.ballX < pose.nearFoot.ballX ? pose.nearFoot : pose.farFoot;
            leading.load = std::lerp(leading.load, 1.0f, pivotWeight);
            trailing.load = 1 - leading.load;
            leading.rock = 2.8f * pivotWeight;
            trailing.rock = 1.6f * pivotWeight;
            // The soles pivot about their balls. Their heels shift underneath the hips as the toes turn.
            pose.bodyX += k_soleLength * (1 - heading) + .35f * pivotWeight * (leading.ballX - trailing.ballX);
            pose.lean = heading * pose.lean + 1.4f * rotation;
            pose.opening = .65f * pivotWeight;
            return pose;
        }

        WalkerPose WirePass::poseAt(const float seconds) const
        {
            if (seconds <= 0)
            {
                return pivotPose(startX, k_pivotSeconds + seconds, true);
            }
            float localTime = seconds;
            for (int index = 0; index < beatCount; ++index)
            {
                const WalkBeat& beat = beats[index];
                if (localTime < beat.duration)
                {
                    const float phase = localTime / beat.duration;
                    const float stepPhase = beat.action == WalkAction::TurnStepTurn
                        ? smoothStep(k_turnedStepStart, k_turnedStepEnd, phase) : smoothStep(0, 1, phase);
                    const float stride = .5f * std::lerp(static_cast<float>(beat.fromStep),
                        static_cast<float>(beat.toStep), stepPhase);
                    const float standing =
                        beat.action == WalkAction::Pose
                            ? smoothStep(0, .65f, localTime) * smoothStep(0, .65f, beat.duration - localTime)
                            : 0;
                    const float sway =
                        standing * (0.78f * std::sin(1.9f * seconds) + 0.22f * std::sin(3.1f * seconds));
                    const auto foot = [&](float offset, float weightShift) {
                        constexpr float transfer{ .04f };
                        const float cycle = stride + offset + .5f * transfer;
                        const float progress = fractionalPart(cycle);
                        const float swing = std::clamp((progress - .5f - transfer) / (.5f - transfer), 0.0f, 1.0f);
                        const float arch = std::sin(swing * std::numbers::pi_v<float>);
                        const float plant = std::floor(cycle) - offset + .25f;
                        const float heel =
                            std::lerp(distanceAt(plant), distanceAt(plant + 1), smoothStep(0, 1, swing));
                        const float weight =
                            smoothStep(0, transfer, progress) * (1 - smoothStep(.5f, .5f + transfer, progress));
                        return WalkerFoot{ heel + k_soleLength, k_footClearance * arch * arch, 0,
                                            weight + weightShift, 0 };
                    };
                    const WalkerPose pose = {
                        .farFoot = foot(.5f, -.08f * sway),
                        .nearFoot = foot(0, .08f * sway),
                        .bodyX = distanceAt(stride),
                        .lean = (1 - standing) * (1.6f + 2.4f * std::sin(2 * k_turn * stride)) + 2.4f * sway,
                        .standing = standing,
                    };
                    if (beat.action == WalkAction::Spin)
                    {
                        return fullTurn(pose, phase);
                    }
                    if (beat.action == WalkAction::TurnStepTurn)
                    {
                        return turnStepTurn(pose, phase);
                    }
                    return pose;
                }
                localTime -= beat.duration;
            }
            return pivotPose(endX, seconds - walkSeconds, false);
        }

        struct Neckline
        {
            FloatPoint left;
            FloatPoint right;
        };

        Neckline necklineAt(const float chestYaw)
        {
            const float profile = std::cos(chestYaw);
            const float width = 1 + .43f * std::abs(std::sin(chestYaw));
            return { { (-4 - profile) * width, -113.5f + .5f * profile },
                     { (4 - profile) * width, -113.5f - .5f * profile } };
        }

        void drawDress(const SceneFrame& torso, const float angle, const Matrix3x2& waistBend, const WalkerPose& pose,
                       const Neckline& neckline, const WirePass& pass, const float seconds)
        {
            const float yaw = pose.chestYaw;
            const auto bodiceAt = [&](const float x, const float y) {
                const float shoulder = smoothStep(0, 22, k_waistY - y);
                const float front = std::abs(std::sin(yaw));
                const FloatPoint point = { x * (1 + 0.43f * front * shoulder), y };
                const float bendShare = smoothStep(0, 9, k_waistY - y);
                return FloatPoint::between(point, waistBend.transform(point), bendShare);
            };
            struct Ring
            {
                float yaw;
                float spin;
                float drift;
            };
            const auto history = [&](float age) {
                return pass.poseAt(seconds - age);
            };
            const auto ring = [&](float age) {
                const WalkerPose cloth = history(age);
                return Ring{ cloth.hipYaw, std::remainder(cloth.hipYaw - history(age + .52f).hipYaw, k_turn) / 1.11f,
                              .50f * (cloth.bodyX - pose.bodyX) };
            };
            const Ring hip = ring(0);
            const Ring knee = ring(.26f);
            const Ring hem = ring(.57f);
            const auto atDepth = [&](float v) {
                const Ring& a = v < .5f ? hip : knee;
                const Ring& b = v < .5f ? knee : hem;
                const float t = v < .5f ? 2 * v : 2 * v - 1;
                return Ring{ a.yaw + t * std::remainder(b.yaw - a.yaw, k_turn), std::lerp(a.spin, b.spin, t),
                              std::lerp(a.drift, b.drift, t) };
            };
            const auto mix = [](FloatPoint a, FloatPoint b, float t) {
                return FloatPoint::between(a, b, t);
            };
            const auto quad = [&](FloatPoint a, FloatPoint b, FloatPoint c, float t) {
                return mix(mix(a, b, t), mix(b, c, t), t);
            };
            const auto cubic = [&](FloatPoint a, FloatPoint b, FloatPoint c, FloatPoint d, float t) {
                return mix(quad(a, b, c, t), quad(b, c, d, t), t);
            };
            const auto leftEdge = [&](float v) {
                if (v < .24f)
                {
                    return quad({ -6, -87 }, { -11, -79 }, { -14, -70 }, v / .24f);
                }
                if (v < .67f)
                {
                    return quad({ -14, -70 }, { -21, -52 }, { -31, -41 }, (v - .24f) / .43f);
                }
                if (v < .86f)
                {
                    return cubic({ -31, -41 }, { -38, -35 }, { -38, -39 }, { -47, -37 }, (v - .67f) / .19f);
                }
                return quad({ -47, -37 }, { -50, -30 }, { -56, -28 }, (v - .86f) / .14f);
            };
            const auto rightEdge = [&](float v) {
                if (v < .57f)
                {
                    return cubic({ 7, -87 }, { 9, -78 }, { 10, -67 }, { 13, -56 }, v / .57f);
                }
                return quad({ 13, -56 }, { 16, -43 }, { 21, -32 }, (v - .57f) / .43f);
            };
            const auto hemEdge = [&](float u) {
                if (u < .21f)
                {
                    return cubic({ -56, -28 }, { -49, -25 }, { -46, -17 }, { -40, -18 }, u / .21f);
                }
                if (u < .44f)
                {
                    return quad({ -40, -18 }, { -32, -23 }, { -22, -20 }, (u - .21f) / .23f);
                }
                if (u < .75f)
                {
                    return cubic({ -22, -20 }, { -13, -20 }, { -10, -28 }, { 2, -29 }, (u - .44f) / .31f);
                }
                return cubic({ 2, -29 }, { 9, -28 }, { 14, -36 }, { 21, -32 }, (u - .75f) / .25f);
            };
            const auto drape = [&](float u, float v) {
                return mix(leftEdge(v), rightEdge(v), u) +
                       (hemEdge(u) - mix({ -56, -28 }, { 21, -32 }, u)) * smoothStep(0, 1, v);
            };
            // The belt follows the hips. Lower rings retain the previous heading and translation longer.
            const auto freeSurface = [&](float u, float v) {
                const Ring cloth = atDepth(v);
                const float drop = smoothStep(0, 1, v);
                const float loose = smoothStep(.30f, 1, v);
                const float heading = std::cos(cloth.yaw);
                const float turned = .5f * (1 - heading);
                const FloatPoint base = drape(u, v);
                const FloatPoint other = drape(1 - u, v);
                const FloatPoint p = mix(base, { -other.x, other.y }, turned);
                const float downwind = std::clamp((18 - std::lerp(base.x, other.x, turned)) / 74, 0.0f, 1.0f);
                const float fullness = smoothStep(-86, -22, p.y) * (.26f + .74f * downwind);
                const float delay = .9f * drop + 1.75f * downwind;
                const float gust = std::sin(3 * angle - delay);
                const float ripple = std::sin(6 * angle - 2.7f * delay);
                const float flare = std::abs(cloth.spin);
                const float span = (u - .5f) * 2;
                const float sweep = 5 * cloth.spin + cloth.drift;
                const float liftedEdge = .55f * flare + .45f * span * cloth.spin;
                return FloatPoint {
                    p.x + loose * (sweep + 5 * span * flare) +
                        4.6f * std::sin(std::numbers::pi_v<float> * v) * span * std::abs(std::sin(pose.hipYaw)) -
                        heading * fullness * (4.4f * gust + ripple),
                    p.y - 10 * loose * liftedEdge - 1.8f * loose * flare * std::sin(cloth.yaw + 4 * u) -
                        fullness * (6.4f * gust + 2.2f * ripple)
                };
            };
            struct LegLine
            {
                FloatPoint hip;
                FloatPoint knee;
                FloatPoint ankle;
            };
            const float hipAcross = 1.7f * std::cos(pose.hipYaw) + 5.5f * std::sin(pose.hipYaw);
            const float rootHeight = 1.4f - .56f * std::max(pose.farFoot.lift, pose.nearFoot.lift);
            const auto legLine = [&](const WalkerFoot& foot, float hipX) {
                const float c = std::cos(foot.yaw);
                const FloatPoint h{ hipX, -68 };
                const FloatPoint a{ foot.ballX - pose.bodyX - 8.6f * c, -rootHeight - 3 - foot.lift - foot.rock };
                const FloatPoint delta = a - h;
                const float length = std::hypot(delta.x, delta.y);
                const float bend = std::sqrt(std::max(0.0f, 35 * 35 - length * length * .25f)) *
                                   (.32f + .12f * foot.lift / 7) * c * (1 - pose.standing);
                return LegLine{ h, mix(h, a, .5f) + FloatPoint{ delta.y, -delta.x } * (bend / length), a };
            };
            const LegLine legs[] = { legLine(pose.farFoot, hipAcross), legLine(pose.nearFoot, -hipAcross) };
            const auto clearance = [&](const FloatPoint edge, float side) {
                float push = 0;
                for (const LegLine& leg : legs)
                {
                    const bool thigh = edge.y < leg.knee.y;
                    const FloatPoint a = thigh ? leg.hip : leg.knee;
                    const FloatPoint b = thigh ? leg.knee : leg.ankle;
                    const float t = std::clamp((edge.y - a.y) / (b.y - a.y), 0.0f, 1.0f);
                    const float radius = thigh ? std::lerp(7.1f, 4.6f, t) : std::lerp(4.6f, 2.3f, t);
                    const float penetration = side * (std::lerp(a.x, b.x, t) - edge.x) + radius;
                    push = std::max(push, penetration);
                }
                return side * push * smoothStep(-79, -68, edge.y);
            };
            // Fold the cloth over the advancing thigh before allowing its free edge to swing away.
            const auto surface = [&](float u, float v) {
                FloatPoint p = freeSurface(u, v);
                const float left = clearance(freeSurface(0, v), -1);
                const float right = clearance(freeSurface(1, v), 1);
                p.x += left * (1 - u) * (1 - u) + right * u * u;
                return p;
            };

            const float leftProfile = (1 - std::cos(yaw)) * .5f;
            const auto edge = [&](float x, float y, float leftX, float leftY) {
                return bodiceAt(std::lerp(x, leftX, leftProfile), std::lerp(y, leftY, leftProfile));
            };
            PixelPath dress;
            dress.moveTo(waistBend.transform(neckline.left));
            dress.quadTo(bodiceAt(0, -110), waistBend.transform(neckline.right));
            dress.cubicTo(edge(7, -110, 8.6f, -111), edge(12, -105, 10, -106), edge(10, -100, 10, -103));
            dress.quadTo(edge(7, -92, 7, -96), surface(1, 0));
            constexpr int sideSteps = 30;
            constexpr int edgeSteps = 56;
            for (int i = 1; i <= sideSteps; ++i)
            {
                dress.lineTo(surface(1, static_cast<float>(i) / sideSteps));
            }
            for (int i = 1; i <= edgeSteps; ++i)
            {
                dress.lineTo(surface(1 - static_cast<float>(i) / edgeSteps, 1));
            }
            for (int i = 1; i <= sideSteps; ++i)
            {
                dress.lineTo(surface(0, 1 - static_cast<float>(i) / sideSteps));
            }

            dress.quadTo(edge(-7, -96, -7, -92), edge(-10, -103, -10, -100));
            dress.cubicTo(edge(-10, -106, -12, -105), edge(-8.6f, -111, -7, -110),
                          waistBend.transform(neckline.left));
            dress.close();
            const float heading = std::cos(yaw);
            fillShape(torso, dress,
                      LinearGradient {
                          { -10 * heading, -112 },
                          { 2 * heading, -20 },
                          { { 0, 0xFF4D353A }, { 0.43f, 0xFF80503F }, { 0.78f, 0xEABA6B45 }, { 1, 0xB9D58252 } } });
            // Project the same fabric pleats around each ring; they narrow as they pass around its side.
            constexpr int pleats = 6;
            constexpr int rows = 24;
            for (int pleat = 0; pleat < pleats; ++pleat)
            {
                const float longitude = k_turn * (static_cast<float>(pleat) + .5f) / pleats;
                const auto direction = [&](float v) {
                    const Ring cloth = atDepth(v);
                    return longitude + cloth.yaw +
                           std::cos(longitude) * (.16f * std::sin(3 * v) * v + .08f * std::sin(3 * angle) * v * v);
                };
                const auto foldAt = [&](float v, float side) {
                    const float phase = direction(v);
                    const float front = std::max(0.0f, std::cos(phase)) * smoothStep(.07f, .32f, std::cos(phase));
                    const float u = .5f + .485f * std::sin(phase) +
                                    side * (.014f + .046f * v) * front * (1 + .18f * std::sin(longitude));
                    return surface(u, v);
                };
                int first = -1;
                const auto depth = [&](int i) {
                    return .035f + .95f * i / rows;
                };
                for (int i = 0; i <= rows + 1; ++i)
                {
                    if (i <= rows && std::cos(direction(depth(i))) > .07f)
                    {
                        if (first < 0)
                        {
                            first = i;
                        }
                    }
                    else if (first >= 0)
                    {
                        if (i - first > 1)
                        {
                            PixelPath fold;
                            fold.moveTo(foldAt(depth(first), -.75f));
                            for (int j = first + 1; j < i; ++j)
                            {
                                fold.lineTo(foldAt(depth(j), -.75f));
                            }
                            for (int j = i - 1; j >= first; --j)
                            {
                                fold.lineTo(foldAt(depth(j), .75f));
                            }
                            fold.close();
                            fillShape(
                                torso, fold,
                                LinearGradient{ { 0, -86 },
                                                 { 0, -20 },
                                                 { { 0, 0x19644340 }, { .48f, 0x5669423B }, { 1, 0x786E443B } } });
                        }
                        first = -1;
                    }
                }
            }
            // A sliver of lining shows on the side lifted by the turn, then disappears as the skirt settles.
            const float flare = std::abs(hem.spin);
            const auto lining = [&](float u) {
                const float side = (2 * u - 1) * hem.spin;
                const float width = (.046f * flare + .041f * side) * std::sin(std::numbers::pi_v<float> * u);
                return surface(u, 1 - width);
            };
            PixelPath underside;
            underside.moveTo(surface(0, 1));
            for (int i = 1; i <= edgeSteps; ++i)
            {
                underside.lineTo(surface(static_cast<float>(i) / edgeSteps, 1));
            }
            for (int i = edgeSteps; i >= 0; --i)
            {
                underside.lineTo(lining(static_cast<float>(i) / edgeSteps));
            }
            underside.close();
            fillShape(torso, underside, SolidColor{ Color(0xFF75483D).withOpacity(.51f * flare) });

            PixelPath light;
            light.moveTo(bodiceAt(5 * std::cos(yaw), -112));
            light.quadTo(bodiceAt(13 * std::cos(yaw), -105), bodiceAt(9.8f * std::cos(yaw), -99));
            strokeShape(torso, light, SolidColor{ 0xB7F7BA77 }, .75f);
        }

        void drawHead(const SceneFrame& upper, const Neckline& neckline, const float yaw, const float breeze)
        {
            const float c = std::cos(yaw);
            const float side = c >= 0 ? 1.0f : -1.0f;
            const float profile = smoothStep(0, 1, std::abs(c));
            const float center = .5f * (neckline.left.x + neckline.right.x);
            const float shift = center - 1.8f * c;
            const SceneFrame f = upper.within(Matrix3x2::Translation(shift, 0));
            const FloatPoint offset{ shift, 0 };
            const FloatPoint nape = (side > 0 ? neckline.left : neckline.right) - offset;
            const FloatPoint throat = (side > 0 ? neckline.right : neckline.left) - offset;
            const auto point = [&](float sx, float sy, float fx, float fy) {
                return FloatPoint{ side * std::lerp(fx, sx, profile), std::lerp(fy, sy, profile) };
            };
            const float back = std::max(0.0f, -std::sin(yaw));
            const float bunX = -12.8f * c;
            const float bunY = -134.0f + 7.8f * profile + 7 * back;
            for (int i = 0; i < 3; ++i)
            {
                PixelPath strand;
                const float y = bunY - 2 + 1.6f * i;
                strand.moveTo(bunX + c, y);
                strand.cubicTo({ bunX - 6 * c, y + 4 }, { bunX - 8 * c, y - 5 + breeze },
                               { bunX + (-16 + i * 1.5f) * c, y - 1 + breeze });
                strokeShape(f, strand, SolidColor{ 0xFF68423E }, 0.72f);
            }
            fillOval(f, { bunX, bunY }, 5.9f, 5.6f, SolidColor{ 0xFF44313A });
            PixelPath face;
            face.moveTo(nape);
            face.quadTo(point(-1, -116, -3, -116), point(-5, -123, -4.5f, -119));
            face.cubicTo(point(-13, -137, -11.4f, -123), point(-1, -147, -15, -140), point(9, -138, 0, -141));
            face.quadTo(point(13, -136, 11.5f, -141), point(12, -131.5f, 11.3f, -131));
            face.quadTo(point(12, -129, 11.2f, -128), point(14.3f, -126.8f, 10.3f, -125.2f));
            face.quadTo(point(15, -125.8f, 10, -124), point(12.6f, -125.4f, 9.1f, -122.9f));
            face.lineTo(point(12.2f, -123.5f, 8.1f, -121.4f));
            face.quadTo(point(13.1f, -122.2f, 7.1f, -120), point(11.5f, -122, 6.5f, -119.6f));
            face.quadTo(point(11.2f, -118, 5.5f, -118.5f), point(7.5f, -119.3f, 4.5f, -119));
            face.quadTo(point(4, -121, 3.7f, -116.6f), point(5, -116, 4.1f, -115.2f));
            face.quadTo(point(4.8f, -114.8f, 4.2f, -114.8f), throat);
            // Continue beneath the curved neckline so its entire opening shows skin.
            face.lineTo(throat + FloatPoint{ 0, 5 });
            face.lineTo(nape + FloatPoint{ 0, 5 });
            face.close();
            fillShape(f, face, SolidColor{ 0xFF5C3B38 });
            PixelPath hair;
            hair.moveTo(point(12, -134, 11.5f, -128.7f));
            hair.cubicTo(point(6, -146, 12, -147.2f), point(-5, -143, -12, -147.2f),
                         point(-8.5f, -136, -11.5f, -128.7f));
            hair.quadTo(point(-12, -132, -10.7f, -131.6f + 7 * back), point(-13, -126, -8.2f, -133 + 10 * back));
            hair.quadTo(point(-11, -120, -5, -134 + 12 * back), point(-5.2f, -122, 0, -132.1f + 13 * back));
            hair.quadTo(point(0, -125, 5, -134 + 12 * back), point(1, -132, 8.2f, -133 + 10 * back));
            hair.quadTo(point(7, -131.6f, 10.7f, -131.6f + 7 * back), point(12, -134, 11.5f, -128.7f));
            hair.close();
            fillShape(f, hair, SolidColor{ 0xFF382C35 });
            if (back > 0)
            {
                fillOval(f, { bunX, bunY }, 5.9f, 5.6f,
                    SolidColor{ Color(0xFF44313A).withOpacity(smoothStep(0, .75f, back)) });
            }
            const float reveal = back > 0 ? 0 : 1 - profile;
            if (reveal > 0.02f)
            {
                for (const float eye : { -1.0f, 1.0f })
                {
                    const float x = 4.5f * c + eye * (3.7f + 0.4f * reveal);
                    PixelPath lid;
                    lid.moveTo(x - 1.65f, -128);
                    lid.quadTo({ x, -128.7f }, { x + 1.4f, -128.15f });
                    strokeShape(f, lid, SolidColor{ Color(0xFF382C35).withOpacity(0.68f * reveal) }, 0.52f);
                }
                const float mid = 5.2f * c;
                PixelPath nose;
                nose.moveTo(mid + .25f, -127.7f);
                nose.quadTo({ mid + .35f, -125.4f }, { mid + 1.02f, -124.5f });
                nose.quadTo({ mid + .55f, -124.05f }, { mid - .55f, -124.25f });
                strokeShape(f, nose, SolidColor{ Color(0xFF805347).withOpacity(.70f * reveal) }, .48f);
                PixelPath mouth;
                mouth.moveTo(mid - 1.6f, -121.75f);
                mouth.quadTo({ mid, -121.05f }, { mid + 1.65f, -121.65f });
                strokeShape(f, mouth, SolidColor{ Color(0xFF442F35).withOpacity(.62f * reveal) }, .48f);
            }
        }

        void drawArm(const SceneFrame& frame, const float side, const float yaw, const float opening, const float sway)
        {
            const float c = std::cos(yaw);
            const float front = std::abs(std::sin(yaw));
            const float lead = (1 + side * c) * 0.5f;
            const float shoulderX = std::lerp(4.2f, 11.5f, front);
            const float elbowX = 22 + 8 * front + 2.5f * opening;
            const float wristX = 40 + 13 * front + 4 * opening;
            const float elbowY = std::lerp(-89.5f, -96.3f, lead) - 4.0f * opening + 0.5f * side * sway;
            const float wristY = std::lerp(-77.5f, -107.5f, lead) - 8 * opening + 1.3f * side * sway;
            const auto atSide = [&](float x, float y) {
                return FloatPoint{ side * x, y };
            };
            PixelPath arm;
            arm.moveTo(atSide(shoulderX - 4.8f, -109.7f));
            arm.quadTo(atSide(shoulderX, -110.8f), atSide(shoulderX + 5.2f, -106.2f));
            arm.quadTo(atSide(elbowX - 4, elbowY - 2.7f), atSide(elbowX, elbowY - 1.7f));
            arm.cubicTo(atSide(elbowX + 3.8f, elbowY - 0.7f), atSide(wristX - 4.5f, wristY - .8f), atSide(wristX, wristY - 1.7f));
            arm.quadTo(atSide(wristX + 3, wristY - 2.7f), atSide(wristX + 7.4f, wristY + 1.1f));
            arm.quadTo(atSide(wristX + 8, wristY + 2.1f), atSide(wristX + 2.8f, wristY + .2f));
            arm.lineTo(atSide(wristX + 5.6f, wristY + 3.6f));
            arm.quadTo(atSide(wristX + 5.3f, wristY + 4.6f), atSide(wristX + .2f, wristY + 1.7f));
            arm.cubicTo(atSide(wristX - 4, wristY + 1.1f), atSide(elbowX + 6, elbowY + 4.1f), atSide(elbowX - .8f, elbowY + 2.8f));
            arm.quadTo(atSide(shoulderX + .5f, -99.5f), atSide(shoulderX - 5.2f, -104.8f));
            arm.close();
            fillShape(frame, arm, SolidColor{ Color(Color(0xFF553A3B), Color(0xFF714840), lead) });
        }

        void drawLeg(const SceneFrame& world, const WalkerFoot& foot, const FloatPoint worldHip,
                     const float floorAtBall, const float worldGrade, const float standing, const Color skin)
        {
            const float heading = std::cos(foot.yaw);
            const float front = std::abs(std::sin(foot.yaw));
            const float side = heading >= 0 ? 1.0f : -1.0f;
            const SceneFrame frame = world.within(Matrix3x2::Translation(foot.ballX, 0) * Matrix3x2::Scale(side, 1));
            const FloatPoint hip{ (worldHip.x - foot.ballX) * side, worldHip.y };
            const float profile = std::abs(heading);
            const float heelX = -k_soleLength * profile;
            const float ground = floorAtBall + heelX * worldGrade * side;
            const FloatPoint ankle = { heelX, ground - 3 - foot.lift - foot.rock };
            const float dx = ankle.x - hip.x;
            const float dy = ankle.y - hip.y;
            const float dist = std::hypot(dx, dy);
            const float bend = std::sqrt(std::max(0.0f, 35 * 35 - dist * dist * 0.25f)) *
                               (0.32f + 0.12f * foot.lift / 7) * profile * (1 - standing);
            const FloatPoint knee = FloatPoint::between(hip, ankle, 0.5f) + FloatPoint{ dy, -dx } * (bend / dist);
            const float slope = dx / dy;
            PixelPath leg;
            leg.moveTo(hip.x - 5.8f, hip.y);
            leg.quadTo({ hip.x - 5.1f + 12 * slope, hip.y + 12 }, { knee.x - 3.6f, knee.y });
            leg.cubicTo({ knee.x - 4.6f + 7 * slope, knee.y + 7 }, { ankle.x - 1.8f - 7 * slope, ankle.y - 7 },
                        { ankle.x - 1.6f, ankle.y + 1.6f });
            leg.quadTo({ ankle.x, ankle.y + 2 }, { ankle.x + 1.7f, ankle.y + 1.55f });
            leg.quadTo({ knee.x + 2.1f + 5 * slope, knee.y + 5 }, { knee.x + 3.8f, knee.y });
            leg.quadTo({ hip.x + 7 + 14 * slope, hip.y + 14 }, { hip.x + 5.8f, hip.y });
            leg.close();
            fillShape(frame, leg, SolidColor{ skin });
            const float heelY = ground - foot.lift - foot.rock;
            const float toeY = floorAtBall - 0.38f * foot.lift;
            const float left = std::min(heelX - 2.1f, -1.5f - 1.15f * front);
            const float right = std::max(heelX + 2.1f, 1.5f + 1.15f * front);
            const auto soleAt = [&](float x) {
                const float u = (heelX - x) * heelX / std::max(2.0f, heelX * heelX);
                const float sideSole = std::lerp(heelY, toeY, std::clamp(u, 0.0f, 1.0f));
                return std::lerp(toeY, sideSole, smoothStep(0.08f, 0.28f, std::abs(profile)));
            };
            PixelPath sole;
            sole.moveTo(heelX - 1.6f, ankle.y - 2);
            sole.quadTo({ std::lerp(heelX, left, .65f), soleAt(left) - 2.7f }, { left, soleAt(left) - 1.0f });
            sole.quadTo({ left - .15f, soleAt(left) }, { left + 1.2f, soleAt(left) });
            sole.lineTo(right - 1.2f, soleAt(right));
            sole.quadTo({ right + .2f, soleAt(right) }, { right, soleAt(right) - 1.1f });
            sole.quadTo({ std::lerp(heelX, right, .6f), soleAt(right) - 2.1f }, { heelX + 1.6f, ankle.y - 2 });
            sole.close();
            fillShape(frame, sole, SolidColor{ skin });
        }

        void drawWalker(const SceneFrame& world, const WireSpan& wire, const WirePass& pass, const WalkerPose& pose,
                        const float seconds, const float angle, const float direction)
        {
            const float span = wire.rightAnchor.x - wire.leftAnchor.x;
            const auto worldHeight = [&](float x) {
                const float u = (x - wire.leftAnchor.x) / span;
                const auto deflect = [&](const WalkerFoot& foot) {
                    return foot.load * pointLoadSag(u, (direction * foot.ballX - wire.leftAnchor.x) / span);
                };
                return std::lerp(wire.leftAnchor.y, wire.rightAnchor.y, u) +
                       4 * wire.sag * std::lerp(deflect(pose.farFoot) + deflect(pose.nearFoot), u * (1 - u), .12f);
            };
            FloatPoint spanStart = wire.leftAnchor;
            PixelPath cable;
            cable.moveTo(spanStart);
            const auto addSpan = [&](float x, float wiggle) {
                FloatPoint spanEnd{ x, worldHeight(x) };
                float midX = (spanStart.x + x) * .5f;
                cable.quadTo({ midX, 2 * (worldHeight(midX) + wiggle) - .5f * (spanStart.y + spanEnd.y) }, spanEnd);
                spanStart = spanEnd;
            };
            addSpan(std::min(direction * pose.farFoot.ballX, direction * pose.nearFoot.ballX), wire.leftDeflection);
            addSpan(std::max(direction * pose.farFoot.ballX, direction * pose.nearFoot.ballX), 0);
            addSpan(wire.rightAnchor.x, wire.rightDeflection);
            strokeShape(world, cable, SolidColor{ 0xFF544044 }, wire.thickness);

            const SceneFrame figure = world.within(Matrix3x2::Scale(direction, 1));
            const auto height = [&](float x) {
                return worldHeight(direction * x);
            };
            float bodyHeight = height(pose.bodyX) + 1.4f - .56f * std::max(pose.farFoot.lift, pose.nearFoot.lift);
            float bodyX = pose.bodyX;
            const float hipAcross = 1.7f * std::cos(pose.hipYaw) + 5.5f * std::sin(pose.hipYaw);
            if (pose.standing > 0)
            {
                const float farHeel = pose.farFoot.ballX - k_soleLength;
                const float nearHeel = pose.nearFoot.ballX - k_soleLength;
                const FloatPoint far = { farHeel - hipAcross, height(farHeel) - k_ankleHeight };
                const FloatPoint near = { nearHeel + hipAcross, height(nearHeel) - k_ankleHeight };
                const FloatPoint stance = near - far;
                const float width = std::hypot(stance.x, stance.y);
                const float rise =
                    std::sqrt(std::max(0.0f, 4 * k_legSegmentLength * k_legSegmentLength - .25f * width * width));
                const FloatPoint pelvis =
                    FloatPoint::between(far, near, .5f) +
                    FloatPoint{ stance.y, -stance.x } * (std::copysign(rise, stance.x) / width);
                bodyHeight = std::lerp(bodyHeight, pelvis.y + k_hipHeight, pose.standing);
                bodyX = std::lerp(bodyX, pelvis.x, pose.standing);
            }
            const Color dark(0xFF65443E);
            const Color light(0xFF966247);
            const float depth = (1 + std::abs(std::cos(pose.hipYaw))) * .5f;
            const auto drawFootAndLeg = [&](const WalkerFoot& foot, float x, Color skin) {
                const float grade = (height(foot.ballX + 1) - height(foot.ballX - 1)) * .5f;
                drawLeg(figure, foot, { x, bodyHeight - 68 }, height(foot.ballX), grade, pose.standing, skin);
            };
            drawFootAndLeg(pose.farFoot, bodyX + hipAcross, Color(dark, light, depth));
            drawFootAndLeg(pose.nearFoot, bodyX - hipAcross, Color(light, dark, depth));
            const SceneFrame torso = figure.within(Matrix3x2::Translation(bodyX, bodyHeight));
            const Matrix3x2 lean = Matrix3x2::Translation(0, k_waistY) * Matrix3x2::RotationDeg(pose.lean) *
                                   Matrix3x2::Translation(0, -k_waistY);
            const SceneFrame upper = torso.within(lean);
            const float sway = (std::sin(3 * angle) + pose.standing * .55f * std::sin(5 * angle)) * std::cos(pose.chestYaw);
            drawArm(upper, -1, pose.chestYaw, pose.opening, sway);
            drawArm(upper, 1, pose.chestYaw, pose.opening, sway);
            const Neckline neckline = necklineAt(pose.chestYaw);
            drawHead(upper, neckline, pose.headYaw, 2.25f * std::sin(4 * angle));
            drawDress(torso, angle, lean, pose, neckline, pass, seconds);
        }

    }

    void HighWireScene::drawIcon(Canvas& canvas, const FloatRect& bounds) const
    {
        if (bounds.empty())
        {
            return;
        }
        const SceneFrame frame = SceneFrame::Spanning(canvas, bounds, 164);
        const SceneFrame figure = frame.within(Matrix3x2::Translation(frame.width * 0.5f,
            frame.height * 0.5f + frame.unit * 68) * Matrix3x2::Scale(frame.unit));
        fillDisc(figure, { 0, -64 }, 65, SolidColor{ 0xFFFFCC8D });
        const WirePass pass;
        WalkerPose pose = pass.poseAt(0);
        pose.standing = 1;
        drawWalker(figure, { { -70, -8 }, { 70, -8 }, 8, 3 }, pass, pose, 0, 0, 1);
    }

    SceneReadoutColors HighWireScene::readoutColors() const
    {
        return { .field = 0xFF7C5260, .series = 0xFF533B50, .ink = 0xFF382C39 };
    }

    void HighWireScene::prepare(const SceneParams& params)
    {
        SceneParams cityParams = params;
        cityParams.bounds = cameraBounds(params.bounds);
        m_sky.prepare(cityParams);
        for (SceneLayer& buildings : m_buildings)
            buildings.prepare(cityParams);
    }

    void HighWireScene::draw(Graphics::Canvas& canvas, const FloatRect& bounds, const SceneTime time)
    {
        if (bounds.empty())
        {
            return;
        }
        const float cycle = fractionalPart(time.cycleTime);
        const SceneFrame view = SceneFrame::FromBounds(canvas, cameraBounds(bounds));
        const CameraPose camera = cameraPose(bounds, cycle);
        const FloatPoint center{ view.width * .5f, view.height * .5f };
        const SceneFrame frame = view.within(Matrix3x2::Translation(center + camera.aim)
            * Matrix3x2::Rotation(camera.roll) * Matrix3x2::Translation(-center.x, -center.y));
        const FloatPoint citySway = camera.travel * .5f;
        const Avenue street = avenueIn(frame);
        const Avenue avenue = avenueIn(frame.within(Matrix3x2::Translation(camera.travel * 1.85f)));
        canvas.pushClip(bounds);
        m_sky.draw(frame);
        for (std::size_t layer = 0; layer < m_buildings.size(); ++layer)
            m_buildings[layer].draw(frame, citySway * (k_horizonParallax + k_buildingDepths[layer]));
        const SceneFrame ground = roadFrame(street, citySway);
        drawRoadMarks(street, ground);
        drawTraffic(street, ground, cycle);
        drawBalcony(avenue, -1);
        drawBalcony(avenue, 1);
        const float figureScale = std::min(avenue.height * 0.00074f, 0.75f);
        const FloatPoint leftAnchor = avenue.wireAnchor(-1);
        const FloatPoint rightAnchor = avenue.wireAnchor(1);
        const FloatPoint origin = { .5f * (leftAnchor.x + rightAnchor.x), avenue.height * .465f };
        const SceneFrame figure = avenue.frame.within(Matrix3x2::Translation(origin)
            * Matrix3x2::Scale(figureScale));
        const float thickness = 1.35f / figureScale;
        const WireSpan wire = {
            (leftAnchor - origin) * (1 / figureScale),
            (rightAnchor - origin) * (1 / figureScale),
            avenue.height * 0.045f / figureScale,
            thickness,
            thickness * windTremor(cycle, 147),
            thickness * windTremor(cycle - 0.008f, 169)
        };
        const float half = 2 * cycle;
        const std::uint32_t slot = half >= 1 ? 1u : 0u;
        std::uint32_t passNumber = 2u * static_cast<std::uint32_t>(time.cyclesPassed) + slot;
        float seconds = (half - static_cast<float>(slot)) * k_passSeconds;
        if (seconds < startDelay(passNumber))
        {
            --passNumber;
            seconds += k_passSeconds;
        }
        seconds -= startDelay(passNumber);
        const float reach = std::min(285.0f, .52f * wire.rightAnchor.x);
        const WirePass pass = walkingPass(passNumber, reach);
        const float direction = (passNumber & 1u) == 0 ? 1.0f : -1.0f;
        drawWalker(figure, wire, pass, pass.poseAt(seconds), seconds, 4 * k_turn * cycle, direction);
        canvas.popClip();
    }

    void HighWireScene::drawSky(const SceneFrame& frame)
    {
        const Avenue avenue = avenueIn(frame);
        const SceneFrame& sky = avenue.frame;
        const float width = avenue.halfWidth;
        const float height = avenue.height;
        fillBox(sky, { -width, 0, width, height }, LinearGradient{ { 0, 0 }, { 0, height }, {
            { 0, 0xFF966F80 }, { 0.19f, 0xFFEAA289 }, { 0.405f, 0xFFFFCA88 },
            { 0.55f, 0xFFF8A665 }, { 0.70f, 0xFFC98A79 }, { 1, 0xFF665261 }
        } });
        const FloatPoint sun = sunPosition(avenue);
        drawGlow(sky, sun, 205, 0xBDFFDE89, 0.78f);
        drawGlow(sky, sun, 96, 0xD8FFEBAB);
        drawSkyDetails(avenue);
    }

    void HighWireScene::drawBuildings(const SceneFrame& frame, const std::size_t layer)
    {
        const Avenue avenue = avenueIn(frame);
        if (layer == 0)
        {
            drawDistantRoofs(avenue);
            drawRoadSurface(avenue);
        }
        const float farDepth = layer == 0 ? 0 : std::midpoint(k_buildingDepths[layer - 1], k_buildingDepths[layer]);
        const float nearDepth = layer + 1 == k_buildingDepths.size() ? std::numeric_limits<float>::infinity()
            : std::midpoint(k_buildingDepths[layer], k_buildingDepths[layer + 1]);
        for (const int side : { -1, 1 })
        {
            float back = side < 0 ? 0.06f : 0.07f;
            for (int i = 0; back * avenue.roadHalfWidth < avenue.halfWidth; ++i)
            {
                const int index = i + (side + 1) * 31;
                const float front = back * (1.24f + 0.32f * pseudoRandom(index, 3));
                const float depth = std::midpoint(back, front);
                if (depth >= nearDepth)
                    break;
                if (depth >= farDepth)
                    drawBuilding(avenue, side, index, back, front);
                back = front * 1.045f;
            }
        }
    }
}
