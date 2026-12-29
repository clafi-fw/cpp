export module ClaFi.PathArt.HighWire.Buildings;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.System.UiTypes;

namespace ClaFi::PathArt::HighWire
{
    export float dormerEyeOpening(float seconds);

    export void drawDormerEyes(const Avenue&, const Building&, int bay,
        FloatPoint layerShift, float opening);

    export constexpr float streetWindowReflectance(const HighWireTheme theme, const bool lit)
    {
        if (lit)
        {
            return theme == HighWireTheme::Midday ? .27f : .16f;
        }
        return isMoonlit(theme) ? .64f : .45f;
    }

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
