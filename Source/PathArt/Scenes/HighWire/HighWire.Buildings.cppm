export module ClaFi.PathArt.HighWire.Buildings;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt::HighWire
{
    export float dormerEyeOpening(float seconds);

    export void drawDormerEyes(const Avenue&, const Building&, int bay,
        FloatPoint layerShift, float opening);

    export inline constexpr float k_buildingWindowReflectance{ .64f };

    export struct WindowPalette
    {
        Color warm;
        Color pale;
        std::array<Color, 5> tints;
    };

    export const WindowPalette& windowPalette(HighWireTheme);

    export void drawStreetWindowMask(const Avenue&, const SceneFrame& frame, const Building&);

    export void drawBuilding(const Avenue&, const SceneFrame& frame, const Building&);

    export Color shopStreetPaint(const Avenue&, const Building&);

    export struct WindowProjection
    {
        int buildingSide;
        FloatPoint alongStreet;
        FloatPoint downWall;
        float curvature;
        float reflectance;

        [[nodiscard]] FloatPoint wallAt(const float elevation) const
        {
            return alongStreet + downWall * elevation;
        }

        [[nodiscard]] constexpr FloatPoint curved(const FloatPoint point) const
        {
            return {
                point.x + curvature * point.y * point.y,
                point.y - curvature * point.x * point.x
            };
        }
    };

    export void drawReflectedStreet(const Avenue&, const SceneFrame& wall, const WindowProjection&);

    export void drawReflectedNeon(const Avenue&, const SceneFrame& lights, const WindowProjection&);
}
