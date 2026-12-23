export module ClaFi.PathArt.HighWire.Avenue;

import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::PathArt::HighWire
{
    using namespace ::ClaFi::Graphics;

    // Scales the camera's drift over the animation cycle.
    export enum class CameraSway
    {
        Off,
        Low,
        Medium,
        High
    };

    export constexpr auto enumNames(CameraSway)
    {
        return std::array<std::wstring_view, 4>{ L"Off", L"Low", L"Medium", L"High" };
    }

    // Both viewpoints follow the same street layout and animation clock.
    export enum class CameraPosition
    {
        Rooftops,
        TheAvenue
    };

    export constexpr auto enumNames(CameraPosition)
    {
        return std::array<std::wstring_view, 2>{ L"She", L"They" };
    }

    // The sky and city lighting share this palette in both viewpoints.
    export enum class HighWireTheme
    {
        Sunset,
        Night
    };

    export constexpr auto enumNames(HighWireTheme)
    {
        return std::array<std::wstring_view, 2>{ L"Sunset", L"Night" };
    }

    export inline constexpr float k_viewFraction{ .70f };
    inline constexpr float k_avenueHeight{ 670 };
    inline constexpr float k_rooftopHorizonShare{ .645f };
    export inline constexpr float k_sunRadius{ 34 };
    export inline constexpr std::array<float, 5> k_buildingDepths{ 0.0f, 0.16f, 0.36f, 0.67f, 1.12f };
    export inline constexpr auto k_buildingLayerEdges = [] {
        std::array<float, k_buildingDepths.size() + 1> edges{};
        for (std::size_t layer = 1; layer < k_buildingDepths.size(); ++layer)
        {
            edges[layer] = std::midpoint(k_buildingDepths[layer - 1], k_buildingDepths[layer]);
        }
        edges.back() = std::numeric_limits<float>::infinity();
        return edges;
    }();

    export inline constexpr float k_horizonParallax{ 0.36f };
    export inline constexpr float k_tunnelDepth{ k_buildingLayerEdges[1] };

    // The street camera's ground band, from the frame's bottom edge to its horizon, in road
    // half-widths.
    export inline constexpr float k_streetGroundBand{ .85f };
    export inline constexpr float k_shopDoorStart{ .39f };
    export inline constexpr float k_shopDoorEnd{ .54f };
    export inline constexpr float k_shopDoorCenter{ std::midpoint(k_shopDoorStart, k_shopDoorEnd) };
    export inline constexpr float k_shopSignProjection{ 13 };

    // A lit window's halo, as a share of the window's shorter side.
    export inline constexpr float k_windowGlowShare{ .26f };
    export inline constexpr float k_windowGlowOpacity{ .50f };
    export inline constexpr float k_shopWindowGlowOpacity{ .30f };
    export inline constexpr float k_atticHeight{ 9 };
    export inline constexpr float k_riverReflection{ .84f };
    export inline constexpr Color k_cityShadow{ 0xFF1D192A };
    export inline constexpr float k_chimneyHeight{ 17 };
    inline constexpr float k_tvAntennaHalfSpan{ 15 };
    export inline constexpr float k_cellTowerHeight{ 75 };
    inline constexpr int k_cellTowerBuilding{ 6 };
    inline constexpr int k_openLot{ k_cellTowerBuilding + 1 };
    export inline constexpr int k_loungingCatBuilding{ k_openLot + 1 };
    inline constexpr int k_leftCafeBuilding{ 4 };
    export inline constexpr int k_rightCafeBuilding{ 68 };
    inline constexpr int k_opticianRooftopBuilding{ 63 };
    export inline constexpr int k_iceCreamRooftopBuilding{ 66 };
    export inline constexpr int k_musicRooftopBuilding{ 65 };
    export inline constexpr float k_rooftopSignHeight{ 50 };
    export inline constexpr int k_antennaBirdBuilding{ k_rightCafeBuilding - 1 };
    export inline constexpr int k_grayCatBuilding{ 69 };
    inline constexpr int k_lastLeftBuilding{ k_loungingCatBuilding };
    inline constexpr int k_lastRightBuilding{ k_grayCatBuilding };
    export inline constexpr float k_dormerHalfWidth{ 4 };
    export inline constexpr float k_tunnelDarkY{ -36 };

    // Where the tunnel's shade stops being solid, as a share of the tunnel's depth.
    export inline constexpr float k_tunnelShadeSolidShare{ .36f };

    export constexpr float avenueShadeAtDepth(const float depth, const float distantShade = 0.0f)
    {
        return std::lerp(distantShade, .57f, smoothStep(.16f, .50f, depth));
    }

    export struct AvenueHaze
    {
        Color air;
        float amount;

        [[nodiscard]] constexpr Color operator()(Color color) const;
        [[nodiscard]] constexpr Color glowing(Color color) const;
    };

    export float maxCameraTravel(FloatPoint size);

    export inline constexpr float k_wideCameraCoverage{ 2.0f };
    export inline constexpr float k_cameraSideMargin{ .15f };
    export FloatRect cameraBounds(const FloatRect& viewport, float sideMargin = k_cameraSideMargin);

    export struct CameraPose
    {
        FloatPoint aim;
        FloatPoint travel;
    };

    export CameraPose cameraPose(const FloatRect& viewport, float cycle, CameraSway sway);

    struct AvenueCamera
    {
        float advance;
        float hazeDistanceScale{ 1 };

        [[nodiscard]] constexpr float distanceTo(float depth) const;
        [[nodiscard]] constexpr float projectDepth(float depth) const;
    };

    export constexpr Color ambientColor(const HighWireTheme theme, const Color color)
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

    export struct Avenue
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
        float walkHalfWidth{ halfWidth };

        [[nodiscard]] FloatPoint anchorAt(int side, float centerHeightFraction) const;
        [[nodiscard]] SceneFrame uprightAt(const SceneFrame& ground, FloatPoint base, float size) const;
        [[nodiscard]] float tunnelBackDepth() const;
        [[nodiscard]] float depthFractionPerRoadUnit() const;
        [[nodiscard]] constexpr AvenueHaze streetHaze(float depth) const;
        [[nodiscard]] LinearGradient pavementGradient(const auto& colorAt) const;
        [[nodiscard]] LinearGradient pavementGradient(Color farColor, Color nearColor) const;
        [[nodiscard]] LinearGradient asphaltGradient() const;
    };

    export Avenue avenueIn(const SceneFrame& frame, CameraPosition position, HighWireTheme theme,
        float horizontalCoverage = 1.0f, float sideMargin = k_cameraSideMargin);

    export void addQuad(PixelPath& path, FloatPoint a, FloatPoint b, FloatPoint c,
        FloatPoint d);

    export FloatPoint sunPosition(const Avenue&);

    export struct ShadowRay
    {
        float reachPerHeight;
        float sideways;
    };

    export ShadowRay shadowRay(const Avenue&, float casterX, FloatPoint sunOffset);

    export struct Building
    {
        int side;
        int index;
        float back;
        float front;
        float curb;
        float roof;
        int floors;
        float faceWidth;
        bool hasCellTower;
        bool hasTvAntenna;

        [[nodiscard]] constexpr bool facesSideStreet() const
        {
            return index + 1 == k_openLot;
        }

        [[nodiscard]] constexpr FloatPoint wallPoint(const Avenue&, float depth, float elevation, float setback = 0.0f) const;
    };

    export constexpr bool hasCafeNeon(const int index)
    {
        return index == k_leftCafeBuilding || index == k_rightCafeBuilding;
    }

    export constexpr bool hasRooftopNeon(const int index)
    {
        return hasCafeNeon(index) || index == k_opticianRooftopBuilding
            || index == k_iceCreamRooftopBuilding || index == k_musicRooftopBuilding;
    }

    float buildingRoofElevation(int index);

    export constexpr float tvAntennaHeight(const int buildingIndex)
    {
        return buildingIndex == k_rightCafeBuilding ? 48.0f : 28.0f;
    }

    constexpr Color AvenueHaze::operator()(const Color color) const
    {
        return Color::between(color, air, amount).withAlpha(color.alpha);
    }

    constexpr Color AvenueHaze::glowing(const Color color) const
    {
        constexpr float k_glowHazeShare{ .10f };
        return Color::between(color, air, amount * k_glowHazeShare).withAlpha(color.alpha);
    }

    constexpr float AvenueCamera::distanceTo(const float depth) const
    {
        if (depth <= 0)
        {
            return std::numeric_limits<float>::infinity();
        }
        // World depth is inverse distance from the original camera.
        constexpr float k_nearPlaneDistance{ .20f };
        return std::max(1 / depth - advance, k_nearPlaneDistance);
    }

    // At a given distance the same share of every surface color gives way to the air.
    constexpr AvenueHaze Avenue::streetHaze(const float depth) const
    {
        constexpr float k_halfContrastDistance{ 7.5f };
        const float distance = camera.distanceTo(depth) * camera.hazeDistanceScale;
        return { ambientColor(theme, 0xFFB78773), 1 - k_halfContrastDistance / (k_halfContrastDistance + distance) };
    }

    constexpr float AvenueCamera::projectDepth(const float depth) const
    {
        if (advance == 0 || depth <= k_tunnelDepth)
        {
            return depth;
        }
        // Only the projection needs to match the fixed backdrop at the tunnel mouth.
        return (1 - advance * k_tunnelDepth) / distanceTo(depth);
    }

    LinearGradient Avenue::pavementGradient(const auto& colorAt) const
    {
        // The pavement's lighting stays fixed in the street. Beyond its endpoints only haze changes.
        constexpr float k_nearDepth{ .54f };
        const float back = tunnelBackDepth();
        const float endDepth = camera.projectDepth(1);
        LinearGradient paint = {
            .startPoint = { 0, std::lerp(horizon, height, back) },
            .endPoint = { 0, std::lerp(horizon, height, endDepth) }
        };
        constexpr int k_intervals{ 8 };
        paint.stops.reserve(k_intervals + 3);
        paint.stops.push_back({ 0, colorAt(back, 0) });
        for (int step = 0; step <= k_intervals; ++step)
        {
            const float position = static_cast<float>(step) / k_intervals;
            const float depth = std::lerp(k_tunnelDepth, k_nearDepth, position);
            const float stop = (camera.projectDepth(depth) - back) / (endDepth - back);
            paint.stops.push_back({ stop, colorAt(depth, position) });
        }
        paint.stops.push_back({ 1, colorAt(1, 1) });
        return paint;
    }

    constexpr FloatPoint Building::wallPoint(const Avenue& avenue, const float depth, const float elevation, const float setback) const
    {
        const float scale = avenue.camera.projectDepth(depth);
        return { side * (curb + setback) * scale, avenue.horizon + elevation * scale };
    }

    export void forEachBuilding(const Avenue& avenue, const float farDepth, const float nearDepth,
        const auto& visit)
    {
        const float railwayBack = avenue.tunnelBackDepth();
        constexpr float k_lotScale{ 1.045f };
        constexpr float k_railwayFront{ k_tunnelDepth * k_lotScale };
        const float curb = 1.30f * avenue.roadHalfWidth;
        for (const int side : { -1, 1 })
        {
            const int lastBuilding = side < 0 ? k_lastLeftBuilding : k_lastRightBuilding;
            const float sideLimit = side < 0 ? -avenue.sceneryBounds.left : avenue.sceneryBounds.right;
            float lotStart = side < 0 ? 0.06f : 0.07f;
            float back = lotStart;
            const float rowLimit = std::min(sideLimit, avenue.halfWidth);
            for (int i = 0; back * avenue.roadHalfWidth < rowLimit; ++i)
            {
                const int index = i + (side + 1) * 31;
                const float front = lotStart * (1.24f + 0.32f * pseudoRandom(index, 3));
                const float wallBack = front <= railwayBack ? back : std::max(back, k_railwayFront);
                const float depth = std::midpoint(wallBack, front);
                if (depth >= nearDepth || index > lastBuilding)
                {
                    break;
                }
                if (index != k_openLot && depth >= farDepth && wallBack < front)
                {
                    const float faceWidth = 125 + 80 * pseudoRandom(index, 11);
                    // Both cameras see the same floors, even when a tall pane stretches the street below the wire.
                    const float roof = buildingRoofElevation(index);
                    constexpr float k_groundElevation = k_avenueHeight * (1 - k_rooftopHorizonShare);
                    const Building building = {
                        .side = side,
                        .index = index,
                        .back = wallBack,
                        .front = front,
                        .curb = curb,
                        .roof = roof - avenue.cameraDrop,
                        .floors = std::max(4, static_cast<int>((k_groundElevation - roof) / 25)),
                        .faceWidth = faceWidth,
                        .hasCellTower = index == k_cellTowerBuilding,
                        .hasTvAntenna = index == k_cellTowerBuilding || index == k_loungingCatBuilding
                            || index == k_grayCatBuilding || pseudoRandom(index, 150) < .40f
                    };
                    // Projecting signs and rooftop fixtures can enter the frame before the walls.
                    const float fixtureHeight = building.hasCellTower ? k_atticHeight + k_cellTowerHeight
                        : building.hasTvAntenna ? k_atticHeight + tvAntennaHeight(index) : k_chimneyHeight;
                    const float rooftopHeight = hasRooftopNeon(index)
                        ? std::max(fixtureHeight, k_rooftopSignHeight) : fixtureHeight;
                    const float overhang = std::max(k_shopSignProjection + 12,
                        building.hasTvAntenna ? k_tvAntennaHalfSpan : k_dormerHalfWidth);
                    const float backScale = avenue.camera.projectDepth(wallBack);
                    if (backScale * (building.curb - overhang) <= rowLimit
                        && avenue.horizon + backScale * (building.roof - rooftopHeight) <= avenue.sceneryBounds.bottom)
                    {
                        visit(building);
                    }
                }
                // Adjoining walls meet at the same corner. The side street keeps its full width.
                lotStart = front * k_lotScale;
                back = index == k_openLot ? lotStart : front;
            }
        }
    }
}
