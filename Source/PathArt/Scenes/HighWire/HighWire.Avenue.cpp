module ClaFi.PathArt.HighWire.Avenue;

import ClaFi.PathArt.HighWire.StreetLayout;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.PathArt.Types;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi::PathArt::HighWire
{
    using namespace ::ClaFi::Graphics;

    constexpr float k_verticalCameraMargin{ .95f };

    LinearLight LinearLight::From(const Color color, const float intensity)
    {
        const auto channel = [intensity](const ColorByte value) {
            const float c = value / 255.0f;
            return intensity * (c <= .04045f ? c / 12.92f : std::pow((c + .055f) / 1.055f, 2.4f));
        };
        return { channel(color.red), channel(color.green), channel(color.blue) };
    }

    Color LinearLight::displayColor() const
    {
        const auto channel = [](float light) {
            constexpr float k_knee{ .72f };
            if (light > k_knee)
            {
                light = 1 - (1 - k_knee) * std::exp((k_knee - light) / (1 - k_knee));
            }
            const float c = light <= .0031308f ? 12.92f * light : 1.055f * std::pow(light, 1 / 2.4f) - .055f;
            return static_cast<ColorByte>(std::lround(255 * c));
        };
        return { channel(red), channel(green), channel(blue) };
    }

    Color addLight(const Color base, const LinearLight light)
    {
        // A highlight already mapped to display white must not dim at the edge of a halo.
        const Color lit = (LinearLight::From(base) + light).displayColor();
        return {
            std::max(base.red, lit.red),
            std::max(base.green, lit.green),
            std::max(base.blue, lit.blue),
            base.alpha
        };
    }

    Color CityColors::emission(const Color color) const
    {
        const float scale = cityLighting(theme).artificialLightScale;
        if (scale == 1)
            return color;
        return LinearLight::From(color, scale).displayColor().withAlpha(color.alpha);
    }

    LinearLight AtmosphericHaze::scatteredLight(const float exposure) const
    {
        return LinearLight::From(air, amount * exposure);
    }

    Color AtmosphericHaze::glowing(const Color color) const
    {
        return addLight(colors.emission(color), scatteredLight());
    }

    float maxCameraTravel(const FloatPoint size)
    {
        return std::midpoint(std::min(.009f * size.x, .018f * size.y), .006f * std::min(size.x, size.y));
    }

    FloatRect cameraBounds(const FloatRect& viewport, const float sideMargin)
    {
        return viewport.inflated(viewport.width() * sideMargin, viewport.height() * k_verticalCameraMargin);
    }

    CameraPose cameraPose(const FloatRect& viewport, const float cycle, const CameraSway sway)
    {
        if (sway == CameraSway::Off)
        {
            return {};
        }
        const float strength = static_cast<float>(sway) / static_cast<float>(CameraSway::High);
        const float phase = k_2Pi * cycle;
        const float width = viewport.width();
        const float height = viewport.height();
        const float shorter = std::min(width, height);
        const float focalLength = 1.25f * shorter * strength;
        constexpr float k_aimAmplitude{ .007f };
        const float yaw = k_aimAmplitude * (.72f * std::sin(3 * phase + .25f) + .28f * std::sin(phase - .55f));
        const float pitch = k_aimAmplitude * (.72f * std::sin(2 * phase - .55f) + .28f * std::sin(3 * phase + .8f));
        const float travel = maxCameraTravel({ width, height }) * (k_cameraTravelScale * strength);
        return {
            { focalLength * std::tan(yaw), focalLength * std::tan(pitch) },
            { travel * (.75f * std::sin(3 * phase) + .25f * std::sin(5 * phase)),
              travel * (.75f * std::sin(2 * phase - .6f) + .25f * std::sin(4 * phase + .4f)) }
        };
    }

    FloatPoint Avenue::anchorAt(const int side, const float centerHeightFraction) const
    {
        const Building& lot = buildingRow(side).back();
        return {
            side * halfWidth,
            height * (centerHeightFraction - .045f) + roofOffset(lot, height - horizon) * lot.front
        };
    }

    float Avenue::westSkylineOffset() const
    {
        const Building& lot = buildingRow(-1)[k_westCellTowerBuilding];
        return roofOffset(lot, height - horizon) * lot.front;
    }

    SceneFrame Avenue::uprightAt(const SceneFrame& ground, const FloatPoint base, const float size) const
    {
        // The ground shifts with depth. A vertical object shares its base's depth from bottom to top.
        const FloatPoint origin = ground.toCanvas.transform(base);
        SceneFrame upright = frame.within(Matrix3x2::Scale(size));
        upright.toCanvas.e = origin.x;
        upright.toCanvas.f = origin.y;
        return upright;
    }

    float Avenue::tunnelBackDepth() const
    {
        const float portalScale = k_tunnelDepth * roadHalfWidth / k_roadHalfWidth;
        return k_tunnelDepth + k_tunnelDarkY * portalScale / (height - horizon);
    }

    float Avenue::depthFractionPerRoadUnit() const
    {
        return roadHalfWidth / (k_roadHalfWidth * (height - horizon));
    }

    float Avenue::laneScale(const float depth) const
    {
        if (depth >= k_bendStartDepth)
        {
            return 1;
        }
        // Bring the lanes together along the bend while the curbs keep their original projection.
        const float back = tunnelBackDepth();
        const float turn = (k_bendStartDepth - std::max(depth, back)) / (k_bendStartDepth - back);
        return 1 - .375f * turn * turn * back / std::max(depth, back);
    }

    FloatPoint Avenue::lanePoint(const float depth, const float offset) const
    {
        return roadPoint(depth, offset * laneScale(depth));
    }

    void addProjectedStrip(PixelPath& path, const float start, const float end,
        const auto inner, const auto outer, const auto& point)
    {
        const float back = std::min(start, end);
        const float front = std::max(start, end);
        const float join = std::clamp(k_bendStartDepth, back, front);
        // The middle of a quadratic Bezier lies halfway between the chord and its control point.
        const auto control = [&](const auto offset) {
            const FloatPoint middle = point(offset, std::midpoint(back, join));
            return middle * 2 - (point(offset, back) + point(offset, join)) * .5f;
        };
        path.moveTo(point(inner, join));
        if (join < front)
        {
            path.lineTo(point(inner, front));
            path.lineTo(point(outer, front));
        }
        path.lineTo(point(outer, join));
        if (back < join)
        {
            path.quadTo(control(outer), point(outer, back));
            path.lineTo(point(inner, back));
            path.quadTo(control(inner), point(inner, join));
        }
        path.close();
    }

    void Avenue::addRoadStrip(PixelPath& path, const float start, const float end,
        const FloatPoint inner, const FloatPoint outer) const
    {
        addProjectedStrip(path, start, end, inner, outer, [&](const FloatPoint offset, const float depth) {
            return roadPoint(depth, offset.x, offset.y);
        });
    }

    void Avenue::addAsphalt(PixelPath& path) const
    {
        const float travel = maxCameraTravel({ 2 * halfWidth, height }) * k_viewFraction;
        const float groundHeight = height - horizon;
        const float bottomDepth = (sceneryBounds.bottom - horizon + travel) / groundHeight;
        const float width = roadHalfWidth * (1 + travel / groundHeight) + travel;
        // The curb and asphalt previews sample different grids. Keep their overlap even at the tunnel.
        const float overlap = 12 / scale;
        addProjectedStrip(path, tunnelBackDepth(), bottomDepth, -1, 1, [&](const int side, const float depth) {
            FloatPoint edge = roadPoint(depth, side * width);
            edge.x += side * overlap;
            return edge;
        });
    }

    LinearGradient Avenue::pavementGradient(const Color farColor, const Color nearColor) const
    {
        const Color far = ambientColor(theme, farColor);
        const Color near = ambientColor(theme, nearColor);
        return pavementGradient([&](const float depth, const float position) {
            return streetHaze(depth)(Color::between(far, near, position));
        });
    }

    LinearGradient Avenue::asphaltGradient() const
    {
        const SceneTheme& palette = cityPalette(theme);
        return pavementGradient(palette.asphaltFar, palette.asphaltNear);
    }

    LaneProjection::LaneProjection(const Avenue& avenue, const int mirrorSide)
        :
        m_avenue{ avenue },
        m_wall{ mirrorSide * k_buildingOffset * avenue.roadHalfWidth },
        m_wallDistance{ std::hypot(avenue.height - avenue.horizon, m_wall) },
        m_farCurb{ 2 * m_wall + mirrorSide * avenue.roadHalfWidth },
        m_farScale{ m_wallDistance / std::hypot(avenue.height - avenue.horizon, m_farCurb) }
    {
    }

    ProjectedLanePoint LaneProjection::at(const float depth, const float lateral) const
    {
        const float laneScale = m_avenue.laneScale(depth);
        const float offset = lateral * laneScale;
        if (m_wall == 0)
        {
            return { m_avenue.roadPoint(depth, offset), depth * laneScale, 1 };
        }
        // A vertical mirror preserves road depth. Measure across the reflected road from the
        // far curb, using the average scale across that span to keep the distant lanes closer.
        const float reflected = 2 * m_wall - offset;
        const float distance = std::hypot(m_avenue.height - m_avenue.horizon, reflected);
        const float ratio = m_wallDistance / distance;
        const float across = std::lerp(m_farCurb, reflected, std::midpoint(m_farScale, ratio));
        return { m_avenue.roadPoint(depth, across), depth * laneScale * ratio, ratio };
    }

    void LaneProjection::addStrip(PixelPath& path, const float start, const float end,
        const float inner, const float outer) const
    {
        addProjectedStrip(path, start, end, inner, outer,
            [&](const float x, const float depth) { return at(depth, x).point; });
    }

    Avenue avenueIn(const SceneFrame& frame, const HighWireTheme theme,
        const float horizontalCoverage, const float sideMargin)
    {
        constexpr float k_rooftopViewTop{ .115f };
        // The layer includes spare scenery on all sides. Compose the avenue in the visible viewport.
        const float viewportWidth = frame.width / (1 + 2 * sideMargin);
        const float viewportHeight = frame.height / (1 + 2 * k_verticalCameraMargin);
        const float coverage = std::max(horizontalCoverage, 1.0f);
        const float viewWidth = viewportWidth / coverage;
        const float scale = std::min(viewWidth / 510, viewportHeight / k_avenueHeight);
        const float width = viewportWidth / scale;
        const float height = viewportHeight / scale;
        const float layoutWidth = viewWidth / scale;
        const float roadHalfWidth = std::min(layoutWidth * .205f, 174.0f);
        const float horizon = height * k_rooftopHorizonShare;
        const float sceneScale = scale / k_viewFraction;
        const float visibleWidth = width * k_viewFraction;
        const FloatRect viewport = FloatRect::FromDimensions({ -.5f * visibleWidth, height * k_rooftopViewTop },
            { visibleWidth, height * k_viewFraction });
        // The wire and skyline extend four road half-widths on either side of the street.
        const float halfWidth = std::min(width * .5f, 4 * roadHalfWidth);
        // Keep the camera's overscan and one extra pixel for sampling the edge of a cached layer.
        const FloatRect sceneryBounds = cameraBounds(viewport, sideMargin).inflated(1 / sceneScale);
        const Matrix3x2 view = Matrix3x2::Translation(viewportWidth * sideMargin, viewportHeight * k_verticalCameraMargin)
            * Matrix3x2::Scale(sceneScale)
            * Matrix3x2::Translation(-viewport.left, -viewport.top);
        return {
            frame.within(view), theme, sceneryBounds, halfWidth, layoutWidth, height, horizon,
            roadHalfWidth, sceneScale, halfWidth / coverage
        };
    }

    bool isVisible(const SceneFrame& frame, const FloatRect& bounds)
    {
        const Matrix3x2& transform = frame.canvas.transform();
        const Matrix3x2 toPixels = transform * frame.toCanvas;
        const FloatPoint center = toPixels.transform(bounds.center());
        const FloatPoint extent = toPixels.transformExtent(bounds.dimensions() * .5f);
        // The root clip is in pixels. A nested clip can be in a different coordinate system.
        const FloatRect clip = transform == Matrix3x2::Identity()
            ? frame.canvas.clipBox() : FloatRect::FromSize(frame.canvas.size().toFloat());
        return clip.inflated(2).intersects(FloatRect::FromCenter(center, extent));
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
        return {
            15,
            avenue.height * cityTheme(avenue.theme).diskHeight + 12
        };
    }

    float buildingRoofElevation(const int index)
    {
        switch (index)
        {
            case k_westCellTowerBuilding:
                return -55.685f;
            case k_loungingCatBuilding:
                return -62.76f;
            case k_iceCreamRooftopBuilding:
                return 5.7352f;
            case k_nearOpticianBuilding:
                return -84.28f;
            case k_rightCafeBuilding:
                return -37.00f;
            case k_grayCatBuilding:
                return -83.90f;
            default:
                return 67 - 183 * pseudoRandom(index, 8.7f);
        }
    }

    template<int firstIndex, int lastIndex>
    std::array<Building, lastIndex - firstIndex + 1> makeBuildingRow(const int side, float lotStart)
    {
        constexpr float k_groundElevation = k_avenueHeight * (1 - k_rooftopHorizonShare);
        constexpr float k_shopHeightToBand = k_shopFacadeFloors - .07f;
        std::array<Building, lastIndex - firstIndex + 1> row{};
        float back = lotStart;
        for (int index = firstIndex; index <= lastIndex; ++index)
        {
            const float front = lotStart * (1.24f + 0.32f * pseudoRandom(index, 3));
            const float roof = buildingRoofElevation(index);
            const int floors = std::max(4, static_cast<int>((k_groundElevation - roof) / 25));
            const int upperFloors = floors - k_shopFacadeFloors;
            // The lowest band meets the shop trim without changing the height of a story.
            const float depthToShopBand = facadeBandBottomInStories(upperFloors - 1, upperFloors);
            row[index - firstIndex] = {
                .side = side,
                .index = index,
                .back = back,
                .front = front,
                .curb = 0,
                .vanishingX = 0,
                .centerSlope = 0,
                .roof = roof,
                .floors = floors,
                .heightInStories = depthToShopBand + k_shopHeightToBand,
                .faceWidth = 125 + 80 * pseudoRandom(index, 11),
                .hasCellTower = index == k_westCellTowerBuilding || index == k_nearOpticianBuilding,
                .hasTvAntenna = index == k_westCellTowerBuilding || index == k_loungingCatBuilding
                    || index == k_grayCatBuilding || pseudoRandom(index, 150) < .40f
            };
            // Adjoining walls meet at the same corner. The side street keeps its full width.
            lotStart = front * k_lotScale;
            back = index == k_openLot ? lotStart : front;
        }
        return row;
    }

    std::span<const Building> buildingRow(const int side)
    {
        // The curb and the cut at the railway depend on the view. The lots stay fixed.
        static const auto s_left = makeBuildingRow<0, k_lastLeftBuilding>(-1, .06f);
        static const auto s_right = makeBuildingRow<62, k_lastRightBuilding>(1, .07f);
        if (side < 0)
        {
            return s_left;
        }
        return s_right;
    }

    std::pair<float, float> sideStreetWallDepths()
    {
        const std::span<const Building> lots = buildingRow(-1);
        return { lots[k_openLot - 1].front, lots[k_openLot + 1].back };
    }
}
