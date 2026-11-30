export module MillScene_App.Icon;

import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.System.UiTypes;

namespace MillScene_App
{
    export void drawFullscreenIcon(ClaFi::DrawIconEvent&);
    // The scene, as a picture: a frame around hills and a sun, beside the other line icons.
    export void drawSceneIcon(ClaFi::DrawIconEvent&);
}

namespace MillScene_App::AppIcon
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Graphics;

    // The application's mark, in its own colors: it stands on task bars and title bars alike.
    export void draw(Canvas&, const FloatRect& bounds);
    // The same mark shaped as a DrawIconFunc, so a control can take it as a property.
    export void drawIcon(DrawIconEvent&);
}
