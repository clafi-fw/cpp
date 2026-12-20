module ClaFi.Browser.BreadcrumbBar;

import ClaFi.Browser.PageData;
import ClaFi.Core.Foundation;

namespace ClaFi::Browser
{
    CrumbHit BreadcrumbBar::crumbAt(Control* hit) const
    {
        Control* child = directChildContaining(hit);
        if (!isNotNullAndVisible(child))
            return {};
        const PageData* page = static_cast<BreadcrumbItem*>(child)->m_page;
        return page ? CrumbHit{ child, page } : CrumbHit{};
    }
}
