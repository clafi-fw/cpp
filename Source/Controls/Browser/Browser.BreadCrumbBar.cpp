module ClaFi.Browser.BreadCrumbBar;

import ClaFi.Browser.PageData;
import ClaFi.Core.Foundation;

namespace ClaFi::Browser
{
    CrumbHit BreadCrumbBar::crumbAt(Control* hit) const
    {
        Control* child = directChildContaining(hit);
        if (!isNotNullAndVisible(child))
            return {};
        const PageData* page = static_cast<BreadCrumbBarItem*>(child)->m_data;
        return page ? CrumbHit{ child, page } : CrumbHit{};
    }
}
