export module ClaFi.PathArt.RidgeGradient;

import ClaFi.PathArt.Types;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

namespace ClaFi::PathArt
{
    // The air above a ridge thins with height above the ground or water.
    export [[nodiscard]] Graphics::LinearGradient hazedRidge(const SceneTheme& theme, float height,
        float topShare, float groundY, float parallax, Color peak, Color foot);
}
