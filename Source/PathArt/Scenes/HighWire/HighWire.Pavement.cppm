export module ClaFi.PathArt.HighWire.Pavement;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.Scene;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

namespace ClaFi::PathArt::HighWire
{
    // Ground depth grows linearly from the horizon. The same shear carries each lane and its traffic.
    export SceneFrame roadFrame(const Avenue&, FloatPoint sway);

    export SceneFrame streetLayerFrame(const SceneFrame& ground, HighWireTheme theme,
        float horizontalCoverage = 1.0f, float sideMargin = k_cameraSideMargin);

    export bool overlapsLampPool(float nearDepth, float farDepth);
    export Color lampLitPaint(const Avenue&, float depth, float lateral, Color paint);

    export void drawPaintLighting(const Avenue&, const SceneFrame& ground);

    export struct ReflectedRoadMarks
    {
        Graphics::PixelPath lanes;
        Graphics::PixelPath center;
        Graphics::PixelPath crossing;
    };

    export ReflectedRoadMarks reflectRoadMarks(const Avenue&, int side);
    export void drawReflectedRoadMarks(const Avenue&, const SceneFrame&, const ReflectedRoadMarks&, float reflectance);

    export void drawReflectedRoad(const Avenue&, const SceneFrame& ground, const FloatRect& bounds);

    export void drawStreetDetails(const Avenue&, const SceneFrame& ground);

    export void drawRoadCrew(const Avenue&, const SceneFrame& ground, SceneTime time);
}
