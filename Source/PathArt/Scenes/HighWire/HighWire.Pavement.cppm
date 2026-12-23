export module ClaFi.PathArt.HighWire.Pavement;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.System.UiTypes;

namespace ClaFi::PathArt::HighWire
{
    // Ground depth grows linearly from the horizon. The same shear carries each lane and its traffic.
    export SceneFrame roadFrame(const Avenue&, FloatPoint sway);

    export SceneFrame streetLayerFrame(const SceneFrame& ground, CameraPosition position, HighWireTheme theme,
        float horizontalCoverage = 1.0f, float sideMargin = k_cameraSideMargin);

    export void drawReflectedRoad(const Avenue&, const SceneFrame& ground, const FloatRect& bounds);

    export void drawStreetDetails(const Avenue&, const SceneFrame& ground);
}
