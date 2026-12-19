export module ClaFi.Icons.ResetIcon;

import ClaFi.Icons.RestartIcon;

import ClaFi.Core.Context.DrawIconEvent;

namespace ClaFi::Icons::ResetIcon
{
    export void draw(DrawIconEvent& event)
    {
        RestartIcon::drawArrow<true>(event);
    }
}
