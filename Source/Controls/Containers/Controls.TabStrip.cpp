module ClaFi.Controls.TabStrip;

import ClaFi.Controls.PageControl;
import ClaFi.Controls.Base.StackBase;
import ClaFi.Controls.Stack;
import ClaFi.Core.Foundation;
import ClaFi.Core.System.Events;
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

    void Tab::setPage(RichControl* page)
    {
        if (m_page == page)
            return;

        RichControl* previous = m_page;
        m_pageConnection = {};
        m_pageChange = {};
        m_pageDestruction = {};
        m_page = page;
        m_actualPageColor.clear();
        m_actualPageRadii = {};

        if (page)
        {
            m_pageDestruction = page->onDestroy([this](DestroyEvent&) {
                m_page = nullptr;
            });
            if (PageControl* pages = PageControl::parentOf(*page))
            {
                m_pageChange = pages->onCurrentItemChange([this, pages](CurrentItemChangeEvent&) {
                    TabStripBase& strip = parent();
                    if (m_page && pages->currentItem() == m_page && strip.pageOf(strip.currentItem()) != m_page)
                        select();
                });
            }
            if (RichControl* surface = visualPage(page))
            {
                m_pageConnection = surface->onPaint([this](PaintEvent& event) {
                    m_actualPageColor = event.surfaceRgb().fullyOpaque();
                    m_actualPageHsl = event.surfaceHsl();
                    m_actualPageTextHsl = event.textHsl();
                    m_actualPageLightness = event.lightness();
                    m_actualPageRadii = event.cornerRadii();
                });
            }
        }

        if (parent().currentItem() == this)
            parent().switchPage(previous, page);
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

    void TabStripBase::currentItemChanged(CurrentItemChangeEvent& event)
    {
        switchPage(pageOf(event.previousItem), pageOf(currentItem()));
        TabStripBaseClass::currentItemChanged(event);
        if (m_overlayHost)
        {
            if (event.previousItem)
                m_overlayHost->removeOverlayControl(*event.previousItem);
            if (currentItem())
                m_overlayHost->addOverlayControl(*currentItem(), ClippingMode::Unbounded);
        }
        if (Control* item = currentItem(); item && item->isHeldInView())
            scrollChildIntoView(*item, item->boundsInParent());
    }

    Control* TabStripBase::pageOf(Control* item) const
    {
        return m_allTabs.contains(item) ? static_cast<Tab*>(item)->page() : nullptr;
    }

    void TabStripBase::switchPage(Control* previous, Control* page)
    {
        if (previous == page)
            return;

        PageControl* pages = page ? PageControl::parentOf(*page) : nullptr;
        if (previous)
        {
            PageControl* previousPages = PageControl::parentOf(*previous);
            if (!previousPages)
                suppressChild(*previous, true);
            else if (previousPages != pages && previousPages->currentItem() == previous)
                previousPages->setCurrentItem(nullptr, ScrollIntoView::No);
        }
        if (!page)
            return;

        if (!pages)
            suppressChild(*page, false);
        else if (pages->currentItem() != page)
            pages->setCurrentItem(page, ScrollIntoView::No);
    }
}
