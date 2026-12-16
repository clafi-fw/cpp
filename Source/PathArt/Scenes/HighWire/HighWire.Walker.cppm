export module ClaFi.PathArt.HighWire.Walker;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.Scene;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt::HighWire
{
    using namespace ::ClaFi::Graphics;

    export void drawRooftopsIcon(Canvas&, const FloatRect& bounds);

    export struct WireWalk;

    export struct WalkerView
    {
        const Avenue& avenue;
        bool follow;
        float centerX{};
        float zoom{ 1 };
    };

    export struct WalkerCameraPose
    {
        float bodyX; // holds its place through a feint
        float facingX;
    };

    export WalkerCameraPose walkerCameraPoseAt(std::shared_ptr<const WireWalk>& walk, WalkerView, SceneTime, float cycle);
    export WalkerCameraPose walkerCameraPoseAt(std::shared_ptr<const WireWalk>& walk, WalkerView, SceneTime,
        float cycle, bool& inTurnStepTurn);
    // The walker's horizontal position in avenue coordinates at this point in her crossing.
    export float walkerXAt(std::shared_ptr<const WireWalk>& walk, WalkerView, SceneTime, float cycle);
    // The camera target in avenue coordinates, with room ahead on the current crossing.
    export float walkerCameraTargetXAt(std::shared_ptr<const WireWalk>& walk, WalkerView,
        SceneTime, float cycle, float leadDistance);
    // The projected crown and soles, in canvas coordinates.
    export std::pair<float, float> walkerVerticalSpanOnCanvas(std::shared_ptr<const WireWalk>& walk,
        WalkerView, SceneTime, float cycle);
    export void drawWireWalk(std::shared_ptr<const WireWalk>& walk, WalkerView, SceneTime, float cycle);
}
