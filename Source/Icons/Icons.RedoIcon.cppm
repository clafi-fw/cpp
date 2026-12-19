export module ClaFi.Icons.RedoIcon;

import ClaFi.Icons.UndoIcon;

import ClaFi.Core.Context.DrawIconEvent;

namespace ClaFi::Icons::RedoIcon
{
    export void draw(DrawIconEvent& event)
    {
        UndoIcon::drawArrow<true>(event);
    }

}
