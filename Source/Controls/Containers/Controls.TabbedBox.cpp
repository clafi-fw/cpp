module ClaFi.Controls.TabbedBox;

import ClaFi.Controls.TabStrip;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.PageControl;
import ClaFi.Core.Foundation;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

namespace ClaFi::Controls
{
    TabStripBase& TabbedBox::tabStrip() const
    {
        return m_tabStrip;
    }

    // TabbedBox::PageTabStrip

    Thickness TabbedBox::PageTabStrip::pageBorder() const
    {
        return ownerBox().pageBorder();
    }

    RichControl* TabbedBox::PageTabStrip::visualPage(RichControl* page)
    {
        return static_cast<PageControl*>(page->parent()); // our m_pageControl
    }

    const TabbedBox& TabbedBox::PageTabStrip::ownerBox() const
    {
        switch (tabPlacement())
        {
        case TabPlacement::Top:
        case TabPlacement::Bottom:
            return parentAs<TabbedBox>();
        case TabPlacement::Left:
            return parentAs<ScrollBox>().parentAs<TabbedBox>();
        default: noReach();
        }
    }
}
