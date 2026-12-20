module ClaFi.Controls.TabStrip;

import ClaFi.Controls.Base.StackBase;
import ClaFi.Controls.Stack;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

namespace ClaFi::Controls
{
    static Orientation stackOrientationFor(TabPlacement placement)
    {
        switch (placement)
        {
        case TabPlacement::Top:
        case TabPlacement::Bottom:
            return Orientation::Horizontal;
        case TabPlacement::Left:
        case TabPlacement::Right:
            return Orientation::Vertical;
        default:
            noReach();
        }
    }

    TabPlacement TabStripBase::tabPlacement() const
    {
        return m_tabPlacement;
    }

    void TabStripBase::setTabPlacement(TabPlacement placement)
    {
        m_tabPlacement = placement;
        setOrientation(stackOrientationFor(placement));
    }
}
