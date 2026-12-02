module ClaFi.PathArt.HighWireScene;

import ClaFi.PathArt.StarsEffect;
import ClaFi.PathArt.SceneLayer;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.PathArt.Scene;
import ClaFi.Core.Dom_StdSerializers;
import ClaFi.Core.DomEngine_Dt;
import ClaFi.Core.DomEngine;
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
        constexpr float k_turn{ 2 * std::numbers::pi_v<float> };

        void drawRooftopsIcon(Canvas&, const FloatRect&);
        void drawStreetIcon(Canvas&, const FloatRect&);
        template<HighWireTheme theme>
        void drawCityThemeIcon(Canvas&, const FloatRect&);

        constexpr auto k_cameraSwayOptions = enumNames(CameraSway{});
        constexpr auto k_cameraPositions = enumNames(CameraPosition{});
        constexpr std::array<std::wstring_view, 2> k_cameraPositionTooltips{
            L"Watch the girl from the rooftops", L"Watch the people from the street"
        };
        constexpr std::array k_cameraPositionIcons{ drawRooftopsIcon, drawStreetIcon };
        constexpr std::array k_cameraColors{
            SceneReadoutColors{ .field = 0xFFE6B7A5, .series = 0xFF533B50, .ink = 0xFF312630 },
            SceneReadoutColors{ .field = 0xFF352932, .series = 0xFFFFD9AC, .ink = 0xFFFFF6E8 }
        };
        constexpr std::array k_nightCameraColors{
            SceneReadoutColors{ .field = 0xFF243552, .series = 0xFFB4CFF1, .ink = 0xFFE6EEFC },
            SceneReadoutColors{ .field = 0xFF1E243C, .series = 0xFFF9D1A0, .ink = 0xFFF5EFE6 }
        };
        constexpr auto k_themes = enumNames(HighWireTheme{});
        constexpr std::array k_themeIcons{ drawCityThemeIcon<HighWireTheme::Sunset>, drawCityThemeIcon<HighWireTheme::Night> };
        constexpr std::array<std::wstring_view, 2> k_themeTooltips{
            L"Watch the city at sunset", L"Watch the city by moonlight"
        };
        constexpr std::size_t k_themeChoice{ 0 };
        constexpr std::size_t k_cameraPositionChoice{ 1 };
        constexpr std::size_t k_cameraSwayChoice{ 2 };
        constexpr std::size_t k_splitViewSwitch{ 0 };
        constexpr std::array k_choices{
            SceneChoice{ .name = L"Theme", .options = k_themes, .optionTooltips = k_themeTooltips,
                .optionIcons = k_themeIcons, .isLocalTheme = true },
            SceneChoice{ .name = L"Camera", .options = k_cameraPositions,
                .optionTooltips = k_cameraPositionTooltips, .showOnCanvas = true, .optionIcons = k_cameraPositionIcons,
                .combinedViewSwitch = k_splitViewSwitch },
            SceneChoice{ L"Camera sway", k_cameraSwayOptions,
                L"Adds subtle camera motion. Turn it off if you experience motion sickness." }
        };
        constexpr std::array<std::wstring_view, 1> k_switches{ L"Both" };
        constexpr std::wstring_view k_splitViewNode{ L"SplitView" };
        constexpr std::wstring_view k_themeNode{ L"Theme" };
        constexpr std::wstring_view k_cameraSwayNode{ L"CameraSway" };
        constexpr std::wstring_view k_cameraPositionNode{ L"CameraPosition" };
        constexpr float k_cameraMargin{ 1.0f / 32 };
        constexpr float k_viewFraction{ .70f };
        constexpr float k_sunRadius{ 34 };
        constexpr float k_groundShadowSampleRadius{ .8f * k_sunRadius };
        // Paired samples cover the sun's disc from its lower rim to its upper rim.
        constexpr std::array<FloatPoint, 12> k_sunDiscSamples{ {
            { .20f, .89f }, { -.54f, .66f }, { .67f, .51f }, { -.13f, .38f },
            { -.86f, .24f }, { .38f, .10f }, { -.38f, -.10f }, { .86f, -.24f },
            { .13f, -.38f }, { -.67f, -.51f }, { .54f, -.66f }, { -.20f, -.89f }
        } };

        constexpr std::array<float, 5> k_buildingDepths{ 0.0f, 0.16f, 0.36f, 0.67f, 1.12f };
        constexpr auto k_buildingLayerEdges = [] {
            std::array<float, k_buildingDepths.size() + 1> edges{};
            for (std::size_t layer = 1; layer < k_buildingDepths.size(); ++layer)
            {
                edges[layer] = std::midpoint(k_buildingDepths[layer - 1], k_buildingDepths[layer]);
            }
            edges.back() = std::numeric_limits<float>::infinity();
            return edges;
        }();
        constexpr float k_horizonParallax{ 0.36f };
        constexpr float k_tunnelDepth{ k_buildingLayerEdges[1] };
        constexpr float k_roadHalfWidth{ 95 };
        // The street camera's ground band, from the frame's bottom edge to its horizon, in road
        // half-widths.
        constexpr float k_streetGroundBand{ .85f };
        // How far a caster's height throws the shadow in the street camera, which keeps the coach
        // roof's shadow above the gantry there. Every camera keeps that share of its own band.
        constexpr float k_streetShadowReach{ .40f };
        constexpr float k_curbHeightFraction{ .014f };
        constexpr float k_shopDoorStart{ .39f };
        constexpr float k_shopDoorEnd{ .54f };
        constexpr float k_shopDoorCenter{ std::midpoint(k_shopDoorStart, k_shopDoorEnd) };
        constexpr int k_shopFacadeFloors{ 2 };
        constexpr float k_shopWindowHeadInset{ .28f };
        constexpr float k_shopSignProjection{ 13 };
        constexpr float k_shopSignCenterInStories{ 3.5f };
        constexpr int k_windowBays{ 5 };
        constexpr float k_windowBayStart{ .21f };
        constexpr float k_windowBayEnd{ .72f };
        // The share of a building's rooms that are lit, on average.
        constexpr float k_litWindowShare{ .55f };
        // The street wall draws a room's light apart from the end wall's.
        constexpr int k_streetWindowSalt{ 131 };
        // A lit window's halo, as a share of the window's shorter side.
        constexpr float k_windowGlowShare{ .26f };
        constexpr float k_windowGlowOpacity{ .50f };
        constexpr float k_shopWindowGlowOpacity{ .30f };
        // A storefront's halo, as a share of its display glass height.
        constexpr float k_displayGlowShare{ .04f };
        constexpr float k_signalCrossingDistance{ .3171f };
        constexpr float k_crosswalkDepthSpan{ .035f };
        constexpr float k_vehicleStopGap{ 16.0f };
        constexpr int k_sceneSeconds{ 40 };
        constexpr int k_signalCycleSeconds{ 60 };
        constexpr int k_sidewalkCycleSeconds{ 2 * k_sceneSeconds };
        constexpr float k_walkStart{ 1.0f / k_signalCycleSeconds };
        constexpr float k_walkHurryStart{ 10.0f / k_signalCycleSeconds };
        constexpr float k_walkEnd{ 24.0f / k_signalCycleSeconds };
        constexpr float k_earliestVehicleGreen{ k_walkEnd + 2.0f / k_signalCycleSeconds };
        constexpr float k_amberStart{ 1 - 4.0f / k_signalCycleSeconds };
        constexpr float k_atticHeight{ 9 };
        constexpr Color k_farBankWater{ 0xFFBC9583 };
        constexpr Color k_nearBankWater{ 0xFF988479 };
        constexpr float k_riverReflection{ .84f };
        constexpr Color k_wallShadow{ 0xFF3F3A50 };
        constexpr Color k_cityShadow{ 0xFF1D192A };
        constexpr Color k_bridgeGroundShade{ 0x9652434E };
        constexpr Color k_bridgeWallShade{ 0x5164535C };
        constexpr float k_chimneyHeight{ 17 };
        constexpr float k_tvAntennaHalfSpan{ 15 };
        constexpr float k_cellTowerHeight{ 75 };
        constexpr float k_cellTowerSetback{ .36f };
        const FloatRect k_cellTowerLeftPanel{ -8.2f, -66, -4.7f, -50 };
        const FloatRect k_cellTowerRightPanel{ 4.4f, -68, 8.6f, -51.5f };
        constexpr std::size_t k_cellTowerLayer{ 3 };
        constexpr int k_cellTowerBuilding{ 6 };
        constexpr int k_lowRoofBuilding{ k_cellTowerBuilding + 1 };
        constexpr int k_cafeRooftopBuilding{ 4 };
        constexpr int k_opticianRooftopBuilding{ 63 };
        constexpr int k_iceCreamRooftopBuilding{ 66 };
        constexpr int k_musicRooftopBuilding{ 65 };
        constexpr float k_rooftopSignHeight{ 50 };
        constexpr int k_antennaBirdBuilding{ 68 };
        constexpr int k_grayCatBuilding{ 69 };
        constexpr float k_dormerHalfWidth{ 4 };
        constexpr float k_dormerRidgeHeight{ 12.2f };
        constexpr float k_tunnelDarkY{ -36 };
        // Where the tunnel's shade stops being solid, as a share of the tunnel's depth.
        constexpr float k_tunnelShadeSolidShare{ .36f };
        constexpr float k_deckY{ -69 };
        constexpr float k_trackTopY{ -6 };
        constexpr float k_railHeight{ -k_deckY - k_trackTopY };

        constexpr float roadDepthAtDistance(const float distance)
        {
            return 1 / (.48f + 7.8f * distance + 28 * distance * distance * distance);
        }

        constexpr float k_signalCrossingDepth{ roadDepthAtDistance(k_signalCrossingDistance) };
        constexpr float k_signalDepth{ k_signalCrossingDepth - .01f };
        constexpr std::array<float, 8> k_streetLampDepths{ .101f, .126f, .158f, .201f, .345f, .47f, .67f, .96f };
        constexpr Color k_streetLampLight{ 0xFFFFD59A };
        // The width a mast keeps on the canvas, in pixels, so a far post does not flicker with
        // the sway.
        constexpr float k_minMastPixels{ 1.5f };
        // The mast's widths, in pixels, over which its round shading gives way to one flat color.
        constexpr float k_flatMastPixels{ 1.5f };
        constexpr float k_shadedMastPixels{ 4.0f };
        constexpr Color k_flatMast{ 0xFF6E5F66 };
        constexpr Color k_crosswalkPaint{ 0xFFD4CCBE };
        constexpr Color k_crosswalkLight{ 0xFFEAF4FF };
        constexpr float k_crosswalkLampOffset{ .48f }; // in road half-widths
        constexpr float k_crosswalkLightHalfWidth{ .76f }; // in road half-widths
        constexpr float k_crosswalkLightHalfDepth{ .085f }; // as a fraction of the crossing depth
        constexpr float k_crosswalkMiddle = k_signalCrossingDepth * (1 + .5f * k_crosswalkDepthSpan);

        constexpr float avenueShadeAtDepth(const float depth, const float distantShade = 0.0f)
        {
            return std::lerp(distantShade, .57f, smoothStep(.16f, .50f, depth));
        }

        float maxCameraTravel(const FloatPoint size)
        {
            return std::midpoint(std::min(.009f * size.x, .018f * size.y), .006f * std::min(size.x, size.y));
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

        CameraPose cameraPose(const FloatRect& viewport, const float cycle, const CameraSway sway)
        {
            if (sway == CameraSway::Off)
            {
                return {};
            }
            const float strength = static_cast<float>(sway) / static_cast<float>(CameraSway::High);
            const float phase = k_turn * cycle;
            const float width = viewport.width();
            const float height = viewport.height();
            const float shorter = std::min(width, height);
            const float focalLength = 1.25f * shorter * strength;
            constexpr float k_aimAmplitude{ .007f };
            const float yaw = k_aimAmplitude * (.72f * std::sin(3 * phase + .25f) + .28f * std::sin(phase - .55f));
            const float pitch = k_aimAmplitude * (.72f * std::sin(2 * phase - .55f) + .28f * std::sin(3 * phase + .8f));
            const float maxRoll = std::min(.005f, .015f * shorter / std::max(width, height)) * strength;
            const float travel = maxCameraTravel({ width, height }) * (.65f * strength);
            return {
                { focalLength * std::tan(yaw), focalLength * std::tan(pitch) },
                { travel * (.75f * std::sin(3 * phase) + .25f * std::sin(5 * phase)),
                  travel * (.75f * std::sin(2 * phase - .6f) + .25f * std::sin(4 * phase + .4f)) },
                maxRoll * (.72f * std::sin(2 * phase + .18f) + .28f * std::sin(5 * phase - .65f))
            };
        }

        struct AvenueCamera
        {
            float advance;

            [[nodiscard]] float projectDepth(float depth) const;
        };

        float AvenueCamera::projectDepth(const float depth) const
        {
            if (advance == 0 || depth <= k_tunnelDepth)
            {
                return depth;
            }
            // Depth is inverse distance. Match the fixed bridge backdrop at the tunnel mouth.
            // The near plane bounds geometry that already extends beyond the viewport.
            constexpr float k_nearPlaneDistance{ .20f };
            const float distance = std::max(1 / depth - advance, k_nearPlaneDistance);
            return (1 - advance * k_tunnelDepth) / distance;
        }

        Color ambientColor(const HighWireTheme theme, const Color color)
        {
            if (theme == HighWireTheme::Sunset)
            {
                return color;
            }
            return {
                static_cast<ColorByte>((color.red + color.blue) / 6),
                static_cast<ColorByte>((3 * color.green + color.blue) / 8),
                static_cast<ColorByte>((color.red + 4 * color.blue) / 6),
                color.alpha
            };
        }

        struct Avenue
        {
            SceneFrame frame;
            HighWireTheme theme;
            FloatRect sceneryBounds;
            float halfWidth;
            float height;
            float horizon;
            float cameraDrop;
            AvenueCamera camera;
            float roadHalfWidth;
            float scale;

            [[nodiscard]] FloatPoint anchorAt(int side, float centerHeightFraction) const;
            [[nodiscard]] float tunnelBackDepth() const;
            [[nodiscard]] LinearGradient pavementGradient(Color farColor, Color nearColor) const;
        };

        FloatPoint Avenue::anchorAt(const int side, const float centerHeightFraction) const
        {
            const float along = side < 0 ? -0.91f : 0.94f;
            return { along * halfWidth, height * (centerHeightFraction - 0.045f * along * along) };
        }

        float Avenue::tunnelBackDepth() const
        {
            const float portalScale = k_tunnelDepth * roadHalfWidth / k_roadHalfWidth;
            return k_tunnelDepth + k_tunnelDarkY * portalScale / (height - horizon);
        }

        LinearGradient Avenue::pavementGradient(const Color farColor, const Color nearColor) const
        {
            return LinearGradient::Simple({ 0, std::lerp(horizon, height, k_tunnelDepth) },
                { 0, sceneryBounds.bottom }, ambientColor(theme, farColor), ambientColor(theme, nearColor));
        }

        Avenue avenueIn(const SceneFrame& frame, const CameraPosition position, const HighWireTheme theme)
        {
            constexpr float k_rooftopViewTop{ .115f };
            // The layer includes spare scenery on all sides. Compose the avenue in the visible viewport.
            const float viewportWidth = frame.width / (1 + 2 * k_cameraMargin);
            const float viewportHeight = frame.height / (1 + 2 * k_cameraMargin);
            const float scale = std::min(viewportWidth / 510, viewportHeight / 670);
            const float width = viewportWidth / scale;
            const float height = viewportHeight / scale;
            const float roadHalfWidth = std::min(width * .205f, 174.0f);
            const bool streetView = position == CameraPosition::TheAvenue;
            const float rooftopHorizon = height * .645f;
            const float streetBand = k_streetGroundBand * roadHalfWidth;
            const float horizon = streetView ? height - streetBand : rooftopHorizon;
            const float cameraDrop = horizon - rooftopHorizon;
            const AvenueCamera camera{ streetView ? .36f / k_crosswalkMiddle : 0.0f };
            const float rooftopViewWidth = width * k_viewFraction;
            FloatRect viewport = FloatRect::FromDimensions({ -.5f * rooftopViewWidth, height * k_rooftopViewTop },
                { rooftopViewWidth, height * k_viewFraction });
            float sceneScale = scale / k_viewFraction;
            if (streetView)
            {
                const float crossingDepth = camera.projectDepth(k_crosswalkMiddle);
                sceneScale = std::min(viewportWidth / (1.24f * roadHalfWidth),
                    viewportHeight / (.71f * roadHalfWidth));
                const FloatPoint viewSize = { viewportWidth / sceneScale, viewportHeight / sceneScale };
                const float crossingY = std::lerp(horizon, height, crossingDepth);
                viewport = FloatRect::FromDimensions({ -.5f * viewSize.x, crossingY - .68f * viewSize.y }, viewSize);
            }
            // Keep the camera's overscan and one extra pixel for sampling the edge of a cached layer.
            const FloatRect sceneryBounds = cameraBounds(viewport).inflated(1 / sceneScale);
            const Matrix3x2 view = Matrix3x2::Translation(viewportWidth * k_cameraMargin, viewportHeight * k_cameraMargin)
                * Matrix3x2::Scale(sceneScale)
                * Matrix3x2::Translation(-viewport.left, -viewport.top);
            return {
                frame.within(view), theme, sceneryBounds, width * 0.5f, height, horizon, cameraDrop, camera, roadHalfWidth, sceneScale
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

        struct ShadowRay
        {
            float reachPerHeight;
            float sideways;
        };

        ShadowRay shadowRay(const Avenue& avenue, const float casterX, const FloatPoint sunOffset)
        {
            const FloatPoint sun = sunPosition(avenue);
            const float sunHeight = avenue.horizon - sun.y;
            const float rayHeight = sunHeight - sunOffset.y;
            return { sunHeight / rayHeight, (sun.x + sunOffset.x - casterX) / rayHeight };
        }

        struct Building
        {
            int side;
            int index;
            float back;
            float front;
            float curb;
            float roof;
            float faceWidth;
            bool hasCellTower;
            bool hasTvAntenna;

            [[nodiscard]] FloatPoint wallPoint(const Avenue&, float depth, float elevation, float setback) const;
        };

        FloatPoint Building::wallPoint(const Avenue& avenue, const float depth, const float elevation, const float setback) const
        {
            const float scale = avenue.camera.projectDepth(depth);
            return { side * (curb + setback) * scale, avenue.horizon + elevation * scale };
        }

        constexpr bool hasRooftopNeon(const int index)
        {
            return index == k_cafeRooftopBuilding || index == k_opticianRooftopBuilding
                || index == k_iceCreamRooftopBuilding || index == k_musicRooftopBuilding;
        }

        float buildingRoofElevation(const int index)
        {
            // The low roof between the taller blocks silhouettes the two dormer birds against different backgrounds.
            switch (index)
            {
                case k_antennaBirdBuilding - 1:
                    return -84.28f;
                case k_antennaBirdBuilding:
                    return -37.00f;
                case k_grayCatBuilding:
                    return -110.71f;
                default:
                    return 67 - 183 * pseudoRandom(index, 8.7f);
            }
        }

        constexpr float tvAntennaHeight(const int buildingIndex)
        {
            return buildingIndex == k_antennaBirdBuilding ? 48.0f : 28.0f;
        }

        void forEachBuilding(const Avenue& avenue, const float farDepth, const float nearDepth,
            const auto& visit)
        {
            const float railwayBack = avenue.tunnelBackDepth();
            constexpr float k_lotSpacing{ 1.045f };
            constexpr float k_railwayFront{ k_tunnelDepth * k_lotSpacing };
            for (const int side : { -1, 1 })
            {
                const float sideLimit = side < 0 ? -avenue.sceneryBounds.left : avenue.sceneryBounds.right;
                float back = side < 0 ? 0.06f : 0.07f;
                const float rowLimit = std::min(sideLimit, avenue.halfWidth);
                for (int i = 0; back * avenue.roadHalfWidth < rowLimit; ++i)
                {
                    const int index = i + (side + 1) * 31;
                    const float front = back * (1.24f + 0.32f * pseudoRandom(index, 3));
                    const float wallBack = front <= railwayBack ? back : std::max(back, k_railwayFront);
                    const float depth = std::midpoint(wallBack, front);
                    if (depth >= nearDepth)
                    {
                        break;
                    }
                    if (depth >= farDepth && wallBack < front)
                    {
                        const Building building = {
                            .side = side,
                            .index = index,
                            .back = wallBack,
                            .front = front,
                            .curb = avenue.roadHalfWidth * (1.24f + 0.15f * pseudoRandom(index, 6)),
                            .roof = buildingRoofElevation(index) - avenue.cameraDrop,
                            .faceWidth = 125 + 80 * pseudoRandom(index, 11),
                            .hasCellTower = index == k_cellTowerBuilding,
                            .hasTvAntenna = index == k_cellTowerBuilding || index == k_grayCatBuilding
                                || (index != k_lowRoofBuilding && pseudoRandom(index, 150) < .40f)
                        };
                        // Projecting signs and rooftop fixtures can enter the frame before the walls.
                        const float rooftopHeight = building.hasCellTower ? k_atticHeight + k_cellTowerHeight
                            : hasRooftopNeon(index) ? k_rooftopSignHeight
                            : building.hasTvAntenna ? k_atticHeight + tvAntennaHeight(index) : k_chimneyHeight;
                        const float overhang = std::max(k_shopSignProjection + 12,
                            building.hasTvAntenna ? k_tvAntennaHalfSpan : k_dormerHalfWidth);
                        const float backScale = avenue.camera.projectDepth(wallBack);
                        if (backScale * (building.curb - overhang) <= sideLimit
                            && avenue.horizon + backScale * (building.roof - rooftopHeight) <= avenue.sceneryBounds.bottom)
                        {
                            visit(building);
                        }
                    }
                    back = front * k_lotSpacing;
                }
            }
        }

        float skylineY(const Avenue& avenue, const float x)
        {
            float y = avenue.horizon - 27;
            forEachBuilding(avenue, 0, std::numeric_limits<float>::infinity(), [&](const Building& building) {
                const float distance = x * building.side;
                const float backScale = avenue.camera.projectDepth(building.back);
                const float frontScale = avenue.camera.projectDepth(building.front);
                if (distance >= building.curb * backScale
                    && distance <= (building.curb + building.faceWidth) * frontScale)
                {
                    const float depth = std::min(distance / building.curb, frontScale);
                    y = std::min(y, avenue.horizon + (building.roof - k_atticHeight) * depth);
                }
            });
            return y;
        }

        void drawSkyDetails(const Avenue& avenue)
        {
            const SceneFrame& frame = avenue.frame;
            const FloatPoint sun = sunPosition(avenue);
            const bool night = avenue.theme == HighWireTheme::Night;
            fillDisc(frame, sun, k_sunRadius, LinearGradient::Simple(
                { 0, sun.y - k_sunRadius }, { 0, sun.y + k_sunRadius },
                night ? 0xFFF4F6F1 : 0xFFFFF7C8, night ? 0xFFB7CCE2 : 0xFFFFE4A1));
            if (night)
            {
                const SceneFrame moon = frame.within(Matrix3x2::Translation(sun));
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
                fillShape(moon, maria, LinearGradient::Simple({ -22, -18 }, { 10, 15 }, 0x327B92AA, 0x127B92AA));
                for (int crater = 0; crater < 24; ++crater)
                {
                    const float angle = k_turn * pseudoRandom(crater, 74);
                    const float distance = 31 * std::sqrt(pseudoRandom(crater, 57));
                    const float radius = .55f + 1.65f * pseudoRandom(crater, 36);
                    const FloatPoint center{ distance * std::cos(angle), distance * std::sin(angle) };
                    fillOval(moon, center, radius, .78f * radius, SolidColor{ 0x2574839E });
                }
            }

            struct CloudBank
            {
                float x;
                float heightAboveRoof;
            };
            constexpr CloudBank k_cloudBanks[] = {
                { -371, 12 }, { -294, 100 }, { -207, 60 }, { -126, 174 }, { -38, 60 },
                { 68, 16 }, { 159, 147 }, { 266, 20 }, { 374, 134 }
            };
            // Leave room for the wisp tips and camera roll in narrow views.
            const float cloudScale = std::min(1.0f, avenue.halfWidth * .66f / 550);
            for (int bank = 0; bank < std::ssize(k_cloudBanks); ++bank)
            {
                const CloudBank& placement = k_cloudBanks[bank];
                const float center = placement.x * cloudScale;
                const float cloudY = skylineY(avenue, center) - placement.heightAboveRoof;
                const SceneFrame cloud = frame.within(Matrix3x2::Translation(center, cloudY)
                    * Matrix3x2::Scale(cloudScale));
                for (int i = 0; i < 15; ++i)
                {
                    const int seed = bank * 23 + i;
                    const float x = 160 * (pseudoRandom(seed, 1) - 0.5f);
                    const float y = 13 * pseudoRandom(seed, 2);
                    const float length = 11 + 61 * pseudoRandom(seed, 4.9f);
                    const float thickness = 1.0f + 4.3f * pseudoRandom(seed, 9.1f);
                    PixelPath wisp;
                    wisp.moveTo(x - length, y);
                    wisp.quadTo({ x - length * 0.38f, y }, { x - length * 0.15f, y - thickness });
                    wisp.quadTo({ x, y - thickness * 2 }, { x + length * 0.21f, y - thickness * 0.6f });
                    wisp.quadTo({ x + length * 0.46f, y - thickness }, { x + length, y });
                    wisp.cubicTo({ x + length * 0.32f, y }, { x, y + thickness * 1.5f }, { x - length, y });
                    wisp.close();
                    fillShape(cloud, wisp, LinearGradient::Simple({ 0, y - thickness * 2 }, { 0, y + thickness },
                        night ? 0x388998BC : 0x48FFE2B3, night ? 0x201A2444 : 0x1ABC8491));
                }
            }
        }

        constexpr std::array<float, 2> k_skylineSpacing{ 11, 18 };
        constexpr Color k_farSkylineStone{ 0xFFB88570 };
        constexpr Color k_nearSkylineStone{ 0xFFAB7967 };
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
            const auto& project)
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
            if (!behindCafe && pseudoRandom(index, 4.0f) > 0.62f)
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

        void drawRiverTowerWindows(const Avenue& avenue)
        {
            constexpr int k_floors{ 6 };
            constexpr int k_bays{ 7 };
            constexpr float k_width = k_skylineSpacing[k_riverTowerLayer];
            constexpr float k_left = k_riverTowerLot * k_width;
            const float lift = distantRoofLift(k_riverTowerLayer, k_riverTowerLot);
            const float top = avenue.horizon + 6 * k_riverTowerLayer - lift;
            const float story = (avenue.horizon - top) / k_floors;
            const float bayWidth = k_width / (k_bays + 1);
            PixelPath unlit;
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
                    PixelPath& panes = light < .45f ? unlit : (light < .80f ? amber : gold);
                    const float left = center - .22f * bayWidth;
                    const float right = center + .22f * bayWidth;
                    const float sill = head + k_paneHeightShare * story;
                    addQuad(panes, { left, head }, { right, head }, { right, sill }, { left, sill });
                }
            }
            for (int bay = -1; bay <= 1; ++bay)
            {
                const float center = k_left + (k_distantSpireCenter + .065f * bay) * k_width;
                const float head = top - (bay == 0 ? .20f : .15f) * lift;
                const float sill = top - .055f * lift;
                addQuad(amber, { center - .21f, head }, { center + .21f, head },
                    { center + .21f, sill }, { center - .21f, sill });
            }
            fillShape(avenue.frame, unlit, SolidColor{ ambientColor(avenue.theme, 0xFFA07163) });
            const float paneReach = k_windowGlowShare * k_paneHeightShare * story;
            const auto drawSkylineWindows = [&](const PixelPath& panes, const Color paneLight) {
                const PathDrawLayer spill = PathDrawLayer::OuterGlow(paneLight.withOpacity(k_windowGlowOpacity),
                    paneReach, StrokeCap::Round, GlowFalloff::Smooth);
                avenue.frame.canvas.drawPath(panes, { spill, PathDrawLayer::Fill(paneLight) },
                    &avenue.frame.toCanvas);
            };
            drawSkylineWindows(amber, k_skylineAmberWindow);
            drawSkylineWindows(gold, k_skylineGoldWindow);
        }

        void drawWestSkyline(const SceneFrame& skyline, const HighWireTheme theme)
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
            const auto drawRow = [&](const std::span<const FloatPoint> roofline, const Color stone) {
                PixelPath row;
                row.moveTo(roofline.front().x, 0);
                for (const FloatPoint corner : roofline)
                {
                    row.lineTo(corner);
                }
                row.lineTo(roofline.back().x, 0);
                row.close();
                fillShape(skyline, row, SolidColor{ ambientColor(theme, stone) });
            };
            drawRow(k_farRoofline, k_farSkylineStone);
            fillBox(skyline, { -478, -88, -471, -60 }, SolidColor{ ambientColor(theme, Color::between(k_farSkylineStone, k_nearSkylineStone, .5f)) });
            drawRow(k_nearRoofline, k_nearSkylineStone);
            for (const float lintel : { -65.0f, -60.5f, -56.0f })
            {
                fillBox(skyline, { -462, lintel, -447, lintel + 1.1f }, SolidColor{ k_skylineAmberWindow });
            }
        }

        void drawDistantRoofs(const Avenue& avenue)
        {
            const SceneFrame skyline = avenue.frame.within(Matrix3x2::Translation(0, avenue.horizon));
            drawWestSkyline(skyline, avenue.theme);
            fillBox(skyline, { 108.2f, -46, 119.5f, 0 }, SolidColor{ ambientColor(avenue.theme, 0xFFC49780) });
            fillBox(skyline, { 117, -46, 119.5f, 0 }, SolidColor{ ambientColor(avenue.theme, 0xFFB98D79) });
            for (const float x : { 110.0f, 112.5f, 115.0f })
            {
                fillBox(skyline, { x, -44.5f, x + .60f, 0 }, SolidColor{ ambientColor(avenue.theme, 0xFFBC907C) });
            }
            fillBox(skyline, { 98.5f, -36.5f, 111.7f, 0 }, SolidColor{ ambientColor(avenue.theme, 0xFFB98C78) });
            fillBox(skyline, { 109.6f, -36.5f, 111.7f, 0 }, SolidColor{ ambientColor(avenue.theme, 0xFFAE8170) });
            for (float lintel = -34.2f; lintel < -1; lintel += 3.6f)
            {
                fillBox(skyline, { 99.6f, lintel, 108.8f, lintel + .8f }, SolidColor{ ambientColor(avenue.theme, 0xFFC69981) });
            }
            for (int layer = 0; layer < std::ssize(k_skylineSpacing); ++layer)
            {
                const float spacing = k_skylineSpacing[layer];
                const int count = static_cast<int>(std::ceil(avenue.halfWidth / spacing));
                const int first = std::max(-count, static_cast<int>(std::floor(avenue.sceneryBounds.left / spacing)));
                const int pastLast = std::min(count + 1, static_cast<int>(std::ceil(avenue.sceneryBounds.right / spacing)));
                const float base = avenue.horizon + layer * 6;
                const SolidColor masonry{ ambientColor(avenue.theme, layer == 0 ? k_farSkylineStone : k_nearSkylineStone) };
                PixelPath roofs;
                for (int i = first; i < pastLast; ++i)
                {
                    addDistantRoof(roofs, layer, i, avenue.horizon, base + 9, std::identity{});
                    // Bounded paths keep the skyline within the rasterizer's scanline edge limit on wide views.
                    if ((i - first + 1) % 96 == 0 || i + 1 == pastLast)
                    {
                        fillShape(avenue.frame, roofs, masonry);
                        roofs.clear();
                    }
                }
            }
            drawRiverTowerWindows(avenue);
            const SceneFrame tower = avenue.frame.within(Matrix3x2::Translation(-90, avenue.horizon)
                * Matrix3x2::Scale(.70f));
            constexpr float k_top{ -56 };
            const SolidColor masonry{ ambientColor(avenue.theme, 0xFFA77769) };
            fillBox(tower, { -8, k_top, 8, 0 }, masonry);
            fillBox(tower, { -11, k_top, 11, k_top + 3 }, masonry);
            PixelPath cupola;
            cupola.moveTo(-9, k_top);
            cupola.quadTo({ -9, k_top - 7 }, { -3, k_top - 11 });
            cupola.lineTo(0, k_top - 21);
            cupola.lineTo(3, k_top - 11);
            cupola.quadTo({ 9, k_top - 7 }, { 9, k_top });
            cupola.close();
            fillShape(tower, cupola, masonry);
            for (int arch = -1; arch <= 1; ++arch)
            {
                fillRoundedBox(tower, { arch * 4.0f - 1, k_top + 4, arch * 4.0f + 1, k_top + 11 },
                    1, SolidColor{ ambientColor(avenue.theme, 0xFFA37D71) });
            }
            constexpr float k_musicBackdropRoof{ -31.5f };
            fillBox(skyline, { 65, k_musicBackdropRoof, 89, 0 }, SolidColor{ ambientColor(avenue.theme, 0xFFA87C6E) });
            fillBox(skyline, { 85.5f, k_musicBackdropRoof, 89, 0 }, SolidColor{ ambientColor(avenue.theme, 0xFF9F7469) });
        }

        LinearGradient riverGradient(const HighWireTheme theme, const float farBankY, const float nearBankY)
        {
            return LinearGradient::Simple({ 0, farBankY }, { 0, nearBankY },
                ambientColor(theme, k_farBankWater), ambientColor(theme, k_nearBankWater));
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

        void drawRiverTowerShadow(const SceneFrame& river, const Avenue& avenue, const float riverDepth)
        {
            constexpr float k_leftSlope{ -1.0f / 8 };
            constexpr float k_rightSlope{ 2.0f / 7 };
            const FloatPoint sun = sunPosition(avenue);
            const float rayOriginX = sun.x + k_leftSlope * (avenue.horizon - sun.y);
            const RiverShadowPaint& paint = riverShadowPaint(river);
            const ScopedCanvasOpacity shadowLayer{ river.canvas, paint.opacity };
            const LinearGradient shade = LinearGradient::Simple({ 0, 0 }, { 0, riverDepth },
                paint.farBankSample, paint.nearBankSample);
            for (const FloatPoint sample : k_sunDiscSamples)
            {
                const ShadowRay ray = shadowRay(avenue, rayOriginX, sample * k_groundShadowSampleRadius);
                PixelPath shadow;
                addDistantRoof(shadow, k_riverTowerLayer, k_riverTowerLot, 0, 0, [&](const FloatPoint point) -> FloatPoint {
                    const float reach = -point.y * ray.reachPerHeight;
                    const float across = point.x / k_skylineSpacing[k_riverTowerLayer] - k_riverTowerLot;
                    const float spread = across * (k_rightSlope - k_leftSlope);
                    return { point.x + reach * (spread - ray.sideways), reach };
                });
                fillShape(river, shadow, shade);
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
            const float halfAsphalt = bottomDepth * (road + padding + road * padding / (height - base));
            fillBox(avenue.frame, { -avenue.halfWidth - padding, base, avenue.halfWidth + padding, bottom },
                avenue.pavementGradient(0xFFB98B76, 0xFF201D2A));
            const float backDepth = avenue.tunnelBackDepth();
            const float bankY = std::lerp(base, height, backDepth);
            fillBox(avenue.frame, { -avenue.halfWidth - padding, base, avenue.halfWidth + padding, bankY },
                riverGradient(avenue.theme, base, bankY));
            const SceneFrame river = avenue.frame.within(Matrix3x2::Translation(0, base));
            const float riverDepth = bankY - base;
            PixelPath water;
            addQuad(water, { avenue.sceneryBounds.left, 0 }, { avenue.sceneryBounds.right, 0 },
                { avenue.sceneryBounds.right, riverDepth }, { avenue.sceneryBounds.left, riverDepth });
            river.canvas.pushClip(water, &river.toCanvas);
            drawRiverTowerShadow(river, avenue, riverDepth);
            river.canvas.popClip();
            PixelPath asphalt;
            addQuad(asphalt, { -road * backDepth, bankY }, { road * backDepth, bankY },
                { halfAsphalt, bottom }, { -halfAsphalt, bottom });
            fillShape(avenue.frame, asphalt, avenue.pavementGradient(0xFFBA8E78, 0xFF0E0E18));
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

        SceneFrame streetLayerFrame(const SceneFrame& ground, const CameraPosition position, const HighWireTheme theme)
        {
            // The cached street already includes the avenue's neutral scale and origin.
            SceneFrame local = ground;
            local.toCanvas = Matrix3x2::Identity();
            const Matrix3x2 avenueToLayer = avenueIn(local, position, theme).frame.toCanvas;
            return ground.within(Matrix3x2::Scale(1 / avenueToLayer.a)
                * Matrix3x2::Translation(-avenueToLayer.e, -avenueToLayer.f));
        }

        void drawRoadMarks(const Avenue& avenue, const SceneFrame& ground)
        {
            const float base = avenue.horizon;
            const float height = avenue.height;
            const float road = avenue.roadHalfWidth;
            const float backDepth = avenue.tunnelBackDepth();
            const Brush roadPaint = avenue.pavementGradient(0xFFCEA88C, 0xFF786E74);
            PixelPath dash;
            for (int lane = -2; lane <= 2; ++lane)
            {
                const float edge = road * lane / 3;
                for (float depth = 0.06f; depth < 1.12f; depth *= 1.19f)
                {
                    const float nearDepth = avenue.camera.projectDepth(lane == 0 ? depth * 1.19f : depth * 1.07f);
                    if (nearDepth <= backDepth)
                    {
                        continue;
                    }
                    const float markDepth = std::max(avenue.camera.projectDepth(depth), backDepth);
                    const float farY = base + (height - base) * markDepth;
                    const float nearY = base + (height - base) * nearDepth;
                    dash.clear();
                    addQuad(dash, { edge * markDepth, farY }, { (edge + 1.6f) * markDepth, farY },
                        { (edge + 1.6f) * nearDepth, nearY }, { edge * nearDepth, nearY });
                    fillShape(ground, dash, roadPaint);
                }
            }
            const Brush crossingPaint = SolidColor{ avenue.theme == HighWireTheme::Night ? Color{ 0xFF8493A8 } : k_crosswalkPaint };
            for (const float depth : { k_signalCrossingDepth, 0.52f, 0.89f })
            {
                const float farDepth = avenue.camera.projectDepth(depth);
                const float nearDepth = avenue.camera.projectDepth(depth * (1 + k_crosswalkDepthSpan));
                const float farY = base + (height - base) * farDepth;
                const float nearY = base + (height - base) * nearDepth;
                PixelPath stripes;
                for (int stripe = -8; stripe < 8; ++stripe)
                {
                    const float x = road * stripe / 8;
                    addQuad(stripes, { x * farDepth, farY }, { (x + road / 17) * farDepth, farY },
                        { (x + road / 17) * nearDepth, nearY }, { x * nearDepth, nearY });
                }
                fillShape(ground, stripes, depth == k_signalCrossingDepth ? crossingPaint : roadPaint);
            }
        }

        void drawCurbs(const Avenue& avenue, const SceneFrame& ground)
        {
            const float road = avenue.roadHalfWidth;
            const float curbHeight = k_curbHeightFraction * road;
            const float curbBack = 1.025f * road;
            const float sidewalkBack = 1.45f * road;
            // Each curb has its own paths so their raster bounds stop at that side of the road.
            for (const int side : { -1, 1 })
            {
                const auto point = [&](const float depth, const float offset, const float elevation) {
                    const float scale = avenue.camera.projectDepth(depth);
                    return FloatPoint{ side * offset * scale,
                        avenue.horizon + (avenue.height - avenue.horizon - elevation) * scale };
                };
                const auto addStrip = [&](PixelPath& path, const float innerOffset, const float innerHeight,
                    const float outerOffset, const float outerHeight) {
                    addQuad(path, point(k_tunnelDepth, innerOffset, innerHeight), point(1, innerOffset, innerHeight),
                        point(1, outerOffset, outerHeight), point(k_tunnelDepth, outerOffset, outerHeight));
                };
                PixelPath sidewalk;
                PixelPath face;
                PixelPath cap;
                PixelPath joints;
                addStrip(sidewalk, road, curbHeight, sidewalkBack, curbHeight);
                addStrip(face, road, 0, road, curbHeight);
                addStrip(cap, road, curbHeight, curbBack, curbHeight);
                for (float distance = 1.0f; distance < 1 / k_tunnelDepth; distance += .24f)
                {
                    const float depth = 1 / distance;
                    const float farEdge = 1 / (distance + .008f);
                    addQuad(joints, point(farEdge, road, curbHeight), point(depth, road, curbHeight),
                        point(depth, sidewalkBack, curbHeight), point(farEdge, sidewalkBack, curbHeight));
                }
                fillShape(ground, sidewalk, avenue.pavementGradient(0xFFBE9B84, 0xFF211F2C));
                fillShape(ground, face, avenue.pavementGradient(0xFF9B7867, 0xFF12111E));
                fillShape(ground, cap, avenue.pavementGradient(0xFFCEAB91, 0xFF383138));
                fillShape(ground, joints, SolidColor{ 0x50201C26 });
            }
        }

        void drawStreetDetails(const Avenue& avenue, const SceneFrame& ground)
        {
            const float base = avenue.horizon;
            const float height = avenue.height;
            const float road = avenue.roadHalfWidth;
            drawRoadMarks(avenue, ground);
            drawCurbs(avenue, ground);
            const auto lightPavement = [&](const float roadDepth, const float offset, const float width, const float length, const Color light) {
                const float depth = avenue.camera.projectDepth(roadDepth);
                const float radiusX = width * road * depth;
                const float radiusY = length * (height - base) * depth;
                const float y = std::lerp(base, height, depth);
                for (const int side : { -1, 1 })
                {
                    drawGlow(ground, { side * offset * road * depth, y }, radiusY, light, radiusY / radiusX);
                }
            };
            for (const float depth : k_streetLampDepths)
            {
                lightPavement(depth, .90f, .42f, .075f, k_streetLampLight.withOpacity(.29f));
            }
            lightPavement(k_crosswalkMiddle, k_crosswalkLampOffset, k_crosswalkLightHalfWidth, k_crosswalkLightHalfDepth,
                k_crosswalkLight.withOpacity(.36f));
        }

        void drawIronBalcony(const SceneFrame& frame, const FloatPoint farEnd, const FloatPoint nearEnd,
            const float depth, const Color sillStone, const Color iron)
        {
            const float scale = .30f * depth;
            const FloatPoint span = nearEnd - farEnd;
            const float width = std::abs(span.x) / scale;
            const SceneFrame balcony = frame.within(Matrix3x2{
                .a = span.x / width, .b = span.y / width, .d = scale, .e = farEnd.x, .f = farEnd.y
            });
            fillBox(balcony, { -2, 0, width + 2, 7 }, SolidColor{ sillStone });
            PixelPath railing;
            railing.moveTo(0, -17);
            railing.lineTo(width, -17);
            for (const float fraction : { .03f, .30f, .70f, .97f })
            {
                railing.moveTo(width * fraction, -17);
                railing.lineTo(width * fraction, 0);
            }
            addEllipse(railing, { width * .5f, -8.5f }, std::min(width * .14f, 4.5f), 8.5f);
            strokeShape(balcony, railing, SolidColor{ iron }, 1.6f);
        }

        enum class ShopKind
        {
            Coffee,
            Records,
            IceCream,
            Glasses
        };

        struct Shop
        {
            ShopKind kind;
            Color lacquer;
            Color windowLight;
            Color neon;
        };

        constexpr std::array k_shops{
            Shop{ ShopKind::Coffee, 0xFF695538, 0xFFDCBF96, 0xFFE8B870 },
            Shop{ ShopKind::Records, 0xFF3B6254, 0xFF9BD2BD, 0xFF75D7B5 },
            Shop{ ShopKind::IceCream, 0xFF6F4D5B, 0xFFE6B4C8, 0xFFF6A4C8 },
            Shop{ ShopKind::Glasses, 0xFF455A74, 0xFFA7C7ED, 0xFF8FC5FF }
        };

        void drawNeonShopSign(const SceneFrame& frame, const Shop& shop, const int side, const float depth, const FloatPoint center)
        {
            const SceneFrame sign = frame.within(Matrix3x2::Translation(center) * Matrix3x2::Scale(depth));
            const float wallX = side * k_shopSignProjection;
            const float clarity = std::min(.50f + depth * 1.3f, 1.0f);
            const SolidColor enamel{ Color::between(0xFF776366, 0xFF352D39, clarity) };
            const SolidColor bracket{ 0xFF52454B };
            drawSegment(sign, { wallX, -4 }, { 0, -4 }, bracket, 1.1f);
            drawSegment(sign, { wallX, 1.8f }, { 0, -4 }, bracket, .8f);

            PixelPath tube;
            PixelPath accent;
            switch (shop.kind)
            {
                case ShopKind::Coffee:
                {
                    fillRoundedBox(sign, { -8, -6.5f, 8, 6.5f }, 2.8f, enamel);
                    tube.moveTo(-5, -.7f);
                    tube.lineTo(2.5f, -.7f);
                    tube.quadTo({ 2.3f, 3.2f }, { -.8f, 3.2f });
                    tube.quadTo({ -4.5f, 3.2f }, { -5, -.7f });
                    tube.moveTo(2.6f, -.4f);
                    tube.cubicTo({ 6, -1.7f }, { 6, 2.2f }, { 2, 2 });
                    tube.moveTo(-5.4f, 4.7f);
                    tube.lineTo(4.4f, 4.7f);
                    accent.moveTo(-1, -2.2f);
                    accent.cubicTo({ .8f, -3.4f }, { -2.4f, -3.7f }, { -.4f, -5.2f });
                    break;
                }
                case ShopKind::Records:
                {
                    fillDisc(sign, {}, 7.4f, enamel);
                    addEllipse(tube, {}, 5.6f, 5.6f);
                    tube.moveTo(-3.9f, -.5f);
                    tube.quadTo({ -3.5f, -3.0f }, { -1.4f, -3.6f });
                    addEllipse(accent, {}, 1.5f, 1.5f);
                    break;
                }
                case ShopKind::IceCream:
                {
                    fillRoundedBox(sign, { -6.3f, -8, 6.3f, 8 }, 5, enamel);
                    tube.moveTo(-4, -.8f);
                    tube.cubicTo({ -4.4f, -7.4f }, { 4.6f, -7.4f }, { 4, -.8f });
                    tube.quadTo({ 2.2f, 1.1f }, { .7f, -.7f });
                    tube.quadTo({ -1.3f, 1.1f }, { -2.4f, -.7f });
                    tube.lineTo(-4, -.8f);
                    accent.moveTo(-3.6f, 1.1f);
                    accent.lineTo(0, 6.2f);
                    accent.lineTo(3.6f, 1.1f);
                    break;
                }
                case ShopKind::Glasses:
                {
                    fillRoundedBox(sign, { -9, -4.7f, 9, 4.7f }, 3.5f, enamel);
                    for (const float x : { -3.5f, 3.5f })
                    {
                        addEllipse(tube, { x, .4f }, 2.6f, 2.3f);
                    }
                    tube.moveTo(-7.5f, -1.6f);
                    tube.lineTo(-5.9f, -.4f);
                    tube.moveTo(5.9f, -.4f);
                    tube.lineTo(7.5f, -1.6f);
                    accent.moveTo(-1, -.1f);
                    accent.quadTo({ 0, -1.3f }, { 1, -.1f });
                    break;
                }
            }
            const auto lightTube = [&](const PixelPath& path, const Color color) {
                const Color glass = Color::between(0xFFCC9E90, color, clarity);
                sign.canvas.drawPath(path, {
                    PathDrawLayer::OuterGlow(glass.withOpacity(.50f), 2.2f, StrokeCap::Round, GlowFalloff::Smooth),
                    PathDrawLayer::Stroke(glass, 1.3f),
                    PathDrawLayer::Stroke(Color::between(glass, 0xFFFFF3DE, .65f), .48f)
                }, &sign.toCanvas);
            };
            lightTube(tube, shop.neon);
            lightTube(accent, 0xFFFFCA7B);
        }

        void drawVinylRecord(const SceneFrame& display, const FloatPoint center, const float radius,
            const SolidColor ink, const SolidColor ivory)
        {
            const SceneFrame record = display.within(Matrix3x2::Translation(center) * Matrix3x2::Scale(radius));
            const Color vinyl = Color::between(ink.color, 0xFF24222D, .84f);
            fillDisc(record, {}, 1, SolidColor{ vinyl });
            PixelPath grooves;
            grooves.moveTo(.22f, -.80f);
            grooves.quadTo({ .67f, -.69f }, { .81f, -.23f });
            grooves.moveTo(.17f, -.64f);
            grooves.quadTo({ .52f, -.55f }, { .65f, -.18f });
            grooves.moveTo(.73f, .26f);
            grooves.quadTo({ .59f, .66f }, { .23f, .75f });
            strokeShape(record, grooves, SolidColor{ Color::between(vinyl, ivory.color, .49f) }, .06f);
            fillDisc(record, {}, .35f, SolidColor{ Color::between(ivory.color, 0xFFF5AC59, .85f) });
            fillDisc(record, {}, .095f, SolidColor{ vinyl });
        }

        void drawShopMerchandise(const SceneFrame& shelf, const ShopKind kind, const SolidColor ink,
            const SolidColor accent, const SolidColor ivory)
        {
            switch (kind)
            {
                case ShopKind::Coffee:
                {
                    // Espresso machine and a grinder with a glass hopper.
                    fillBox(shelf, { 3, -5.4f, 5, 0 }, ink);
                    fillRoundedBox(shelf, { 2.4f, -7.5f, 16, -3.9f }, 1.0f, accent);
                    fillBox(shelf, { 3, -1, 16, 0 }, ink);
                    for (const float x : { 7.0f, 12.0f })
                    {
                        fillBox(shelf, { x, -4, x + 1, -2.9f }, ink);
                        fillRoundedBox(shelf, { x - 1, -2.7f, x + 1.8f, -.9f }, .6f, ivory);
                    }
                    PixelPath hopper;
                    addQuad(hopper, { 20, -8 }, { 26, -8 }, { 24.2f, -4 }, { 21.8f, -4 });
                    fillShape(shelf, hopper, accent);
                    fillRoundedBox(shelf, { 20.8f, -4.4f, 25.2f, 0 }, .6f, ink);
                    break;
                }
                case ShopKind::Records:
                {
                    const SceneFrame sleeve = shelf.within(Matrix3x2::Translation(6, -.8f) * Matrix3x2::Rotation(-.08f));
                    drawVinylRecord(shelf, { 19, -5.5f }, 5.6f, ink, ivory);
                    fillBox(sleeve, { 0, -10.8f, 11.4f, 0 }, ivory);
                    PixelPath cover;
                    addQuad(cover, { 0, -3.7f }, { 11.4f, -9.5f }, { 11.4f, -6.6f }, { 0, -.8f });
                    fillShape(sleeve, cover, accent);
                    break;
                }
                case ShopKind::IceCream:
                {
                    // The scoops sit behind the curved glass of the freezer.
                    PixelPath caseGlass;
                    caseGlass.moveTo(2, 0);
                    caseGlass.lineTo(2, -3.5f);
                    caseGlass.quadTo({ 2, -7.5f }, { 6, -7.5f });
                    caseGlass.lineTo(19, -7.5f);
                    caseGlass.lineTo(19, 0);
                    strokeShape(shelf, caseGlass, ink, .65f);
                    fillOval(shelf, { 5.8f, -2.6f }, 2.5f, 1.9f, accent);
                    fillOval(shelf, { 10.7f, -2.6f }, 2.6f, 2.6f, ivory);
                    fillOval(shelf, { 15.8f, -2.6f }, 2.5f, 2.1f, accent);
                    fillBox(shelf, { 1.6f, -2.8f, 19.4f, 0 }, ink);
                    PixelPath cones;
                    for (const float x : { 23.0f, 26.5f })
                    {
                        cones.moveTo(x - 1.7f, -6.2f);
                        cones.lineTo(x, 0);
                        cones.lineTo(x + 1.7f, -6.2f);
                        cones.close();
                    }
                    fillShape(shelf, cones, accent);
                    break;
                }
                case ShopKind::Glasses:
                {
                    fillBox(shelf, { 5, -1.1f, 25, 0 }, accent);
                    fillBox(shelf, { 14.5f, -4.8f, 15.5f, -.8f }, accent);
                    PixelPath spectacles;
                    for (const float x : { 10.1f, 19.9f })
                    {
                        addEllipse(spectacles, { x, -5.7f }, 3.8f, 2.7f);
                    }
                    spectacles.moveTo(13.9f, -6);
                    spectacles.quadTo({ 15, -7.4f }, { 16.1f, -6 });
                    spectacles.moveTo(6.4f, -6.5f);
                    spectacles.lineTo(4, -7.7f);
                    spectacles.moveTo(23.6f, -6.5f);
                    spectacles.lineTo(26, -7.7f);
                    strokeShape(shelf, spectacles, ink, 1.15f);
                    break;
                }
            }
        }

        void drawCounterDisplay(const SceneFrame& counter, const ShopKind kind, const SolidColor ink,
            const SolidColor accent, const SolidColor ivory)
        {
            switch (kind)
            {
                case ShopKind::Coffee:
                {
                    fillOval(counter, {}, 3.7f, .7f, ink);
                    fillBox(counter, { -.55f, -6.5f, .55f, 0 }, ink);
                    fillOval(counter, { 0, -6.6f }, 7, 1, accent);
                    fillRoundedBox(counter, { -2.7f, -9.3f, 0, -7.3f }, .7f, ivory);
                    for (const float x : { -8.5f, 8.5f })
                    {
                        const float outerLeg = x + std::copysign(2.3f, x);
                        const float innerLeg = x - std::copysign(1.8f, x);
                        drawSegment(counter, { outerLeg, -6.7f }, { outerLeg, 0 }, ink, .58f);
                        drawSegment(counter, { innerLeg, -3.7f }, { innerLeg, 0 }, ink, .58f);
                        fillRoundedBox(counter, { outerLeg - .8f, -7.4f, outerLeg + .8f, -5.3f }, .5f, accent);
                        fillOval(counter, { x, -3.5f }, 2.9f, .9f, ink);
                    }
                    break;
                }
                case ShopKind::Records:
                {
                    drawVinylRecord(counter, { 3.5f, -5.2f }, 6, ink, ivory);
                    const SceneFrame sleeve = counter.within(Matrix3x2::Translation(-9.4f, 0) * Matrix3x2::Rotation(-.06f));
                    fillBox(sleeve, { 0, -10.5f, 10.8f, 0 }, SolidColor{ Color::between(accent.color, 0xFFB75E4E, .85f) });
                    PixelPath cover;
                    cover.moveTo(0, -.8f);
                    cover.lineTo(4.6f, -7.5f);
                    cover.lineTo(8.4f, -.8f);
                    cover.close();
                    fillShape(sleeve, cover, ivory);
                    break;
                }
                case ShopKind::IceCream:
                {
                    drawSegment(counter, { 1, -6 }, { 4.6f, -11 }, accent, 1.3f);
                    fillDisc(counter, { -2.2f, -6 }, 2.2f, accent);
                    fillDisc(counter, { 1.4f, -6.6f }, 2.5f, ivory);
                    PixelPath bowl;
                    bowl.moveTo(-5.5f, -6);
                    bowl.lineTo(5.5f, -6);
                    bowl.quadTo({ 4, -2.4f }, { .7f, -2 });
                    bowl.lineTo(.7f, -.9f);
                    bowl.lineTo(3.2f, 0);
                    bowl.lineTo(-3.2f, 0);
                    bowl.lineTo(-.7f, -.9f);
                    bowl.lineTo(-.7f, -2);
                    bowl.quadTo({ -4, -2.4f }, { -5.5f, -6 });
                    bowl.close();
                    fillShape(counter, bowl, ink);
                    break;
                }
                case ShopKind::Glasses:
                {
                    fillBox(counter, { -3.5f, -5, -2.5f, -.7f }, ink);
                    fillOval(counter, { -3, -.6f }, 3.8f, .7f, ink);
                    fillOval(counter, { -3, -7.2f }, 3.4f, 4.1f, ink, -.18f);
                    fillOval(counter, { -3, -7.3f }, 2.7f, 3.4f, ivory, -.18f);
                    fillRoundedBox(counter, { 2.5f, -2.4f, 9.4f, 0 }, 1.1f, accent);
                    break;
                }
            }
        }

        void addArchedWindow(PixelPath& path, const auto& point, const float left, const float right,
            const float sill, const float spring, const float crown)
        {
            constexpr float k_quarterEllipseControl{ .5523f };
            const float middle = std::midpoint(left, right);
            const float controlWidth = (middle - left) * k_quarterEllipseControl;
            const float controlHeight = std::lerp(spring, crown, k_quarterEllipseControl);
            path.moveTo(point(left, sill));
            path.lineTo(point(left, spring));
            path.cubicTo(point(left, controlHeight), point(middle - controlWidth, crown), point(middle, crown));
            path.cubicTo(point(middle + controlWidth, crown), point(right, controlHeight), point(right, spring));
            path.lineTo(point(right, sill));
            path.close();
        }

        void drawStorefront(const Avenue& avenue, const SceneFrame& frame, const Building& building, const auto& wall,
            const float ground, const float story, const int shopFloors, const Shop& shop, const Color streetPaint,
            const Color endPaint, const Color endGlass, const Color displayLight)
        {
            const auto depthAt = [&](const float along) {
                return std::lerp(building.back, building.front, along);
            };
            const Color accent = Color::between(displayLight, shop.lacquer, .60f);
            const Color ivory = Color::between(displayLight, 0xFFFFEED0, .66f);
            const bool cafe = shop.kind == ShopKind::Coffee;
            const bool archedStorefront = cafe || shopFloors == k_shopFacadeFloors;
            constexpr float k_doorHeight{ .72f };
            const float windowHead = shopFloors - k_shopWindowHeadInset;
            const float archCrown = shopFloors - .17f;
            const float transom = windowHead - (shopFloors == 2 ? .34f : .12f);
            const auto drawFace = [&](const auto& point, const Color paint) {
                const auto atHeight = [&](const float along, const float height) {
                    return point(along, ground - height * story);
                };
                const auto addPanel = [&](PixelPath& path, const float start, const float end, const float sill, const float head) {
                    addQuad(path, atHeight(start, head), atHeight(end, head), atHeight(end, sill), atHeight(start, sill));
                };
                const FloatPoint across = atHeight(1, transom) - atHeight(0, transom);
                if (across.x == 0)
                {
                    return;
                }
                PixelPath surround;
                addPanel(surround, 0, 1, 0, k_shopFacadeFloors - .03f);
                fillShape(frame, surround, SolidColor{ paint });
                const Color joinery = Color::between(paint, accent, .37f);
                const Color ink = Color::between(paint, displayLight, .19f);
                PixelPath molding;
                addPanel(molding, 0, 1, shopFloors - .12f, shopFloors - .07f);
                addPanel(molding, .035f, .37f, .11f, .15f);
                addPanel(molding, .56f, .965f, .11f, .15f);
                fillShape(frame, molding, SolidColor{ joinery });

                PixelPath displayWindows;
                const auto addWindow = [&](const float start, const float end, const float sill) {
                    if (!archedStorefront)
                    {
                        addPanel(displayWindows, start, end, sill, windowHead);
                        return;
                    }
                    const float spring = std::max(transom + .028f, sill);
                    addArchedWindow(displayWindows, atHeight, start, end, sill, spring, archCrown);
                };
                addWindow(.05f, .36f, .15f);
                addWindow(.57f, .95f, .15f);
                if (shopFloors == 2 || cafe)
                {
                    addWindow(k_shopDoorStart, k_shopDoorEnd, shopFloors == 2 ? .78f : k_doorHeight);
                }

                const FloatPoint top = atHeight(.5f, archedStorefront ? archCrown : windowHead);
                const FloatPoint normal = FloatPoint{ -across.y, across.x } * (1 / std::hypot(across.x, across.y));
                const FloatPoint bottom = top + normal * ((atHeight(.5f, .15f).y - top.y) * normal.y);
                frame.canvas.drawPath(displayWindows, { PathDrawLayer::OuterGlow(
                    displayLight.withOpacity(k_shopWindowGlowOpacity),
                    k_displayGlowShare * std::abs(top.y - bottom.y), StrokeCap::Round, GlowFalloff::Smooth) },
                    &frame.toCanvas);
                fillShape(frame, displayWindows, LinearGradient{ top, bottom, {
                    { 0, Color::between(displayLight, paint, .51f) }, { .64f, displayLight },
                    { 1, Color::between(displayLight, accent, .58f) }
                } });

                constexpr float k_doorGlassHead{ k_doorHeight - .035f };
                PixelPath doorway;
                addPanel(doorway, k_shopDoorStart, k_shopDoorEnd, 0, k_doorHeight);
                fillShape(frame, doorway, SolidColor{ Color::between(paint, endGlass, .5f) });
                const auto addDoorGlass = [&](PixelPath& path) {
                    addPanel(path, k_shopDoorStart + .013f, k_shopDoorEnd - .013f, .16f, k_doorGlassHead);
                };
                PixelPath doorGlass;
                addDoorGlass(doorGlass);
                fillShape(frame, doorGlass, LinearGradient::Simple(atHeight(k_shopDoorCenter, k_doorHeight),
                    atHeight(k_shopDoorCenter, .16f), Color::between(displayLight, paint, .38f), ink));
                if (cafe && shopFloors == 1)
                {
                    addDoorGlass(displayWindows);
                }

                constexpr float k_counterHeight{ .25f };
                const FloatPoint farCounter = atHeight(.57f, k_counterHeight);
                const FloatPoint nearCounter = atHeight(.95f, k_counterHeight);
                const FloatPoint shelfAxis = (nearCounter - farCounter) * (1.0f / 30);
                const float upright = (atHeight(.76f, 0).y - atHeight(.76f, 1).y) / 25;
                const SceneFrame shelf = frame.within({ .a = shelfAxis.x, .b = shelfAxis.y, .d = upright,
                    .e = farCounter.x, .f = farCounter.y });
                frame.canvas.pushClip(displayWindows, &frame.toCanvas);

                PixelPath fittings;
                PixelPath brass;
                const auto addPendant = [&](const float x, const float lampHeight, const float cordTop) {
                    addPanel(fittings, x - .002f, x + .002f, lampHeight, cordTop);
                    addQuad(fittings, atHeight(x - .012f, lampHeight), atHeight(x + .012f, lampHeight),
                        atHeight(x + .038f, lampHeight - .075f), atHeight(x - .038f, lampHeight - .075f));
                    addPanel(brass, x - .033f, x + .033f, lampHeight - .087f, lampHeight - .075f);
                    if (cafe)
                    {
                        const float lightHeight = lampHeight - .33f;
                        const FloatPoint center = atHeight(x, lightHeight);
                        const FloatPoint acrossLight = atHeight(x + .10f, lightHeight) - center;
                        const float reach = atHeight(x, lightHeight - .42f).y - center.y;
                        const SceneFrame pendant = frame.within({ .a = acrossLight.x, .b = acrossLight.y,
                            .d = reach, .e = center.x, .f = center.y });
                        fillBox(pendant, { -1, -1, 1, 1 }, RadialGradient{
                            .offset = { 0, -.55f }, .radiusX = 1, .radiusY = 1,
                            .stops = { { 0, ivory.withOpacity(.72f) }, { .48f, displayLight.withOpacity(.32f) },
                                { 1, displayLight.withOpacity(0) } }
                        });
                    }
                };
                if (cafe)
                {
                    const float lampHeight = transom - (shopFloors == 2 ? .20f : .06f);
                    const float entranceHead = shopFloors == 2 ? archCrown : k_doorGlassHead;
                    for (int offset = -2; offset <= 2; ++offset)
                    {
                        addPendant(k_shopDoorCenter + offset * .18f, lampHeight, offset == 0 ? entranceHead : transom);
                    }
                }
                else if (shop.kind != ShopKind::Records)
                {
                    const float lampHeight = transom - (shopFloors == 2 ? .30f : .10f);
                    for (const float x : { .14f, .27f })
                    {
                        addPendant(x, lampHeight, transom);
                    }
                }
                drawShopMerchandise(shelf, shop.kind, { ink }, { accent }, { ivory });

                const FloatPoint counterCenter = atHeight(.205f, k_counterHeight);
                const float counterUpright = (atHeight(.205f, 0).y - atHeight(.205f, 1).y) / 25;
                const float counterWidth = std::min(std::abs(atHeight(.30f, 0).x - atHeight(.11f, 0).x), 23 * counterUpright);
                FloatPoint counterAxis{ counterWidth / 23, 0 };
                if (cafe)
                {
                    // Tilt the whole café silhouette along the street-facing windowsill.
                    const FloatPoint alongStreet = counterCenter - FloatPoint{ 0, avenue.horizon };
                    counterAxis = alongStreet * (counterAxis.x / std::hypot(alongStreet.x, alongStreet.y));
                }
                else if (shop.kind == ShopKind::Records)
                {
                    counterAxis.x *= building.side;
                }
                const SceneFrame counter = frame.within({ .a = counterAxis.x, .b = counterAxis.y, .d = counterUpright,
                    .e = counterCenter.x, .f = counterCenter.y });
                drawCounterDisplay(counter, shop.kind, { ink }, { accent }, { ivory });
                frame.canvas.popClip();

                addPanel(fittings, .05f, .36f, .15f, k_counterHeight);
                addPanel(fittings, .57f, .95f, .15f, k_counterHeight);
                if (shop.kind != ShopKind::Records || shopFloors == 2)
                {
                    addPanel(fittings, .05f, .36f, transom, transom + .028f);
                    addPanel(fittings, .57f, .95f, transom, transom + .028f);
                }
                fillShape(frame, fittings, SolidColor{ ink });

                addPanel(brass, k_shopDoorEnd - .032f, k_shopDoorEnd - .022f, .25f, .40f);
                fillShape(frame, brass, SolidColor{ ivory });
            };
            drawFace([&](float along, float elevation) {
                return wall(depthAt(along), elevation);
            }, streetPaint);
            drawFace([&](float along, float elevation) {
                return wall(building.front, elevation, building.faceWidth * along);
            }, endPaint);

            if (shopFloors == 1 && building.index % 4 != 0)
            {
                const bool records = shop.kind == ShopKind::Records;
                const float top = ground - (records ? .99f : .78f) * story;
                const float lip = ground - (records ? .90f : .62f) * story;
                const float overhang = records ? -2.0f : -4.0f;
                const auto addAwning = [&](PixelPath& path, const float start, const float end) {
                    const float farEdge = depthAt(start);
                    const float nearEdge = depthAt(end);
                    addQuad(path, wall(farEdge, top), wall(nearEdge, top),
                        wall(nearEdge, lip, overhang), wall(farEdge, lip, overhang));
                };
                PixelPath awning;
                addAwning(awning, .025f, .975f);
                fillShape(frame, awning, SolidColor{ Color::between(streetPaint, accent, .52f) });
                PixelPath stripes;
                for (int stripe = 0; stripe < 7; stripe += 2)
                {
                    addAwning(stripes, .025f + .95f * stripe / 7, .025f + .95f * (stripe + 1) / 7);
                }
                fillShape(frame, stripes, SolidColor{ Color::between(streetPaint, displayLight, .55f) });
                PixelPath hem;
                const float hemBottom = ground - (records ? .85f : .57f) * story;
                addQuad(hem, wall(depthAt(.025f), lip, overhang), wall(depthAt(.975f), lip, overhang),
                    wall(depthAt(.975f), hemBottom, overhang), wall(depthAt(.025f), hemBottom, overhang));
                fillShape(frame, hem, SolidColor{ Color::between(streetPaint, accent, .36f) });
            }
        }

        struct RooftopNeonFace
        {
            FloatPoint leftEave;
            FloatPoint rightEave;
            float leftScale;
            float rightScale;

            [[nodiscard]] FloatPoint point(float along, float height) const;
            [[nodiscard]] bool overlaps(const FloatRect& pane) const;
        };

        RooftopNeonFace rooftopNeonFace(const Avenue& avenue, const Building& building)
        {
            const float far = std::lerp(building.back, building.front, .03f);
            const float near = std::lerp(building.back, building.front, .97f);
            const float left = building.side < 0 ? near : far;
            const float right = building.side < 0 ? far : near;
            return { building.wallPoint(avenue, left, building.roof, 5), building.wallPoint(avenue, right, building.roof, 5),
                avenue.camera.projectDepth(left), avenue.camera.projectDepth(right) };
        }

        FloatPoint RooftopNeonFace::point(const float along, const float height) const
        {
            const float fraction = along / 100;
            const FloatPoint eave = FloatPoint::between(leftEave, rightEave, fraction);
            return { eave.x, eave.y - height * std::lerp(leftScale, rightScale, fraction) };
        }

        bool RooftopNeonFace::overlaps(const FloatRect& pane) const
        {
            const float left = std::max(leftEave.x, pane.left);
            const float right = std::min(rightEave.x, pane.right);
            if (left >= right)
            {
                return false;
            }
            const float along = 100 / (rightEave.x - leftEave.x);
            const float start = (left - leftEave.x) * along;
            const float end = (right - leftEave.x) * along;
            const float top = std::min(point(start, k_rooftopSignHeight).y, point(end, k_rooftopSignHeight).y);
            const float bottom = std::max(point(start, 17).y, point(end, 17).y);
            return top < pane.bottom && bottom > pane.top;
        }

        void addCafeNeon(const RooftopNeonFace& face, PixelPath& cup, PixelPath& letters)
        {
            cup.moveTo(face.point(3, 34));
            cup.lineTo(face.point(22, 34));
            cup.cubicTo(face.point(21, 18), face.point(5, 18), face.point(3, 34));
            cup.close();
            cup.moveTo(face.point(22, 32));
            cup.cubicTo(face.point(31, 38), face.point(30, 25), face.point(20, 26));
            cup.moveTo(face.point(2, 20));
            cup.quadTo(face.point(13, 18), face.point(25, 20));
            cup.moveTo(face.point(12, 37));
            cup.cubicTo(face.point(18, 42), face.point(8, 42), face.point(15, 48));

            letters.moveTo(face.point(52, 40));
            letters.cubicTo(face.point(56, 48), face.point(46, 50), face.point(40, 44));
            letters.cubicTo(face.point(32, 37), face.point(27, 22), face.point(36, 20));
            letters.cubicTo(face.point(41, 18), face.point(47, 21), face.point(50, 25));
            letters.moveTo(face.point(66, 32));
            letters.cubicTo(face.point(62, 37), face.point(55, 32), face.point(53, 26));
            letters.cubicTo(face.point(50, 16), face.point(59, 18), face.point(64, 27));
            letters.lineTo(face.point(67, 34));
            letters.lineTo(face.point(64, 22));
            letters.quadTo(face.point(63, 16), face.point(70, 24));
            letters.moveTo(face.point(70, 17));
            letters.lineTo(face.point(75, 37));
            letters.cubicTo(face.point(79, 53), face.point(88, 49), face.point(82, 41));
            letters.quadTo(face.point(79, 37), face.point(75, 35));
            letters.moveTo(face.point(69, 31));
            letters.lineTo(face.point(81, 31));
            letters.moveTo(face.point(83, 27));
            letters.cubicTo(face.point(92, 28), face.point(98, 37), face.point(91, 35));
            letters.cubicTo(face.point(84, 34), face.point(79, 22), face.point(86, 20));
            letters.quadTo(face.point(91, 17), face.point(99, 25));
            letters.moveTo(face.point(89, 40));
            letters.lineTo(face.point(95, 46));
        }

        void addOpticianNeon(const RooftopNeonFace& face, PixelPath& glasses, PixelPath& letters)
        {
            for (const float lens : { 7.0f, 22.0f })
            {
                glasses.moveTo(face.point(lens - 5.8f, 36));
                glasses.quadTo(face.point(lens - 6.5f, 39), face.point(lens, 39));
                glasses.quadTo(face.point(lens + 6.5f, 39), face.point(lens + 5.8f, 36));
                glasses.cubicTo(face.point(lens + 5, 25), face.point(lens - 5, 25), face.point(lens - 5.8f, 36));
                glasses.close();
            }
            glasses.moveTo(face.point(12.8f, 36));
            glasses.quadTo(face.point(14.5f, 39), face.point(16.2f, 36));
            glasses.moveTo(face.point(1.2f, 36));
            glasses.lineTo(face.point(-1, 40));
            glasses.moveTo(face.point(27.8f, 36));
            glasses.lineTo(face.point(30, 40));

            letters.moveTo(face.point(34, 39));
            letters.cubicTo(face.point(34, 50), face.point(47, 50), face.point(47, 39));
            letters.lineTo(face.point(47, 28));
            letters.cubicTo(face.point(47, 17), face.point(34, 17), face.point(34, 28));
            letters.close();
            letters.moveTo(face.point(53, 20));
            letters.lineTo(face.point(53, 47));
            letters.lineTo(face.point(58, 47));
            letters.cubicTo(face.point(67, 47), face.point(67, 33), face.point(58, 33));
            letters.lineTo(face.point(53, 33));
            letters.moveTo(face.point(68, 47));
            letters.lineTo(face.point(80, 47));
            letters.moveTo(face.point(74, 47));
            letters.lineTo(face.point(74, 20));
            letters.moveTo(face.point(85, 47));
            letters.lineTo(face.point(85, 20));
            letters.moveTo(face.point(100, 44));
            letters.cubicTo(face.point(96, 50), face.point(90, 47), face.point(90, 39));
            letters.lineTo(face.point(90, 28));
            letters.cubicTo(face.point(90, 19), face.point(97, 17), face.point(100, 23));
        }

        void addMusicNeon(const RooftopNeonFace& face, PixelPath& letters)
        {
            letters.moveTo(face.point(2, 20));
            letters.lineTo(face.point(2, 47));
            letters.lineTo(face.point(14, 32));
            letters.lineTo(face.point(26, 47));
            letters.lineTo(face.point(26, 20));
            letters.moveTo(face.point(33, 37));
            letters.lineTo(face.point(33, 26));
            letters.cubicTo(face.point(33, 17), face.point(49, 18), face.point(49, 27));
            letters.moveTo(face.point(49, 37));
            letters.lineTo(face.point(49, 20));
            letters.moveTo(face.point(70, 35));
            letters.cubicTo(face.point(64, 40), face.point(54, 37), face.point(55, 32));
            letters.cubicTo(face.point(56, 27), face.point(70, 31), face.point(70, 25));
            letters.cubicTo(face.point(70, 19), face.point(61, 18), face.point(55, 22));
            letters.moveTo(face.point(77, 20));
            letters.lineTo(face.point(77, 37));
            letters.moveTo(face.point(77, 42));
            letters.lineTo(face.point(77, 44));
            letters.moveTo(face.point(99, 34.5f));
            letters.cubicTo(face.point(93, 41), face.point(84, 36), face.point(84, 28.5f));
            letters.cubicTo(face.point(84, 21), face.point(93, 16), face.point(99, 22.5f));
        }

        void addIceCreamNeon(const RooftopNeonFace& face, PixelPath& cone, PixelPath& scoops,
            PixelPath& topLetters, PixelPath& bottomLetters)
        {
            // Lean the cone sixty degrees toward the avenue, its tip at the street.
            constexpr float k_coneTiltRadians{ 1.047f };
            constexpr FloatPoint k_conePivot{ 16, 34 };
            const float tiltCos = std::cos(k_coneTiltRadians);
            const float tiltSin = std::sin(k_coneTiltRadians);
            const auto conePoint = [&](const float x, const float y) {
                const float dx = x - k_conePivot.x;
                const float dy = y - k_conePivot.y;
                return face.point(k_conePivot.x + dx * tiltCos + dy * tiltSin,
                    k_conePivot.y - dx * tiltSin + dy * tiltCos);
            };

            cone.moveTo(conePoint(7, 32));
            cone.lineTo(conePoint(25, 32));
            cone.lineTo(conePoint(16, 16));
            cone.close();
            cone.moveTo(conePoint(9, 29));
            cone.lineTo(conePoint(17, 22));
            cone.moveTo(conePoint(14, 31));
            cone.lineTo(conePoint(21, 24));

            const auto addScoop = [&](const float centerX, const float centerY,
                const float radiusX, const float radiusY) {
                constexpr int k_steps{ 14 };
                for (int step = 0; step < k_steps; ++step)
                {
                    const float angle = k_turn * step / k_steps;
                    const FloatPoint point = conePoint(centerX + radiusX * std::cos(angle),
                        centerY + radiusY * std::sin(angle));
                    if (step == 0)
                    {
                        scoops.moveTo(point);
                    }
                    else
                    {
                        scoops.lineTo(point);
                    }
                }
                scoops.close();
            };
            addScoop(16, 38, 9.0f, 6.0f);
            addScoop(16, 46, 5.5f, 4.5f);

            topLetters.moveTo(face.point(38, 35));
            topLetters.lineTo(face.point(38, 50));
            topLetters.moveTo(face.point(64, 48));
            topLetters.cubicTo(face.point(56, 51), face.point(47, 45), face.point(47, 42.5f));
            topLetters.cubicTo(face.point(47, 37), face.point(56, 32), face.point(64, 35));
            topLetters.moveTo(face.point(72, 35));
            topLetters.lineTo(face.point(72, 50));
            topLetters.lineTo(face.point(90, 50));
            topLetters.moveTo(face.point(72, 42.5f));
            topLetters.lineTo(face.point(87, 42.5f));
            topLetters.moveTo(face.point(72, 35));
            topLetters.lineTo(face.point(90, 35));

            bottomLetters.moveTo(face.point(46, 28.5f));
            bottomLetters.cubicTo(face.point(40, 31), face.point(34, 27), face.point(34, 23.5f));
            bottomLetters.cubicTo(face.point(34, 20), face.point(40, 16), face.point(46, 18.5f));
            bottomLetters.moveTo(face.point(50, 17));
            bottomLetters.lineTo(face.point(50, 30));
            bottomLetters.lineTo(face.point(56, 30));
            bottomLetters.cubicTo(face.point(59.5f, 30), face.point(59.5f, 24), face.point(56, 23));
            bottomLetters.lineTo(face.point(50, 23));
            bottomLetters.moveTo(face.point(54, 23));
            bottomLetters.lineTo(face.point(59, 17));
            bottomLetters.moveTo(face.point(63, 17));
            bottomLetters.lineTo(face.point(63, 30));
            bottomLetters.lineTo(face.point(73, 30));
            bottomLetters.moveTo(face.point(63, 23.5f));
            bottomLetters.lineTo(face.point(71, 23.5f));
            bottomLetters.moveTo(face.point(63, 17));
            bottomLetters.lineTo(face.point(73, 17));
            bottomLetters.moveTo(face.point(76, 17));
            bottomLetters.lineTo(face.point(81, 30));
            bottomLetters.lineTo(face.point(86, 17));
            bottomLetters.moveTo(face.point(78.2f, 23.5f));
            bottomLetters.lineTo(face.point(83.8f, 23.5f));
            bottomLetters.moveTo(face.point(88, 17));
            bottomLetters.lineTo(face.point(88, 30));
            bottomLetters.lineTo(face.point(93.5f, 22.5f));
            bottomLetters.lineTo(face.point(99, 30));
            bottomLetters.lineTo(face.point(99, 17));
        }

        void drawRooftopNeon(const SceneFrame& frame, const RooftopNeonFace& face, const Color metal, const int buildingIndex)
        {
            const float scale = std::midpoint(face.leftScale, face.rightScale);
            PixelPath rack;
            for (const float post : { 6.0f, 49.0f, 94.0f })
            {
                rack.moveTo(face.point(post, k_atticHeight - 1));
                rack.lineTo(face.point(post, 39));
            }
            for (const float rail : { 19.0f, 39.0f })
            {
                rack.moveTo(face.point(1, rail));
                rack.lineTo(face.point(99, rail));
            }
            strokeShape(frame, rack, SolidColor{ metal }, .85f * scale);

            const auto lightTubes = [&](const PixelPath& tubes, const Color glass, const float brightness = 1.0f) {
                frame.canvas.drawPath(tubes, {
                    PathDrawLayer::OuterGlow(glass.withOpacity(.58f * brightness), 3.6f * scale, StrokeCap::Round, GlowFalloff::Smooth),
                    PathDrawLayer::Stroke(glass, 1.9f * scale),
                    PathDrawLayer::Stroke(Color::between(glass, 0xFFFFF4DC, .75f * brightness), .72f * scale)
                }, &frame.toCanvas);
            };
            PixelPath letters;
            if (buildingIndex == k_iceCreamRooftopBuilding)
            {
                PixelPath cone;
                PixelPath scoops;
                PixelPath topLetters;
                PixelPath bottomLetters;
                addIceCreamNeon(face, cone, scoops, topLetters, bottomLetters);
                const SolidColor backing{ 0xFF5C4A51 };
                strokeShape(frame, cone, backing, 3.2f * scale);
                strokeShape(frame, scoops, backing, 3.2f * scale);
                strokeShape(frame, topLetters, backing, 3.2f * scale);
                strokeShape(frame, bottomLetters, backing, 3.2f * scale);
                lightTubes(cone, 0xFFB08F70, .42f);
                lightTubes(scoops, 0xFFB07E8C, .42f);
                lightTubes(topLetters, 0xFF6F8C80, .35f);
                lightTubes(bottomLetters, 0xFF6F8C80, .35f);
                return;
            }
            if (buildingIndex == k_musicRooftopBuilding)
            {
                addMusicNeon(face, letters);
                strokeShape(frame, letters, SolidColor{ 0xFF666C65 }, 3.4f * scale);
                lightTubes(letters, 0xFF93B3A7, .38f);
                return;
            }
            PixelPath emblem;
            const bool cafe = buildingIndex == k_cafeRooftopBuilding;
            if (cafe)
            {
                addCafeNeon(face, emblem, letters);
                const SolidColor copper{ 0xFF965951 };
                strokeShape(frame, emblem, copper, 3.2f * scale);
                strokeShape(frame, letters, copper, 3.2f * scale);
            }
            else
            {
                addOpticianNeon(face, emblem, letters);
            }
            lightTubes(emblem, cafe ? 0xFFFFB574 : 0xFFFFC578);
            lightTubes(letters, cafe ? 0xFFFF8B75 : 0xFFFF799F);
        }

        void drawTvAntenna(const SceneFrame& frame, const Building& building, const Avenue& avenue, const Color metal)
        {
            const float depth = std::lerp(building.back, building.front, .60f);
            const float ridge = building.roof - k_atticHeight;
            const FloatPoint base = building.wallPoint(avenue, depth, ridge, 5);
            const float scale = avenue.camera.projectDepth(depth);
            const SceneFrame antenna = frame.within(Matrix3x2::Translation(base) * Matrix3x2::Scale(scale));
            const int antennaSeed = building.hasCellTower ? k_lowRoofBuilding : building.index;
            const float mastHeight = tvAntennaHeight(building.index) - 6 - 5 * pseudoRandom(antennaSeed, 13);
            const float heading = k_turn * pseudoRandom(antennaSeed, 25);
            const float across = std::cos(heading);
            const float away = std::sin(heading);
            constexpr float k_depthForeshortening = .42f;
            const FloatPoint boomDirection = { across, -k_depthForeshortening * away };
            const FloatPoint rodDirection = { -away, -k_depthForeshortening * across };
            const auto boomAt = [&](const float distance) {
                return FloatPoint{ 0, -mastHeight } + boomDirection * distance;
            };

            const float cableRoute = pseudoRandom(antennaSeed, 26);
            const float entryDepth = std::lerp(building.back, building.front,
                std::lerp(.10f, .94f, pseudoRandom(antennaSeed, 19)));
            const FloatPoint roofEntry = cableRoute > .67f
                ? building.wallPoint(avenue, building.front, building.roof - k_chimneyHeight + 1, 19.5f)
                : building.wallPoint(avenue, entryDepth, ridge, 5);
            const FloatPoint entry = (roofEntry - base) * (1 / scale);
            FloatPoint cableStart = boomAt(-5);
            PixelPath lead;
            lead.moveTo(cableStart);
            if (cableRoute < .33f)
            {
                const FloatPoint mastClip = { 0, -.48f * mastHeight };
                lead.quadTo({ cableStart.x, mastClip.y + 2 }, mastClip);
                cableStart = mastClip;
            }
            const float slack = std::lerp(3.0f, 15.0f, pseudoRandom(antennaSeed, 21));
            lead.quadTo(FloatPoint::between(cableStart, entry, .5f) + FloatPoint{ 0, slack }, entry);

            const SolidColor steel = { metal };
            strokeShape(antenna, lead, steel, .43f);
            drawSegment(antenna, { 0, 0 }, boomAt(0), steel, 1.15f);
            drawSegment(antenna, boomAt(-11), boomAt(12), steel, .85f);
            PixelPath elements;
            for (int rod = 0; rod < 5; ++rod)
            {
                const FloatPoint center = boomAt(-10.5f + rod * 5.5f);
                const FloatPoint tip = rodDirection * (8.0f - rod * 1.04f);
                elements.moveTo(center - tip);
                elements.lineTo(center + tip);
            }
            strokeShape(antenna, elements, steel, .70f);
        }

        void drawCellTower(const SceneFrame& tower, const Color steel, const Color panel)
        {
            constexpr float k_baseHalfWidth = 17.5f;
            constexpr float k_topHalfWidth = 2.5f;
            constexpr std::array<float, 5> k_braceHeights = { 0, 20, 36, 48, 56 };
            const SolidColor frameColor{ steel };
            const SolidColor shadedMetal{ Color::between(steel, panel, .36f) };
            drawSegment(tower, { 3, 0 }, { 0, -k_cellTowerHeight }, shadedMetal, .95f);
            PixelPath braces;
            float lowerWidth = k_baseHalfWidth;
            for (std::size_t i = 1; i < k_braceHeights.size(); ++i)
            {
                const float bottom = -k_braceHeights[i - 1];
                const float top = -k_braceHeights[i];
                const float upperWidth = std::lerp(k_baseHalfWidth, k_topHalfWidth, k_braceHeights[i] / k_braceHeights.back());
                braces.moveTo(-lowerWidth, bottom);
                braces.lineTo(upperWidth, top);
                braces.lineTo(-upperWidth, top);
                braces.lineTo(lowerWidth, bottom);
                lowerWidth = upperWidth;
            }
            strokeShape(tower, braces, shadedMetal, .78f);
            for (const float side : { -1.0f, 1.0f })
            {
                const float foot = side * k_baseHalfWidth;
                drawSegment(tower, { foot, 0 }, { side * k_topHalfWidth, -k_braceHeights.back() }, frameColor, 1.35f);
                fillBox(tower, { foot - 2.1f, -1.2f, foot + 2.1f, 1 }, frameColor);
            }
            for (const float y : { -54.0f, -63.0f })
            {
                drawSegment(tower, { -6, y + 1 }, { 5.7f, y }, frameColor, 1.1f);
            }
            fillRoundedBox(tower, k_cellTowerLeftPanel, .8f, shadedMetal);
            fillRoundedBox(tower, { -7.7f, k_cellTowerLeftPanel.top, -5.6f, -50.4f }, .6f, SolidColor{ panel });
            fillRoundedBox(tower, k_cellTowerRightPanel, .8f, shadedMetal);
            fillRoundedBox(tower, { 5.1f, k_cellTowerRightPanel.top, k_cellTowerRightPanel.right, -52 },
                .6f, SolidColor{ panel });
        }

        void drawCatHead(const SceneFrame& head, const Color coat)
        {
            PixelPath face;
            face.moveTo(-1.3f, -6.95f);
            face.quadTo({ -2.75f, -7.55f }, { -2.3f, -9.3f });
            face.quadTo({ -2.65f, -10.65f }, { -2.45f, -11.85f });
            face.quadTo({ -1.4f, -11.5f }, { -.65f, -10.35f });
            face.quadTo({ -.1f, -10.55f }, { .45f, -10.5f });
            face.lineTo(1.65f, -11.65f);
            face.quadTo({ 1.85f, -10.9f }, { 1.65f, -10.15f });
            face.quadTo({ 2.25f, -9.8f }, { 2.3f, -9.15f });
            face.quadTo({ 2.35f, -8.9f }, { 2.8f, -8.65f });
            face.cubicTo({ 2.9f, -7.95f }, { 2.55f, -7.45f }, { 1.95f, -7.35f });
            face.quadTo({ .4f, -6.55f }, { -1.3f, -6.95f });
            face.close();
            fillShape(head, face, SolidColor{ coat });
            fillOval(head, { 1.24f, -9.18f }, .52f, .35f, SolidColor{ 0xFFB59872 });

            PixelPath whiskers;
            whiskers.moveTo(1.98f, -8.04f);
            whiskers.quadTo({ .45f, -8.23f }, { -.8f, -7.85f });
            whiskers.moveTo(1.92f, -7.9f);
            whiskers.quadTo({ .68f, -7.69f }, { -.34f, -7.07f });
            strokeShape(head, whiskers, SolidColor{ Color::between(coat, 0xFF737178, .25f) }, .14f);
        }

        void drawRooftopCat(const SceneFrame& cat, const Color coat, const bool crouching)
        {
            const SolidColor fur{ coat };
            PixelPath tail;
            tail.moveTo(-2, -1.2f);
            tail.cubicTo({ -5, -.4f }, { -7.1f, -.7f }, { -7.8f, -2.5f });
            tail.cubicTo({ -8.4f, -4.2f }, { -7.5f, -5.2f }, { -8.3f, -5.9f });
            tail.cubicTo({ -9.8f, -6.1f }, { -9.6f, -3.4f }, { -9, -2 });
            tail.quadTo({ -7.5f, .8f }, { -2, 0 });
            tail.close();
            fillShape(cat, tail, fur);

            PixelPath body;
            body.moveTo(-3.8f, .2f);
            if (crouching)
            {
                body.cubicTo({ -6.3f, -1.3f }, { -5.6f, -4.4f }, { -2.2f, -4.7f });
                body.quadTo({ .7f, -4.5f }, { 2.3f, -5.7f });
                body.lineTo(4.35f, -5.95f);
                body.cubicTo({ 4.23f, -4.6f }, { 3.48f, -2.2f }, { 2.1f, -1.2f });
                body.quadTo({ 6.2f, -1.5f }, { 6, .2f });
            }
            else
            {
                body.cubicTo({ -6.1f, -.8f }, { -5, -3.8f }, { -3.3f, -4.9f });
                body.quadTo({ -1.8f, -6 }, { -.9f, -7.9f });
                body.lineTo(1.85f, -7.8f);
                body.quadTo({ 2.1f, -5.7f }, { 1.9f, -3.9f });
                body.lineTo(2.1f, -.9f);
                body.quadTo({ 3.7f, -.6f }, { 3.2f, .2f });
            }
            body.close();
            fillShape(cat, body, fur);

            const SceneFrame head = cat.within(crouching ? Matrix3x2::Translation(2.4f, 2) : Matrix3x2{});
            drawCatHead(head, coat);
        }

        void drawCatAtEave(const SceneFrame& cat, const Color coat, const Color tailTip)
        {
            PixelPath body;
            body.moveTo(-4.7f, -.2f);
            body.cubicTo({ -6.3f, -1.1f }, { -5.65f, -4.2f }, { -4.5f, -6.3f });
            body.cubicTo({ -3.5f, -8.15f }, { -1.25f, -8.25f }, { -.45f, -10.3f });
            body.lineTo(2.75f, -9.3f);
            body.cubicTo({ 2.55f, -6.6f }, { 2.95f, -2.4f }, { 3.5f, -1 });
            body.quadTo({ 4.65f, -.8f }, { 4.25f, -.25f });
            body.quadTo({ 3.5f, .1f }, { 2.8f, -.4f });
            body.lineTo(1.95f, -3.25f);
            body.quadTo({ 1.95f, -1.9f }, { 2.35f, -.8f });
            body.quadTo({ 3.5f, -.5f }, { 3.0f, .1f });
            body.quadTo({ 2.1f, .45f }, { 1.5f, -.12f });
            body.lineTo(.8f, -1.5f);
            body.quadTo({ -.6f, .3f }, { -4.7f, -.2f });
            body.close();
            fillShape(cat, body, SolidColor{ coat });

            PixelPath tail;
            tail.moveTo(-4.75f, -1.9f);
            tail.cubicTo({ -5.7f, -.45f }, { -4.8f, .6f }, { -3.25f, .95f });
            tail.cubicTo({ -.6f, 1.5f }, { 1.5f, 2.1f }, { 1.45f, 4.15f });
            tail.quadTo({ 1.35f, 4.85f }, { .75f, 4.7f });
            tail.cubicTo({ .25f, 4.55f }, { .65f, 3.5f }, { -.45f, 3.05f });
            tail.cubicTo({ -1.95f, 2.35f }, { -4.7f, 2.15f }, { -5.65f, .8f });
            tail.quadTo({ -6.6f, -.8f }, { -5.35f, -2.3f });
            tail.close();
            fillShape(cat, tail, LinearGradient::Simple({ 0, 3.4f }, { 0, 3.55f }, coat, tailTip));
            const SceneFrame head = cat.within(Matrix3x2::Translation(.9f, -9.55f)
                * Matrix3x2::RotationDeg(-12) * Matrix3x2::Translation(0, 8));
            drawCatHead(head, coat);
        }

        void drawPerchedBird(const SceneFrame& bird, const Color plumage)
        {
            const SolidColor feathers{ plumage };
            PixelPath legs;
            legs.moveTo(-.5f, -1.4f);
            legs.lineTo(-.7f, .1f);
            legs.lineTo(-.1f, .1f);
            legs.moveTo(.6f, -1.5f);
            legs.lineTo(.8f, 0);
            legs.lineTo(1.5f, 0);
            strokeShape(bird, legs, feathers, .32f);
            PixelPath body;
            body.moveTo(-4.4f, -1.6f);
            body.lineTo(-3.9f, -2.3f);
            body.quadTo({ -1.9f, -2.5f }, { -.5f, -3.7f });
            body.quadTo({ .3f, -4.3f }, { .5f, -4.9f });
            body.cubicTo({ .9f, -6.1f }, { 2.5f, -6 }, { 2.8f, -5 });
            body.lineTo(4, -5.1f);
            body.lineTo(2.8f, -4.4f);
            body.cubicTo({ 2.6f, -2.1f }, { 1.4f, -1.1f }, { -.5f, -1.2f });
            body.quadTo({ -1.5f, -1.3f }, { -2.1f, -1.9f });
            body.close();
            fillShape(bird, body, feathers);
            PixelPath wing;
            wing.moveTo(-2.3f, -2.2f);
            wing.quadTo({ -.6f, -4 }, { 1, -3.9f });
            wing.quadTo({ .7f, -2.6f }, { -2.3f, -2.2f });
            wing.close();
            fillShape(bird, wing, SolidColor{ Color::between(plumage, 0xFFA59180, .44f) });
        }

        float dormerDepth(const Building& building, const int bay)
        {
            return std::lerp(building.back, building.front, (bay + .5f) / 3);
        }

        void drawRooftopAnimals(const Avenue& avenue, const SceneFrame& frame, const Building& building,
            const auto& inAir, const Color plumage)
        {
            const auto perch = [&](const float depth, const float height, const float setback, const float size) {
                const FloatPoint feet = building.wallPoint(avenue, depth, building.roof - height, setback);
                const float scale = avenue.camera.projectDepth(depth);
                return frame.within(Matrix3x2::Translation(feet)
                    * Matrix3x2::Scale(-building.side * scale * size, scale * size));
            };
            const auto drawDormerBird = [&](const int bay) {
                const float depth = dormerDepth(building, bay);
                drawPerchedBird(perch(depth, k_dormerRidgeHeight - .5f, 1, .93f), plumage);
            };
            if (building.hasCellTower)
            {
                const float seatedCatSetback = std::lerp(5.0f, building.faceWidth - 5, .83f);
                drawCatAtEave(perch(building.front, k_atticHeight, seatedCatSetback, .90f),
                    inAir(0xFF3E3946), inAir(0xFFA09A99));
                drawRooftopCat(perch(building.front, k_atticHeight, 34, 1), inAir(0xFF754B44), false);
                drawPerchedBird(perch(building.front, k_chimneyHeight, 19.5f, .85f), plumage);
            }
            else if (building.index == k_antennaBirdBuilding)
            {
                drawDormerBird(2);
            }
            else if (building.index == k_grayCatBuilding)
            {
                const SceneFrame forepaws = perch(building.back, k_atticHeight, 5, 1);
                drawRooftopCat(forepaws.within(Matrix3x2::Translation(-6, 0)), inAir(0xFF443C45), true);
                drawDormerBird(1);
            }
        }

        void drawDormers(const SceneFrame& frame, const Building& building, const Avenue& avenue, const Color wall,
                         const Color sideWall, const Color slate, const Color sunlitSlate, const Color atticInterior)
        {
            constexpr float k_faceHalfWidth{ .82f };
            constexpr float k_capThickness{ .45f };
            constexpr float k_baseHeight{ k_atticHeight / 5 };
            constexpr float k_wallTop{ std::lerp(k_dormerRidgeHeight, k_atticHeight, k_faceHalfWidth) };
            for (int bay = 0; bay < 3; ++bay)
            {
                const float depth = dormerDepth(building, bay);
                const float halfDepth = std::min(k_dormerHalfWidth * depth / (building.curb + 1),
                    .12f * (building.front - building.back));
                const auto at = [&](float along, float height, float setback = 1.0f) {
                    return building.wallPoint(avenue, depth + along * halfDepth, building.roof - height, setback);
                };
                const FloatPoint ridge = at(0, k_dormerRidgeHeight);
                const FloatPoint backRidge = at(0, k_dormerRidgeHeight, 5);
                const FloatPoint farEave = at(-1, k_atticHeight);
                const FloatPoint nearEave = at(1, k_atticHeight);
                const FloatPoint backFarEave = at(-1, k_atticHeight, 5);
                const FloatPoint backNearEave = at(1, k_atticHeight, 5);
                PixelPath soffit;
                addQuad(soffit, farEave, nearEave, backNearEave, backFarEave);
                fillShape(frame, soffit, SolidColor{ sideWall });
                PixelPath farPitch;
                addQuad(farPitch, farEave, ridge, backRidge, backFarEave);
                fillShape(frame, farPitch, SolidColor{ sunlitSlate });
                PixelPath nearPitch;
                addQuad(nearPitch, ridge, nearEave, backNearEave, backRidge);
                fillShape(frame, nearPitch, SolidColor{ slate });

                PixelPath cheek;
                addQuad(cheek, at(k_faceHalfWidth, k_baseHeight), at(k_faceHalfWidth, k_wallTop),
                    at(k_faceHalfWidth, k_wallTop, 5), at(k_faceHalfWidth, k_atticHeight, 5));
                fillShape(frame, cheek, SolidColor{ sideWall });
                PixelPath gable;
                gable.moveTo(at(-k_faceHalfWidth, k_baseHeight));
                gable.lineTo(at(-k_faceHalfWidth, k_wallTop));
                gable.lineTo(ridge);
                gable.lineTo(at(k_faceHalfWidth, k_wallTop));
                gable.lineTo(at(k_faceHalfWidth, k_baseHeight));
                gable.close();
                fillShape(frame, gable, SolidColor{ wall });
                PixelPath fascia;
                fascia.moveTo(farEave);
                fascia.lineTo(ridge);
                fascia.lineTo(nearEave);
                fascia.lineTo(at(1, k_atticHeight - k_capThickness));
                fascia.lineTo(at(0, k_dormerRidgeHeight - k_capThickness));
                fascia.lineTo(at(-1, k_atticHeight - k_capThickness));
                fascia.close();
                fillShape(frame, fascia, SolidColor{ slate });
                constexpr float k_openingBase{ k_baseHeight + .9f };
                PixelPath opening;
                addQuad(opening, at(-.47f, 8.1f), at(.47f, 8.1f), at(.47f, k_openingBase), at(-.47f, k_openingBase));
                fillShape(frame, opening, SolidColor{ atticInterior });
                PixelPath jamb;
                addQuad(jamb, at(-.47f, 8.1f), at(-.35f, 7.9f), at(-.35f, k_openingBase), at(-.47f, k_openingBase));
                fillShape(frame, jamb, SolidColor{ Color::between(atticInterior, sideWall, .45f) });
            }
        }

        float dormerEyeOpening(const float seconds)
        {
            for (const float start : { 15.1f, 15.55f, 33.7f })
            {
                const float elapsed = seconds - start;
                if (elapsed >= 0 && elapsed < .28f)
                {
                    return 1 - smoothStep(0, .08f, elapsed) + smoothStep(.14f, .28f, elapsed);
                }
            }
            return 1;
        }

        void drawDormerEyes(const Avenue& avenue, const Building& building, const int bay,
            const FloatPoint layerShift, const float opening)
        {
            if (opening <= 0)
            {
                return;
            }
            const float depth = dormerDepth(building, bay);
            const FloatPoint center = building.wallPoint(avenue, depth, building.roof - 5.8f, 1);
            const SceneFrame eyes = avenue.frame.within(Matrix3x2::Translation(center + layerShift * (1 / avenue.scale))
                * Matrix3x2::Scale(avenue.camera.projectDepth(depth)));
            for (const float side : { -1.0f, 1.0f })
            {
                const FloatPoint eye = { side * .78f + building.side * .16f, 0 };
                drawGlow(eyes, eye, .81f, Color(0xFFFFC451).withOpacity(.64f * opening));
                fillOval(eyes, eye, .46f, .27f * opening, SolidColor{ 0xFFFFEBA2 }, -side * .16f * opening);
            }
        }

        Color softenNearBuildingColor(const Color color, const float frontDepth)
        {
            return Color::between(color, 0xFFB89180, .23f * smoothStep(.62f, 1.08f, frontDepth));
        }

        void drawStreetWindowReflection(const SceneFrame& frame, const Avenue& avenue, const Building& building,
                                        const PixelPath& panes, const float lowestSill, const Color glass)
        {
            const float riverDepth = (avenue.height - avenue.horizon) * avenue.tunnelBackDepth();
            const float lot = k_skylineSpacing[1];
            const FloatPoint farEave = building.wallPoint(avenue, building.back, building.roof, 0);
            const FloatPoint nearEave = building.wallPoint(avenue, building.front, building.roof, 0);
            // One view of the water spans the receding facade, so the tower shadow continues between panes.
            const FloatPoint along = (farEave - nearEave) * (1 / (3 * lot));
            const FloatPoint origin = nearEave + along * lot;
            const SceneFrame reflection = frame.within(Matrix3x2{
                .a = along.x, .b = along.y, .d = avenue.camera.projectDepth(building.front) * (lowestSill - building.roof) / riverDepth,
                .e = origin.x, .f = origin.y
            });
            frame.canvas.pushClip(panes, &frame.toCanvas);
            fillBox(reflection, { -lot, 0, 2 * lot, riverDepth }, riverGradient(avenue.theme, 0, riverDepth));
            drawRiverTowerShadow(reflection, avenue, riverDepth);
            frame.canvas.popClip();
            fillShape(frame, panes, SolidColor{ glass.withOpacity(1 - k_riverReflection) });
        }

        // A floor's own draw of light stretches the building's share, so floors lean together.
        bool roomIsLit(const int buildingIndex, const int floor, const int bay)
        {
            constexpr float k_darkFloor{ .6f };
            constexpr float k_floorRange{ .8f };
            const float floorLight = pseudoRandom(buildingIndex, 60 + static_cast<float>(floor) * 1.7f);
            const float roomLight = pseudoRandom(buildingIndex,
                200 + static_cast<float>(floor * k_windowBays + bay));
            return roomLight < k_litWindowShare * (k_darkFloor + k_floorRange * floorLight);
        }

        void drawLitWindows(const SceneFrame& frame, const PixelPath& openings, const float reach,
            const Color light, const Color glow, const float glowOpacity)
        {
            const PathDrawLayer spill = PathDrawLayer::OuterGlow(glow.withOpacity(glowOpacity), reach,
                StrokeCap::Round, GlowFalloff::Smooth);
            const PathDrawLayer interior = PathDrawLayer::Fill(Color::between(light, glow, .5f));
            frame.canvas.drawPath(openings, { spill, interior }, &frame.toCanvas);
        }

        void drawBuilding(const Avenue& avenue, const SceneFrame& frame, const Building& building)
        {
            const auto& [side, index, back, front, curb, roof, faceWidth, hasCellTower, hasTvAntenna] = building;
            const float ground = avenue.height - avenue.horizon;
            const auto wall = [&](const float depth, const float elevation, const float setback = 0.0f) {
                return building.wallPoint(avenue, depth, elevation, setback);
            };
            const float shade = std::min(front * 0.92f, 1.0f);
            const Color stone = Color::between(0xFF8E6568, 0xFFD8A17D, pseudoRandom(index, 2.5f));
            const auto inAir = [shade, front](const Color color) {
                return softenNearBuildingColor(Color::between(0xFFDB9C7C, color, shade), front);
            };
            const float ambientShade = std::lerp(.16f, .38f, shade);
            const float facadeShade = avenueShadeAtDepth(front, .30f);
            const float buildingShade = std::lerp(ambientShade, 1.0f, facadeShade);
            const auto shadedMaterial = [&](const Color color) {
                return ambientColor(avenue.theme, Color::between(inAir(color), k_cityShadow, buildingShade));
            };
            // The sun straddles the vanishing point. Each street wall catches the part of the disc across from it.
            const float sunAcrossStreet = std::clamp(sunPosition(avenue).x / k_sunRadius, -1.0f, 1.0f);
            const float streetShade = .29f + .25f * side * sunAcrossStreet;
            constexpr float k_endShade{ .77f };
            const Color shadow = shadedMaterial(k_wallShadow);
            const Color masonry = shadedMaterial(stone);
            const Color ledgeColor = shadedMaterial(0xFFCE956F);
            const Color streetLedgeColor = Color::between(ledgeColor, shadow, streetShade);
            const Color endLedgeColor = Color::between(ledgeColor, shadow, k_endShade);
            const Color charcoal = shadedMaterial(0xFF443B4C);
            const Color windowTint = ambientColor(avenue.theme, Color::between(inAir(0xFF2F2735), k_cityShadow, ambientShade));
            const Color endGlass = Color::between(windowTint, k_cityShadow, facadeShade);
            Color light = inAir(0xFFE6B07F);
            Color lampGlow = inAir(0xFFFFE5A9);
            if (avenue.theme == HighWireTheme::Night)
            {
                const Color roomLight = Color::between(0xFFF0AE73, 0xFFFFE3AD, pseudoRandom(index, 81));
                light = Color::between(0xFF8388A4, roomLight, .45f + .55f * shade);
                lampGlow = Color::between(light, 0xFFFFE6B9, .20f + .25f * shade);
            }
            const Color trimHighlight = ambientColor(avenue.theme, Color::between(light, k_cityShadow, buildingShade));
            const Color sillStone = Color::between(streetLedgeColor, trimHighlight, .42f);
            const float eaves = roof + 3.5f;
            PixelPath sideWall;
            addQuad(sideWall, wall(back, roof), wall(front, roof), wall(front, ground), wall(back, ground));
            fillShape(frame, sideWall, SolidColor{ masonry });
            PixelPath frontWall;
            addQuad(frontWall, wall(front, roof), wall(front, roof, faceWidth),
                wall(front, ground, faceWidth), wall(front, ground));
            fillShape(frame, frontWall, SolidColor{ masonry });
            PixelPath streetLedges;
            PixelPath endLedges;
            PixelPath floorBands;
            PixelPath streetWindows;
            PixelPath unlitStreetWindows;
            std::array<PixelPath, k_windowBays> litStreetWindows;
            std::array<float, k_windowBays> litStreetGlowReaches{};
            std::array<PixelPath, k_windowBays> shopUpperStreetWindows;
            std::array<float, k_windowBays> shopUpperStreetGlowReaches{};
            PixelPath shopUpperEndWindows;
            float shopUpperEndGlowReach = 0;
            PixelPath endWindows;
            PixelPath litEndWindows;
            PixelPath dimEndWindows;
            PixelPath endGlints;
            PixelPath windowSills;
            PixelPath rails;
            PixelPath railHighlights;
            const int floors = std::max(4, static_cast<int>((ground - roof) / 25));
            const float story = (ground - roof) / floors;
            const bool groupWindowGlows = frame.canvas.backend()->type() == BackendType::Direct2D;
            float windowGlowReach = 0;
            const int shopFloors = index % 3 == 1 ? k_shopFacadeFloors : 1;
            const int upperFloors = floors - shopFloors;
            const int balconyFloor = side < 0 ? 1 : (index % 3 == 0 ? 0 : 2);
            const bool hasIronBalcony = balconyFloor < upperFloors && front > .65f && back < 1.35f && index % 2 == 0;
            const int balconyBay = side < 0 ? 2 : 1 + index % 3;
            const Shop& shop = k_shops[index % k_shops.size()];
            const Color shopPaint = Color::between(ambientColor(avenue.theme, inAir(shop.lacquer)), shadow, .52f * buildingShade);
            const Color displayLight = Color::between(shop.windowLight, inAir(shop.windowLight), .50f);
            std::optional<RooftopNeonFace> neonInFront;
            if (hasRooftopNeon(index + 1))
            {
                forEachBuilding(avenue, front, std::numeric_limits<float>::infinity(), [&](const Building& nearer) {
                    if (nearer.index == index + 1)
                    {
                        neonInFront = rooftopNeonFace(avenue, nearer);
                    }
                });
            }
            fillShape(frame, sideWall, SolidColor{ shadow.withOpacity(streetShade) });
            fillShape(frame, frontWall, SolidColor{ shadow.withOpacity(k_endShade) });
            drawStorefront(avenue, frame, building, wall, ground, story, shopFloors, shop, Color::between(shopPaint, shadow, streetShade),
                Color::between(shopPaint, shadow, k_endShade), endGlass, displayLight);
            const auto bayDepth = [&](const int bay, const float offset) {
                return std::lerp(back, front, (bay + offset) / k_windowBays);
            };
            for (int floor = 0; floor < upperFloors; ++floor)
            {
                const bool usesShopLight = floors - floor <= k_shopFacadeFloors;
                const float sill = roof + (floor + 0.80f) * story;
                const float lintel = sill - 0.51f * story;
                for (int bay = 0; bay < k_windowBays; ++bay)
                {
                    const float farEdge = bayDepth(bay, k_windowBayStart);
                    const float nearEdge = bayDepth(bay, k_windowBayEnd);
                    const float left = faceWidth * (bay + 0.23f) / k_windowBays;
                    const float right = faceWidth * (bay + 0.69f) / k_windowBays;
                    const auto addStreetWindow = [&](PixelPath& windows) {
                        addQuad(windows, wall(farEdge, lintel), wall(nearEdge, lintel),
                            wall(nearEdge, sill), wall(farEdge, sill));
                    };
                    const auto addEndWindow = [&](PixelPath& windows) {
                        addQuad(windows, wall(front, lintel, left), wall(front, lintel, right),
                            wall(front, sill, right), wall(front, sill, left));
                    };
                    if (usesShopLight)
                    {
                        if (shop.kind == ShopKind::Coffee)
                        {
                            addStreetWindow(shopUpperStreetWindows[bay]);
                            addEndWindow(shopUpperEndWindows);
                        }
                        else
                        {
                            const float spring = std::lerp(lintel, sill, .43f);
                            addArchedWindow(shopUpperStreetWindows[bay], wall, farEdge, nearEdge, sill, spring, lintel);
                            const auto endWall = [&](const float across, const float elevation) {
                                return wall(front, elevation, across);
                            };
                            addArchedWindow(shopUpperEndWindows, endWall, left, right, sill, spring, lintel);
                        }
                        shopUpperStreetGlowReaches[bay] = k_windowGlowShare * (sill - lintel)
                            * avenue.camera.projectDepth(std::midpoint(farEdge, nearEdge));
                        shopUpperEndGlowReach = k_windowGlowShare * (sill - lintel)
                            * avenue.camera.projectDepth(front);
                    }
                    else
                    {
                        addStreetWindow(streetWindows);
                        const bool streetRoomLit = roomIsLit(index + k_streetWindowSalt, floor, bay);
                        if (streetRoomLit)
                        {
                            addStreetWindow(litStreetWindows[bay]);
                            litStreetGlowReaches[bay] = k_windowGlowShare * (sill - lintel)
                                * avenue.camera.projectDepth(std::midpoint(farEdge, nearEdge));
                        }
                        else
                        {
                            addStreetWindow(unlitStreetWindows);
                        }
                        const bool endRoomLit = roomIsLit(index, floor, bay);
                        if (endRoomLit)
                        {
                            const FloatPoint innerHead = wall(front, lintel, left);
                            const FloatPoint outerSill = wall(front, sill, right);
                            const FloatRect pane = { std::min(innerHead.x, outerSill.x), innerHead.y,
                                std::max(innerHead.x, outerSill.x), outerSill.y };
                            if (neonInFront && neonInFront->overlaps(pane))
                            {
                                addEndWindow(dimEndWindows);
                            }
                            else
                            {
                                addQuad(litEndWindows, pane.topLeft(), pane.topRight(), pane.bottomRight(), pane.bottomLeft());
                                windowGlowReach = k_windowGlowShare * std::min(pane.width(), pane.height());
                                if (!groupWindowGlows)
                                {
                                    drawLitWindows(frame, litEndWindows, windowGlowReach, light, lampGlow,
                                        k_windowGlowOpacity);
                                    litEndWindows.clear();
                                }
                            }
                        }
                        else
                        {
                            addEndWindow(endWindows);
                            if ((floor + bay) % 3 == 0)
                            {
                                addQuad(endGlints, wall(front, lintel, left), wall(front, lintel, left + 2),
                                    wall(front, sill, left + 2), wall(front, sill, left));
                            }
                        }
                    }
                    const float mullion = std::lerp(farEdge, nearEdge, 0.5f);
                    addQuad(streetLedges, wall(mullion, lintel), wall(mullion + (nearEdge - farEdge) * 0.075f, lintel),
                        wall(mullion + (nearEdge - farEdge) * 0.075f, sill), wall(mullion, sill));
                    if (floor % 3 == 1 && !(hasIronBalcony && floor == balconyFloor && bay == balconyBay))
                    {
                        addQuad(rails, wall(farEdge, sill - 3, -1.5f), wall(nearEdge, sill - 3, -1.5f),
                            wall(nearEdge, sill - 2, -1.5f), wall(farEdge, sill - 2, -1.5f));
                        addQuad(railHighlights, wall(farEdge, sill - 3, -1.5f), wall(nearEdge, sill - 3, -1.5f),
                            wall(nearEdge, sill - 2.6f, -1.5f), wall(farEdge, sill - 2.6f, -1.5f));
                        addQuad(windowSills, wall(farEdge, sill, -2), wall(nearEdge, sill, -2),
                            wall(nearEdge, sill + 2.4f, -2), wall(farEdge, sill + 2.4f, -2));
                    }
                }
                if (floor % 3 == 0)
                {
                    const float nextLintel = floor + 1 < upperFloors ? lintel + story
                        : ground - (shopFloors - k_shopWindowHeadInset) * story;
                    const float bandCenter = std::midpoint(sill, nextLintel);
                    const float bandTop = bandCenter - .75f;
                    const float bandBottom = bandCenter + .75f;
                    addQuad(floorBands, wall(back, bandTop), wall(front, bandTop),
                        wall(front, bandBottom), wall(back, bandBottom));
                    addQuad(floorBands, wall(front, bandTop), wall(front, bandTop, faceWidth),
                        wall(front, bandBottom, faceWidth), wall(front, bandBottom));
                }
            }
            // The evenly spaced panes on one end wall share a glow radius and a Direct2D blur.
            if (!litEndWindows.isEmpty())
            {
                drawLitWindows(frame, litEndWindows, windowGlowReach, light, lampGlow, k_windowGlowOpacity);
            }
            drawStreetWindowReflection(frame, avenue, building, streetWindows, ground - shopFloors * story, windowTint);
            for (int bay = 0; bay < k_windowBays; ++bay)
            {
                if (!litStreetWindows[bay].isEmpty())
                {
                    drawLitWindows(frame, litStreetWindows[bay], litStreetGlowReaches[bay], light, lampGlow,
                        k_windowGlowOpacity);
                }
            }
            if (!unlitStreetWindows.isEmpty())
            {
                fillShape(frame, unlitStreetWindows, SolidColor{ k_cityShadow.withOpacity(facadeShade) });
            }
            if (!endWindows.isEmpty())
            {
                const FloatPoint endRoof = wall(front, roof);
                const FloatPoint endSill = wall(front, ground - shopFloors * story);
                fillShape(frame, endWindows, riverGradient(avenue.theme, endRoof.y, endSill.y));
                fillShape(frame, endWindows,
                    SolidColor{ windowTint.withOpacity(1 - k_riverReflection) });
                fillShape(frame, endWindows, SolidColor{ k_cityShadow.withOpacity(facadeShade) });
            }
            if (!dimEndWindows.isEmpty())
            {
                fillShape(frame, dimEndWindows, SolidColor{ Color::between(endGlass, light, .25f) });
            }
            for (int bay = 0; bay < k_windowBays; ++bay)
            {
                if (!shopUpperStreetWindows[bay].isEmpty())
                {
                    drawLitWindows(frame, shopUpperStreetWindows[bay], shopUpperStreetGlowReaches[bay],
                        displayLight, displayLight, k_shopWindowGlowOpacity);
                }
            }
            if (!shopUpperEndWindows.isEmpty())
            {
                drawLitWindows(frame, shopUpperEndWindows, shopUpperEndGlowReach, displayLight, displayLight,
                    k_shopWindowGlowOpacity);
            }
            fillShape(frame, endGlints, SolidColor{ Color::between(trimHighlight, shadow, k_endShade) });
            addQuad(streetLedges, wall(back, roof, -2), wall(front, roof, -2),
                wall(front, eaves, -2), wall(back, eaves, -2));
            addQuad(endLedges, wall(front, roof, -2), wall(front, roof, faceWidth),
                wall(front, eaves, faceWidth), wall(front, eaves, -2));
            fillShape(frame, streetLedges, SolidColor{ streetLedgeColor });
            fillShape(frame, endLedges, SolidColor{ endLedgeColor });
            fillShape(frame, floorBands, SolidColor{ endGlass.withOpacity(.59f) });
            fillShape(frame, windowSills, SolidColor{ sillStone });
            if (shade < 1)
            {
                fillShape(frame, frontWall, SolidColor{ k_wallShadow.withOpacity(.16f * (1 - shade)) });
            }
            if (hasCellTower)
            {
                const FloatPoint base = wall(front, roof - k_atticHeight, faceWidth * k_cellTowerSetback);
                const SceneFrame tower = frame.within(Matrix3x2::Translation(base) * Matrix3x2::Scale(avenue.camera.projectDepth(front)));
                drawCellTower(tower, shadedMaterial(0xFF554B53), shadedMaterial(0xFFABA09A));
                for (const FloatPoint panelTop : { k_cellTowerLeftPanel.topCenter(), k_cellTowerRightPanel.topCenter() })
                {
                    const SceneFrame perch = tower.within(Matrix3x2::Translation(panelTop) * Matrix3x2::Scale(.85f));
                    drawPerchedBird(perch, charcoal);
                }
            }
            if (hasTvAntenna)
            {
                drawTvAntenna(frame, building, avenue, charcoal);
            }
            if (hasRooftopNeon(index))
            {
                drawRooftopNeon(frame, rooftopNeonFace(avenue, building), charcoal, index);
            }
            PixelPath attic;
            addQuad(attic, wall(back, roof), wall(front, roof), wall(front, roof - k_atticHeight, 5),
                wall(back, roof - k_atticHeight, 5));
            addQuad(attic, wall(front, roof), wall(front, roof, faceWidth), wall(front, roof - k_atticHeight, faceWidth - 5),
                wall(front, roof - k_atticHeight, 5));
            addQuad(attic, wall(front, roof - 8, 17), wall(front, roof - 8, 22),
                wall(front, roof - k_chimneyHeight, 22), wall(front, roof - k_chimneyHeight, 17));
            const Color slate = shadedMaterial(0xFF544655);
            fillShape(frame, attic, SolidColor{ slate });
            drawRooftopAnimals(avenue, frame, building, shadedMaterial, charcoal);
            fillShape(frame, rails, SolidColor{ charcoal });
            fillShape(frame, railHighlights, SolidColor{ Color::between(streetLedgeColor, trimHighlight, .6f) });
            if (hasIronBalcony)
            {
                const float sill = roof + (balconyFloor + .80f) * story;
                const float farEnd = bayDepth(balconyBay, .12f);
                const float nearEnd = bayDepth(balconyBay, .82f);
                const Color sideColor = Color::between(masonry, shadow, streetShade);
                drawIronBalcony(frame, wall(farEnd, sill, -2), wall(nearEnd, sill, -2),
                    avenue.camera.projectDepth(std::midpoint(farEnd, nearEnd)), sillStone, Color::between(sideColor, charcoal, .65f));
            }
            drawDormers(frame, building, avenue, Color::between(masonry, shadow, streetShade),
                Color::between(masonry, shadow, k_endShade), Color::between(slate, ledgeColor, .14f),
                Color::between(slate, ledgeColor, .36f), endGlass);
            const float bracketDepth = std::midpoint(bayDepth(k_windowBays - 2, k_windowBayEnd),
                bayDepth(k_windowBays - 1, k_windowBayStart));
            drawNeonShopSign(frame, shop, side, avenue.camera.projectDepth(bracketDepth),
                wall(bracketDepth, ground - k_shopSignCenterInStories * story, -k_shopSignProjection));
        }

        void drawCellTowerWires(const Avenue& avenue, const FloatPoint sway, const Building& mast, const Building& nearer)
        {
            const float mastDepth = avenue.camera.projectDepth(k_buildingDepths[k_cellTowerLayer]);
            const float nearRoofDepth = avenue.camera.projectDepth(k_buildingDepths[k_cellTowerLayer + 1]);
            const FloatPoint shift = sway * (1 / avenue.scale);
            const SceneFrame frame = avenue.frame.within(Matrix3x2::Translation(shift * (k_horizonParallax + mastDepth)));
            const FloatPoint base = mast.wallPoint(avenue, mast.front, mast.roof - k_atticHeight,
                mast.faceWidth * k_cellTowerSetback);
            const FloatPoint chimney = nearer.wallPoint(avenue, nearer.front, nearer.roof - 8, 19.5f)
                + shift * (nearRoofDepth - mastDepth);
            const FloatPoint dormer = mast.wallPoint(avenue, std::midpoint(mast.back, mast.front),
                mast.roof - k_atticHeight, 3.5f);
            PixelPath wires;
            const auto addWire = [&](const FloatPoint joint, const FloatPoint anchor, const float firstDrop, const float secondDrop) {
                const FloatPoint start = base + joint * avenue.camera.projectDepth(mast.front);
                wires.moveTo(start);
                wires.cubicTo({ std::lerp(start.x, anchor.x, 1.0f / 3), std::lerp(start.y, anchor.y, firstDrop) },
                    { std::lerp(start.x, anchor.x, 2.0f / 3), std::lerp(start.y, anchor.y, secondDrop) }, anchor);
            };
            addWire({ -3.2f, -53.5f }, chimney, .67f, .74f);
            addWire({ 4.3f, -49.5f }, dormer, .52f, .76f);
            const Color wire = softenNearBuildingColor(0xFF362F3B, mast.front);
            const Color shadedWire = ambientColor(avenue.theme, Color::between(wire, k_cityShadow, avenueShadeAtDepth(mast.front)));
            strokeShape(frame, wires, SolidColor{ shadedWire.withOpacity(.85f) }, .32f * avenue.camera.projectDepth(mast.front));
        }

        float carLength(const bool bus, const float depth)
        {
            return (bus ? 12.0f : 5.5f) + (bus ? 23.0f : 13.0f) * std::min(depth, 1.15f);
        }

        struct CarLamps
        {
            SceneFrame car;
            float offset;
            float depth;
            bool approaching;
            // How much of a lamp shows where the tunnel's shade hides the car.
            float presence{ 1.0f };

            void draw() const;
        };

        void CarLamps::draw() const
        {
            const float distance = 1 - smoothStep(.06f, .45f, depth);
            const Color emission = approaching ? Color{ 0xFFFFFBF1 } : Color{ 0xFFFF382D };
            const SolidColor light{ Color::between(emission, 0xFFA48A7A, .06f * distance)
                .withOpacity(presence) };
            // Widen distant lenses where each one covers a fraction of a pixel.
            constexpr float k_lensY{ -1.875f };
            const float halfWidth = 1.15f + .35f * distance;
            const float halfHeight = .575f + .28f * distance;
            // The lens follows the car's perspective. Its halo spreads around the projected center.
            SceneFrame haloFrame = car;
            haloFrame.toCanvas = Matrix3x2::Identity();
            const float haloRadius = (approaching ? 4.2f : 3.6f) * halfWidth * std::hypot(car.toCanvas.a, car.toCanvas.b);
            const Color haloColor = emission.withOpacity((approaching ? .48f : .43f) * presence);
            for (const float x : { -offset, offset })
            {
                drawGlow(haloFrame, car.toCanvas.transform({ x, k_lensY }), haloRadius, haloColor);
                fillBox(car, { x - halfWidth, k_lensY - halfHeight, x + halfWidth, k_lensY + halfHeight }, light);
            }
        }

        void drawCar(const SceneFrame& car, const Color paint, const bool bus, const bool approaching,
            const float depth, std::vector<CarLamps>* deferredLamps, const float lampPresence, const HighWireTheme theme)
        {
            const float halfWidth = bus ? 7.2f : 5.9f;
            const float length = carLength(bus, depth);
            const float glassTop = -length * (bus ? 0.36f : 0.58f);
            const float glassBottom = -length * (bus ? 0.16f : (approaching ? 0.30f : 0.19f));
            const float shade = avenueShadeAtDepth(depth);
            const auto inShade = [shade, theme](const Color color) {
                return ambientColor(theme, Color::between(color, k_cityShadow, shade));
            };
            const Color body = inShade(Color::between(0xFF9E7C6B, paint, std::min(0.55f + depth, 1.0f)));
            const Color glass = Color::between(body, inShade(0xFF343545), 0.80f);
            const Color roof = Color::between(body, inShade(0xFFB7A182), bus ? 0.65f : 0.43f);
            fillOval(car, { 1.1f, -1 }, halfWidth + 1, 2.4f, SolidColor{ inShade(0xFF4B3C49).withOpacity(.40f) });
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
            const CarLamps lamps{ car, halfWidth - 1.8f, depth, approaching, lampPresence };
            if (deferredLamps)
            {
                deferredLamps->push_back(lamps);
            }
            else
            {
                lamps.draw();
            }
        }

        Color pedestrianSignalLight(const float phase)
        {
            return phase >= k_walkStart && phase < k_walkEnd
                ? Color{ 0xFF79DCAC }
                : Color{ 0xFFF56853 };
        }

        void drawSignalHalo(const SceneFrame& frame, const FloatPoint center, const float lensRadius, const Color light)
        {
            drawGlow(frame, center, 3.8f * lensRadius, light.withOpacity(.62f));
        }

        void drawPedestrianFigure(const SceneFrame& face, const bool walking, const float gait,
            const Color ink)
        {
            const SolidColor body{ ink };
            constexpr float k_headRadius{ .7f };
            if (!walking)
            {
                fillDisc(face, { 0, 2.5f }, k_headRadius, body);
                drawSegment(face, { 0, 1.95f }, { 0, -.5f }, body, .9f);
                drawSegment(face, { 0, 1.45f }, { -1.0f, -.25f }, body, .65f);
                drawSegment(face, { 0, 1.45f }, { 1.0f, -.25f }, body, .65f);
                drawSegment(face, { 0, -.5f }, { -.55f, -2.9f }, body, .78f);
                drawSegment(face, { 0, -.5f }, { .55f, -2.9f }, body, .78f);
                return;
            }
            constexpr float k_legLength{ 2.6f };
            constexpr float k_armLength{ 2.0f };
            const float bob = .06f * std::abs(std::cos(gait));
            const float legSwing = .4f + .25f * std::sin(gait);
            const float armSwing = .3f + .2f * std::sin(gait + k_turn / 2);
            const FloatPoint hip = { 0, -.5f + bob };
            const FloatPoint leftShoulder = { -.2f, 1.45f + bob };
            const FloatPoint rightShoulder = { .2f, 1.45f + bob };
            fillDisc(face, { 0, 2.5f + bob }, k_headRadius, body);
            drawSegment(face, { 0, 1.95f + bob }, hip, body, .95f);
            drawSegment(face, hip, { hip.x + std::sin(-legSwing) * k_legLength,
                hip.y - std::cos(legSwing) * k_legLength }, body, .82f);
            drawSegment(face, hip, { hip.x + std::sin(legSwing) * k_legLength,
                hip.y - std::cos(legSwing) * k_legLength }, body, .82f);
            const auto armEnd = [&](const FloatPoint shoulder, const float swing) {
                return FloatPoint{ shoulder.x + std::sin(swing) * k_armLength,
                    shoulder.y - std::cos(swing) * k_armLength };
            };
            drawSegment(face, leftShoulder, armEnd(leftShoulder, -armSwing), body, .62f);
            drawSegment(face, rightShoulder, armEnd(rightShoulder, armSwing), body, .62f);
        }

        void drawPedestrianSignal(const SceneFrame& pole, const int side, const Color light,
            const float phase)
        {
            constexpr float k_lensRadius{ 3.05f };
            constexpr float k_bodyHalfWidth{ 4.25f };
            constexpr float k_bodyHalfHeight{ 4.75f };
            constexpr float k_figureScale{ .92f };
            const FloatPoint center = { -4.2f * side, -32 };
            const SceneFrame face = pole.within(Matrix3x2{
                .a = .78f * side, .b = .16f, .d = 1, .e = center.x, .f = center.y
            });
            fillRoundedBox(face,
                { -k_bodyHalfWidth, -k_bodyHalfHeight, k_bodyHalfWidth, k_bodyHalfHeight },
                1.0f, SolidColor{ 0xFF2A2630 });
            fillDisc(face, {}, k_lensRadius, SolidColor{ light });
            // The face's y grows down the canvas; the figure is drawn with its head up.
            const SceneFrame figure = face.within(Matrix3x2::Scale(k_figureScale, -k_figureScale));
            const bool walking = phase >= k_walkStart && phase < k_walkEnd;
            if (!walking)
            {
                drawPedestrianFigure(figure, false, 0, 0xFF1E2226);
            }
            else
            {
                constexpr float k_walkGaitHz{ 1.45f };
                constexpr float k_hurryGaitHz{ 2.70f };
                const float walkSeconds = (phase - k_walkStart) * k_signalCycleSeconds;
                const float hurrySeconds = std::max(0.0f, phase - k_walkHurryStart)
                    * k_signalCycleSeconds;
                const float gaitSeconds = phase < k_walkHurryStart
                    ? walkSeconds
                    : (k_walkHurryStart - k_walkStart) * k_signalCycleSeconds
                        + hurrySeconds * (k_hurryGaitHz / k_walkGaitHz);
                drawPedestrianFigure(figure, true, k_turn * gaitSeconds * k_walkGaitHz, 0xFF1E2226);
            }
            drawSignalHalo(pole, center, k_lensRadius, light);
        }

        struct Pedestrian
        {
            int index{};
            float roadOffset{}; // in road half-widths from the center line
            float depth{};
            float stride{};
            int crossingDirection{};
            float opacity{ 1 };
        };

        constexpr float sidewalkCadence(const int index)
        {
            return (43.0f + index % 9) / k_sidewalkCycleSeconds;
        }

        float pedestrianStride(const int index, const float cycle, const float extraStrides = 0)
        {
            const float strides = cycle * k_sidewalkCycleSeconds * sidewalkCadence(index) + extraStrides;
            return std::sin(k_turn * (strides + pseudoRandom(index, 17)));
        }

        constexpr int k_passersPerSide{ 120 };
        constexpr int k_everyNthPasser{ 3 };
        constexpr float k_pedestrianRedSeconds = (1 - k_walkEnd + k_walkStart) * k_signalCycleSeconds;
        constexpr int k_shoppersPerBlock{ 8 };
        struct StreetCrowd
        {
            std::vector<Pedestrian> people;
            float vehicleGreenStart{ k_earliestVehicleGreen };
        };

        struct ShopDoor
        {
            float roadOffset{};
            float depth{};
            int buildingIndex{};
        };

        constexpr float k_doorwayPart{ .20f };
        constexpr float k_sidewalkDepthRate{ .048f };
        constexpr float k_sidewalkClearance{ .04f };
        constexpr float k_turnSeconds{ 1.25f };

        float outerWalkingLimit(const ShopDoor& door)
        {
            return std::abs(door.roadOffset) - k_sidewalkClearance;
        }

        float sidewalkWalkingOffset(const float widthFraction, const float outerLimit)
        {
            return std::lerp(1 + k_sidewalkClearance, outerLimit, widthFraction);
        }

        float sidewalkSpeed(const int index)
        {
            return .092f + .013f * pseudoRandom(index, 5);
        }

        float sidewalkTripSeconds(const ShopDoor& door, const float offset, const float depth, const float speed)
        {
            const float across = std::abs(std::abs(door.roadOffset) + .012f - offset);
            // With reciprocal-depth travel the nearest end has the greatest apparent speed.
            const float along = std::max(depth, door.depth) / std::min(depth, door.depth) - 1;
            return std::max(across / (k_doorwayPart * speed), along / ((1 - k_doorwayPart) * k_sidewalkDepthRate));
        }

        Pedestrian walkFromDoor(const int index, const float stride, const ShopDoor& door,
            const float sidewalkOffset, const float targetDepth, const float progress)
        {
            const float out = std::clamp(progress / k_doorwayPart, 0.0f, 1.0f);
            const float along = std::clamp((progress - k_doorwayPart) / (1 - k_doorwayPart), 0.0f, 1.0f);
            const float inside = door.roadOffset + std::copysign(.012f, door.roadOffset);
            const float offset = std::lerp(inside, sidewalkOffset, out);
            return {
                .index = index,
                .roadOffset = offset,
                .depth = 1 / std::lerp(1 / door.depth, 1 / targetDepth, along),
                .stride = stride,
                .opacity = smoothStep(0, .037f, std::abs(inside - offset))
            };
        }

        void addShoppers(std::vector<Pedestrian>& crowd, const ShopDoor& farDoor, const ShopDoor& nearDoor, const float cycle)
        {
            const float midDepth = 2 / (1 / farDoor.depth + 1 / nearDoor.depth);
            const float outerLimit = std::min(outerWalkingLimit(farDoor), outerWalkingLimit(nearDoor));
            for (int i = 0; i < k_shoppersPerBlock; ++i)
            {
                const int index = 4 * k_passersPerSide + nearDoor.buildingIndex * k_shoppersPerBlock + i;
                const float start = (i + pseudoRandom(index, 4)) / k_shoppersPerBlock;
                const float trip = 2 * fractionalPart(cycle + start);
                const bool towardTunnel = trip >= 1;
                const float offset = sidewalkWalkingOffset(pseudoRandom(index, 9), outerLimit);
                const float speed = sidewalkSpeed(index);
                const float halfTrip = std::max({ 18.0f + 1.3f * pseudoRandom(index, 3),
                    sidewalkTripSeconds(farDoor, offset, midDepth, speed), sidewalkTripSeconds(nearDoor, offset, midDepth, speed) });
                const float progress = fractionalPart(trip) * k_sidewalkCycleSeconds / (4 * halfTrip);
                if (progress >= 1)
                {
                    continue;
                }
                const ShopDoor& door = ((progress < .5f) == towardTunnel) ? nearDoor : farDoor;
                crowd.push_back(walkFromDoor(index, pedestrianStride(index, cycle), door,
                    std::copysign(offset, door.roadOffset), midDepth, 1 - std::abs(2 * progress - 1)));
            }
        }

        using CornerDoors = std::array<ShopDoor, 4>;

        float curbLaneBrakingTime(int bank, float progress);

        float cornerWalkingLimit(const CornerDoors& doors)
        {
            return std::min(outerWalkingLimit(doors[1]), outerWalkingLimit(doors[2]));
        }

        Pedestrian walkByCrosswalk(const int index, const float stride, const ShopDoor& door, const float walkingOffset,
            const float cornerOffset, const float cornerDepth, const float secondsFromCorner, const float duration, const float speed)
        {
            Pedestrian person = walkFromDoor(index, stride, door, std::copysign(walkingOffset, door.roadOffset),
                cornerDepth, 1 - secondsFromCorner / duration);
            const float turn = std::max(k_turnSeconds, 1.5f * std::abs(walkingOffset - cornerOffset) / speed);
            person.roadOffset = std::lerp(std::copysign(cornerOffset, door.roadOffset), person.roadOffset,
                smoothStep(0, turn, secondsFromCorner));
            return person;
        }

        struct CrossingRoute
        {
            float entryDepth;
            float centerDepth;
            float exitDepth;
            float firstHalfLength{ 1 }; // in road half-widths
            float secondHalfLength{ 1 };

            [[nodiscard]] float length() const { return firstHalfLength + secondHalfLength; }

            [[nodiscard]] FloatPoint position(float progress, int side) const;
        };

        FloatPoint CrossingRoute::position(const float progress, const int side) const
        {
            if (entryDepth == exitDepth)
            {
                return { side * (1 - 2 * progress), entryDepth };
            }
            const float distance = std::clamp(progress, 0.0f, 1.0f) * length();
            if (distance <= firstHalfLength)
            {
                const float along = distance / firstHalfLength;
                return { side * (1 - along), 1 / std::lerp(1 / entryDepth, 1 / centerDepth, along) };
            }
            const float along = (distance - firstHalfLength) / secondHalfLength;
            return { -side * along, 1 / std::lerp(1 / centerDepth, 1 / exitDepth, along) };
        }

        CrossingRoute crossingRoute(const int index, const int side, const float stripeDepth,
            const ShopDoor& origin, const ShopDoor& destination, const float stopGapFraction, const float speed,
            const bool canTakeShortcut)
        {
            if (!canTakeShortcut)
            {
                return { stripeDepth, stripeDepth, stripeDepth };
            }
            const bool diagonalFirst = pseudoRandom(index, 41) >= .55f;
            const int queueSide = diagonalFirst ? -side : side;
            const float doorDepth = diagonalFirst ? origin.depth : destination.depth;
            if (queueSide * (doorDepth / stripeDepth - 1) < .10f)
            {
                return { stripeDepth, stripeDepth, stripeDepth };
            }
            // The straight half passes the stopped queue. The diagonal meets the curb on the open side.
            const float stripeEdge = queueSide < 0 ? k_signalCrossingDepth : k_signalCrossingDepth * (1 + k_crosswalkDepthSpan);
            const float center = stripeEdge * (1 + queueSide * stopGapFraction * std::lerp(.18f, .34f, pseudoRandom(index, 42)));
            const float along = std::min(std::abs(center / doorDepth - 1), std::lerp(.14f, .24f, pseudoRandom(index, 43)));
            const float curb = center / (1 - queueSide * along);
            const float diagonalLength = std::hypot(1.0f, along * speed / k_sidewalkDepthRate);
            if (diagonalFirst)
            {
                return { curb, center, center, diagonalLength, 1 };
            }
            return { center, center, curb, 1, diagonalLength };
        }

        float addCrosswalkPassers(std::vector<Pedestrian>& crowd, const std::array<CornerDoors, 2>& doors,
            const int bank, const int trip, const float cycle, const float seconds, const float stopGapFraction)
        {
            constexpr float k_runnerEntry = k_signalCycleSeconds - .25f;
            constexpr float k_runnerRoadSeconds{ 3 };
            constexpr float k_shortestWalkSeconds{ 7.25f };
            const int side = bank == 0 ? -1 : 1;
            const float cornerLimit = cornerWalkingLimit(doors[bank]);
            const float oppositeLimit = cornerWalkingLimit(doors[1 - bank]);
            float lastCurbArrival = 0;
            for (int passer = 0; passer < k_passersPerSide; ++passer)
            {
                const int index = (2 * (trip % 2) + bank) * k_passersPerSide + (passer + trip / 2) % k_passersPerSide;
                const float arrival = (passer + .12f + .76f * pseudoRandom(index, 4)) * k_signalCycleSeconds / k_passersPerSide;
                const bool runner = bank == trip % 2 && passer == k_passersPerSide - 2;
                const bool arrivesOnRed = arrival < k_pedestrianRedSeconds;
                // Late walkers can share the stripes with the runner until the runner reaches the far curb.
                const float secondsToClear = k_runnerEntry + k_runnerRoadSeconds - (arrival + k_turnSeconds);
                const bool canCross = arrivesOnRed || secondsToClear >= k_shortestWalkSeconds;
                const bool crosses = runner || ((passer + 1) % k_everyNthPasser == 0 && canCross);
                const int door = 2 * ((passer + bank + trip) % 2) + static_cast<int>(pseudoRandom(index, 11) > .5f);
                const ShopDoor& origin = doors[bank][door];
                const ShopDoor& destination = doors[crosses ? 1 - bank : bank][3 - door];
                const float widthFraction = pseudoRandom(index, 6);
                const float alongSidewalk = sidewalkWalkingOffset(widthFraction, std::min(cornerLimit, outerWalkingLimit(origin)));
                const int rank = passer / k_everyNthPasser;
                float atCurb = crosses ? 1.035f : sidewalkWalkingOffset(widthFraction, cornerLimit);
                float waitingDepth = k_crosswalkMiddle;
                if (crosses && arrivesOnRed)
                {
                    // Successive arrivals fill a patch around the mouth of the crossing.
                    constexpr float k_waiters = k_passersPerSide * k_pedestrianRedSeconds / (k_signalCycleSeconds * k_everyNthPasser);
                    const float radius = std::sqrt((rank + .5f) / k_waiters);
                    const float angle = rank * (std::numbers::pi_v<float> * (3 - std::sqrt(5.0f))) + bank + .18f * trip;
                    atCurb = 1.025f + radius * (.094f + .077f * std::cos(angle));
                    waitingDepth += k_signalCrossingDepth * .048f * radius * std::sin(angle);
                }
                const float speed = sidewalkSpeed(index);
                const float stripe = (bank == 0 ? .04f : .52f) + .43f * pseudoRandom(index, 8);
                const float stripeDepth = runner ? k_crosswalkMiddle : k_signalCrossingDepth * (1 + k_crosswalkDepthSpan * stripe);
                const CrossingRoute route = crossingRoute(index, side, stripeDepth, origin, destination, stopGapFraction, speed,
                    crosses && arrivesOnRed && rank >= 5);
                if (route.entryDepth != route.centerDepth)
                {
                    waitingDepth = route.entryDepth;
                }
                const float approach = std::max(13 + 4 * pseudoRandom(index, 9),
                    sidewalkTripSeconds(origin, alongSidewalk, waitingDepth, speed));
                if (seconds < arrival - approach)
                {
                    continue;
                }
                const float stride = pedestrianStride(index, cycle);
                if (seconds < arrival)
                {
                    crowd.push_back(walkByCrosswalk(index, stride, origin, alongSidewalk, atCurb, waitingDepth,
                        arrival - seconds, approach, speed));
                    continue;
                }
                const float leavingOffset = sidewalkWalkingOffset(widthFraction,
                    std::min(crosses ? oppositeLimit : cornerLimit, outerWalkingLimit(destination)));

                const float leavingDepth = route.entryDepth == route.exitDepth ? waitingDepth : route.exitDepth;
                const float toShop = std::max(13 + 4 * pseudoRandom(index, 3),
                    sidewalkTripSeconds(destination, leavingOffset, leavingDepth, speed));
                if (!crosses)
                {
                    if (seconds < arrival + toShop)
                    {
                        crowd.push_back(walkByCrosswalk(index, stride, destination, leavingOffset, atCurb, waitingDepth,
                            seconds - arrival, toShop, speed));
                    }
                    continue;
                }
                const float lateralSeconds = (atCurb - 1) / speed;
                const float depthSeconds = 1.5f * std::abs(waitingDepth - route.entryDepth)
                    / (std::min(waitingDepth, route.entryDepth) * k_sidewalkDepthRate);
                const float curbSeconds = runner ? lateralSeconds : std::max({ k_turnSeconds, lateralSeconds, depthSeconds });
                const float walk = k_pedestrianRedSeconds + .10f + .65f * pseudoRandom(index, 2) + .04f * rank;
                float roadEntry = (arrivesOnRed ? walk : arrival) + curbSeconds;
                if (runner)
                {
                    roadEntry = k_runnerEntry;
                }
                else if (arrivesOnRed && rank < 5 && pseudoRandom(index, 27) < .20f)
                {
                    // A few walkers step off as the car beside their curb slows for the light.
                    constexpr float k_vehicleRedSeconds = (1 - k_walkEnd) * k_signalCycleSeconds;
                    roadEntry = k_vehicleRedSeconds + curbLaneBrakingTime(bank, std::lerp(.35f, .75f, pseudoRandom(index, 28)));
                }
                // Each walker takes a moment to notice the quicker walk figure, then holds a brisker pace to the curb.
                constexpr float k_hurryEntrySeconds = (1 - k_walkEnd + k_walkHurryStart) * k_signalCycleSeconds;
                const float reaction = std::lerp(.4f, 2.8f, pseudoRandom(index, 29));
                const float roadLength = route.length();
                const float usualRoadSeconds = runner ? k_runnerRoadSeconds
                    : std::min(secondsToClear, .5f * roadLength * std::lerp(k_shortestWalkSeconds, 17.0f, pseudoRandom(index, 13)));
                const float usualSeconds = runner ? usualRoadSeconds
                    : std::min(usualRoadSeconds, std::max(0.0f, k_hurryEntrySeconds - roadEntry) + reaction);
                const float briskPace = std::lerp(1.3f, 1.6f, pseudoRandom(index, 30));
                const float roadSeconds = usualSeconds + (usualRoadSeconds - usualSeconds) / briskPace;
                lastCurbArrival = std::max(lastCurbArrival, roadEntry + roadSeconds + lateralSeconds);
                const float sinceEntry = seconds - roadEntry;
                if (sinceEntry >= roadSeconds + curbSeconds + toShop)
                {
                    continue;
                }
                if (sinceEntry < -curbSeconds)
                {
                    crowd.push_back({ index, side * atCurb, waitingDepth, 0, -side });
                    continue;
                }
                const float timeOnRoad = std::clamp(sinceEntry, 0.0f, roadSeconds);
                const float walkingProgress = (timeOnRoad + std::max(0.0f, timeOnRoad - usualSeconds) * (briskPace - 1)) / usualRoadSeconds;
                const float cadence = sidewalkCadence(index);
                const float crossingStrides = runner ? 1.24f * usualRoadSeconds + 2.2f : cadence * roadLength / speed;
                const float movingStride = pedestrianStride(index, cycle, walkingProgress * crossingStrides - timeOnRoad * cadence);
                if (sinceEntry < roadSeconds + curbSeconds)
                {
                    const float fromCurb = std::abs(sinceEntry - timeOnRoad);
                    const float offset = 1 + speed * std::min(fromCurb, lateralSeconds);
                    const FloatPoint roadPosition = route.position(walkingProgress, side);
                    const float sidewalkDepth = sinceEntry < 0 ? waitingDepth : leavingDepth;
                    const float depth = std::lerp(roadPosition.y, sidewalkDepth, smoothStep(0, curbSeconds, fromCurb));
                    const int direction = fromCurb < lateralSeconds ? -side : 0;
                    const float sprint = runner ? smoothStep(0, .12f, std::min(sinceEntry, roadSeconds - sinceEntry)) : 0;
                    crowd.push_back({ index, roadPosition.x * offset, depth,
                        movingStride * (1 + .4f * sprint), direction });
                }
                else
                {
                    crowd.push_back(walkByCrosswalk(index, movingStride, destination, leavingOffset, atCurb, leavingDepth,
                        sinceEntry - roadSeconds - curbSeconds, toShop, speed));
                }
            }
            return lastCurbArrival;
        }

        SceneTime streetTimeAt(const SceneTime time, const int cycleSeconds)
        {
            // Scene and street clocks meet again after a whole number of cycles on both clocks.
            const int blockSeconds = std::lcm(k_sceneSeconds, cycleSeconds);
            const int scenesPerBlock = blockSeconds / k_sceneSeconds;
            const std::int64_t block = time.cyclesPassed / scenesPerBlock;
            const double scenes = static_cast<double>(time.cyclesPassed % scenesPerBlock) + time.cycleTime;
            const double cycles = scenes * k_sceneSeconds / cycleSeconds;
            const auto wholeCycles = static_cast<std::int64_t>(std::floor(cycles));
            return {
                static_cast<float>(cycles - wholeCycles),
                block * (blockSeconds / cycleSeconds) + wholeCycles
            };
        }

        StreetCrowd streetCrowd(const Avenue& avenue, const SceneTime signal, const float sidewalkCycle)
        {
            std::array<std::vector<ShopDoor>, 2> doors;
            StreetCrowd crowd;
            crowd.people.reserve(2 * k_passersPerSide);
            forEachBuilding(avenue, k_tunnelDepth, 1, [&](const Building& building) {
                std::vector<ShopDoor>& row = doors[building.side > 0];
                const ShopDoor door = {
                    building.side * building.curb / avenue.roadHalfWidth,
                    std::lerp(building.back, building.front, k_shopDoorCenter),
                    building.index
                };
                if (!row.empty() && (row.back().depth >= k_crosswalkMiddle || door.depth < k_crosswalkMiddle))
                {
                    addShoppers(crowd.people, row.back(), door, sidewalkCycle);
                }
                row.push_back(door);
            });
            std::array<CornerDoors, 2> corners{};
            for (int bank = 0; bank < 2; ++bank)
            {
                const auto& row = doors[bank];
                const auto near = std::ranges::lower_bound(row, k_crosswalkMiddle, {}, &ShopDoor::depth);
                if (near == row.begin() || near == row.end())
                {
                    std::ranges::sort(crowd.people, {}, &Pedestrian::depth);
                    return crowd;
                }
                corners[bank] = { near - row.begin() >= 2 ? near[-2] : near[-1], near[-1],
                    *near, near + 1 == row.end() ? *near : near[1] };
            }
            // The last runner can still be crossing when the next red starts gathering its crowd.
            constexpr int k_trips{ 2 * k_passersPerSide };
            const float stopGapFraction = k_vehicleStopGap * avenue.roadHalfWidth / (k_roadHalfWidth * (avenue.height - avenue.horizon));
            for (const int previous : { 1, 0 })
            {
                const float seconds = (signal.cycleTime - k_walkEnd + previous) * k_signalCycleSeconds;
                const int trip = (static_cast<int>(signal.cyclesPassed % k_trips) + k_trips - previous) % k_trips;
                for (int bank = 0; bank < 2; ++bank)
                {
                    const float lastCurbArrival = addCrosswalkPassers(crowd.people, corners, bank, trip, sidewalkCycle, seconds,
                        stopGapFraction);
                    if (previous == 1)
                    {
                        // This group gathered at the curb during the preceding signal cycle.
                        const float clearPhase = k_walkEnd - 1 + lastCurbArrival / k_signalCycleSeconds;
                        crowd.vehicleGreenStart = std::max(crowd.vehicleGreenStart, clearPhase);
                    }
                }
            }
            std::ranges::sort(crowd.people, {}, &Pedestrian::depth);
            return crowd;
        }

        float crosswalkIllumination(const Pedestrian& person)
        {
            const float relativeDepth = person.depth / k_crosswalkMiddle;
            const float along = (relativeDepth - 1) / k_crosswalkLightHalfDepth;
            if (std::abs(along) >= 1)
            {
                return 0;
            }
            const float offset = person.roadOffset * relativeDepth;
            const auto lightFrom = [&](const float lampOffset) {
                const float across = (offset - lampOffset) / k_crosswalkLightHalfWidth;
                return std::max(0.0f, 1 - std::sqrt(across * across + along * along));
            };
            return std::min(1.0f, lightFrom(-k_crosswalkLampOffset) + lightFrom(k_crosswalkLampOffset));
        }

        void drawPedestrian(const SceneFrame& figure, const Pedestrian& person, const HighWireTheme theme)
        {
            constexpr std::array<Color, 8> k_coats{ 0xFF375057, 0xFF894B43, 0xFF474257, 0xFF926B48,
                0xFF4F5B6F, 0xFF693E4A, 0xFF53584F, 0xFFAB8C76 };
            constexpr std::array<Color, 4> k_heads{ 0xFF42353D, 0xFF6E5048, 0xFF3D3238, 0xFF8D6A56 };
            const float contrast = std::min(.47f + 1.45f * person.depth, 1.0f);
            const float illumination = crosswalkIllumination(person);
            const float shade = avenueShadeAtDepth(person.depth) * (1 - illumination);
            const auto surfaceColor = [&](const Color color, const float exposure) {
                const Color hazedColor = Color::between(0xFF9A796E, color, contrast);
                const Color shaded = ambientColor(theme, Color::between(hazedColor, k_cityShadow, shade));
                return Color::between(shaded, k_crosswalkLight, exposure * illumination).withOpacity(person.opacity);
            };
            const bool inProfile = person.crossingDirection != 0;
            const float stepX = person.stride * (inProfile ? 1.85f : .35f);
            const float stepY = person.stride * (inProfile ? .25f : .85f);
            PixelPath legs;
            legs.moveTo(-.6f - stepX, -stepY);
            legs.lineTo(-.6f, -3.8f);
            legs.moveTo(.6f, -3.8f);
            legs.lineTo(.6f + stepX, stepY);
            strokeShape(figure, legs, SolidColor{ surfaceColor(0xFF413B45, .07f) }, 1.05f);
            const float bob = .28f * std::abs(person.stride);
            const float shoulder = inProfile ? 1.20f : 1.55f;
            const Color coat = k_coats[person.index % k_coats.size()];
            const Color hem = surfaceColor(coat, .12f);
            Brush coatBrush = SolidColor{ hem };
            if (illumination > 0)
            {
                coatBrush = LinearGradient::Simple({ 0, -7.0f + bob }, { 0, -2.9f + bob }, surfaceColor(coat, .48f), hem);
            }
            fillRoundedBox(figure, { -shoulder, -7.0f + bob, shoulder, -2.9f + bob }, 1.15f, coatBrush);
            PixelPath sleeves;
            for (const int side : { -1, 1 })
            {
                sleeves.moveTo(side * .65f * shoulder, -6.05f + bob);
                sleeves.lineTo(side * (shoulder - .8f * stepX), -3.95f + bob - side * .4f * stepY);
            }
            strokeShape(figure, sleeves, SolidColor{ surfaceColor(Color::between(coat, 0xFF3D353E, .23f), .24f) }, 1.0f);
            fillOval(figure, { .46f * person.crossingDirection, -7.8f + bob }, 1.18f, 1.35f,
                SolidColor{ surfaceColor(k_heads[person.index % k_heads.size()], .44f) });
        }

        SceneFrame crosswalkIconFrame(Canvas& canvas, const FloatRect& bounds)
        {
            const SceneFrame frame = SceneFrame::Spanning(canvas, bounds, 13);
            return frame.within(Matrix3x2::Translation(frame.width * .5f, frame.height * .5f)
                * Matrix3x2::Scale(frame.unit));
        }

        void drawIconCrosswalk(const SceneFrame& group)
        {
            PixelPath stripes;
            for (int stripe = -2; stripe <= 2; ++stripe)
            {
                const float farX = 1.9f * stripe + .4f;
                const float nearX = 2.4f * stripe - .4f;
                addQuad(stripes, { farX - .45f, 2.5f }, { farX + .45f, 2.5f },
                    { nearX + .64f, 5.7f }, { nearX - .64f, 5.7f });
            }
            drawGlow(group, { 0, 4.1f }, 2.3f, k_crosswalkLight.withOpacity(.42f), .36f);
            strokeShape(group, stripes, SolidColor{ k_crosswalkLight.withOpacity(.30f) }, .5f);
            fillShape(group, stripes, LinearGradient::Simple({ 0, 2.5f }, { 0, 5.7f }, k_crosswalkPaint, k_crosswalkLight));
        }

        void drawStreetIcon(Canvas& canvas, const FloatRect& bounds)
        {
            if (bounds.empty())
                return;
            const SceneFrame group = crosswalkIconFrame(canvas, bounds);
            drawIconCrosswalk(group);
            drawPedestrian(group.within(Matrix3x2::Translation(-2.7f, 2.9f) * Matrix3x2::Scale(.92f)),
                { .index = 1, .roadOffset = -.90f, .depth = k_signalCrossingDepth, .stride = .78f, .crossingDirection = 1 }, HighWireTheme::Sunset);
            drawPedestrian(group.within(Matrix3x2::Translation(2.3f, 4.1f)),
                { .index = 4, .roadOffset = .85f, .depth = k_signalCrossingDepth, .stride = -.82f, .crossingDirection = -1 }, HighWireTheme::Sunset);
        }

        void drawPedestrians(const Avenue& avenue, const SceneFrame& ground, std::span<const Pedestrian>& remainingPeople,
            const float nearDepth)
        {
            while (!remainingPeople.empty() && remainingPeople.front().depth < nearDepth)
            {
                const Pedestrian& person = remainingPeople.front();
                remainingPeople = remainingPeople.subspan(1);
                if (person.opacity == 0)
                {
                    continue;
                }
                const float onCurb = std::clamp((std::abs(person.roadOffset) - 1) * 40, 0.0f, 1.0f);
                const float curbHeight = onCurb * k_curbHeightFraction * avenue.roadHalfWidth;
                const float depth = avenue.camera.projectDepth(person.depth);
                const float x = person.roadOffset * avenue.roadHalfWidth * depth;
                const float y = std::lerp(avenue.horizon, avenue.height - curbHeight, depth);
                const float scale = depth * avenue.roadHalfWidth / k_roadHalfWidth
                    * (.60f + .03f * (person.index % 5));
                const SceneFrame figure = ground.within(Matrix3x2::Translation(x, y) * Matrix3x2::Scale(scale));
                drawPedestrian(figure, person, avenue.theme);
            }
        }

        void drawLuminaire(const SceneFrame& fixture, const float halfWidth, const Color light)
        {
            drawGlow(fixture, { 0, .5f }, halfWidth * 2.4f, light.withOpacity(.38f), .83f);
            fillRoundedBox(fixture, { -halfWidth, -1.9f, halfWidth, .35f }, 1.1f, SolidColor{ 0xFF51474A });
            fillOval(fixture, { 0, .35f }, halfWidth - .4f, .65f, SolidColor{ light });
        }

        LinearGradient streetPoleGradient(const float halfWidth, const int side)
        {
            const float curbEdge = side * halfWidth;
            return { { -curbEdge, 0 }, { curbEdge, 0 }, {
                { 0, 0xFF38323D }, { .34f, 0xFF5C5359 }, { .70f, 0xFFA89283 }, { 1, 0xFF564A4E }
            } };
        }

        void drawPedestriansAndLamps(const Avenue& avenue, const SceneFrame& ground, std::span<const Pedestrian>& remainingPeople,
            const float farDepth, const float nearDepth)
        {
            for (const float lampDepth : k_streetLampDepths)
            {
                if (lampDepth < farDepth || lampDepth >= nearDepth)
                {
                    continue;
                }
                drawPedestrians(avenue, ground, remainingPeople, lampDepth);
                const float depth = avenue.camera.projectDepth(lampDepth);
                const float scale = depth * avenue.roadHalfWidth / k_roadHalfWidth;
                const float y = std::lerp(avenue.horizon, avenue.height - k_curbHeightFraction * avenue.roadHalfWidth, depth);
                for (const int side : { -1, 1 })
                {
                    const float x = side * 1.035f * avenue.roadHalfWidth * depth;
                    const SceneFrame post = ground.within(Matrix3x2::Translation(x, y) * Matrix3x2::Scale(scale));
                    constexpr float k_mastWidth{ 1.15f };
                    constexpr float k_baseHalfWidth{ 1.12f };
                    // A mast narrower than a pixel takes its darkness from where it lands on the
                    // canvas, and the sway makes a far post flicker between dark and light.
                    const float screenScale = std::hypot(post.toCanvas.a, post.toCanvas.b);
                    const float mastWidth = std::max(k_mastWidth, k_minMastPixels / screenScale);
                    PixelPath mast;
                    mast.moveTo(0, -1.5f);
                    mast.lineTo(0, -28);
                    mast.quadTo({ 0, -33 }, { -5.0f * side, -34 });
                    mast.lineTo(-13.0f * side, -35.5f);
                    // Too thin for a round pole, the gradient's dark edge and light band swap
                    // under the sway, so the shading flattens to one tone as the mast narrows.
                    LinearGradient pole = streetPoleGradient(.5f * mastWidth, side);
                    const float shading = smoothStep(k_flatMastPixels, k_shadedMastPixels,
                        mastWidth * screenScale);
                    for (GradientStop& stop : pole.stops)
                    {
                        stop.color = Color::between(k_flatMast, stop.color, shading);
                    }
                    strokeShape(post, mast, pole, mastWidth);
                    fillRoundedBox(post, { -k_baseHalfWidth, -3.4f, k_baseHalfWidth, 0 }, .4f,
                        streetPoleGradient(k_baseHalfWidth, side));
                    drawLuminaire(post.within(Matrix3x2::Translation(-13.0f * side, -35)), 3.3f, k_streetLampLight);
                }
            }
            drawPedestrians(avenue, ground, remainingPeople, nearDepth);
        }

        void drawVehicleSignal(const SceneFrame& head, const float phase, const float greenStart)
        {
            struct Lamp
            {
                float y;
                Color color;
                bool lit;
            };
            constexpr float k_lensRadius{ 3.4f };
            const Lamp lamps[] = {
                { 4, 0xFFFF5543, phase < greenStart },
                { 12.6f, 0xFFFFBF43, phase >= k_amberStart },
                { 21.2f, 0xFF67D6A3, phase >= greenStart && phase < k_amberStart }
            };
            fillRoundedBox(head, { -6.5f, -2, 6.5f, 27 }, 2.5f, SolidColor{ 0xFF755C4B });
            fillRoundedBox(head, { -5.6f, -1, 5.6f, 26.4f }, 2, SolidColor{ 0xFF292631 });
            for (const Lamp& lamp : lamps)
            {
                if (lamp.lit)
                {
                    drawSignalHalo(head, { 0, lamp.y }, k_lensRadius, lamp.color);
                }
            }
            for (const Lamp& lamp : lamps)
            {
                fillOval(head, { 0, lamp.y - .8f }, 4.3f, k_lensRadius, SolidColor{ 0xFF25232E });
                fillDisc(head, { 0, lamp.y }, k_lensRadius,
                    SolidColor{ lamp.lit ? lamp.color : Color::between(0xFF25232E, lamp.color, .16f) });
                if (lamp.lit)
                {
                    fillDisc(head, { -.6f, lamp.y - .6f }, 1.5f,
                        SolidColor{ Color::between(lamp.color, 0xFFFFE9BD, .55f) });
                }
            }
        }

        void drawCrosswalkSign(const SceneFrame& sign)
        {
            fillRoundedBox(sign, { -5.3f, -5.3f, 5.3f, 5.3f }, .7f, SolidColor{ 0xFFBEB9AF });
            fillRoundedBox(sign, { -4.9f, -4.9f, 4.9f, 4.9f }, .5f, SolidColor{ 0xFF41657E });
            PixelPath triangle;
            triangle.moveTo(0, -4.3f);
            triangle.lineTo(4.5f, 3.8f);
            triangle.lineTo(-4.5f, 3.8f);
            triangle.close();
            fillShape(sign, triangle, SolidColor{ 0xFFF1E8D6 });
            const SolidColor ink{ 0xFF343944 };
            fillDisc(sign, { .65f, -1.8f }, .63f, ink);
            PixelPath figure;
            figure.moveTo(.35f, -.8f);
            figure.lineTo(-.45f, .9f);
            figure.lineTo(-1.85f, 2.7f);
            figure.moveTo(-.45f, .9f);
            figure.lineTo(.8f, 1.55f);
            figure.lineTo(1.35f, 2.7f);
            figure.moveTo(-1.65f, .55f);
            figure.lineTo(-1.05f, -.55f);
            figure.lineTo(.35f, -.8f);
            figure.lineTo(1.15f, .15f);
            figure.lineTo(2.05f, .5f);
            strokeShape(sign, figure, ink, .72f);
        }

        void drawTwoWayTrafficSign(const SceneFrame& sign)
        {
            const SceneFrame diamond = sign.within(Matrix3x2::Rotation(k_turn / 8));
            const SolidColor ink{ 0xFF3E3536 };
            fillRoundedBox(diamond, { -3.9f, -3.9f, 3.9f, 3.9f }, .5f, ink);
            fillRoundedBox(diamond, { -3.5f, -3.5f, 3.5f, 3.5f }, .35f, SolidColor{ 0xFFEBC77D });

            PixelPath arrow;
            arrow.moveTo(1.25f, -2.85f);
            arrow.lineTo(2.7f, -.85f);
            arrow.lineTo(1.8f, -.85f);
            arrow.lineTo(1.8f, 2.1f);
            arrow.lineTo(.7f, 2.1f);
            arrow.lineTo(.7f, -.85f);
            arrow.lineTo(-.2f, -.85f);
            arrow.close();
            fillShape(sign, arrow, ink);
            fillShape(sign, arrow, ink, Matrix3x2::Scale(-1));
        }

        void drawCrosswalkGantry(const Avenue& avenue, const SceneFrame& ground, const float phase, const float greenStart)
        {
            constexpr float k_halfSpan = 1.08f * k_roadHalfWidth;
            constexpr float k_top{ -46 };
            constexpr float k_bottom{ -40.5f };
            constexpr float k_postHalfWidth{ 1.1f };
            constexpr float k_baseHalfWidth{ 1.7f };
            constexpr int k_braceCount{ 24 };
            const float depth = avenue.camera.projectDepth(k_signalDepth);
            const float scale = depth * avenue.roadHalfWidth / k_roadHalfWidth;
            const float curbHeight = k_curbHeightFraction * avenue.roadHalfWidth;
            const float y = std::lerp(avenue.horizon, avenue.height - curbHeight, depth);
            const SceneFrame gantry = ground.within(Matrix3x2::Translation(0, y) * Matrix3x2::Scale(scale));
            const SolidColor steel{ 0xFF544B50 };
            const SolidColor rim{ 0xFF827270 };
            const Color pedestrianLight = pedestrianSignalLight(phase);
            // Draw the braces before the posts so each pole hides where they meet it.
            for (const int side : { -1, 1 })
            {
                const float postX = side * k_halfSpan;
                const SceneFrame post = gantry.within(Matrix3x2::Translation(postX, 0));
                drawSegment(post, { 0, k_bottom + 6 }, { -7.5f * side, k_bottom }, steel, 1.15f);
            }
            PixelPath braces;
            braces.moveTo(-k_halfSpan, k_bottom);
            for (int brace = 1; brace <= k_braceCount; ++brace)
            {
                const float x = std::lerp(-k_halfSpan, k_halfSpan, static_cast<float>(brace) / k_braceCount);
                braces.lineTo(x, brace % 2 == 0 ? k_bottom : k_top);
            }
            strokeShape(gantry, braces, steel, .83f);
            drawSegment(gantry, { -k_halfSpan, k_bottom }, { k_halfSpan, k_bottom }, steel, 1.65f);
            for (const int side : { -1, 1 })
            {
                const float postX = side * k_halfSpan;
                const SceneFrame post = gantry.within(Matrix3x2::Translation(postX, 0));
                fillOval(post, { .6f, 0 }, 2.45f, .85f, SolidColor{ 0x423E3339 });
                fillBox(post, { -k_postHalfWidth, k_top, k_postHalfWidth, 0 }, streetPoleGradient(k_postHalfWidth, side));
                fillRoundedBox(post, { -k_baseHalfWidth, -2.8f, k_baseHalfWidth, 0 }, .45f,
                    streetPoleGradient(k_baseHalfWidth, side));
                drawPedestrianSignal(post.within(Matrix3x2::Scale(.70f)), side, pedestrianLight, phase);
            }
            // The top rail draws over the posts; the rest of the frame sits behind them.
            drawSegment(gantry, { -k_halfSpan, k_top }, { k_halfSpan, k_top }, rim, 1.45f);
            drawTwoWayTrafficSign(gantry.within(Matrix3x2::Translation(0, std::midpoint(k_top, k_bottom))));
            for (const int side : { -1, 1 })
            {
                const float signalX = side * .65f * k_roadHalfWidth;
                const float signX = side * .86f * k_roadHalfWidth;
                const float lampX = side * k_crosswalkLampOffset * k_roadHalfWidth;
                drawSegment(gantry, { signalX, k_bottom }, { signalX, k_bottom + 2.5f }, steel, 1.05f);
                const SceneFrame head = gantry.within(Matrix3x2::Translation(signalX, k_bottom + 2.5f) * Matrix3x2::Scale(.4f));
                drawVehicleSignal(head, phase, greenStart);
                drawCrosswalkSign(gantry.within(Matrix3x2::Translation(signX, std::midpoint(k_top, k_bottom))));
                drawLuminaire(gantry.within(Matrix3x2::Translation(lampX, k_bottom + 1.5f)), 3.7f, k_crosswalkLight);
            }
        }

        // The integral of a linear speed ramp rounds off both braking and pulling away.
        float rampedTravelTime(const float time, const float rampTime)
        {
            const float ramp = std::clamp(time, 0.0f, rampTime);
            return .5f * ramp * ramp / rampTime + std::max(0.0f, time - rampTime);
        }

        struct LaneCar
        {
            int index;
            bool bus;
            float arrivalSeconds;
            float releaseSeconds;
            float cruiseSpeed;
            float rampTime;
            float bumperGap;
            float paceFrequency;
            float pacePhase;
            float paceSwing;
        };

        std::vector<LaneCar> makeTrafficLane(const int lane)
        {
            struct Lane
            {
                int carCount;
                float speed;
            };
            constexpr std::array<Lane, 6> k_lanes{ {
                { 20, .028f }, { 23, .032f }, { 32, .049f },
                { 31, .054f }, { 23, .030f }, { 21, .029f }
            } };
            const auto [carCount, speed] = k_lanes[lane];
            const bool busLane = lane == 0 || lane == 5;
            const bool fastLane = lane == 2 || lane == 3;
            const float firstArrival = -2.60f + 2.35f * pseudoRandom(lane, 17);
            // Spread arrivals up to amber. The next lane leader brakes for the upcoming red.
            const float headway = (k_amberStart * k_signalCycleSeconds - firstArrival) / carCount;
            float releaseSeconds = k_earliestVehicleGreen * k_signalCycleSeconds;
            std::vector<LaneCar> cars;
            cars.reserve(carCount);
            for (int place = 0; place < carCount; ++place)
            {
                const int index = lane * 32 + place;
                const bool bus = busLane && place % 6 == (lane == 0 ? 1 : 3);
                const float clearance = pseudoRandom(index, 7);
                const float gap = 1.1f + 4.4f * clearance * clearance;
                const float reaction = pseudoRandom(index, 29);
                // The lead driver can anticipate green. Each follower reacts to the car ahead.
                if (place == 0)
                {
                    releaseSeconds += std::lerp(-.30f, 2.2f, reaction);
                }
                else
                {
                    releaseSeconds += fastLane ? std::lerp(.25f, .85f, reaction) : std::lerp(.35f, 1.25f, reaction);
                }
                const float arrivalOffset = place == 0 ? 0.0f : .32f * (pseudoRandom(index, 3) - .5f);
                const float arrival = firstArrival + headway * (place + arrivalOffset);
                const float cruise = speed * (4.0f / 3) * (1.055f + .20f * clearance);
                const float ramp = (bus ? 1.5f : .75f) + 1.15f * pseudoRandom(index, 13);
                const float frequency = k_turn / (7.0f + 2.0f * pseudoRandom(index, 21));
                const float phase = k_turn * pseudoRandom(index, 24);
                const float swing = .17f + .14f * pseudoRandom(index, 26);
                cars.push_back({ index, bus, arrival, releaseSeconds, cruise, ramp, gap, frequency, phase, swing });
            }
            return cars;
        }

        // Invert the road projection starting at the adjacent bumper.
        float roadDistanceAtDepth(const float depth, float distance)
        {
            const float inverseDepth = 1 / depth;
            for (int step = 0; step < 3; ++step)
            {
                distance += (inverseDepth - 1 / roadDepthAtDistance(distance)) / (7.8f + 84 * distance * distance);
            }
            return distance;
        }

        float bumperSpacing(const float leaderDistance, const float direction, const bool bus, const float gap,
            const float bodyScale)
        {
            const float distance = std::clamp(leaderDistance, 0.0f, 1.0f);
            const float depth = roadDepthAtDistance(distance);
            const float body = (carLength(bus, depth) + gap) * bodyScale;
            float behind = depth * (1 - body);
            if (direction > 0)
            {
                // Here the follower's far bumper faces the leader. Its body is drawn at its near bumper's scale.
                behind = depth / (1 - body);
                behind = depth / (1 - (carLength(bus, behind) + gap) * bodyScale);
            }
            return std::abs(roadDistanceAtDepth(behind, distance) - distance);
        }

        const std::vector<LaneCar>& trafficLane(const int lane)
        {
            static const std::array k_lanes{ makeTrafficLane(0), makeTrafficLane(1), makeTrafficLane(2),
                makeTrafficLane(3), makeTrafficLane(4), makeTrafficLane(5) };
            return k_lanes[lane];
        }

        float curbLaneBrakingTime(const int bank, const float progress)
        {
            const LaneCar& lead = trafficLane(bank == 0 ? 0 : 5).front();
            return std::lerp(lead.arrivalSeconds - lead.rampTime, lead.arrivalSeconds, progress);
        }

        void forEachLaneCar(const int lane, const float phase, const float greenStart, const float bodyScale,
            const auto& visit)
        {
            const std::vector<LaneCar>& cars = trafficLane(lane);
            const float direction = lane < 3 ? -1.0f : 1.0f;
            // Leave room above the walkers' heads in the lower camera's view.
            const float nearEdge = roadDistanceAtDepth(k_signalCrossingDepth * (1 + k_crosswalkDepthSpan),
                k_signalCrossingDistance);
            const float stopLine = direction < 0
                ? -roadDistanceAtDepth(k_signalCrossingDepth * (1 - k_vehicleStopGap * bodyScale), k_signalCrossingDistance)
                : nearEdge - bumperSpacing(nearEdge, direction, cars.front().bus, k_vehicleStopGap, bodyScale);
            // Shift the drivers' reactions with the actual green, then ease back onto the timetable by amber.
            const float departureDelay = (greenStart - k_earliestVehicleGreen) * k_signalCycleSeconds
                * (1 - smoothStep(greenStart, k_amberStart, phase));
            float leader = std::numeric_limits<float>::infinity();
            bool busAhead = cars.back().bus;
            // The previous green's last car can still be ahead of the next queue.
            for (const int cycleOffset : { 1, 0, -1 })
            {
                const float seconds = (phase + cycleOffset) * k_signalCycleSeconds;
                const float departureSeconds = seconds - (cycleOffset == 0 ? departureDelay : 0);
                float stop = stopLine;
                for (std::size_t place = 0; place < cars.size(); ++place)
                {
                    const LaneCar& car = cars[place];
                    const bool nearerBus = direction < 0 ? busAhead : car.bus;
                    if (place > 0)
                    {
                        stop -= bumperSpacing(direction * stop, direction, nearerBus, car.bumperGap, bodyScale);
                    }
                    // Arrival is timed at the stop line. A standing queue meets the driver farther upstream.
                    const float queueArrival = car.arrivalSeconds - (stopLine - stop) / car.cruiseSpeed;
                    const float wait = car.releaseSeconds - queueArrival;
                    float travel = seconds - queueArrival;
                    if (wait > 0)
                    {
                        const float ramp = std::min(wait, car.rampTime);
                        travel = rampedTravelTime(departureSeconds - car.releaseSeconds, ramp)
                            - rampedTravelTime(queueArrival - seconds, ramp);
                    }
                    // Integrate the change in cruising speed from the driver's own stopping position.
                    const float paceChange = (std::sin(car.pacePhase + car.paceFrequency * travel) - std::sin(car.pacePhase))
                        / car.paceFrequency;
                    const float freePosition = stop + car.cruiseSpeed * (travel + car.paceSwing * paceChange);
                    const float spacing = bumperSpacing(direction * leader, direction, nearerBus, .55f * car.bumperGap, bodyScale);
                    const float limit = leader - spacing;
                    // Shrink the easing distance to zero at a stop so the leader cannot pull a waiting driver forward.
                    const float catchupDistance = std::min(.28f * spacing, std::abs(freePosition - stop));
                    const float blend = std::max(0.0f, catchupDistance - std::abs(limit - freePosition));
                    leader = std::min(freePosition, limit);
                    if (blend > 0)
                    {
                        leader -= .25f * blend * blend / catchupDistance;
                    }
                    busAhead = car.bus;
                    const float distance = direction * leader;
                    if (distance >= 0 && distance < 1)
                    {
                        visit(car.index, car.bus, roadDepthAtDistance(distance));
                    }
                }
            }
        }

        void drawTraffic(const Avenue& avenue, const SceneFrame& ground, const float cycleTime, const float greenStart,
            const float farDepth, const float nearDepth, std::vector<CarLamps>* deferredLamps = nullptr)
        {
            constexpr std::array<Color, 7> k_paint{ 0xFF804744, 0xFF9F7853, 0xFF4F4856,
                0xFFA28077, 0xFF666A76, 0xFF7D5656, 0xFF96664A };
            const float groundHeight = avenue.height - avenue.horizon;
            const float rooftopGroundHeight = groundHeight + avenue.cameraDrop;
            const float bodyScale = avenue.roadHalfWidth / (k_roadHalfWidth * rooftopGroundHeight);
            for (int lane = 0; lane < 6; ++lane)
            {
                const bool approaching = lane < 3;
                const float laneX = (lane - 2.5f) * avenue.roadHalfWidth / 3;
                const Matrix3x2 lanePerspective{ .c = .65f * laneX / rooftopGroundHeight,
                    .d = groundHeight / rooftopGroundHeight };
                forEachLaneCar(lane, cycleTime, greenStart, bodyScale, [&](const int index, const bool bus, const float depth) {
                    if (depth < farDepth || depth >= nearDepth)
                    {
                        return;
                    }
                    const float projectedDepth = avenue.camera.projectDepth(depth);
                    const float y = avenue.horizon + (avenue.height - avenue.horizon) * projectedDepth;
                    const float x = (laneX + 9 * (pseudoRandom(index, 6) - 0.5f)) * projectedDepth;
                    const float scale = projectedDepth * avenue.roadHalfWidth / k_roadHalfWidth;
                    const float lengthFraction = carLength(bus, depth) * bodyScale;
                    const float farBumper = depth * (1 - lengthFraction);
                    const float lengthScale = avenue.camera.advance == 0 ? 1.0f
                        : (projectedDepth - avenue.camera.projectDepth(farBumper)) / (projectedDepth * lengthFraction);
                    if (lengthScale <= 0)
                    {
                        return;
                    }
                    const SceneFrame car = ground.within(Matrix3x2::Translation(x, y)
                        * Matrix3x2::Scale(scale) * lanePerspective * Matrix3x2::Scale(1, lengthScale));
                    // Lamps drawn after the tunnel's shade fade in across its solid share.
                    const float lampPresence = deferredLamps
                        ? smoothStep(farDepth,
                            farDepth + (k_tunnelDepth - farDepth) * k_tunnelShadeSolidShare, depth)
                        : 1.0f;
                    drawCar(car, k_paint[index % k_paint.size()], bus, approaching, depth,
                        deferredLamps, lampPresence, avenue.theme);
                });
            }
        }

        constexpr float k_bridgeHalfSpan{ 157 };
        constexpr float k_coachRoofY{ -26 };
        constexpr int k_coachCount{ 3 };
        constexpr float k_coachSpacing{ 76 };
        constexpr float k_coachWidth{ 73 };

        constexpr float k_trainHeight{ -k_deckY - k_coachRoofY };

        struct BridgeShadow
        {
            explicit BridgeShadow(const Avenue& avenue);

            float scale;
            float distanceToHorizon;
            float sideways;
            float reachPerHeight;

            [[nodiscard]] bool reachesBuilding(float backDepth) const;
            [[nodiscard]] float castX(float x, float reach) const;
        };

        BridgeShadow::BridgeShadow(const Avenue& avenue)
            :
            scale{ k_tunnelDepth * avenue.roadHalfWidth / k_roadHalfWidth },
            distanceToHorizon{ (avenue.height - avenue.horizon) * k_tunnelDepth / scale },
            sideways{ shadowRay(avenue, 0, {}).sideways },
            // The shadow covers the same share of the ground band in every camera, so both views
            // darken the same buildings.
            reachPerHeight{ k_streetShadowReach * distanceToHorizon
                / (k_streetGroundBand * k_roadHalfWidth) }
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
            fillShape(bridge, shadow, SolidColor{ ambientColor(avenue.theme, k_bridgeGroundShade) });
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
            fillShape(bridge, shadow, SolidColor{ ambientColor(avenue.theme, k_bridgeWallShade) });
        }

        void drawTunnelShade(const SceneFrame& bridge, const HighWireTheme theme)
        {
            fillBox(bridge, { -96, k_deckY, 96, 0 }, LinearGradient{ { 0, k_tunnelDarkY }, { 0, 0 }, {
                { 0, ambientColor(theme, 0xFF3E333B) }, { k_tunnelShadeSolidShare, ambientColor(theme, 0xF84C3B42) },
                { .72f, ambientColor(theme, 0xC3614C50) }, { 1, ambientColor(theme, 0x00614C50) }
            } });
        }

        void drawRailwayBridge(const SceneFrame& bridge, const float trainX, const HighWireTheme theme)
        {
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
            fillShape(bridge, archFace(96, -50), SolidColor{ ambientColor(theme, 0xFF514148) });
            fillShape(bridge, archFace(101, -54), SolidColor{ ambientColor(theme, 0xFF70564F) });
            fillShape(bridge, archFace(107, -60), SolidColor{ ambientColor(theme, 0xFF654D4B) });
            PixelPath joints;
            for (int stone = 1; stone < 12; ++stone)
            {
                const float angle = k_turn * stone / 24;
                const float x = std::cos(angle);
                const float y = std::sin(angle);
                joints.moveTo(101 * x, -9 - 45 * y);
                joints.lineTo(107 * x, -9 - 51 * y);
            }
            strokeShape(bridge, joints, SolidColor{ ambientColor(theme, 0xFF514043) }, 1.4f);
            PixelPath keystone;
            addQuad(keystone, { -5, -62 }, { 5, -62 }, { 3.5f, -53 }, { -3.5f, -53 });
            fillShape(bridge, keystone, SolidColor{ ambientColor(theme, 0xFF785D55) });

            const SceneFrame track = bridge.within(Matrix3x2::Translation(0, k_deckY));
            fillBox(track, { -k_bridgeHalfSpan, -5, k_bridgeHalfSpan, 0 }, SolidColor{ ambientColor(theme, 0xFF654F4C) });
            fillBox(track, { -k_bridgeHalfSpan, k_trackTopY, k_bridgeHalfSpan, -4.5f }, SolidColor{ ambientColor(theme, 0xFF5C4A4B) });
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
            track.canvas.pushClip(track.toCanvas.mapRect({ -k_bridgeHalfSpan, -27, k_bridgeHalfSpan, 0 }));
            for (int coach = 0; coach < k_coachCount; ++coach)
            {
                const float left = trainX + k_coachSpacing * coach;
                const float right = left + k_coachWidth;
                fillBox(track, { left + 3, -8, right + (coach + 1 < k_coachCount ? 3 : -3), -5 }, SolidColor{ ambientColor(theme, 0xFF514044) });
                for (const float wheel : { left + 11, left + 18, right - 18, right - 11 })
                {
                    fillDisc(track, { wheel, -5 }, 3.5f, SolidColor{ ambientColor(theme, 0xFF433840) });
                }
                fillRoundedBox(track, { left, -25, right, -6 }, 3, SolidColor{ ambientColor(theme, 0xFF694441) });
                fillRoundedBox(track, { left + 1, k_coachRoofY, right - 1, -22 }, 2, SolidColor{ ambientColor(theme, 0xFF876557) });
                const CabinLight& light = k_cabinLights[coach];
                const LinearGradient cabinLight = LinearGradient::Simple({ 0, -18 }, { 0, -10 }, light.ceiling, light.sill);
                for (int window = 0; window < 7; ++window)
                {
                    const float pane = left + 4 + 9.5f * window;
                    fillBox(track, { pane - .75f, -18.75f, pane + 7.25f, -9.25f }, SolidColor{ light.glow });
                    fillBox(track, { pane, -18, pane + 6.5f, -10 }, cabinLight);
                }
            }
            track.canvas.popClip();
            fillBox(track, { -k_bridgeHalfSpan, -1.5f, k_bridgeHalfSpan, 1.5f }, SolidColor{ ambientColor(theme, 0xFF4F3F45) });
            fillBox(track, { -k_bridgeHalfSpan, 1.5f, k_bridgeHalfSpan, 4.5f }, SolidColor{ ambientColor(theme, 0xFF70564F) });
        }

        constexpr float k_strideLength{ 88 };
        constexpr float k_standingHeelGap{ 31.5f };
        constexpr float k_hipHeight{ 68 };
        // One switch for the A-line and waist: false restores the longer bodice and wider skirt.
        constexpr bool k_narrowerSilhouette{ true };
        constexpr float k_waistY{ k_narrowerSilhouette ? -89.5f : -87.0f };
        constexpr float k_chestY{ -101 };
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
            float strideArmSway{};
            float lean{};
            float standing{};
            float acknowledge{};
        };

        constexpr float k_pivotSeconds{ 4.2f };

        enum class WalkAction
        {
            Walk,
            Pose,
            Spin,
            TurnStepTurn,
            Acknowledge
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
            double endTime{};
            std::vector<int> heldSteps;
            std::vector<WalkBeat> beats;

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

        WirePass walkingPass(const std::uint32_t passNumber, const float startX, const float endX)
        {
            WirePass pass;
            pass.startX = startX;
            pass.endX = endX;
            pass.strides = std::max(1, static_cast<int>(std::round((endX - startX) / k_strideLength)));
            const int steps = 2 * pass.strides;
            std::uint32_t noise = passNumber * 0x9e3779b9u + 0x85ebca6bu;
            const auto pick = [&](int low, int high) {
                noise += 0x9e3779b9u;
                std::uint32_t z = noise;
                z ^= z >> 16;
                z *= 0x7feb352du;
                z ^= z >> 15;
                z *= 0x846ca68bu;
                z ^= z >> 16;
                return low + static_cast<int>(z % static_cast<unsigned>(high - low + 1));
            };
            int step = 0;
            const auto addBeat = [&](int toStep, float duration, WalkAction action) {
                pass.beats.push_back({ step, toStep, duration, action });
                pass.walkSeconds += duration;
                step = toStep;
            };
            const auto walkTo = [&](int target) {
                const float stepSeconds = 1.15f + .07f * pick(0, 4);
                addBeat(target, std::abs(target - step) * stepSeconds, WalkAction::Walk);
            };
            while (step < steps)
            {
                const int lastStop = step == 0 && steps >= 4 ? steps - 2 : steps;
                const int stop = std::min(step + pick(3, 5), lastStop);
                walkTo(stop >= steps - 1 ? steps : stop);
                if (step == steps)
                {
                    break;
                }
                const int choice = pick(0, 99);
                if (choice < 26)
                {
                    walkTo(step - pick(1, std::min(2, step - 1)));
                    continue;
                }
                pass.heldSteps.push_back(step);
                if (choice < 34)
                {
                    addBeat(step - 1, 5.6f, WalkAction::TurnStepTurn);
                }
                else if (choice < 42)
                {
                    addBeat(step, 4.2f, WalkAction::Spin);
                }
                else
                {
                    const float poseSeconds = 2.4f + .5f * pick(0, 4);
                    if (pick(0, 9) < 4)
                    {
                        addBeat(step, 4.6f, WalkAction::Acknowledge);
                    }
                    else
                    {
                        addBeat(step, poseSeconds, WalkAction::Pose);
                    }
                }
            }
            return pass;
        }

        float WirePass::distanceAt(const float stride) const
        {
            // Keep the usual stance at each pivot even when the last step falls between stride lengths.
            const float correction = endX - startX - strides * k_strideLength;
            const float along = smoothStep(.25f, strides - .25f, stride);
            const float x = startX + stride * k_strideLength + correction * along;
            for (const int heldStep : heldSteps)
            {
                const float heldStride = .5f * heldStep;
                const float fromPose = stride - heldStride;
                if (std::abs(fromPose) < .5f)
                {
                    const float heldAlong = smoothStep(.25f, strides - .25f, heldStride);
                    const float narrowing = .25f * (k_strideLength - 2 * k_standingHeelGap) * std::sin(k_turn * fromPose);
                    return x + (correction * (heldAlong - along) - narrowing) * (1 - smoothStep(.25f, .5f, std::abs(fromPose)));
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
            for (const WalkBeat& beat : beats)
            {
                if (localTime < beat.duration)
                {
                    const float phase = localTime / beat.duration;
                    const float stepPhase = beat.action == WalkAction::TurnStepTurn
                        ? smoothStep(k_turnedStepStart, k_turnedStepEnd, phase) : smoothStep(0, 1, phase);
                    const float stride = .5f * std::lerp(static_cast<float>(beat.fromStep),
                        static_cast<float>(beat.toStep), stepPhase);
                    const bool posing = beat.action == WalkAction::Pose || beat.action == WalkAction::Acknowledge;
                    const float standing = posing
                        ? smoothStep(0, 1.2f, localTime) * smoothStep(0, 1.2f, beat.duration - localTime)
                        : 0;
                    const float acknowledge = beat.action == WalkAction::Acknowledge
                        ? smoothStep(0, 1.2f, localTime) *
                          (1 - smoothStep(beat.duration - 1.6f, beat.duration, localTime))
                        : 0;
                    const float sway =
                        standing * (0.50f * std::sin(1.4f * seconds) + 0.15f * std::sin(2.3f * seconds));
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
                        .strideArmSway = 3.4f * std::sin(k_turn * stride),
                        .lean = (1.6f + 2.4f * std::sin(2 * k_turn * stride)) + 2.4f * sway,
                        .standing = standing,
                        .acknowledge = acknowledge,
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

        void drawDress(const SceneFrame& torso, const float angle, const Matrix3x2& waistBend,
                       const Matrix3x2& chestBend, const WalkerPose& pose,
                       const Neckline& neckline, const WirePass& pass, const float seconds, const HighWireTheme theme)
        {
            const float yaw = pose.chestYaw;
            const Matrix3x2 upperBend = waistBend * chestBend;
            const auto bodiceAt = [&](const float x, const float y) {
                const float shoulder = smoothStep(0, 22, k_waistY - y);
                const float front = std::abs(std::sin(yaw));
                const FloatPoint point = { x * (1 + 0.43f * front * shoulder), y };
                const float bendShare = smoothStep(0, 9, k_waistY - y);
                const FloatPoint waistPoint = FloatPoint::between(point, waistBend.transform(point), bendShare);
                const float chestShare = smoothStep(-94, -110, y);
                return FloatPoint::between(waistPoint, upperBend.transform(point), chestShare);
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
            const float billow = smoothStep(.15f, .85f, .5f - .5f * std::cos(angle));
            const float gustEnvelope = .5f + .5f * std::sin(.5f * angle + 1.7f);
            const float waveAmplitude = billow * (4.2f + 2.0f * gustEnvelope);
            const auto leftEdgeBase = [&](float v) {
                if (v < .24f)
                {
                    return quad({ -6, k_waistY }, { -11, -79 }, { -14, -70 }, v / .24f);
                }
                if (v < .67f)
                {
                    return quad({ -14, -70 }, { -21, -52 }, { -31, -41 }, (v - .24f) / .43f);
                }
                const FloatPoint relaxed = quad({ -31, -41 }, { -39, -32.2f }, { -56, -28 }, (v - .67f) / .33f);
                const FloatPoint raised = v < .86f
                    ? cubic({ -31, -41 }, { -38, -35 }, { -38, -39 }, { -47, -37 }, (v - .67f) / .19f)
                    : quad({ -47, -37 }, { -50, -30 }, { -56, -28 }, (v - .86f) / .14f);
                return mix(relaxed, raised, billow);
            };
            const auto leftEdge = [&](float v) {
                const FloatPoint base = leftEdgeBase(v);
                const float wave = waveAmplitude *
                    std::sin(std::numbers::pi_v<float> * v) *
                    std::sin(2.0f * std::numbers::pi_v<float> * v - 1.75f * angle + .6f);
                return base + FloatPoint{ .2f * wave, -wave };
            };
            const auto rightEdge = [&](float v) {
                if (v < .57f)
                {
                    return cubic({ 7, k_waistY }, { 9, -78 }, { 10, -67 }, { 13, -56 }, v / .57f);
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
                FloatPoint p = mix(leftEdge(v), rightEdge(v), u) +
                       (hemEdge(u) - mix({ -56, -28 }, { 21, -32 }, u)) * smoothStep(0, 1, v);
                // Slightly narrower A-line toward the hem.
                p.x *= 1 - (k_narrowerSilhouette ? .10f : 0.0f) * smoothStep(0, 1, v);
                return p;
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
            dress.moveTo(upperBend.transform(neckline.left));
            dress.quadTo(bodiceAt(0, -110), upperBend.transform(neckline.right));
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
                          upperBend.transform(neckline.left));
            dress.close();
            const float heading = std::cos(yaw);
            struct Fabric
            {
                Color bodice, waist, skirt, hem;
                Color upperPleat, middlePleat, lowerPleat;
                Color lining, stitching;
            };
            static constexpr Fabric k_sunsetFabric{
                0xFF4D353A, 0xFF80503F, 0xEABA6B45, 0xB9D58252,
                0x19644340, 0x5669423B, 0x786E443B, 0xFF75483D, 0xB7F7BA77
            };
            static constexpr Fabric k_nightFabric{
                0xFF483D58, 0xFF826D98, 0xEAB19DC9, 0xD3DFD2E8,
                0x193C3953, 0x56574B70, 0x78695B82, 0xFF5C4E70, 0xC8F6E9FF
            };
            const Fabric& fabric = theme == HighWireTheme::Night ? k_nightFabric : k_sunsetFabric;
            fillShape(torso, dress,
                      LinearGradient {
                          { -10 * heading, -112 },
                          { 2 * heading, -20 },
                          { { 0, fabric.bodice }, { .43f, fabric.waist }, { .78f, fabric.skirt }, { 1, fabric.hem } } });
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
                                                 { { 0, fabric.upperPleat }, { .48f, fabric.middlePleat }, { 1, fabric.lowerPleat } } });
                        }
                        first = -1;
                    }
                }
            }
            // A sliver of lining shows on the side lifted by the turn, then disappears as the skirt settles.
            const float flare = std::abs(hem.spin);
            const Color liningColor = fabric.lining.withOpacity(.51f * flare);
            if (liningColor.alpha != 0)
            {
                PixelPath underside;
                underside.moveTo(surface(0, 1));
                for (int i = 1; i <= edgeSteps; ++i)
                {
                    underside.lineTo(surface(static_cast<float>(i) / edgeSteps, 1));
                }
                for (int i = edgeSteps; i >= 0; --i)
                {
                    const float u = static_cast<float>(i) / edgeSteps;
                    const float side = (2 * u - 1) * hem.spin;
                    const float width = (.046f * flare + .041f * side) * std::sin(std::numbers::pi_v<float> * u);
                    underside.lineTo(surface(u, 1 - width));
                }
                underside.close();
                fillShape(torso, underside, SolidColor{ liningColor });
            }

            // The front stitching slips out of sight just past either profile.
            const float facingViewer = std::sin(yaw);
            const Color stitching = fabric.stitching.faded(smoothStep(-.2f, 0, facingViewer));
            if (stitching.alpha != 0)
            {
                PixelPath stripe;
                stripe.moveTo(bodiceAt(5 * heading, -112));
                stripe.quadTo(bodiceAt(13 * heading, -105), bodiceAt(9.8f * heading, -99));
                strokeShape(torso, stripe, SolidColor{ stitching }, .75f);
            }
        }

        void drawHead(const SceneFrame& upper, const Neckline& neckline, const float yaw, const float breeze,
                      const float tilt, const float stabilize, const float blink, const Color skin)
        {
            const float c = std::cos(yaw);
            const float side = c >= 0 ? 1.0f : -1.0f;
            const float profile = smoothStep(0, 1, std::abs(c));
            const float center = .5f * (neckline.left.x + neckline.right.x);
            const float shift = center - 1.8f * c;
            const Matrix3x2 headTilt = Matrix3x2::Translation(0, -113.5f) * Matrix3x2::RotationDeg(tilt) *
                                       Matrix3x2::Translation(0, 113.5f);
            const Matrix3x2 steady = Matrix3x2::Translation(0, -113.5f) * Matrix3x2::RotationDeg(stabilize) *
                                     Matrix3x2::Translation(0, 113.5f);
            const SceneFrame f = upper.within(Matrix3x2::Translation(shift, 0) * headTilt * steady);
            const FloatPoint offset{ shift, 0 };
            const FloatPoint nape = (side > 0 ? neckline.left : neckline.right) - offset;
            const FloatPoint throat = (side > 0 ? neckline.right : neckline.left) - offset;
            const auto point = [&](float sx, float sy, float fx, float fy) {
                return FloatPoint{ side * std::lerp(fx, sx, profile), std::lerp(fy, sy, profile) };
            };
            const float facingViewer = std::sin(yaw);
            const float back = std::max(0.0f, -facingViewer);
            const float bunX = -12.6f * c;
            const float bunY = -132.2f + 6.4f * profile + 6.5f * back;
            // Two long S-curves and one short nape wisp make the chignon.
            if (std::abs(c) > .2f)
            {
                for (int i = 0; i < 2; ++i)
                {
                    const float length = i == 0 ? 16.4f : 13.2f;
                    const float lift = 4.4f + .7f * i;
                    const float drop = 1.9f + .5f * i;
                    PixelPath strand;
                    strand.moveTo(bunX - .8f * c, bunY - 1.2f + 1.4f * i);
                    strand.cubicTo({ bunX - 4.6f * c, bunY - lift + 1.4f * i },
                                   { bunX - 9.6f * c, bunY + drop + 1.4f * i },
                                   { bunX - length * c, bunY - .4f + 1.7f * i + breeze * .25f });
                    strokeShape(f, strand, SolidColor{ 0xFF5A3E41 }, .72f - .08f * i);
                }
                PixelPath napeWisp;
                napeWisp.moveTo(bunX - 3.2f * c, bunY + 2.0f);
                napeWisp.quadTo({ bunX - 5.2f * c, bunY + 5.0f },
                                { bunX - 4.4f * c, bunY + 7.8f + breeze * .15f });
                strokeShape(f, napeWisp, SolidColor{ 0xFF4A343C }, .5f);
            }
            fillOval(f, { bunX, bunY }, 6.0f, 5.3f, SolidColor{ 0xFF44313A });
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
            fillShape(f, face, SolidColor{ skin });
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
                fillOval(f, { bunX, bunY }, 6.0f, 5.3f,
                    SolidColor{ Color(0xFF44313A).withOpacity(smoothStep(0, .75f, back)) });
            }
            const float reveal = back > 0 ? 0 : 1 - profile;
            if (reveal > 0.02f)
            {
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

            constexpr float k_eyeForward{ 9.9f };
            constexpr float k_eyeOffset{ 4.1f };
            const float eyeScale = std::lerp(.9f, 1.0f, profile);
            const float pulse = .82f + .18f * (breeze / 2.25f);
            for (const float offsetAcrossFace : { -k_eyeOffset, k_eyeOffset })
            {
                const float depth = k_eyeForward * facingViewer - offsetAcrossFace * c;
                if (depth <= 0)
                {
                    continue;
                }
                const float visibility = smoothStep(0, k_eyeOffset, depth);
                const FloatPoint eye = {
                    k_eyeForward * c + offsetAcrossFace * facingViewer,
                    std::lerp(-128.25f, -129.35f, profile),
                };
                PixelPath lid;
                lid.moveTo(eye.x - 1.65f, eye.y + .25f);
                lid.quadTo({ eye.x, eye.y - .45f }, { eye.x + 1.4f, eye.y + .1f });
                strokeShape(f, lid, SolidColor{ Color(0xFF382C35).withOpacity(.68f * reveal * visibility) }, .52f);
                drawGlow(f, eye, 2.6f * eyeScale, Color(0xFFFFC451).withOpacity(.64f * pulse * blink * visibility));
                fillOval(f, eye, 1.35f * eyeScale, .78f * eyeScale * blink,
                    SolidColor{ Color(0xFFFFEBA2).withOpacity(visibility) }, -.16f * eyeScale);
            }
        }

        void drawArm(const SceneFrame& frame, const float side, const float yaw, const float opening, const float sway,
            const Color skin)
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
            const float handSlope = .4f * (wristY - elbowY) / (wristX - elbowX) + .22f;
            const auto atWrist = [&](float x, float y) {
                return atSide(wristX + x, wristY + x * handSlope + y);
            };
            PixelPath arm;
            arm.moveTo(atSide(shoulderX - 4.8f, -109.7f));
            arm.quadTo(atSide(shoulderX, -110.8f), atSide(shoulderX + 5.2f, -106.2f));
            arm.quadTo(atSide(elbowX - 4, elbowY - 2.7f), atSide(elbowX, elbowY - 1.7f));
            arm.cubicTo(atSide(elbowX + 3.8f, elbowY - .7f), atWrist(-4.5f, -1.5f), atWrist(0, -1.5f));
            // A relaxed hand with a broad palm and a thumb, so it still reads at a small size.
            arm.cubicTo(atWrist(1.8f, -1.7f), atWrist(5.4f, -1.85f), atWrist(7.4f, -1.3f));
            arm.cubicTo(atWrist(8.8f, -.9f), atWrist(9.9f, -.35f), atWrist(10.2f, -.05f));
            arm.cubicTo(atWrist(9.5f, .55f), atWrist(8.4f, 1.0f), atWrist(7.0f, 1.25f));
            arm.cubicTo(atWrist(5.9f, 1.45f), atWrist(4.9f, 1.5f), atWrist(4.2f, 1.9f));
            arm.cubicTo(atWrist(3.5f, 2.35f), atWrist(2.7f, 2.3f), atWrist(2.2f, 1.8f));
            arm.quadTo(atWrist(1.2f, 1.55f), atWrist(0, 1.55f));
            arm.cubicTo(atWrist(-4, .8f), atSide(elbowX + 6, elbowY + 4.1f), atSide(elbowX - .8f, elbowY + 2.8f));
            arm.quadTo(atSide(shoulderX + .5f, -99.5f), atSide(shoulderX - 5.2f, -104.8f));
            arm.close();
            fillShape(frame, arm, SolidColor{ skin });
        }

        void drawLeg(const SceneFrame& world, const WalkerFoot& foot, const FloatPoint worldHip,
                     const float floorAtBall, const float worldGrade, const float standing, const Color skinColor)
        {
            const SolidColor skin{ skinColor };
            const float heading = std::cos(foot.yaw);
            const float front = std::abs(std::sin(foot.yaw));
            const float side = heading >= 0 ? 1.0f : -1.0f;
            const SceneFrame frame = world.within(Matrix3x2::Translation(foot.ballX, 0) * Matrix3x2::Scale(side, 1));
            const FloatPoint hip{ (worldHip.x - foot.ballX) * side, worldHip.y };
            const float profile = std::abs(heading);
            const float heelX = -k_soleLength * profile;
            const float ground = floorAtBall + heelX * worldGrade * side;
            const float swing = std::clamp(foot.lift / k_footClearance, 0.0f, 1.0f);
            const float behind = smoothStep(1.5f, 9.0f, (worldHip.x - foot.ballX) * side);
            const float heelOff = 3.2f * behind * (1 - swing) * profile;
            const FloatPoint ankle = { heelX, ground - 3 - foot.lift - foot.rock - heelOff };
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
            fillShape(frame, leg, skin);
            const float heelY = ground - foot.lift - foot.rock - heelOff;
            const float toeY = floorAtBall - 0.55f * foot.lift;
            const float left = std::min(heelX - 1.7f, -1.3f - .95f * front);
            const float right = std::max(heelX + 1.7f, 1.35f + .95f * front);
            const float toeX = right + .18f * profile;
            const auto soleAt = [&](float x) {
                const float u = (heelX - x) * heelX / std::max(2.0f, heelX * heelX);
                const float sideSole = std::lerp(heelY, toeY, std::clamp(u, 0.0f, 1.0f));
                const float along = std::clamp((x - heelX) / std::max(1.0f, toeX - heelX), 0.0f, 1.0f);
                const float arch = .9f * std::sin(std::numbers::pi_v<float> * along) * swing * profile;
                return std::lerp(toeY, sideSole, smoothStep(0.08f, 0.28f, std::abs(profile))) - arch;
            };
            PixelPath sole;
            sole.moveTo(heelX - 1.45f, ankle.y - 1.85f);
            sole.quadTo({ std::lerp(heelX, left, .65f), soleAt(left) - 2.0f }, { left, soleAt(left) - .8f });
            sole.quadTo({ left - .1f, soleAt(left) }, { left + .9f, soleAt(left) });
            sole.lineTo(right - .8f, soleAt(right));
            sole.quadTo({ right + .08f, soleAt(right) + .05f }, { toeX, soleAt(right) + .05f });
            sole.quadTo({ toeX - .1f, soleAt(right) - .7f }, { right - .2f, soleAt(right) - .9f });
            sole.quadTo({ std::lerp(heelX, right, .6f), soleAt(right) - 2.2f }, { heelX + 1.45f, ankle.y - 1.85f });
            sole.close();
            fillShape(frame, sole, skin);
        }

        template<typename GroundHeight>
        void drawWalkerFigure(const SceneFrame& figure, const WirePass& pass, const WalkerPose& pose,
            const float seconds, const float angle, const HighWireTheme theme, const GroundHeight& height)
        {
            float bodyHeight = height(pose.bodyX) + 1.4f - .56f * (pose.farFoot.lift + pose.nearFoot.lift);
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
            const bool night = theme == HighWireTheme::Night;
            const auto drawFootAndLeg = [&](const WalkerFoot& foot, float x) {
                const float grade = (height(foot.ballX + 1) - height(foot.ballX - 1)) * .5f;
                drawLeg(figure, foot, { x, bodyHeight - 68 }, height(foot.ballX), grade, pose.standing,
                    night ? 0xFFAA8582 : 0xFF7E5343);
            };
            drawFootAndLeg(pose.farFoot, bodyX + hipAcross);
            drawFootAndLeg(pose.nearFoot, bodyX - hipAcross);
            const SceneFrame torso = figure.within(Matrix3x2::Translation(bodyX, bodyHeight));
            const Matrix3x2 lean = Matrix3x2::Translation(0, k_waistY) * Matrix3x2::RotationDeg(pose.lean) *
                                   Matrix3x2::Translation(0, -k_waistY);
            const float chestAngle = -.6f * pose.lean;
            const Matrix3x2 chestBend = Matrix3x2::Translation(0, k_chestY) * Matrix3x2::RotationDeg(chestAngle) *
                                        Matrix3x2::Translation(0, -k_chestY);
            const Matrix3x2 upperBend = lean * chestBend;
            const SceneFrame upper = torso.within(upperBend);
            const float sway = (pose.strideArmSway + std::sin(3 * angle - .4f) +
                pose.standing * .55f * std::sin(5 * angle - .4f)) * std::cos(pose.chestYaw);
            const Color armColor = night ? 0xFFAA8787 : 0xFF63413E;
            drawArm(upper, -1, pose.chestYaw, pose.opening, sway, armColor);
            drawArm(upper, 1, pose.chestYaw, pose.opening, sway, armColor);
            const Neckline neckline = necklineAt(pose.chestYaw);
            const float blink = dormerEyeOpening(fractionalPart(angle / (4 * k_turn) - 4.0f / k_sceneSeconds) *
                k_sceneSeconds);
            drawHead(upper, neckline, pose.headYaw, 2.25f * std::sin(4 * angle),
                -1.2f, -.4f * pose.lean, blink, night ? 0xFFA38386 : 0xFF5C3B38);
            drawDress(torso, angle, lean, chestBend, pose, neckline, pass, seconds, theme);
        }

        void drawWalker(const SceneFrame& world, const WireSpan& wire, const WirePass& pass, const WalkerPose& pose,
                        const float seconds, const float angle, const float direction, const HighWireTheme theme)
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
            strokeShape(world, cable, SolidColor{ theme == HighWireTheme::Night ? 0xFF9BAAC7 : 0xFF544044 }, wire.thickness);

            drawWalkerFigure(world.within(Matrix3x2::Scale(direction, 1)), pass, pose, seconds, angle, theme,
                [&](const float x) { return worldHeight(direction * x); });
        }

        void drawRooftopsIcon(Canvas& canvas, const FloatRect& bounds)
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
            drawWalker(figure, { { -70, -8 }, { 70, -8 }, 8, 3 }, pass, pose, 0, 0, 1, HighWireTheme::Sunset);
        }

        template<HighWireTheme theme>
        void drawCityThemeIcon(Canvas& canvas, const FloatRect& bounds)
        {
            const SceneFrame frame = SceneFrame::Spanning(canvas, bounds, 40);
            const SceneFrame icon = frame.within(Matrix3x2::Translation(frame.width * .5f, frame.height * .5f)
                * Matrix3x2::Scale(frame.unit));
            constexpr bool night = theme == HighWireTheme::Night;
            fillRoundedBox(icon, { -19, -16, 19, 16 }, 4, LinearGradient::Simple({ 0, -16 }, { 0, 16 },
                night ? 0xFF202C55 : 0xFFBC817C, night ? 0xFF606D94 : 0xFFFFCF93));
            if constexpr (night)
            {
                fillDisc(icon, { 6, -7 }, 4.5f, SolidColor{ 0xFFFFE9BF });
                fillDisc(icon, { 4.8f, -7.7f }, 1.4f, SolidColor{ 0xFFD8CBB4 });
                for (const FloatPoint star : { FloatPoint{ -13, -9 }, { -7, -5 }, { -2, -12 }, { 14, -2 } })
                {
                    fillDisc(icon, star, .75f, SolidColor{ 0xFFDCE7FC });
                }
            }
            else
            {
                fillDisc(icon, { 0, 4 }, 8, SolidColor{ 0xFFFFE2A3 });
            }
            PixelPath roofs;
            roofs.moveTo(-19, 3);
            for (const FloatPoint corner : { FloatPoint{ -12, 3 }, { -12, -1 }, { -7, -1 }, { -7, 7 },
                { 3, 7 }, { 3, 4 }, { 10, 4 }, { 10, 1 }, { 15, 1 }, { 15, 5 }, { 19, 5 }, { 19, 12 } })
            {
                roofs.lineTo(corner);
            }
            roofs.quadTo({ 19, 16 }, { 15, 16 });
            roofs.lineTo(-15, 16);
            roofs.quadTo({ -19, 16 }, { -19, 12 });
            roofs.close();
            fillShape(icon, roofs, SolidColor{ night ? 0xFF263049 : 0xFF785458 });
        }

        void drawNightSky(const Avenue& avenue, const float cycleTime)
        {
            const FloatRect bounds{ -avenue.halfWidth, 0, avenue.halfWidth, avenue.height };
            fillBox(avenue.frame, bounds, LinearGradient{ { 0, 0 }, { 0, avenue.height }, {
                { 0, 0xFF0B1028 }, { .22f, 0xFF172346 }, { .45f, 0xFF334972 },
                { .65f, 0xFF667493 }, { 1, 0xFF252E49 }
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
            const float width = avenue.halfWidth;
            const float height = avenue.height;
            const FloatPoint sun = sunPosition(avenue);
            if (avenue.theme == HighWireTheme::Night)
            {
                drawGlow(sky, sun, 132, 0x526E9BDE);
                drawGlow(sky, sun, 61, 0x9DB9D9F0);
            }
            else
            {
                fillBox(sky, { -width, 0, width, height }, LinearGradient{ { 0, 0 }, { 0, height }, {
                    { 0, 0xFF966F80 }, { 0.19f, 0xFFEAA289 }, { 0.405f, 0xFFFFCA88 },
                    { 0.55f, 0xFFF8A665 }, { 0.70f, 0xFFC98A79 }, { 1, 0xFF665261 }
                } });
                drawGlow(sky, sun, 205, 0xBDFFDE89, 0.78f);
                drawGlow(sky, sun, 96, 0xD8FFEBAB);
            }
            drawSkyDetails(avenue);
        }

        template<std::size_t layer>
        void drawBuildings(const Avenue& avenue)
        {
            if (layer == 0)
            {
                drawDistantRoofs(avenue);
                drawRoadSurface(avenue);
            }
            const BridgeShadow projection{ avenue };
            forEachBuilding(avenue, k_buildingLayerEdges[layer], k_buildingLayerEdges[layer + 1], [&](const Building& building) {
                if (!projection.reachesBuilding(avenue.camera.projectDepth(building.back)))
                {
                    drawBuilding(avenue, avenue.frame, building);
                }
            });
        }

        void drawPavement(const Avenue& avenue)
        {
            drawStreetDetails(avenue, avenue.frame);
        }

        void drawBridgeFacades(const Avenue& avenue)
        {
            const BridgeShadow projection{ avenue };
            const float base = std::lerp(avenue.horizon, avenue.height, k_tunnelDepth);
            const SceneFrame bridge = avenue.frame.within(Matrix3x2::Translation(0, base)
                * Matrix3x2::Scale(projection.scale));
            forEachBuilding(avenue, k_tunnelDepth, std::numeric_limits<float>::infinity(), [&](const Building& building) {
                if (projection.reachesBuilding(avenue.camera.projectDepth(building.back)))
                {
                    drawBuilding(avenue, avenue.frame, building);
                    drawBuildingShadow(avenue, bridge, projection, building);
                }
            });
        }

        template<void (*draw)(const Avenue&), CameraPosition position, HighWireTheme theme>
        void drawCityLayer(const SceneFrame& frame)
        {
            draw(avenueIn(frame, position, theme));
        }

        template<void (*draw)(const Avenue&)>
        SceneLayer cityLayer(const CameraPosition position, const HighWireTheme theme, const float resolution = 1.0f)
        {
            const bool night = theme == HighWireTheme::Night;
            const SceneLayer::Drawing drawing = position == CameraPosition::Rooftops
                ? (night ? drawCityLayer<draw, CameraPosition::Rooftops, HighWireTheme::Night>
                         : drawCityLayer<draw, CameraPosition::Rooftops, HighWireTheme::Sunset>)
                : (night ? drawCityLayer<draw, CameraPosition::TheAvenue, HighWireTheme::Night>
                         : drawCityLayer<draw, CameraPosition::TheAvenue, HighWireTheme::Sunset>);
            return SceneLayer{ drawing, SceneLayer::Sampling::Bilinear, resolution };
        }
    }

    HighWireScene::CityLayers::CityLayers(const CameraPosition cameraPosition, const HighWireTheme theme)
        :
        position{ cameraPosition },
        // **The sky and the pavement are smooth light**, and half their pixels are enough: the
        // gradient, the clouds, the sun's glow, the road, curbs, pavement and street shadows.
        sky{ cityLayer<drawSky>(position, theme, 0.5f) },
        buildings{
            cityLayer<drawBuildings<0>>(position, theme), cityLayer<drawBuildings<1>>(position, theme),
            cityLayer<drawBuildings<2>>(position, theme), cityLayer<drawBuildings<3>>(position, theme),
            cityLayer<drawBuildings<4>>(position, theme)
        },
        bridgeFacades{ cityLayer<drawBridgeFacades>(position, theme) }
    {
    }

    struct HighWireScene::WireWalk
    {
        FloatPoint avenueSize;
        std::uint32_t block;
        std::int64_t cyclesPerBlock;
        std::array<WirePass, 96> passes;

        WireWalk(const Avenue& avenue, const float originX, const float figureScale,
            const std::uint32_t blockNumber = 0, const std::int64_t blockCycles = 0)
            : avenueSize{ avenue.halfWidth, avenue.height }, block{ blockNumber }, cyclesPerBlock{ blockCycles }
        {
            const float leftLimit = (-.38f * avenue.halfWidth - originX) / figureScale;
            const float rightLimit = (.46f * avenue.halfWidth - originX) / figureScale;
            const float sunX = (sunPosition(avenue).x - originX) / figureScale;
            const float shortOfSun = k_sunRadius / figureScale + .5f * k_strideLength;
            const auto passCount = static_cast<std::uint32_t>(passes.size());
            const std::uint32_t firstPass = block * passCount;
            const auto startingPoint = [&](std::uint32_t number) {
                return std::lerp(leftLimit, std::max(leftLimit, sunX - shortOfSun - k_strideLength),
                    passVariation(number + 42u));
            };
            float position = startingPoint(firstPass);
            double elapsed = 0;
            for (std::size_t index = 0; index < passes.size(); ++index)
            {
                const bool rightward = (index & 1u) == 0;
                const float direction = rightward ? 1.0f : -1.0f;
                // She can turn before reaching the sun, provided she has room to take a full stride.
                const float near = std::max(direction * position + k_strideLength, direction * sunX - shortOfSun);
                const float far = rightward ? rightLimit : -leftLimit;
                const std::uint32_t number = firstPass + static_cast<std::uint32_t>(index);
                const float target = index + 1 == passes.size() ? -startingPoint(firstPass + passCount)
                    : std::lerp(near, far, passVariation(number + 43u));
                WirePass& pass = passes[index];
                pass = walkingPass(number, direction * position, target);
                elapsed += pass.walkSeconds + k_pivotSeconds;
                pass.endTime = elapsed;
                position = direction * target;
            }
            // Whole scene cycles let the clock seek directly to a fresh set of passes in either direction.
            if (cyclesPerBlock == 0)
            {
                cyclesPerBlock = std::llround(elapsed / k_sceneSeconds);
            }
        }

        void draw(const SceneFrame& figure, const WireSpan& wire, const double cycleInBlock, const float angle, const HighWireTheme theme) const
        {
            const double elapsed = cycleInBlock / static_cast<double>(cyclesPerBlock) * passes.back().endTime;
            const auto pass = std::ranges::upper_bound(passes, elapsed, {}, &WirePass::endTime);
            const float seconds = static_cast<float>(elapsed - (pass == passes.begin() ? 0 : std::prev(pass)->endTime));
            const float direction = (std::distance(passes.begin(), pass) & 1) == 0 ? 1.0f : -1.0f;
            drawWalker(figure, wire, *pass, pass->poseAt(seconds), seconds, angle, direction, theme);
        }
    };

    void HighWireScene::drawIcon(Canvas& canvas, const FloatRect& bounds) const
    {
        drawRooftopsIcon(canvas, bounds);
    }

    SceneReadoutColors HighWireScene::readoutColors() const
    {
        const std::span<const SceneReadoutColors> colors = m_theme == HighWireTheme::Night ? k_nightCameraColors : k_cameraColors;
        return colors[m_splitView ? 0 : static_cast<std::size_t>(m_cameraPosition)];
    }

    bool HighWireScene::wearLocalTheme(const std::wstring_view name)
    {
        const auto theme = std::ranges::find(k_themes, name);
        if (theme == k_themes.end())
        {
            return false;
        }
        setCityTheme(static_cast<HighWireTheme>(theme - k_themes.begin()));
        return true;
    }

    template<typename Visit>
    void HighWireScene::forEachCamera(const FloatRect& bounds, Visit&& visit)
    {
        if (bounds.empty())
            return;
        if (m_splitView)
        {
            const float middle = std::midpoint(bounds.top, bounds.bottom);
            visit(m_rooftops, FloatRect{ bounds.left, bounds.top, bounds.right, middle });
            visit(m_street, FloatRect{ bounds.left, middle, bounds.right, bounds.bottom });
            return;
        }
        if (m_cameraProgress < 1 || m_cameraPosition == CameraPosition::Rooftops)
        {
            visit(m_rooftops, bounds);
        }
        if (m_cameraProgress > 0 || m_cameraPosition == CameraPosition::TheAvenue)
        {
            visit(m_street, bounds);
        }
    }

    void HighWireScene::prepare(const SceneParams& params)
    {
        forEachCamera(params.bounds, [&](CityLayers& city, const FloatRect& viewport) {
            SceneParams cityParams = params;
            cityParams.bounds = cameraBounds(viewport);
            city.sky.prepare(cityParams);
            for (SceneLayer& buildings : city.buildings)
            {
                buildings.prepare(cityParams);
            }
            city.bridgeFacades.prepare(cityParams);
            if (params.backend == BackendType::Direct2D)
            {
                if (!city.gpuPavement)
                {
                    city.gpuPavement.emplace(cityLayer<drawPavement>(city.position, m_theme, 0.5f));
                }
                city.gpuPavement->prepare(cityParams);
            }
            else
            {
                city.gpuPavement.reset();
            }
        });
    }

    void HighWireScene::draw(Canvas& canvas, const FloatRect& bounds, const SceneTime time)
    {
        if (bounds.empty())
        {
            return;
        }
        const auto now = std::chrono::steady_clock::now();
        if (m_lastCameraFrame && !m_warmCameraLayers && !m_splitView)
        {
            advanceCameraBlend(std::chrono::duration<float>(now - *m_lastCameraFrame).count());
        }
        const float blend = smoothStep(0, .98f, m_cameraProgress);
        if (m_warmCameraLayers && canvas.backend()->type() == BackendType::Direct2D)
        {
            // Prime the detailed rooftops at their widest crop before timing the camera move.
            drawCamera(m_rooftops, canvas, bounds, time, .42f);
        }
        forEachCamera(bounds, [&](CityLayers& city, const FloatRect& viewport) {
            const bool street = city.position == CameraPosition::TheAvenue;
            const bool hidden = !m_splitView && (street ? blend == 0 : blend == 1);
            if (hidden && !m_warmCameraLayers)
            {
                return;
            }
            const float opacity = street && !m_splitView ? blend : 1.0f;
            const float cropProgress = !street && !m_splitView && !hidden ? blend : 0.0f;
            const ScopedCanvasOpacity layer{ canvas, opacity };
            drawCamera(city, canvas, viewport, time, cropProgress);
        });
        // The first draw can build both cameras' device bitmaps before the dissolve starts.
        m_lastCameraFrame = m_warmCameraLayers ? std::chrono::steady_clock::now() : now;
        m_warmCameraLayers = false;
    }

    void HighWireScene::advanceCameraBlend(const float seconds)
    {
        const float destination = m_cameraPosition == CameraPosition::TheAvenue ? 1.0f : 0.0f;
        if (m_cameraProgress == destination && m_blendVelocity == 0)
        {
            return;
        }
        // Critical damping carries the visible blend and its velocity through a reversal.
        constexpr float k_responseRate{ 9.6f };
        const float offset = m_cameraProgress - destination;
        const float slope = m_blendVelocity + k_responseRate * offset;
        const float decay = std::exp(-k_responseRate * seconds);
        m_cameraProgress = std::clamp(destination + (offset + slope * seconds) * decay, 0.0f, 1.0f);
        m_blendVelocity = (m_blendVelocity - k_responseRate * slope * seconds) * decay;
        if (std::abs(m_cameraProgress - destination) < .0001f && std::abs(m_blendVelocity) < .001f)
        {
            settleCameraBlend();
        }
    }

    void HighWireScene::drawCamera(CityLayers& city, Canvas& canvas, const FloatRect& bounds, const SceneTime time,
        const float cropProgress)
    {
        const float cycle = fractionalPart(time.cycleTime);
        const SceneFrame view = SceneFrame::FromBounds(canvas, cameraBounds(bounds));
        const CameraPose camera = cameraPose(bounds, cycle, m_cameraSway);
        const FloatPoint center{ view.width * .5f, view.height * .5f };
        SceneFrame frame = view.within(Matrix3x2::Translation(center + camera.aim)
            * Matrix3x2::Rotation(camera.roll) * Matrix3x2::Translation(-center.x, -center.y));
        if (cropProgress > 0)
        {
            const Avenue rooftops = avenueIn(frame, CameraPosition::Rooftops, m_theme);
            const float crossingY = std::lerp(rooftops.horizon, rooftops.height, k_crosswalkMiddle);
            const FloatPoint crosswalk = rooftops.frame.toCanvas.transform({ 0, crossingY });
            const FloatPoint cropCrosswalk = {
                bounds.centerX(),
                bounds.top + .80f * bounds.height()
            };
            constexpr float k_crosswalkZoom{ 3.18f };
            const float zoom = std::pow(k_crosswalkZoom, cropProgress);
            const FloatPoint shift = crosswalk * (1 - zoom) + (cropCrosswalk - crosswalk) * cropProgress;
            frame.toCanvas = Matrix3x2::Translation(shift) * Matrix3x2::Scale(zoom) * frame.toCanvas;
        }
        const FloatPoint citySway = camera.travel * .5f;
        const Avenue street = avenueIn(frame, city.position, m_theme);
        canvas.pushClip(bounds);
        if (m_theme == HighWireTheme::Night)
        {
            drawNightSky(street, cycle);
        }
        city.sky.draw(frame);
        city.buildings.front().draw(frame, citySway * k_horizonParallax);
        const SceneFrame ground = roadFrame(street, citySway);
        const SceneFrame streetLayer = streetLayerFrame(ground, city.position, m_theme);
        if (city.gpuPavement && canvas.backend()->type() == BackendType::Direct2D)
        {
            city.gpuPavement->draw(streetLayer);
        }
        else
        {
            drawStreetDetails(street, ground);
        }
        const SceneTime signal = streetTimeAt(time, k_signalCycleSeconds);
        const float sidewalkCycle = streetTimeAt(time, k_sidewalkCycleSeconds).cycleTime;
        // Keep the same shop doors and walking routes when the camera crops a sidewalk.
        const StreetCrowd crowd = streetCrowd(city.position == CameraPosition::Rooftops
            ? street : avenueIn(frame, CameraPosition::Rooftops, m_theme), signal, sidewalkCycle);
        std::vector<CarLamps> distantLamps;
        drawTraffic(street, ground, signal.cycleTime, crowd.vehicleGreenStart, street.tunnelBackDepth(), k_signalDepth, &distantLamps);
        std::span<const Pedestrian> remainingPeople = crowd.people;
        drawPedestrians(street, ground, remainingPeople, k_tunnelDepth);
        const BridgeShadow projection{ street };
        const float bridgeBase = std::lerp(street.horizon, street.height, k_tunnelDepth);
        const SceneFrame bridge = ground.within(Matrix3x2::Translation(0, bridgeBase)
            * Matrix3x2::Scale(projection.scale));
        const float trainX = std::lerp(-k_bridgeHalfSpan - k_coachCount * k_coachSpacing, k_bridgeHalfSpan,
            fractionalPart(2 * cycle + .44f));
        drawRoadShadow(street, bridge, projection, trainX);
        drawTunnelShade(bridge, street.theme);
        // The deck and tunnel shade the traffic. Their masonry still occludes its emitted light.
        for (const CarLamps& lamps : distantLamps)
        {
            lamps.draw();
        }
        drawRailwayBridge(bridge, trainX, street.theme);
        city.bridgeFacades.draw(streetLayer);
        std::optional<Building> cellTower;
        std::optional<Building> nearerRoof;
        std::optional<Building> antennaBirdRoof;
        std::optional<Building> grayCatRoof;
        std::array sidewalkDepths = k_buildingLayerEdges;
        forEachBuilding(street, k_tunnelDepth, std::numeric_limits<float>::infinity(), [&](const Building& building) {
            // The midpoint selects the facade's layer. Its sidewalk starts at the far end of the wall.
            const float middle = std::midpoint(building.back, building.front);
            const auto nearEdge = std::ranges::upper_bound(k_buildingLayerEdges, middle);
            const std::size_t layer = static_cast<std::size_t>(nearEdge - k_buildingLayerEdges.begin() - 1);
            sidewalkDepths[layer] = std::min(sidewalkDepths[layer], building.back);
            if (building.hasCellTower)
            {
                cellTower = building;
            }
            else if (cellTower && building.side == cellTower->side && building.index == cellTower->index + 1)
            {
                nearerRoof = building;
            }
            else if (building.index == k_antennaBirdBuilding)
            {
                antennaBirdRoof = building;
            }
            else if (building.index == k_grayCatBuilding)
            {
                grayCatRoof = building;
            }
        });
        for (std::size_t layer = 1; layer < city.buildings.size(); ++layer)
        {
            const FloatPoint layerShift = citySway * (k_horizonParallax + street.camera.projectDepth(k_buildingDepths[layer]));
            city.buildings[layer].draw(frame, layerShift);
            if (layer == k_cellTowerLayer + 1)
            {
                constexpr float k_blinkDelaySeconds{ 4 };
                const float eyeOpening = dormerEyeOpening(cycle * k_sceneSeconds);
                const float delayedOpening = dormerEyeOpening(fractionalPart(cycle - k_blinkDelaySeconds / k_sceneSeconds)
                    * k_sceneSeconds);
                if (nearerRoof)
                {
                    drawDormerEyes(street, *nearerRoof, 1, layerShift, eyeOpening);
                    drawDormerEyes(street, *nearerRoof, 0, layerShift, delayedOpening);
                }
                if (antennaBirdRoof)
                {
                    drawDormerEyes(street, *antennaBirdRoof, 1, layerShift, eyeOpening);
                }
                if (grayCatRoof)
                {
                    drawDormerEyes(street, *grayCatRoof, 0, layerShift, delayedOpening);
                }
            }
            const float farDepth = sidewalkDepths[layer];
            const float nearDepth = sidewalkDepths[layer + 1];
            if (farDepth <= k_signalDepth && k_signalDepth < nearDepth)
            {
                drawPedestriansAndLamps(street, ground, remainingPeople, farDepth, k_signalDepth);
                drawCrosswalkGantry(street, ground, signal.cycleTime, crowd.vehicleGreenStart);
                drawPedestriansAndLamps(street, ground, remainingPeople, k_signalDepth, nearDepth);
                drawTraffic(street, ground, signal.cycleTime, crowd.vehicleGreenStart, k_signalDepth, std::numeric_limits<float>::infinity());
            }
            else
            {
                drawPedestriansAndLamps(street, ground, remainingPeople, farDepth, nearDepth);
            }
            if (layer == k_cellTowerLayer && cellTower && nearerRoof)
            {
                drawCellTowerWires(street, citySway, *cellTower, *nearerRoof);
            }
        }
        if (city.position == CameraPosition::TheAvenue)
        {
            canvas.popClip();
            return;
        }
        const Avenue avenue = avenueIn(frame.within(Matrix3x2::Translation(camera.travel * 1.85f)), CameraPosition::Rooftops, m_theme);
        const float figureScale = std::min(avenue.height * 0.00074f, 0.75f);
        constexpr float k_wireCenterHeightFraction{ .395f };
        const FloatPoint leftAnchor = avenue.anchorAt(-1, k_wireCenterHeightFraction);
        const FloatPoint rightAnchor = avenue.anchorAt(1, k_wireCenterHeightFraction);
        const FloatPoint origin = { .5f * (leftAnchor.x + rightAnchor.x), avenue.height * k_wireCenterHeightFraction };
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
        if (!m_wireWalk || m_wireWalk->avenueSize != FloatPoint{ avenue.halfWidth, avenue.height })
        {
            m_wireWalk = std::make_shared<const WireWalk>(avenue, origin.x, figureScale);
        }
        const std::int64_t blockCycles = m_wireWalk->cyclesPerBlock;
        const std::int64_t remainder = time.cyclesPassed % blockCycles;
        const auto block = static_cast<std::uint32_t>(time.cyclesPassed / blockCycles - (remainder < 0 ? 1 : 0));
        if (m_wireWalk->block != block)
        {
            m_wireWalk = std::make_shared<const WireWalk>(avenue, origin.x, figureScale, block, blockCycles);
        }
        const double cycleInBlock = static_cast<double>(remainder < 0 ? remainder + blockCycles : remainder) + cycle;
        m_wireWalk->draw(figure, wire, cycleInBlock, 4 * k_turn * cycle, m_theme);
        canvas.popClip();
    }

    std::span<const SceneChoice> HighWireScene::choices() const
    {
        return k_choices;
    }

    std::span<const SceneReadoutColors> HighWireScene::canvasChoicePanes(const std::size_t choiceIndex) const
    {
        if (m_splitView && choiceIndex == k_cameraPositionChoice)
        {
            return m_theme == HighWireTheme::Night ? k_nightCameraColors : k_cameraColors;
        }
        return {};
    }

    std::size_t HighWireScene::chosenOption(const std::size_t choiceIndex) const
    {
        if (choiceIndex >= k_choices.size())
        {
            noReach("HighWireScene offers no such choice");
        }
        if (choiceIndex == k_themeChoice)
        {
            return static_cast<std::size_t>(m_theme);
        }
        return choiceIndex == k_cameraSwayChoice ? static_cast<std::size_t>(m_cameraSway)
            : static_cast<std::size_t>(m_cameraPosition);
    }

    void HighWireScene::chooseOption(const std::size_t choiceIndex, const std::size_t option)
    {
        if (choiceIndex >= k_choices.size() || option >= k_choices[choiceIndex].options.size())
        {
            noReach("HighWireScene offers no such option");
        }
        if (choiceIndex == k_cameraPositionChoice)
        {
            setCameraPosition(static_cast<CameraPosition>(option));
            return;
        }
        if (choiceIndex == k_themeChoice)
        {
            m_savedTheme = static_cast<HighWireTheme>(option);
            setCityTheme(m_savedTheme);
            return;
        }
        m_cameraSway = static_cast<CameraSway>(option);
    }

    void HighWireScene::setCityTheme(const HighWireTheme theme)
    {
        if (m_theme != theme)
        {
            m_theme = theme;
            m_rooftops = CityLayers{ CameraPosition::Rooftops, theme };
            m_street = CityLayers{ CameraPosition::TheAvenue, theme };
        }
    }

    void HighWireScene::setCameraPosition(const CameraPosition position)
    {
        if (m_cameraPosition == position && !m_splitView)
        {
            return;
        }
        m_cameraPosition = position;
        if (m_splitView || !m_lastCameraFrame)
        {
            settleCameraBlend();
        }
        else
        {
            m_warmCameraLayers = m_blendVelocity == 0;
            m_lastCameraFrame = std::chrono::steady_clock::now();
        }
        m_splitView = false;
    }

    void HighWireScene::settleCameraBlend()
    {
        m_cameraProgress = m_cameraPosition == CameraPosition::TheAvenue ? 1.0f : 0.0f;
        m_blendVelocity = 0;
        m_warmCameraLayers = false;
    }

    std::span<const std::wstring_view> HighWireScene::switches() const
    {
        return k_switches;
    }

    std::wstring_view HighWireScene::switchTooltip(const std::size_t index) const
    {
        if (index != k_splitViewSwitch)
            noReach("HighWireScene offers no such switch");
        return L"She above them";
    }

    bool HighWireScene::showsSwitchOnCanvas(const std::size_t index) const
    {
        return index == k_splitViewSwitch;
    }

    bool HighWireScene::isSwitchOn(const std::size_t index) const
    {
        if (index != k_splitViewSwitch)
            noReach("HighWireScene offers no such switch");
        return m_splitView;
    }

    void HighWireScene::setSwitch(const std::size_t index, const bool on)
    {
        if (index != k_splitViewSwitch)
            noReach("HighWireScene offers no such switch");
        if (m_splitView != on)
        {
            m_splitView = on;
            settleCameraBlend();
        }
    }

    void HighWireScene::storeView(Dom::Section& view) const
    {
        (view / k_themeNode).set(m_savedTheme);
        (view / k_cameraSwayNode).set(m_cameraSway);
        (view / k_cameraPositionNode).set(m_cameraPosition);
        (view / k_splitViewNode).set(m_splitView);
    }

    void HighWireScene::restoreView(const Dom::Section& view)
    {
        m_savedTheme = (view / k_themeNode).get<HighWireTheme>();
        setCityTheme(m_savedTheme);
        m_cameraSway = (view / k_cameraSwayNode).get<CameraSway>();
        m_cameraPosition = (view / k_cameraPositionNode).get<CameraPosition>();
        m_splitView = (view / k_splitViewNode).get<bool>();
        settleCameraBlend();
        m_lastCameraFrame.reset();
    }

    Dom::Dt::Section HighWireScene::viewSchema()
    {
        return Dom::Dt::Section{
            k_name,
            Dom::Dt::Value{ k_cameraSwayNode, k_defaultCameraSway },
            Dom::Dt::Value{ k_cameraPositionNode, CameraPosition::Rooftops },
            Dom::Dt::Value{ k_splitViewNode, false },
            Dom::Dt::Value{ k_themeNode, HighWireTheme::Sunset }
        };
    }
}
