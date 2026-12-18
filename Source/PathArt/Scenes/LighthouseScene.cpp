module ClaFi.PathArt.LighthouseScene;

import ClaFi.PathArt.FogEffect;
import ClaFi.PathArt.Scene;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.PathArt.SceneLayer;
import ClaFi.PathArt.ShootingStarsEffect;
import ClaFi.PathArt.StarsEffect;
import ClaFi.PathArt.WaterReflection;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    using namespace ::ClaFi::Graphics;

    namespace
    {
        constexpr float k_breachInterval{ 20.0f };

        float breachStartAt(const int breach)
        {
            return breach * k_breachInterval + std::lerp(7.0f, 13.0f, pseudoRandom(breach));
        }

        constexpr float k_horizonShare{ 0.67f };
        constexpr float k_moonShare{ 0.26f };
        constexpr FloatPoint k_towerFootShare{ 0.72f, 0.64f };
        constexpr FloatPoint k_headlandToe{ -132, 73 };
        constexpr std::array<FloatPoint, 7> k_headlandRidge{ {
            { -102, 52 }, { -81, 37 }, { -65, 23 }, { -59, 11 }, { -45, 1 }, { 33, -4 }, { 57, 5 }
        } };
        constexpr FloatPoint k_shoreBend{ 18, 109 };
        constexpr float k_shoreFootX{ 63 };
        constexpr FloatPoint k_reef{ -150, 85 };
        constexpr Color k_foamColor{ 0xFFDBD3C6 };
        constexpr float k_fleckThickness{ 0.875f };
        constexpr int k_openWaterFleckCount{ 100 };
        constexpr int k_moonGlintCount{ 40 };
        constexpr FloatPoint k_towerOrigin{ 0, -70 };
        constexpr FloatPoint k_lamp{ 0, -88 };
        const FloatRect k_secondFloorWindow{ -3.4f, -3, 2.6f, 7 };
        constexpr float k_doorwayScale{ 0.6885f };
        constexpr float k_leftJamb{ -9.4f };
        constexpr float k_openDoorEdge{ 3.2f };
        constexpr float k_doorHingeX{ 5.6f };
        constexpr float k_doorHeadY{ 39.0f };
        constexpr FloatPoint k_sill{ (k_leftJamb + k_openDoorEdge) * 0.5f, 65.6f };
        constexpr FloatPoint k_doorwayLightReach{ -57.75f, 34.36f };

        void fillPolygon(const SceneFrame& frame, std::initializer_list<FloatPoint> corners,
            const Brush& brush)
        {
            PixelPath path;
            path.addRoundedPolygon(corners, 0);
            fillShape(frame, path, brush);
        }

        SceneFrame doorwayFrame(const SceneFrame& tower)
        {
            return tower.within(Matrix3x2::Translation(k_sill * (1 - k_doorwayScale))
                * Matrix3x2::Scale(k_doorwayScale));
        }

        void drawDoorway(const SceneFrame& tower)
        {
            const SceneFrame frame = doorwayFrame(tower);
            fillOval(tower, { k_sill.x, 58 }, 24, 23, RadialGradient{
                .center = {}, .radiusX = 24, .radiusY = 23,
                .stops = { { 0, 0x94FFE79A }, { 0.28f, 0x61FFDF86 }, { 0.64f, 0x20EBC288 },
                    { 1, 0x00EBC288 } }
            });
            fillRoundedBox(frame, { k_leftJamb - 1, k_doorHeadY - 1, k_doorHingeX + 1, 66 },
                1.1f, SolidColor{ 0xFFA38C60 });
            fillRoundedBox(frame, { k_leftJamb, k_doorHeadY, k_doorHingeX, k_sill.y }, 0.7f,
                LinearGradient::Simple({ 0, k_doorHeadY }, { 0, k_sill.y }, 0xFFFFE99A, 0xFFFFF3BE));
            fillOval(tower, k_sill + k_doorwayLightReach * 0.275f, 27, 4.3f, RadialGradient{
                .center = {}, .offset = { 12, 0 }, .radiusX = 27, .radiusY = 4.3f,
                .stops = { { 0, 0x5DFFCF88 }, { 1, 0x00F6C784 } }
            }, std::atan2(-k_doorwayLightReach.y, -k_doorwayLightReach.x));
            const FloatPoint doorTop{ k_openDoorEdge, k_doorHeadY + 1.7f };
            const FloatPoint doorBottom{ k_openDoorEdge, k_sill.y - 1 };
            fillPolygon(frame, { { k_doorHingeX, k_doorHeadY }, doorTop, doorBottom, { k_doorHingeX, k_sill.y } },
                LinearGradient::Simple({ k_openDoorEdge, 52 }, { k_doorHingeX, 52 }, 0xFF915F49, 0xFF4A4146));
            drawSegment(frame, doorTop, doorBottom, SolidColor{ 0xBFFFCC83 }, 0.5f);
        }

        PixelPath headlandShelf(const FloatPoint foot)
        {
            PixelPath shelf;
            shelf.moveTo(foot + k_headlandRidge.front());
            for (const FloatPoint corner : std::span{ k_headlandRidge }.subspan(1))
                shelf.lineTo(foot + corner);
            shelf.lineTo(foot + FloatPoint{ -20, 9 });
            shelf.lineTo(foot + FloatPoint{ -37, 17 });
            shelf.lineTo(foot + FloatPoint{ -62, 28 });
            shelf.close();
            return shelf;
        }

        void drawDoorwaySpill(const SceneFrame& tower, const float reachScale,
            const std::span<const FloatPoint> silhouette, const float keeperOpacity)
        {
            const FloatPoint reach = k_doorwayLightReach * reachScale;
            const LinearGradient light{ k_sill, { k_sill.x, k_sill.y + reach.y }, {
                { 0, 0x3DFFE5AA }, { 0.48f, 0x2AFFD58F }, { 0.80f, 0x16F6C784 }, { 1, 0x00F6C784 }
            } };
            LinearGradient transmitted = light;
            for (GradientStop& stop : transmitted.stops)
                stop.color = stop.color.faded(1.0f - 0.94f * keeperOpacity);

            PixelPath ground = headlandShelf(k_towerOrigin * -1.0f);
            const std::array<FloatPoint, 4> plinth{ { { -35, 65 }, { 35, 65 }, { 35, 71 }, { -35, 71 } } };
            ground.addRoundedPolygon(plinth, 2);
            const ScopedCanvasClip clipScope{ tower.canvas, ground, &tower.toCanvas };

            // Light from different parts of the lamp separates at a distance, softening both edges.
            for (int sample = -3; sample <= 3; ++sample)
            {
                const auto onStone = [&](const float across, const float depth) {
                    const float spread = std::lerp(k_doorwayScale, 6.65f, depth * reachScale);
                    return k_sill + reach * depth + FloatPoint{
                        (across - k_sill.x) * spread + sample * depth * reachScale, 0 };
                };
                PixelPath shadow;
                if (!silhouette.empty())
                {
                    // Rays through higher points of the figure meet the ground farther from the sill.
                    const auto project = [&](const FloatPoint point) {
                        const float depth = point.y / (46.0f - point.y);
                        return onStone(std::clamp(point.x, k_leftJamb, k_openDoorEdge), depth);
                    };
                    shadow.moveTo(project(silhouette.front()));
                    for (const FloatPoint point : silhouette.subspan(1))
                        shadow.lineTo(project(point));
                    shadow.close();
                    fillShape(tower, shadow, transmitted);
                }
                PixelPath lit = shadow;
                lit.setFillRule(FillRule::EvenOdd);
                const std::array corners{ onStone(k_leftJamb, 0), onStone(k_openDoorEdge, 0),
                    onStone(k_openDoorEdge, 1), onStone(k_leftJamb, 1) };
                lit.addRoundedPolygon(corners, 0);
                fillShape(tower, lit, light);
            }
        }

        struct KeeperVisit
        {
            bool second;
            float elapsed;
            float turnHomeAt;
            float walk;
        };

        KeeperVisit keeperVisitAt(const float seconds)
        {
            constexpr float k_secondVisitSeconds{ 74 };
            const bool secondVisit = seconds >= k_secondVisitSeconds;
            const float visit = secondVisit ? seconds - k_secondVisitSeconds : seconds;
            const float turnHomeAt = secondVisit ? 18.0f : 57.0f;
            const float walk = 1 - smoothStep(0, 6, visit) + smoothStep(turnHomeAt + 3, turnHomeAt + 9, visit);
            return { secondVisit, visit, turnHomeAt, walk };
        }

        void drawLightkeeperAndSpill(const SceneFrame& tower, const KeeperVisit& keeper, const float spillReach = 1.0f)
        {
            const auto& [secondVisit, visit, turnHomeAt, walk] = keeper;
            const float opacity = 1.0f - smoothStep(0.20f, 0.98f, walk);
            if (opacity <= 0)
            {
                drawDoorwaySpill(tower, spillReach, {}, 0);
                return;
            }

            const float turnInside = smoothStep(turnHomeAt, turnHomeAt + 3, visit);
            const float headAngle = k_2Pi * (0.38f * smoothStep(5.4f, 6.4f, visit)
                + 0.28f * smoothStep(0, 0.8f, turnInside));
            const float bodyAngle = k_2Pi * (0.32f * smoothStep(5.6f, 6.9f, visit)
                + 0.32f * smoothStep(0.12f, 1, turnInside));
            const float headFacing = std::cos(headAngle);
            const float bodyFacing = std::cos(bodyAngle);
            const float shoulderView = std::sin(bodyAngle);
            const float backView = std::max(0.0f, -shoulderView);
            constexpr FloatPoint k_pathInside{ -5.8f, -4.8f };
            constexpr float k_stepPairs{ 6.0f };
            const float size = 1.0f - 0.24f * walk;
            const float stepPhase = fractionalPart(k_stepPairs * walk);
            const float stride = std::sin(k_2Pi * stepPhase);
            const float rise = 0.10f * stride * stride;
            const FloatPoint feet = FloatPoint{ -2.1f, k_sill.y - rise } + k_pathInside * walk;
            const SceneFrame doorway = doorwayFrame(tower);
            const SceneFrame frame = doorway.within(Matrix3x2::Translation(feet) * Matrix3x2::Scale(size));
            const auto ankleAt = [&](const float hipX, const float step) {
                const float lift = 0.4f * (4 * step * (1 - step));
                return FloatPoint{ hipX, -1 } + (k_pathInside * ((step - stepPhase) / k_stepPairs)
                    + FloatPoint{ 0, rise - lift }) * (1.0f / size);
            };
            const float stance = 0.65f + 0.45f * std::abs(shoulderView);
            const FloatPoint leftAnkle = ankleAt(-stance, smoothStep(0, 0.5f, stepPhase));
            const FloatPoint rightAnkle = ankleAt(stance, smoothStep(0.5f, 1, stepPhase));
            const float shoulder = 2.55f + 1.15f * std::abs(shoulderView);
            const float lean = 0.8f * bodyFacing;
            const float headX = lean + 0.35f * headFacing;
            const float profile = headFacing * (1 - 0.6f * backView);
            constexpr float k_lastPortraitAt{ 49.5f };
            const float portraitAt = visit < k_lastPortraitAt ? 28.25f : k_lastPortraitAt;
            const float shot = visit - (secondVisit ? 9.0f : portraitAt);
            const float photo = smoothStep(0, 2.5f, shot) * (1 - smoothStep(5, 7.5f, shot));
            const FloatPoint sleeve{ lean - shoulder, -13 };
            const FloatPoint hem{ -shoulder - 1, -4.7f };
            const FloatPoint pocket = FloatPoint::between(sleeve, hem, 0.55f);
            const FloatPoint elbow = FloatPoint::between(pocket, { -5.4f, -10.7f }, photo);
            // Held upright for both pictures on the first visit and sideways on the second visit.
            const FloatPoint hand = FloatPoint::between(pocket,
                secondVisit ? FloatPoint{ -4.2f, -16.4f } : FloatPoint{ -4.9f, -15.6f }, photo);
            const float phoneWidth = secondVisit ? 2.9f : 1.7f;
            const FloatPoint phoneTop = hand + (secondVisit ? FloatPoint{ 0.45f, -1.6f }
                : FloatPoint{ -0.1f, -3.0f }) * photo;
            const FloatPoint phoneLeft = phoneTop + FloatPoint{ -phoneWidth, 0.1f } * photo;
            const FloatPoint phoneBase = hand + FloatPoint{ -phoneWidth, 0.1f } * photo;
            const auto aboveSill = [&](const float x, const float height) {
                return FloatPoint{ feet.x + x * size, std::max(0.0f, height * size) };
            };
            const auto ontoShadow = [&](const FloatPoint point) { return aboveSill(point.x, -point.y); };
            const std::array outline{
                aboveSill(leftAnkle.x - 0.9f, -leftAnkle.y - 1),
                aboveSill(leftAnkle.x + 0.6f, -leftAnkle.y - 1), aboveSill(0, 4.3f),
                aboveSill(rightAnkle.x - 0.6f, -rightAnkle.y - 1),
                aboveSill(rightAnkle.x + 0.9f, -rightAnkle.y - 1), aboveSill(stance + 1, 4.8f),
                aboveSill(shoulder + 0.8f, 4.9f), aboveSill(lean + shoulder, 13.5f),
                aboveSill(lean + 1.1f, 16.1f), aboveSill(headX + 2, 17.9f),
                aboveSill(headX + profile + 3, 19.2f), aboveSill(headX + 2, 20.2f),
                aboveSill(headX + 0.8f, 20.9f), aboveSill(headX - 0.8f, 20.9f),
                aboveSill(headX - 2, 20.2f), aboveSill(headX + profile - 3, 19.2f),
                aboveSill(headX - 2, 17.9f), aboveSill(lean - 1.1f, 16.1f),
                ontoShadow(sleeve), ontoShadow(hand), ontoShadow(phoneTop), ontoShadow(phoneLeft),
                ontoShadow(phoneBase), ontoShadow(elbow), ontoShadow(pocket), ontoShadow(hem),
                aboveSill(-stance - 1, 4.7f)
            };
            drawDoorwaySpill(tower, spillReach, outline, opacity);

            {
                const ScopedCanvasClip clipScope{ tower.canvas,
                    doorway.toCanvas.mapRect({ k_leftJamb, k_doorHeadY, k_openDoorEdge, 66 }) };
                {
                    const ScopedCanvasOpacity layer{ tower.canvas, opacity };
                    const SolidColor wool = { 0xFF303746 };
                    const auto drawLeg = [&](const float hipX, const FloatPoint ankle) {
                        constexpr float k_legLength{ 5.4f };
                        const FloatPoint towardHip = FloatPoint{ hipX, -6.4f } - ankle;
                        const FloatPoint hip = ankle + towardHip * (k_legLength / towardHip.length());
                        drawSegment(frame, hip, ankle, wool, 1.9f);
                        drawSegment(frame, ankle, ankle + FloatPoint{ 1.3f * bodyFacing, 0.1f }, wool, 1.8f);
                    };
                    drawLeg(-stance, leftAnkle);
                    drawLeg(stance, rightAnkle);
                    if (photo > 0)
                    {
                        fillPolygon(frame, { sleeve, hand, phoneBase, elbow, pocket }, wool);
                        fillPolygon(frame, { hand, phoneTop, phoneLeft, phoneBase }, SolidColor{ 0xFF202934 });
                        drawSegment(frame, phoneTop, hand, SolidColor{ Color{ 0xFFC3C7B0 }.faded(photo) },
                            0.65f * photo);
                    }
                    PixelPath coat;
                    coat.moveTo(lean - 1.1f, -16.1f);
                    coat.quadTo({ lean - shoulder, -15.8f }, { lean - shoulder, -12.8f });
                    coat.lineTo(-shoulder - 1, -4.7f);
                    coat.quadTo({ 0, -3.4f }, { shoulder + 0.8f, -4.9f });
                    coat.lineTo(lean + shoulder, -13.5f);
                    coat.quadTo({ lean + shoulder, -15.8f }, { lean + 1.1f, -16.1f });
                    coat.close();
                    fillShape(frame, coat, wool);
                    const FloatPoint sleeveEnd = FloatPoint::between({ 0.6f * stride - lean + backView, -8.2f },
                        elbow, photo);
                    drawSegment(frame, { lean + 1.8f * backView, -14 }, sleeveEnd,
                        SolidColor{ 0xB06C6261 }, 0.75f);
                    if (backView > 0)
                    {
                        drawSegment(frame, { lean - 1.8f, -15.3f }, { lean + 1.8f, -15.1f },
                            SolidColor{ Color{ 0xC06C6261 }.faded(backView) }, 0.8f);
                    }

                    fillOval(frame, { headX, -17.6f }, 2.05f, 2.4f, wool);
                    fillPolygon(frame, { { headX + headFacing, -18.8f }, { headX + 3.0f * profile, -17.2f },
                        { headX + headFacing, -16.8f } }, wool);
                    const SolidColor cap = { 0xFF39404B };
                    fillOval(frame, { headX, -19.8f }, 2.5f, 1.15f, cap);
                    fillOval(frame, { headX + profile, -19.2f }, 3.0f, 0.55f, cap);
                }
            }
            const float flash = smoothStep(3.65f, 3.71f, shot) * (1 - smoothStep(3.71f, 3.99f, shot));
            if (flash > 0)
            {
                const FloatPoint lens = phoneLeft + FloatPoint{ 0.35f, 0.4f };
                drawGlow(frame, lens, 18, Color{ 0xD5FFF2D6 }.faded(flash));
                drawGlow(frame, lens, 3.5f, Color{ 0xFFFFFFFF }.faded(flash), 0.38f);
                fillDisc(frame, lens, 1.35f, SolidColor{ Color{ 0xFFFFFFFF }.faded(flash) });
            }
        }

        struct TowerPaint
        {
            Color sunlit;
            Color front;
            Color side;
            Color shadow;
        };

        void drawTowerCourse(const SceneFrame& frame, const float top, const float bottom,
            const TowerPaint& paint)
        {
            const auto radiusAt = [](const float y) {
                return std::lerp(17.0f, 32.0f, (y + 70) / 138);
            };
            const float upper = radiusAt(top);
            const float lower = radiusAt(bottom);
            fillPolygon(frame, { { -upper, top }, { upper, top }, { lower, bottom }, { -lower, bottom } },
                LinearGradient::Simple({ -upper, top }, { upper, top }, paint.front, paint.side));
            fillPolygon(frame, { { 0.64f * upper, top }, { upper, top },
                { lower, bottom }, { 0.64f * lower, bottom } },
                LinearGradient::Simple({ 0.64f * upper, top }, { upper, top }, paint.side, paint.shadow));
            fillPolygon(frame, { { -upper, top }, { 5.0f - upper, top },
                { 5.0f - lower, bottom }, { -lower, bottom } }, SolidColor{ paint.sunlit });
        }

        void drawTower(const SceneFrame& frame)
        {
            constexpr TowerPaint k_stone{ 0xFFE4D3B7, 0xFF606274, 0xFF4D566C, 0xFF36445C };
            constexpr TowerPaint k_red{ 0xFFCF6A50, 0xFF5F2431, 0xFF4C202F, 0xFF371B2C };
            drawTowerCourse(frame, -70, 68, k_stone);
            drawTowerCourse(frame, -49, -14, k_red);
            drawTowerCourse(frame, 15, 44, k_red);
            fillPolygon(frame, { { -17, -70 }, { 17, -70 }, { 18, -60 }, { -18, -60 } },
                LinearGradient::Simple({ 0, -70 }, { 0, -60 }, 0x88172438, 0x00172438));
            fillRoundedBox(frame, { -3.4f, -41, 2.6f, -30 }, 2.8f, SolidColor{ 0xFF26293E });
            fillRoundedBox(frame, k_secondFloorWindow, 2.8f, SolidColor{ 0xFF28334A });

            fillBox(frame, { -13, -100, 14, -75 }, LinearGradient{ { 0, -100 }, { 0, -75 }, {
                { 0, 0xFFE8A165 }, { 0.6f, 0xFFF1B572 }, { 1, 0xFFC19A7C }
            } });
            drawGlow(frame, k_lamp, 13, 0xDAFFE29A);
            fillOval(frame, k_lamp, 5.6f, 7.1f, SolidColor{ 0xFFFFF3C4 });
            const LinearGradient iron{ { -24, -80 }, { 24, -80 }, {
                { 0, 0xFF9E8970 }, { 0.24f, 0xFF68513B }, { 0.5f, 0xFF3E342D },
                { 0.8f, 0xFF292535 }, { 1, 0xFF1B2236 }
            } };
            for (int post = -1; post <= 1; ++post)
            {
                const float x = 13.0f * post;
                drawSegment(frame, { x, -100 }, { x, -75 }, iron, 1.7f);
            }
            drawSegment(frame, { 0.5f, -120 }, { 0.5f, -116 }, SolidColor{ 0xFF472D33 }, 1.6f);
            fillPolygon(frame, { { -19, -99 }, { 0.5f, -117 }, { 21, -99 } },
                LinearGradient::Simple({ -10, -108 }, { 21, -108 }, 0xFF692A2D, 0xFF481F2C));
            fillPolygon(frame, { { -19, -99 }, { 0.5f, -117 }, { -12, -99 } },
                SolidColor{ 0xFFC55E48 });

            drawSegment(frame, { -23, -83 }, { 24, -83 }, iron, 1.8f);
            for (const float x : { -23.0f, 24.0f })
                drawSegment(frame, { x, -83 }, { x, -75 }, iron, 1.7f);
            fillPolygon(frame, { { -24, -75 }, { 25, -75 }, { 18, -68 }, { -18, -68 } },
                LinearGradient{ { -24, -72 }, { 24, -72 }, {
                    { 0, 0xFFAA9272 }, { 0.19f, 0xFF746654 }, { 0.26f, 0xFF252A3B },
                    { 1, 0xFF152239 }
                } });
            fillRoundedBox(frame, { -35, 65, 35, 71 }, 2, LinearGradient::Simple({ -35, 65 }, { 30, 71 },
                0xFF414455, 0xFF252D44));
            drawDoorway(frame);
        }

        void drawOuterLanternGlow(const SceneFrame& tower, const float radius = 60.0f)
        {
            drawGlow(tower, k_lamp, radius, 0x2AFFE2B0, 0.56f);
        }

        void drawSecondFloorLight(const SceneFrame& tower, const float light)
        {
            if (light <= 0)
                return;
            const FloatRect pane = k_secondFloorWindow.inflated(-0.6f);
            drawGlow(tower, pane.center(), 12, Color{ 0x40F0C283 }.faded(light));
            fillRoundedBox(tower, pane, 2.2f, LinearGradient::Simple(pane.topLeft(), pane.bottomRight(),
                Color{ 0xFFDBAB71 }.faded(light), Color{ 0xFFF7DCA0 }.faded(light)));
        }

        SceneFrame towerFrame(const SceneFrame& coast, const FloatPoint foot)
        {
            return coast.within(Matrix3x2::Translation(foot + k_towerOrigin));
        }

        void drawBeam(const SceneFrame& tower, const FloatPoint direction, const float glowRadius)
        {
            const float length = direction.length();
            const SceneFrame beam = tower.within(Matrix3x2::Translation(k_lamp)
                * Matrix3x2::Rotation(std::atan2(direction.y, direction.x)));
            const float radius = length * 0.51f;
            const FloatPoint center = { length - radius, 0 };
            const float spread = 5.0f + length * 0.036f;
            const auto plume = [&](const float halfWidth, const Color light) {
                fillOval(beam, center, radius, halfWidth, RadialGradient{
                    .center = {},
                    .offset = { -center.x, 0 },
                    .radiusX = radius,
                    .radiusY = halfWidth,
                    .stops = { { 0, light }, { 0.45f, light.faded(0.54f) },
                        { 0.8f, light.faded(0.14f) }, { 1, 0x00FFF0C7 } }
                });
            };
            plume(spread, 0x74FFF0C7);
            plume(spread * 0.42f, 0xB0FFF4BC);
            drawGlow(tower, k_lamp, glowRadius, 0xC8FFE6A3);
        }

        void drawGulls(const SceneFrame& coast, const FloatPoint moon, const FloatPoint lamp,
            const float cycleTime)
        {
            constexpr float k_flightShare{ 0.90f };
            constexpr float k_moonCrossingTime{ 0.14f };
            constexpr float k_offscreenMargin{ 52.0f };
            const float startX = coast.width / coast.unit + k_offscreenMargin;
            const float moonShare = (startX - moon.x) / (startX + k_offscreenMargin);
            const float flight = fractionalPart(cycleTime - k_moonCrossingTime + k_flightShare * moonShare)
                / k_flightShare;
            if (flight <= 0 || flight >= 1)
            {
                return;
            }
            constexpr std::array<FloatPoint, 4> k_flock{ {
                { -34, 0 }, { -9, -7 }, { 5, 9 }, { 34, 3 }
            } };
            constexpr float k_flockScale{ 0.9f };
            const float flockX = std::lerp(startX, -k_offscreenMargin, flight);
            const float approachY = lamp.y - 54.0f;
            const float glideY = std::lerp(11.0f, -5.0f, flight)
                - 3 * std::sin(std::numbers::pi_v<float> * flight);
            const SolidColor silhouette = { 0xF11C293D };
            for (int i = 0; i < static_cast<int>(k_flock.size()); ++i)
            {
                const FloatPoint offset = k_flock[static_cast<std::size_t>(i)] * k_flockScale;
                const float pace = k_2Pi * ((2.5f + 0.6f * i) * flight + pseudoRandom(i, 240.0f));
                const float rise = k_2Pi * ((5.2f - 0.55f * i) * flight + pseudoRandom(i, 236.0f));
                const float x = flockX + offset.x + 8.5f * std::sin(pace);
                const float y = std::lerp(moon.y, approachY, smoothStep(moon.x, lamp.x, x));
                const FloatPoint center = { x, y + offset.y + glideY + 6.5f * std::sin(rise) };
                const float bank = -0.2f * std::cos(rise);
                const float size = k_flockScale * (1.02f - 0.085f * i);
                const SceneFrame bird = coast.within(Matrix3x2::Translation(center)
                    * Matrix3x2::Rotation(bank) * Matrix3x2::Scale(size));
                const float beat = std::sin(cycleTime * k_2Pi * (64 + 4 * i) + i * 1.9f);
                const float wingtip = -2.8f - 4.4f * beat;
                PixelPath wings;
                wings.moveTo(-12, wingtip + 0.8f);
                wings.quadTo({ -7.5f, -2.5f - 3 * beat }, { -4.8f, -3.2f });
                wings.quadTo({ -2.8f, -3.3f }, { -0.9f, -0.8f });
                wings.quadTo({ 2.7f, -4.6f }, { 5.6f, -4.1f });
                wings.quadTo({ 8, -3.8f - 2 * beat }, { 11.5f, wingtip - 0.6f });
                wings.quadTo({ 6.8f, -1.1f }, { 4.3f, -2 });
                wings.quadTo({ 1.8f, -1.6f }, { 0.6f, 1.6f });
                wings.lineTo(1.2f, 3);
                wings.lineTo(-1.7f, 2);
                wings.lineTo(-3.9f, 1);
                wings.lineTo(-2.4f, 0.3f);
                wings.quadTo({ -4.4f, -2.6f }, { -6.2f, -1.6f });
                wings.quadTo({ -8.6f, -1.4f }, { -12, wingtip + 0.8f });
                wings.close();
                fillShape(bird, wings, silhouette);
            }
        }

        void drawSeaMist(const SceneFrame& frame, const SceneFrame& coast, const FloatPoint lamp,
            const FloatPoint direction, const float cycleTime)
        {
            SceneFrame bank = frame;
            bank.unit *= 0.46f;
            drawFog(bank, cycleTime, FogBank{
                .y = frame.height * k_horizonShare - 3 * frame.unit,
                .start = 0.08f,
                .color = 0x3BD9CED1,
                .puffs = 5
            });
            const float width = frame.width / frame.unit;
            const float horizon = frame.height * k_horizonShare / frame.unit;
            for (int i = 0; i < 4; ++i)
            {
                const float wind = k_2Pi * cycleTime + i * 1.7f;
                const float x = (i + 0.45f) * width * 0.25f + 36 * std::sin(wind);
                const float surfaceY = horizon - 4 - 8 * std::cos(wind + i);
                const float height = 6 + 2.4f * std::sin(wind);
                drawGlow(coast, { x, surfaceY }, height, 0x6EE3D4D0, 0.060f);
                drawGlow(coast, { x + 48, surfaceY - 1.7f }, height * 0.60f, 0x4EE3D4D0, 0.058f);
                if (std::abs(direction.x) < 1)
                {
                    continue;
                }
                const float along = (x - lamp.x) / direction.x;
                if (along <= 0 || along >= 1)
                {
                    continue;
                }
                const float y = lamp.y + 15 * std::cos(wind) + 4 * i - 8;
                const float beamY = lamp.y + direction.y * along;
                const float light = smoothStep(0, 0.18f, along) * (1 - smoothStep(0.35f, 1, along))
                    * (1 - smoothStep(2, 6 + 15 * along, std::abs(y - beamY)));
                drawGlow(coast, { x, y }, 3.5f + 2 * along, Color{ 0x40FFE6B3 }.faded(light), 0.1f);
            }
        }

        void drawIsland(const SceneFrame& coast, const float width, const float horizon)
        {
            fillPolygon(coast, { { 0, horizon - 12 }, { width * 0.06f, horizon - 14 },
                { width * 0.10f, horizon - 9 }, { width * 0.16f, horizon - 8 },
                { width * 0.19f, horizon - 3 }, { width * 0.24f, horizon }, { 0, horizon } },
                SolidColor{ 0xFF8C7F91 });
        }

        void drawReef(const SceneFrame& reef)
        {
            fillPolygon(reef, { { -30, 0 }, { -15, -5 }, { -6, -4 }, { 4, -9 }, { 14, -8 }, { 29, 0 } },
                SolidColor{ 0xFF2C354A });
            fillPolygon(reef, { { -30, 0 }, { -15, -5 }, { -6, -4 }, { 4, -9 }, { 14, -8 },
                { 19, -5 }, { 5, -6 }, { -4, -2 }, { -16, -3 } },
                LinearGradient::Simple({ -20, -5 }, { 18, 0 }, 0xFF706B6A, 0xFF454A5C));
        }

        void drawBreachingWhale(const SceneFrame& surface, const float elapsed)
        {
            constexpr float k_jumpSeconds{ 2.2f };
            if (elapsed <= 0 || elapsed >= k_jumpSeconds)
                return;
            const float leap = elapsed / k_jumpSeconds;
            const float height = 4 * leap * (1 - leap);
            const float pitch = std::lerp(-1.16f, 0.72f, smoothStep(0.17f, 1, leap));
            const SceneFrame whale = surface.within(Matrix3x2::Translation(
                std::lerp(-15.0f, 15.0f, leap), 21 - 36 * height) * Matrix3x2::Rotation(pitch));
            const ScopedCanvasClip clipScope{ surface.canvas,
                surface.toCanvas.mapRect({ -40, -40, 40, 0 }) };

            const float tail = 2.4f * std::sin(k_2Pi * (leap - 0.15f));
            PixelPath body;
            body.moveTo({ -13, tail });
            body.quadTo({ -9, 0 }, { -6, -3 });
            body.quadTo({ -6, -4.8f }, { -7, -6.2f });
            body.quadTo({ -4, -6.1f }, { -2.6f, -4.6f });
            body.cubicTo({ 2, -6.4f }, { 10, -6.5f }, { 15, -3.7f });
            body.quadTo({ 18, -1.6f }, { 15, 1.2f });
            body.cubicTo({ 9, 6.3f }, { 2, 5.3f }, { -4, 3.2f });
            body.quadTo({ -9, 1.2f }, { -13, tail + 1.5f });
            body.quadTo({ -14.8f, tail + 5 }, { -20, tail + 5.8f });
            body.quadTo({ -18.4f, tail + 2.3f }, { -16.5f, tail + 0.6f });
            body.quadTo({ -19.3f, tail - 1.3f }, { -20.2f, tail - 5.1f });
            body.quadTo({ -15.5f, tail - 4 }, { -13, tail });
            body.close();
            fillShape(whale, body, LinearGradient::Simple({ 0, -5 }, { 1, 5 }, 0xFF485269, 0xFF78808C));

            PixelPath flipper;
            flipper.moveTo({ 6, 1.5f });
            flipper.quadTo({ 3.1f, 8.4f }, { -3.7f, 10.5f });
            flipper.quadTo({ -4.4f, 8.8f }, { 1.9f, 2.2f });
            flipper.close();
            fillShape(whale, flipper, SolidColor{ 0xFF555F73 });
        }

        void drawWhaleSplash(const SceneFrame& surface, const float elapsed, const float strength)
        {
            constexpr float k_wakeSeconds{ 2.5f };
            if (elapsed <= 0 || elapsed >= k_wakeSeconds)
                return;
            const float wake = elapsed / k_wakeSeconds;
            const float reach = strength * (2 + 26 * std::sqrt(wake));
            const SolidColor foam{ k_foamColor.faded(strength * smoothStep(0, 0.09f, elapsed)
                * (1 - smoothStep(0.14f, 1, wake))) };
            PixelPath ring;
            ring.moveTo({ -reach, 0 });
            ring.quadTo({ -reach * 0.40f, reach * 0.10f }, { reach * 0.25f, reach * 0.07f });
            ring.moveTo({ reach * 0.45f, reach * 0.045f });
            ring.quadTo({ reach * 1.4f, 0 }, { reach * 0.32f, -reach * 0.075f });
            strokeShape(surface, ring, foam, 0.7f);

            for (int i = 0; i < 9; ++i)
            {
                const float flight = elapsed / (0.44f + 0.42f * pseudoRandom(i, 2.9f));
                if (flight >= 1)
                    continue;
                const float spread = (i - 4) * 3.2f;
                const float crest = strength * (4 + 5 * pseudoRandom(i, 8.3f)) * 4 * flight * (1 - flight);
                const float x = strength * spread * (0.14f + flight);
                drawSegment(surface, { x - strength * spread * 0.09f, -crest * 0.73f }, { x, -crest },
                    foam, strength * (1.15f - 0.5f * flight));
            }
        }

        float waterFleckScale(const SceneFrame& coast, const float y)
        {
            const float bottom = coast.height / coast.unit;
            const float horizon = bottom * k_horizonShare;
            const float depth = std::clamp((y - horizon) / (bottom - horizon), 0.0f, 1.0f);
            return std::lerp(0.35f, 2.8f, depth);
        }

        float waterFleckPhase(const float cycleTime, const int index)
        {
            return fractionalPart(5 * cycleTime + pseudoRandom(index, 3.7f));
        }

        void drawWaterFleck(const SceneFrame& coast, const FloatPoint center, const int index,
            const float wash, const Color color, const float opacity, const bool glowing = false)
        {
            const float lift = std::sin(std::numbers::pi_v<float> * wash);
            const float halfWidth = (3 + 8 * pseudoRandom(index, 8.3f)) * (0.6f + 0.4f * lift);
            const float scale = waterFleckScale(coast, center.y);
            const float visibility = std::lerp(0.18f, 1.0f, smoothStep(0.35f, 2.1f, scale));
            const Color ink = color.faded(opacity * lift * visibility);
            const SceneFrame fleck = coast.within(Matrix3x2::Translation(center) * Matrix3x2::Scale(scale));
            paintWaterFleck(fleck, {}, halfWidth, k_fleckThickness, wash, ink, glowing);
        }

        void drawDriftingFleck(const SceneFrame& coast, const FloatPoint rest, const int index,
            const float cycleTime, const Color color, const float opacity, const bool glowing = false)
        {
            const float wash = waterFleckPhase(cycleTime, index);
            const float drift = (wash - 0.5f) * waterFleckScale(coast, rest.y);
            const FloatPoint center{ rest.x + 13 * drift, rest.y + 5 * drift };
            drawWaterFleck(coast, center, index, wash, color, opacity, glowing);
        }

        struct ShoreEdge
        {
            FloatPoint from;
            FloatPoint to;
        };

        bool nearShore(const FloatPoint point, const std::span<const ShoreEdge> shore, const float reach)
        {
            for (const auto& [from, to] : shore)
            {
                const FloatPoint edge = to - from;
                const FloatPoint offset = point - from;
                const float along = std::clamp((offset.x * edge.x + offset.y * edge.y)
                    / (edge.x * edge.x + edge.y * edge.y), 0.0f, 1.0f);
                const FloatPoint gap = offset - edge * along;
                if (gap.x * gap.x + gap.y * gap.y <= reach * reach)
                    return true;
            }
            return false;
        }

        void drawOpenWaterFlecks(const SceneFrame& coast, const std::span<const ShoreEdge> shore,
            const float cycleTime)
        {
            const float width = coast.width / coast.unit;
            const float bottom = coast.height / coast.unit;
            const float horizon = bottom * k_horizonShare;
            for (int i = 0; i < k_openWaterFleckCount; ++i)
            {
                const float row = pseudoRandom(i, 3.3f);
                const float depth = row * row;
                const float y = std::lerp(horizon, bottom, depth);
                const float x = width * pseudoRandom(i, 0.8f);
                const float density = std::lerp(0.20f, 1.0f, smoothStep(0.24f, 0.72f, depth));
                if (pseudoRandom(i, 11.6f) > density && !nearShore({ x, y }, shore,
                    32 * waterFleckScale(coast, y)))
                    continue;
                drawDriftingFleck(coast, { x, y }, i, cycleTime, k_foamColor,
                    std::lerp(0.60f, 0.66f, depth));
            }
        }

        void drawShoreWash(const SceneFrame& coast, const FloatPoint from, const FloatPoint to,
            const float cycleTime)
        {
            const FloatPoint delta = to - from;
            const float length = delta.length();
            const FloatPoint tangent = delta * (1.0f / length);
            const FloatPoint seaward = { -tangent.y, tangent.x };
            float covered = 0;
            for (int i = 0; covered < length; ++i)
            {
                const float spacing = std::min(15 * waterFleckScale(coast, from.y + tangent.y * covered),
                    length - covered);
                const float distance = covered + (0.38f + 0.24f * pseudoRandom(i, 6.1f)) * spacing;
                covered += spacing;
                const FloatPoint shore = from + tangent * distance;
                const FloatPoint washNormal = seaward * waterFleckScale(coast, shore.y);
                const float swell = 0.5f + 0.5f * std::sin(k_2Pi * cycleTime * 4
                    - distance * 0.075f + from.x * 0.02f);
                const float reach = spacing * (0.26f + 0.28f * swell);
                const FloatPoint start = shore - tangent * reach + washNormal * 0.3f;
                const FloatPoint tip = shore + tangent * reach + washNormal * swell;
                const FloatPoint front = shore - tangent * (0.65f * reach)
                    + washNormal * (1.1f + 2.3f * swell);
                const FloatPoint back = shore + tangent * (0.42f * reach) + washNormal * 1.2f;
                PixelPath foam;
                foam.moveTo(start);
                foam.cubicTo(front, back, tip);
                foam.cubicTo(back - washNormal * 0.8f, front - washNormal * (0.9f + swell), start);
                foam.close();
                fillShape(coast, foam, SolidColor{ k_foamColor.faded(0.32f + 0.45f * swell) });

                const float wash = waterFleckPhase(cycleTime, i);
                const FloatPoint center = shore + washNormal * (3 + (1 - wash)
                    * (6 + 16 * pseudoRandom(i, 4.6f)));
                drawWaterFleck(coast, center, i, wash, k_foamColor, 0.62f);
            }
        }

        void drawCliffFaces(const SceneFrame& rock, const FloatPoint extent)
        {
            constexpr FloatPoint k_faceExtent{ 300, 216 };
            const FloatPoint stretch{ (extent.x - k_faceExtent.x) / (k_faceExtent.x - k_shoreFootX),
                (extent.y - k_faceExtent.y) / (k_faceExtent.y - k_shoreBend.y) };
            std::vector<FloatPoint> corners;
            const auto drawFace = [&](const std::initializer_list<FloatPoint> outline,
                const Brush& brush, const float radius) {
                corners.clear();
                // Keep the shoreline fixed while the nearest faces reach the edges of the view.
                for (FloatPoint point : outline)
                {
                    point.x += std::max(0.0f, point.x - k_shoreFootX) * stretch.x;
                    point.y += std::max(0.0f, point.y - k_shoreBend.y) * stretch.y;
                    corners.push_back(point);
                }
                PixelPath face;
                face.addRoundedPolygon(corners, radius);
                fillShape(rock, face, brush);
            };
            const LinearGradient litStone{ { 0, 6 }, { 0, extent.y }, {
                { 0, 0xFF5C5865 }, { 0.38f, 0xFF42465A }, { 1, 0xFF343C50 }
            } };
            const LinearGradient shadedStone = LinearGradient::Simple({ 0, 15 }, { 0, extent.y },
                0xFF494A5D, 0xFF30394C);
            const LinearGradient capStone = LinearGradient::Simple({ 0, 0 }, { 0, 65 },
                0xFF464858, 0xFF303A50);
            const LinearGradient rimStone = LinearGradient::Simple({ 40, 0 }, { extent.x, 0 },
                0xFF867B72, 0xFF646572);
            drawFace({
                { -111, 80 }, { -102, 73 }, { -94, 63 }, { -74, 56 }, { -63, 48 },
                { -53, 35 }, { -42, 26 }, { -47, 38 }, { -52, 43 }, { -54, 56 },
                { -63, 67 }, { -70, 84 }, { -77, 90 }
            }, litStone, 2);
            drawFace({
                { -62, 91 }, { -46, 84 }, { -38, 70 }, { -30, 61 }, { -18, 35 },
                { -10, 29 }, { 1, 18 }, { -6, 28 }, { 8, 25 }, { 16, 20 },
                { 8, 32 }, { 1, 37 }, { 4, 46 }, { 0, 55 }, { 3, 62 },
                { -8, 71 }, { -27, 79 }, { -41, 95 }
            }, litStone, 3);
            drawFace({
                { 17, 111 }, { 26, 100 }, { 31, 82 }, { 44, 71 }, { 64, 41 },
                { 77, 37 }, { 89, 25 }, { 83, 39 }, { 76, 52 }, { 73, 68 },
                { 76, 83 }, { 62, 107 }, { 58, 121 }, { 48, 139 }, { 38, 164 }
            }, litStone, 3);
            drawFace({
                { 34, 164 }, { 55, 148 }, { 66, 123 }, { 80, 92 }, { 105, 82 },
                { 127, 57 }, { 137, 40 }, { 145, 36 }, { 166, 31 }, { 153, 39 },
                { 140, 52 }, { 136, 72 }, { 133, 100 }, { 126, 121 }, { 128, 102 },
                { 125, 89 }, { 122, 107 }, { 108, 136 }, { 87, 150 }, { 70, 164 },
                { 60, 180 }, { 56, 201 }, { 63, 218 }
            }, litStone, 4);
            drawFace({
                { 59, 219 }, { 94, 205 }, { 114, 192 }, { 138, 174 }, { 170, 155 },
                { 201, 140 }, { 209, 110 }, { 220, 84 }, { 239, 64 }, { 266, 47 },
                { 248, 63 }, { 230, 86 }, { 223, 105 }, { 219, 126 }, { 209, 143 },
                { 179, 161 }, { 160, 176 }, { 133, 189 }, { 111, 203 }, { 94, 220 }
            }, litStone, 4);
            drawFace({
                { 226, 212 }, { 230, 168 }, { 236, 147 }, { 243, 130 }, { 265, 115 },
                { 283, 105 }, { 268, 120 }, { 250, 130 }, { 243, 143 }, { 235, 173 }
            }, shadedStone, 2);
            drawFace({
                { 237, 118 }, { 242, 103 }, { 251, 89 }, { 263, 78 }, { 253, 91 },
                { 244, 105 }
            }, shadedStone, 1);
            drawFace({
                { -72, 18 }, { -48, -12 }, { 36, -20 }, { 79, -22 }, { 301, -26 },
                { 301, 57 }, { 256, 57 }, { 266, 50 }, { 194, 49 }, { 165, 39 },
                { 144, 37 }, { 168, 30 }, { 112, 30 }, { 87, 25 }, { 53, 23 },
                { 24, 21 }, { 0, 18 }, { -34, 18 }, { -52, 14 }
            }, capStone, 2);
            drawFace({
                { 35, -8 }, { 70, -11 }, { 301, -27 }, { 301, -6 }, { 229, 1 },
                { 167, 7 }, { 118, 9 }, { 76, 7 }, { 50, 4 }
            }, rimStone, 1);
            const LinearGradient sunwardStone = LinearGradient::Simple({ -65, 13 }, { -60, 82 },
                0xFF9A826C, 0xFF535567);
            const LinearGradient shelfStone = LinearGradient::Simple({ -48, 0 }, { 41, 18 },
                0xFF98866D, 0xFF625F67);
            drawFace({
                { -132, 74 }, { -114, 61 }, { -87, 41 }, { -67, 22 }, { -56, 10 },
                { -61, 25 }, { -64, 33 }, { -61, 42 }, { -70, 47 }, { -68, 41 },
                { -82, 46 }, { -106, 61 }
            }, sunwardStone, 1);
            drawFace({
                { -92, 66 }, { -79, 58 }, { -67, 54 }, { -52, 39 }, { -43, 27 },
                { -49, 40 }, { -60, 54 }, { -69, 61 }, { -78, 64 }
            }, sunwardStone, 1);
            drawFace({
                { -21, 42 }, { -14, 32 }, { -2, 19 }, { -9, 30 }, { 8, 25 },
                { -5, 32 }, { -13, 35 }
            }, sunwardStone, 1);
            drawFace({
                { 58, 49 }, { 66, 39 }, { 76, 38 }, { 87, 27 }, { 81, 38 },
                { 76, 41 }, { 68, 41 }
            }, sunwardStone, 1);
            drawFace({
                { -59, 11 }, { -49, 4 }, { -39, 2 }, { -13, 5 }, { 7, 7 },
                { 27, 15 }, { 41, 22 }, { 17, 20 }, { -12, 17 }, { -36, 18 },
                { -52, 16 }
            }, shelfStone, 2);
            drawFace({
                { 50, 8 }, { 76, 8 }, { 98, 10 }, { 135, 11 }, { 168, 18 },
                { 130, 14 }, { 110, 14 }, { 87, 11 }
            }, shadedStone, 1);
            drawFace({
                { -42, 43 }, { -32, 32 }, { -20, 27 }, { -30, 35 }
            }, shadedStone, 1);
            drawFace({
                { 23, 52 }, { 33, 37 }, { 45, 28 }, { 36, 39 }
            }, shadedStone, 1);
            drawFace({
                { 46, 47 }, { 52, 37 }, { 63, 29 }, { 58, 37 }
            }, litStone, 1);
        }

        void drawTowerGroundShadow(const SceneFrame& ground)
        {
            PixelPath shadow;
            shadow.moveTo(-34, -3);
            shadow.lineTo(31, -7);
            shadow.lineTo(57, 4);
            shadow.quadTo({ 70, 8 }, { 87, 9 });
            shadow.cubicTo({ 122, 11 }, { 153, 13 }, { 181, 19 });
            shadow.quadTo({ 130, 15 }, { 101, 19 });
            shadow.lineTo(72, 23);
            shadow.quadTo({ 52, 24 }, { 35, 18 });
            shadow.lineTo(12, 11);
            shadow.quadTo({ -13, 8 }, { -35, 3 });
            shadow.close();
            fillShape(ground, shadow, LinearGradient{ { -14, 0 }, { 181, 19 }, {
                { 0, 0xEB1C233B }, { 0.34f, 0xDF1D2842 }, { 0.70f, 0xA31C263E }, { 1, 0x001C263E }
            } });
        }

        void drawHeadland(const SceneFrame& frame, const FloatPoint foot, const float width,
            const float height)
        {
            const float ledge = foot.x;
            const float base = foot.y;
            PixelPath cliff;
            cliff.moveTo(foot + k_headlandToe);
            for (const FloatPoint corner : k_headlandRidge)
                cliff.lineTo(foot + corner);
            cliff.lineTo(ledge + 91, base + 6);
            cliff.lineTo(width, base - 8);
            cliff.lineTo(width, height);
            cliff.lineTo(ledge + k_shoreFootX, height);
            cliff.lineTo(foot + k_shoreBend);
            cliff.close();
            fillShape(frame, cliff, LinearGradient::Simple({ ledge, base }, { ledge, height },
                0xFF1D233B, 0xFF1B293D));
            const ScopedCanvasClip clipScope{ frame.canvas, cliff, &frame.toCanvas };
            const SceneFrame rock = frame.within(Matrix3x2::Translation(foot));
            drawCliffFaces(rock, { width - ledge, height - base });
            fillShape(frame, headlandShelf(foot), LinearGradient::Simple(foot + FloatPoint{ -86, 36 },
                foot + FloatPoint{ -10, 0 }, 0xFF776D69, 0xFF827A72));
            drawTowerGroundShadow(rock);
        }
    }

    SceneBenchmark LighthouseScene::benchmark() const
    {
        // The reflected breach, its landing splash, and the beam facing the viewer.
        static const double breachStart = breachStartAt(0);
        static const std::array moments{ breachStart + 0.6, breachStart + 1.8, 33.0 };
        return { moments };
    }

    void LighthouseScene::drawIcon(Canvas& canvas, const FloatRect& bounds) const
    {
        if (bounds.empty())
        {
            return;
        }
        const SceneFrame frame = SceneFrame::Spanning(canvas, bounds, 213);
        const SceneFrame tower = frame.within(Matrix3x2::Translation(frame.width * 0.5f,
            frame.height * 0.5f + 19 * frame.unit) * Matrix3x2::Scale(frame.unit));
        const std::array<FloatPoint, 8> rim{ { { -67, 80 }, { -38, 69 }, { -25, 65 }, { 26, 65 },
            { 45, 68 }, { 64, 81 }, { 29, 84 }, { -31, 84 } } };
        PixelPath mound;
        mound.addRoundedPolygon(rim, 0);
        fillShape(tower, mound, LinearGradient::Simple({ 0, 66 }, { 0, 84 }, 0xFF9A8B84, 0xFF556273));
        {
            const ScopedCanvasClip clipScope{ canvas, mound, &tower.toCanvas };
            drawTowerGroundShadow(tower.within(Matrix3x2::Translation(-k_towerOrigin)));
        }
        drawTower(tower);
        drawBeam(tower, { -96, 0 }, 22);
        drawLightkeeperAndSpill(tower, keeperVisitAt(20.0f), 0.45f);
        drawOuterLanternGlow(tower, 24);
    }

    SceneReadoutColors LighthouseScene::readoutColors() const
    {
        return { .field = 0xFFB8C8E6, .series = 0xFFFFD59A };
    }

    void LighthouseScene::prepare(const SceneParams& params)
    {
        m_backdrop.prepare(params);
        m_foreground.prepare(params);
    }

    void LighthouseScene::draw(Canvas& canvas, const FloatRect& bounds, const SceneTime time)
    {
        if (bounds.empty())
        {
            return;
        }
        const SceneFrame frame = SceneFrame::FromBounds(canvas, bounds);
        m_backdrop.draw(frame);
        const SceneFrame coast = frame.within(Matrix3x2::Scale(frame.unit));
        const float width = frame.width / frame.unit;
        const float height = frame.height / frame.unit;
        const float horizon = height * k_horizonShare;
        drawStars(frame, time.cycleTime, StarField{
            .count = 120,
            .bottom = horizon * 0.79f * frame.unit,
            .color = 0xFFFBE8CD
        });
        const ShootingStars shootingStar{
            .count = 1,
            .top = frame.height * 0.04f,
            .bottom = frame.height * 0.13f,
            .heading = { -0.91f, 0.415f },
            .flightShare = 0.023f,
            .color = 0xFFFFEDCC
        };
        drawShootingStars(frame, time.cycleTime, shootingStar);
        const SceneFrame distantSky = frame.within(Matrix3x2::Scale(0.62f));
        drawShootingStars(distantSky, fractionalPart(time.cycleTime - 0.4f), shootingStar);
        const FloatPoint moon = { width * k_moonShare, horizon * 0.57f };
        drawGlow(coast, moon, 104, 0x27F6D9A8, 0.62f);
        drawGlow(coast, moon, 41, 0xDCFFE6B4);
        fillDisc(coast, moon, 24, SolidColor{ 0xFFC9B896 });
        fillOval(coast, { moon.x - 8, moon.y + 4 }, 6, 4, SolidColor{ 0x29A28A71 }, -0.6f);
        fillDisc(coast, { moon.x - 13, moon.y - 3 }, 3, SolidColor{ 0x20A28A71 });
        fillDisc(coast, { moon.x + 7, moon.y - 10 }, 4, SolidColor{ 0x23A28A71 });
        const FloatPoint foot = { width * k_towerFootShare.x, height * k_towerFootShare.y };
        const float bearing = k_2Pi * time.cycleTime + 2.65f;
        const float depth = std::sin(bearing);
        const FloatPoint direction = { width * 1.06f * std::cos(bearing), 62.0f * depth };
        const float glowRadius = 17.0f + 13.0f * std::max(depth, 0.0f);
        constexpr float k_keeperStartSeconds{ 8.0f };
        const auto keeperCycle = (time.cyclesPassed % 3 + 3) % 3;
        const float keeperSeconds = (static_cast<float>(keeperCycle) + time.cycleTime)
            * static_cast<float>(cycleDuration().count()) - k_keeperStartSeconds;
        const KeeperVisit keeper = keeperVisitAt(keeperSeconds);
        const float roomLight = smoothStep(0.98f, 1.0f, keeper.walk);

        const float waterTop = frame.height * k_horizonShare;
        const FloatPoint farGlint{ frame.width * k_moonShare, waterTop + 0.008f * frame.height };
        const FloatPoint nearGlint{ farGlint.x, 0.98f * frame.height };
        const FloatPoint reef = foot + k_reef;
        const auto whaleCycle = static_cast<int>((time.cyclesPassed % 384 + 384) % 384);
        const float whaleSeconds = (whaleCycle + time.cycleTime) * static_cast<float>(cycleDuration().count());
        const int breach = static_cast<int>(whaleSeconds / k_breachInterval);
        const float breachElapsed = whaleSeconds - breachStartAt(breach);
        const Matrix3x2 breachSite = Matrix3x2::Translation(width * (0.40f + 0.05f * pseudoRandom(breach, 4.1f)),
            horizon + 9) * Matrix3x2::Scale(breach % 2 == 0 ? 1.0f : -1.0f, 1);
        const Ripples ripples = {
            .top = waterTop,
            .farReach = 0.4f,
            .nearReach = 4.0f,
            .cycleTime = time.cycleTime,
            .opacity = 0.34f
        };
        PixelPath water;
        water.drawRoundedRect({ 0, waterTop, frame.width, frame.height }, 0, 0);
        m_reflection.draw(frame, water, {}, [&](const SceneFrame& mirror) {
            const SceneFrame sea = mirror.within(Matrix3x2::Scale(mirror.unit));
            drawIsland(sea.within(Matrix3x2::Translation(0, 2 * horizon)
                * Matrix3x2::Scale(1, -1)), width, horizon);
            drawBreachingWhale(sea.within(breachSite * Matrix3x2::Scale(1, -0.48f)), breachElapsed);
            const float shore = std::max(horizon, foot.y + k_headlandToe.y);
            const SceneFrame nearCoast = sea.within(Matrix3x2::Translation(0, shore)
                * Matrix3x2::Scale(1, -0.46f) * Matrix3x2::Translation(0, -shore));
            const SceneFrame reflectedTower = towerFrame(nearCoast, foot);
            drawHeadland(nearCoast, foot, width, height);
            drawTower(reflectedTower);
            drawSecondFloorLight(reflectedTower, roomLight);
            drawBeam(reflectedTower, direction, glowRadius);
            drawLightkeeperAndSpill(reflectedTower, keeper);
            drawOuterLanternGlow(reflectedTower);
            drawReef(sea.within(Matrix3x2::Translation(reef) * Matrix3x2::Scale(1, -0.82f)));
            drawGlitterPathSource(mirror, farGlint, nearGlint, 0xBFF6D9A8, k_moonGlintCount,
                [&](FloatPoint center, float, int index) {
                    drawDriftingFleck(sea, center * (1.0f / mirror.unit), k_openWaterFleckCount + index,
                        ripples.cycleTime, 0xFFEDCCA2, 0.75f, true);
                });
        }, ripples);
        const SceneFrame breachSurface = coast.within(breachSite);
        drawWhaleSplash(breachSurface.within(Matrix3x2::Translation(-12, 0)), breachElapsed - 0.15f, 0.42f);
        drawBreachingWhale(breachSurface, breachElapsed);
        drawWhaleSplash(breachSurface.within(Matrix3x2::Translation(15, 0)), breachElapsed - 1.65f, 0.86f);
        const FloatPoint waterCorner = frame.toCanvas.transform({ 0, waterTop });
        const FloatPoint bottomCorner = frame.toCanvas.transform({ frame.width, frame.height });
        {
            const ScopedCanvasClip clipScope{ canvas,
                FloatRect{ waterCorner.x, waterCorner.y, bottomCorner.x, bottomCorner.y } };
            const FloatPoint bend = foot + k_shoreBend;
            const std::array<ShoreEdge, 3> shore{ {
                { foot + k_headlandToe, bend }, { bend, { foot.x + k_shoreFootX, height } },
                { { reef.x - 30, reef.y }, { reef.x + 29, reef.y } }
            } };
            drawOpenWaterFlecks(coast, shore, time.cycleTime);
            for (const auto& [from, to] : shore)
                drawShoreWash(coast, from, to, time.cycleTime);
        }

        const SceneFrame tower = towerFrame(coast, foot);
        const FloatPoint lamp = foot + k_towerOrigin + k_lamp;
        drawGulls(coast, moon, lamp, time.cycleTime);
        drawSeaMist(frame, coast, lamp, direction, time.cycleTime);
        m_foreground.draw(frame);
        drawSecondFloorLight(tower, roomLight);
        drawBeam(tower, direction, glowRadius);
        drawLightkeeperAndSpill(tower, keeper);
        drawOuterLanternGlow(tower);
    }

    void LighthouseScene::drawBackdrop(const SceneFrame& frame)
    {
        const float width = frame.width / frame.unit;
        const float height = frame.height / frame.unit;
        const float horizon = height * k_horizonShare;
        const SceneFrame coast = frame.within(Matrix3x2::Scale(frame.unit));
        fillBox(coast, { 0, 0, width, horizon }, LinearGradient{ { 0, 0 }, { 0, horizon }, {
            { 0, 0xFF0E1930 }, { 0.53f, 0xFF30405A }, { 0.88f, 0xFF957785 }, { 1, 0xFFDCAB9A }
        } });
        drawIsland(coast, width, horizon);
        fillBox(coast, { 0, horizon, width, height },
            LinearGradient::Simple({ 0, horizon }, { 0, height }, 0xFF7C778C, 0xFF142E44));
        fillBox(coast, { 0, horizon - 12, width, horizon + 12 },
            LinearGradient{ { 0, horizon - 12 }, { 0, horizon + 12 }, {
                { 0, 0x00C3ADB5 }, { 0.32f, 0x38C3ADB5 }, { 0.5f, 0xCBC3ADB5 },
                { 0.70f, 0x48C3ADB5 }, { 1, 0x00C3ADB5 }
            } });
    }

    void LighthouseScene::drawForeground(const SceneFrame& frame)
    {
        const float width = frame.width / frame.unit;
        const float height = frame.height / frame.unit;
        const SceneFrame coast = frame.within(Matrix3x2::Scale(frame.unit));
        const FloatPoint foot = { width * k_towerFootShare.x, height * k_towerFootShare.y };
        drawHeadland(coast, foot, width, height);
        drawTower(towerFrame(coast, foot));
        drawReef(coast.within(Matrix3x2::Translation(foot + k_reef)));
    }
}
