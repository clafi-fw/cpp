export module ClaFi.PathArt.HighWire.Avenue;

import ClaFi.PathArt.SceneHelpers;
import ClaFi.PathArt.Themes;
import ClaFi.PathArt.Types;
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

    export using HighWireTheme = Themes::City::Theme;
    export using CityMaterials = Themes::City::Materials;
    export using CitySky = Themes::City::Sky;
    export using CityLighting = Themes::City::Lighting;
    export using StreetLighting = Themes::City::StreetLighting;
    export using VehicleLighting = Themes::City::VehicleLighting;
    export using WindowPalette = Themes::City::Windows;
    export inline constexpr auto k_cityThemeCount = Themes::City::k_palettes.size();

    export constexpr const Themes::City::Palette& cityTheme(const HighWireTheme theme)
    {
        return Themes::City::k_palettes[static_cast<std::size_t>(theme)];
    }

    export constexpr const CityLighting& cityLighting(const HighWireTheme theme)
    {
        return cityTheme(theme).lighting;
    }

    export constexpr const SceneTheme& cityPalette(const HighWireTheme theme)
    {
        return cityTheme(theme).scene;
    }

    export constexpr const CitySky& skyColors(const HighWireTheme theme)
    {
        return cityTheme(theme).sky;
    }

    export constexpr bool isMoonlit(const HighWireTheme theme)
    {
        return cityPalette(theme).hasStars > 0;
    }

    export constexpr float lampExposure(const HighWireTheme theme)
    {
        return cityLighting(theme).street.lampExposure;
    }

    // The street and its reflections share the tints computed for each literal at compile time.
    export struct CitySwatch
    {
        consteval CitySwatch(ColorAsUint value);

        std::array<Color, Themes::City::k_materials.size()> colors{};
    };

    consteval CitySwatch::CitySwatch(const ColorAsUint value)
    {
        for (std::size_t i = 0; i < colors.size(); ++i)
        {
            colors[i] = Themes::City::k_materials[i].tint(value);
        }
    }

    export struct CityColors
    {
        HighWireTheme theme{};

        [[nodiscard]] constexpr const CityMaterials& materials() const;
        [[nodiscard]] constexpr Color operator()(const CitySwatch& swatch) const;
        [[nodiscard]] constexpr Color sign(const CitySwatch& swatch) const;
        [[nodiscard]] Color emission(Color color) const;
    };

    constexpr const CityMaterials& CityColors::materials() const
    {
        return cityTheme(theme).materials();
    }

    constexpr Color CityColors::operator()(const CitySwatch& swatch) const
    {
        return swatch.colors[static_cast<std::size_t>(cityTheme(theme).materialStyle)];
    }

    constexpr Color CityColors::sign(const CitySwatch& swatch) const
    {
        return cityLighting(theme).signTint.apply((*this)(swatch));
    }

    export constexpr float vehiclePaintShare(const HighWireTheme theme)
    {
        return cityLighting(theme).vehicle.paintShare;
    }

    // Scene layers store function pointers. Bind the palette to each drawing at compile time.
    export template<typename Make>
    constexpr auto cityThemeTable(Make make)
    {
        return [&]<std::size_t... indices>(std::index_sequence<indices...>) {
            return std::array{ make.template operator()<static_cast<HighWireTheme>(indices)>()... };
        }(std::make_index_sequence<k_cityThemeCount>{});
    }

    export inline constexpr float k_viewFraction{ .70f };
    inline constexpr float k_avenueHeight{ 670 };
    inline constexpr float k_rooftopHorizonShare{ .645f };
    export inline constexpr float k_sunRadius{ 38 };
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

    export inline constexpr float k_cameraTravelScale{ .65f };
    export inline constexpr float k_cityParallax{ .5f };
    export inline constexpr float k_horizonParallax{ 0.36f };
    export inline constexpr float k_tunnelDepth{ k_buildingLayerEdges[1] };
    inline constexpr float k_bendStartDepth{ .52f };
    inline constexpr float k_tunnelOffset{ -.15f }; // in road half-widths

    export inline constexpr float k_buildingOffset{ 1.30f }; // in road half-widths
    export inline constexpr int k_shopFacadeFloors{ 2 };
    export inline constexpr float k_shopWindowHeadInset{ .28f };
    export inline constexpr float k_facadeBandHeight{ .10f };
    inline constexpr float k_windowPitch{ .90f };
    export inline constexpr float k_windowHeightInStories{ .51f };
    export inline constexpr float k_shopDoorStart{ .39f };
    export inline constexpr float k_shopDoorEnd{ .54f };
    export inline constexpr float k_shopDoorCenter{ std::midpoint(k_shopDoorStart, k_shopDoorEnd) };
    export inline constexpr float k_shopSignProjection{ 13 };
    export inline constexpr float k_shopSignHalfWidth{ 9 };
    export inline constexpr float k_shopTubeGlowReach{ 6.5f };
    export inline constexpr float k_shopSignOverhang = k_shopSignProjection + k_shopSignHalfWidth + k_shopTubeGlowReach;

    // The share of a building's rooms that are lit, on average.
    export inline constexpr float k_litWindowShare{ .35f };
    export inline constexpr std::array k_roomIntensities{ .4f, .7f, 1.0f };

    export constexpr std::size_t roomIntensityIndex(const float choice)
    {
        if (choice < .50f)
            return 0;
        return choice < .80f ? 1 : 2;
    }

    // A lit window's halo, as a share of the window's shorter side.
    export inline constexpr float k_windowGlowShare{ .26f };
    export inline constexpr float k_windowGlowOpacity{ .50f };
    export inline constexpr float k_shopWindowGlowOpacity{ .30f };
    export inline constexpr float k_atticHeight{ 9 };
    export inline constexpr float k_atticSetback{ 5 };
    export inline constexpr float k_chimneyHeight{ 17 };
    inline constexpr float k_tvAntennaHalfSpan{ 15 };
    export inline constexpr float k_cellTowerHeight{ 67 };
    export inline constexpr int k_westCellTowerBuilding{ 6 };
    inline constexpr int k_openLot{ k_westCellTowerBuilding + 1 };
    export inline constexpr int k_loungingCatBuilding{ k_openLot + 1 };
    inline constexpr int k_leftCafeBuilding{ 4 };
    export inline constexpr int k_rightCafeBuilding{ 68 };
    inline constexpr int k_opticianRooftopBuilding{ 63 };
    export inline constexpr int k_iceCreamRooftopBuilding{ 66 };
    export inline constexpr int k_petShopRooftopBuilding{ 65 };
    export inline constexpr float k_rooftopSignHeight{ 50 };
    export inline constexpr float k_rooftopTubeGlowReach{ 9.5f };
    export inline constexpr int k_nearOpticianBuilding{ k_rightCafeBuilding - 1 };
    export inline constexpr int k_grayCatBuilding{ 69 };
    inline constexpr int k_lastLeftBuilding{ k_loungingCatBuilding };
    inline constexpr int k_lastRightBuilding{ k_grayCatBuilding };
    inline constexpr float k_lotScale{ 1.045f };
    export inline constexpr float k_dormerHalfWidth{ 4 };
    export inline constexpr float k_tunnelDarkY{ -36 };

    // Where the tunnel's shade stops being solid, as a share of the tunnel's depth.
    export inline constexpr float k_tunnelShadeSolidShare{ .36f };

    export constexpr float avenueShadeAtDepth(const float depth, const float distantShade = 0.0f)
    {
        return std::lerp(distantShade, .57f, smoothStep(.16f, .50f, depth));
    }

    // A sign and its reflection share the paths, colors and relative widths of the tubes.
    export struct NeonTube
    {
        PixelPath path;
        Color emission;
        float widthScale{ 1 };
    };

    export using NeonTubes = std::vector<NeonTube>;

    // Sum the sources in linear RGB before mapping the highlights to the display.
    export struct LinearLight
    {
        float red{}, green{}, blue{};

        [[nodiscard]] static LinearLight From(Color color, float intensity = 1);
        [[nodiscard]] constexpr LinearLight operator+(const LinearLight other) const
        {
            return { red + other.red, green + other.green, blue + other.blue };
        }

        [[nodiscard]] Color displayColor() const;
    };

    export Color addLight(Color base, LinearLight light);

    export struct AtmosphericHaze
    {
        Color air;
        float amount;
        CityColors colors;

        [[nodiscard]] constexpr Color operator()(Color color) const;
        [[nodiscard]] constexpr Color reflective(Color color) const;
        [[nodiscard]] LinearLight scatteredLight(float exposure = 1) const;
        [[nodiscard]] Color glowing(Color color) const;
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

    export constexpr Color ambientColor(const HighWireTheme theme, const Color color)
    {
        return cityTheme(theme).ambient.apply(color);
    }

    export constexpr Color streetReflectionTint(const HighWireTheme theme)
    {
        const CityColors colors = { theme };
        return ambientColor(theme, colors(0xFF242338));
    }

    export struct Avenue
    {
        SceneFrame frame;
        HighWireTheme theme;
        FloatRect sceneryBounds;
        float halfWidth;
        float layoutWidth;
        float height;
        float horizon;
        float roadHalfWidth;
        float scale;
        float walkHalfWidth{ halfWidth };

        [[nodiscard]] FloatPoint anchorAt(int side, float centerHeightFraction) const;
        [[nodiscard]] float westSkylineOffset() const;
        [[nodiscard]] SceneFrame uprightAt(const SceneFrame& ground, FloatPoint base, float size) const;
        [[nodiscard]] float tunnelBackDepth() const;
        [[nodiscard]] float depthFractionPerRoadUnit() const;
        [[nodiscard]] constexpr float roadCenterX(float depth) const;
        [[nodiscard]] constexpr FloatPoint roadPoint(float depth, float offset, float elevation = 0) const;
        [[nodiscard]] float laneScale(float depth) const;
        [[nodiscard]] FloatPoint lanePoint(float depth, float offset) const;
        void addRoadStrip(PixelPath& path, float start, float end, FloatPoint inner, FloatPoint outer) const;
        void addAsphalt(PixelPath& path) const;
        [[nodiscard]] constexpr AtmosphericHaze streetHaze(float depth) const;
        [[nodiscard]] LinearGradient pavementGradient(const auto& colorAt) const;
        [[nodiscard]] LinearGradient pavementGradient(Color farColor, Color nearColor) const;
        [[nodiscard]] LinearGradient asphaltGradient() const;
    };

    export struct ProjectedLanePoint
    {
        FloatPoint point;
        float scale;
        float distanceScale;
    };

    export class LaneProjection
    {
    public:
        explicit LaneProjection(const Avenue&, int mirrorSide = 0);
        [[nodiscard]] ProjectedLanePoint at(float depth, float lateral) const;
        void addStrip(PixelPath&, float start, float end, float inner, float outer) const;
    private:
        const Avenue& m_avenue;
        float m_wall;
        float m_wallDistance;
        float m_farCurb;
        float m_farScale;
    };

    export Avenue avenueIn(const SceneFrame& frame, HighWireTheme theme,
        float horizontalCoverage = 1.0f, float sideMargin = k_cameraSideMargin);

    export [[nodiscard]] bool isVisible(const SceneFrame& frame, const FloatRect& bounds);

    export void addQuad(PixelPath& path, FloatPoint a, FloatPoint b, FloatPoint c,
        FloatPoint d);

    export FloatPoint sunPosition(const Avenue&);

    export struct Building
    {
        int side;
        int index;
        float back;
        float front;
        float curb;
        float vanishingX;
        float centerSlope;
        float roof;
        int floors;
        float heightInStories;
        float faceWidth;
        bool hasCellTower;
        bool hasTvAntenna;

        [[nodiscard]] constexpr bool facesSideStreet() const
        {
            return index + 1 == k_openLot;
        }

        [[nodiscard]] constexpr bool isLastInRow() const
        {
            return index == (side < 0 ? k_lastLeftBuilding : k_lastRightBuilding);
        }

        [[nodiscard]] constexpr FloatPoint wallPoint(const Avenue&, float depth, float elevation, float setback = 0.0f) const;
    };

    export constexpr float windowCenter(const int index, const int count)
    {
        return std::lerp(count * .5f, index + .5f, k_windowPitch);
    }

    export constexpr float windowSillInStories(const int floor, const int upperFloors)
    {
        return windowCenter(floor, upperFloors) + .5f * k_windowHeightInStories;
    }

    export constexpr float facadeBandBottomInStories(const int floor, const int upperFloors)
    {
        const float sill = windowSillInStories(floor, upperFloors);
        const float nextLintel = floor + 1 < upperFloors ? sill + k_windowPitch - k_windowHeightInStories
            : upperFloors + k_shopWindowHeadInset;
        return std::midpoint(sill, nextLintel) + .5f * k_facadeBandHeight;
    }

    constexpr float roofOffset(const Building& lot, const float ground)
    {
        const float story = (ground - lot.roof) / lot.floors;
        return (lot.floors - lot.heightInStories) * story;
    }

    export constexpr bool hasCafeNeon(const int index)
    {
        return index == k_leftCafeBuilding || index == k_rightCafeBuilding;
    }

    export constexpr bool hasRooftopNeon(const int index)
    {
        return hasCafeNeon(index) || index == k_opticianRooftopBuilding
            || index == k_iceCreamRooftopBuilding || index == k_petShopRooftopBuilding;
    }

    [[nodiscard]] std::span<const Building> buildingRow(int side);
    export [[nodiscard]] std::pair<float, float> sideStreetWallDepths();

    export constexpr float tvAntennaHeight(const int buildingIndex)
    {
        return buildingIndex == k_rightCafeBuilding ? 48.0f : 28.0f;
    }

    constexpr Color AtmosphericHaze::operator()(const Color color) const
    {
        return Color::between(color, air, amount).withAlpha(color.alpha);
    }

    constexpr Color AtmosphericHaze::reflective(const Color color) const
    {
        constexpr float k_reflectorHazeShare{ .10f };
        return Color::between(color, air, amount * k_reflectorHazeShare).withAlpha(color.alpha);
    }

    constexpr float Avenue::roadCenterX(const float depth) const
    {
        const float turn = std::max(0.0f, k_bendStartDepth - depth) / (k_bendStartDepth - k_tunnelDepth);
        return roadHalfWidth * k_tunnelOffset * turn * turn;
    }

    constexpr FloatPoint Avenue::roadPoint(const float depth, const float offset, const float elevation) const
    {
        return {
            roadCenterX(depth) + offset * depth,
            std::lerp(horizon, height - elevation, depth)
        };
    }

    // At a given distance the same share of every surface color gives way to the air.
    constexpr AtmosphericHaze Avenue::streetHaze(const float depth) const
    {
        const auto& palette = cityTheme(theme);
        constexpr float k_nearPlaneDistance{ .20f };
        const float distance = depth > 0 ? std::max(1 / depth, k_nearPlaneDistance)
            : std::numeric_limits<float>::infinity();
        const float amount = 1 - palette.halfContrastDistance / (palette.halfContrastDistance + distance);
        return { palette.streetAir, amount, { theme } };
    }

    LinearGradient Avenue::pavementGradient(const auto& colorAt) const
    {
        // The pavement's lighting stays fixed in the street. Beyond its endpoints only haze changes.
        constexpr float k_nearDepth{ .54f };
        const float back = tunnelBackDepth();
        LinearGradient paint = {
            .startPoint = { 0, std::lerp(horizon, height, back) },
            .endPoint = { 0, height }
        };
        constexpr int k_intervals{ 8 };
        paint.stops.reserve(k_intervals + 3);
        paint.stops.push_back({ 0, colorAt(back, 0) });
        for (int step = 0; step <= k_intervals; ++step)
        {
            const float position = static_cast<float>(step) / k_intervals;
            const float depth = std::lerp(k_tunnelDepth, k_nearDepth, position);
            const float stop = (depth - back) / (1 - back);
            paint.stops.push_back({ stop, colorAt(depth, position) });
        }
        paint.stops.push_back({ 1, colorAt(1, 1) });
        return paint;
    }

    constexpr FloatPoint Building::wallPoint(const Avenue& avenue, const float depth, const float elevation, const float setback) const
    {
        return {
            vanishingX + (centerSlope + side * (curb + setback)) * depth,
            avenue.horizon + elevation * depth
        };
    }

    export void forEachBuilding(const Avenue& avenue, const float farDepth, const float nearDepth,
        const auto& visit)
    {
        const float railwayBack = avenue.tunnelBackDepth();
        constexpr float k_railwayFront{ k_tunnelDepth * k_lotScale };
        const float curb = k_buildingOffset * avenue.roadHalfWidth;
        for (const int side : { -1, 1 })
        {
            const float sideLimit = side < 0 ? -avenue.sceneryBounds.left : avenue.sceneryBounds.right;
            const float rowLimit = std::min(sideLimit, avenue.halfWidth);
            for (const Building& lot : buildingRow(side))
            {
                const int index = lot.index;
                const float wallBack = lot.front <= railwayBack ? lot.back : std::max(lot.back, k_railwayFront);
                const float depth = std::midpoint(wallBack, lot.front);
                const float backX = avenue.roadCenterX(wallBack);
                if (depth >= nearDepth || wallBack * avenue.roadHalfWidth + side * backX >= rowLimit)
                {
                    break;
                }
                if (index != k_openLot && depth >= farDepth && wallBack < lot.front)
                {
                    // Projecting signs and rooftop fixtures can enter the frame before the walls.
                    const float fixtureHeight = lot.hasCellTower ? k_atticHeight + k_cellTowerHeight
                        : lot.hasTvAntenna ? k_atticHeight + tvAntennaHeight(index) : k_chimneyHeight;
                    const float rooftopHeight = hasRooftopNeon(index)
                        ? std::max(fixtureHeight, k_rooftopSignHeight + k_rooftopTubeGlowReach) : fixtureHeight;
                    const float overhang = std::max(k_shopSignOverhang,
                        lot.hasTvAntenna ? k_tvAntennaHalfSpan : k_dormerHalfWidth);
                    const float roof = lot.roof + roofOffset(lot, avenue.height - avenue.horizon);
                    if (wallBack * (curb - overhang) + side * backX <= rowLimit
                        && avenue.horizon + wallBack * (roof - rooftopHeight) <= avenue.sceneryBounds.bottom)
                    {
                        Building building = lot;
                        building.roof = roof;
                        building.back = wallBack;
                        building.curb = curb;
                        // The corners follow the curb. Each wall spans the straight line between them.
                        building.centerSlope = (avenue.roadCenterX(lot.front) - backX) / (lot.front - wallBack);
                        building.vanishingX = backX - building.centerSlope * wallBack;
                        visit(std::as_const(building));
                    }
                }
            }
        }
    }
}
