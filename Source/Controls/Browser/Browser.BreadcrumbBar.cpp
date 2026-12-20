module ClaFi.Browser.BreadcrumbBar;

import ClaFi.Browser.PageData;
import ClaFi.Controls.Base.DropdownControlBase;
import ClaFi.Controls.InPlaceEdit;
import ClaFi.Core.Foundation;
import ClaFi.Core.System.UiTypes;

namespace ClaFi::Browser
{
    EditorAccess BreadcrumbItem::editorAccess() const
    {
        // Only the current page can be renamed. Its permissions can change while the bar is open.
        if (!isCurrentPage() || !m_page || !parentAs<BreadcrumbBar>().canRenamePage(*m_page))
            return EditorAccess::None;
        return BreadcrumbItemBase::editorAccess();
    }

    CrumbHit BreadcrumbBar::crumbAt(Control* hit) const
    {
        Control* child = directChildContaining(hit);
        if (!isNotNullAndVisible(child))
            return {};
        const PageData* page = static_cast<BreadcrumbItem*>(child)->m_page;
        return page ? CrumbHit{ child, page } : CrumbHit{};
    }
}
