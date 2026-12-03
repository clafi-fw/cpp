export module ClaFi.PathArt.HighWire.Buildings;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.System.UiTypes;

namespace ClaFi::PathArt::HighWire
{
    export float dormerEyeOpening(float seconds);

    export void drawDormerEyes(const Avenue&, const Building&, int bay,
        FloatPoint layerShift, float opening);

    export void drawBuilding(const Avenue&, const SceneFrame& frame, const Building&);

    export void drawCellTowerWires(const Avenue&, FloatPoint sway, const Building& mast, const Building& nearer);
}
