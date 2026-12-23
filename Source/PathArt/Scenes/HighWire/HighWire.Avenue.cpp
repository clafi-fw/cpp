module ClaFi.PathArt.HighWire.Avenue;

import ClaFi.PathArt.HighWire.StreetLayout;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi::PathArt::HighWire
{
    using namespace ::ClaFi::Graphics;

    // Both panes need scenery beyond the widest lens, including room for camera sway.
    constexpr float k_verticalCameraMargin{ .95f };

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
        const float travel = maxCameraTravel({ width, height }) * (.65f * strength);
        return {
            { focalLength * std::tan(yaw), focalLength * std::tan(pitch) },
            { travel * (.75f * std::sin(3 * phase) + .25f * std::sin(5 * phase)),
              travel * (.75f * std::sin(2 * phase - .6f) + .25f * std::sin(4 * phase + .4f)) }
        };
    }

    FloatPoint Avenue::anchorAt(const int side, const float centerHeightFraction) const
    {
        return { side * halfWidth, height * (centerHeightFraction - .045f) };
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
        const float rooftopGroundHeight = height - horizon + cameraDrop;
        return roadHalfWidth / (k_roadHalfWidth * rooftopGroundHeight);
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
        return pavementGradient(0xFFA98673, 0xFF0E0E18);
    }

    Avenue avenueIn(const SceneFrame& frame, const CameraPosition position, const HighWireTheme theme,
        const float horizontalCoverage, const float sideMargin)
    {
        constexpr float k_rooftopViewTop{ .115f };
        constexpr float k_streetViewCoverage{ 3.4f };
        // The layer includes spare scenery on all sides. Compose the avenue in the visible viewport.
        const float viewportWidth = frame.width / (1 + 2 * sideMargin);
        const float viewportHeight = frame.height / (1 + 2 * k_verticalCameraMargin);
        // Extra scenery on the sides shares the lens and street layout of the single-camera view.
        const float coverage = std::max(horizontalCoverage, 1.0f);
        const float singleWidth = viewportWidth / coverage;
        const float scale = std::min(singleWidth / 510, viewportHeight / k_avenueHeight);
        const float width = viewportWidth / scale;
        const float height = viewportHeight / scale;
        const float layoutWidth = singleWidth / scale;
        const float roadHalfWidth = std::min(layoutWidth * .205f, 174.0f);
        const bool streetView = position == CameraPosition::TheAvenue;
        const float rooftopHorizon = height * k_rooftopHorizonShare;
        const float streetBand = k_streetGroundBand * roadHalfWidth;
        const float horizon = streetView ? height - streetBand : rooftopHorizon;
        const float cameraDrop = horizon - rooftopHorizon;
        const float rooftopScale = scale / k_viewFraction;
        const float cameraScale = streetView
            ? std::min(singleWidth / (1.24f * roadHalfWidth), viewportHeight / (.71f * roadHalfWidth))
            : rooftopScale;
        // The camera position sets the haze. Lens coverage and manual zoom only change the framing.
        const AvenueCamera camera{
            .advance = streetView ? .36f / k_crosswalkMiddle : 0.0f,
            .hazeDistanceScale = rooftopScale / cameraScale
        };
        // Keep both curbs in the street view wherever the crossing lies along the avenue.
        const float crossingDepth = camera.projectDepth(k_crosswalkMiddle);
        const float sceneScale = streetView ? cameraScale / (k_streetViewCoverage * crossingDepth) : cameraScale;
        const float rooftopViewWidth = width * k_viewFraction;
        FloatRect viewport = FloatRect::FromDimensions({ -.5f * rooftopViewWidth, height * k_rooftopViewTop },
            { rooftopViewWidth, height * k_viewFraction });
        if (streetView)
        {
            const FloatPoint viewSize = { viewportWidth / sceneScale, viewportHeight / sceneScale };
            const float crossingY = std::lerp(horizon, height, crossingDepth);
            viewport = FloatRect::FromDimensions({ -.5f * viewSize.x, crossingY - .68f * viewSize.y }, viewSize);
        }
        // The wire and skyline extend four road half-widths on either side of the street.
        const float halfWidth = streetView ? width * .5f : std::min(width * .5f, 4 * roadHalfWidth);
        // Keep the camera's overscan and one extra pixel for sampling the edge of a cached layer.
        const FloatRect sceneryBounds = cameraBounds(viewport, sideMargin).inflated(1 / sceneScale);
        const Matrix3x2 view = Matrix3x2::Translation(viewportWidth * sideMargin, viewportHeight * k_verticalCameraMargin)
            * Matrix3x2::Scale(sceneScale)
            * Matrix3x2::Translation(-viewport.left, -viewport.top);
        return {
            frame.within(view), theme, sceneryBounds, halfWidth, height, horizon, cameraDrop, camera,
            roadHalfWidth, sceneScale, halfWidth / coverage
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

    ShadowRay shadowRay(const Avenue& avenue, const float casterX, const FloatPoint sunOffset)
    {
        const FloatPoint sun = sunPosition(avenue);
        const float sunHeight = avenue.horizon - sun.y;
        const float rayHeight = sunHeight - sunOffset.y;
        return { sunHeight / rayHeight, (sun.x + sunOffset.x - casterX) / rayHeight };
    }

    float buildingRoofElevation(const int index)
    {
        // The low roof between the taller blocks silhouettes the two dormer birds against different backgrounds.
        switch (index)
        {
            case k_cellTowerBuilding:
                return -55.685f;
            case k_loungingCatBuilding:
                return -62.76f;
            case k_antennaBirdBuilding - 1:
                return -84.28f;
            case k_antennaBirdBuilding:
                return -37.00f;
            case k_grayCatBuilding:
                return -83.90f;
            default:
                return 67 - 183 * pseudoRandom(index, 8.7f);
        }
    }
}
