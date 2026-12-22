module ClaFi.Controls.PageControl;

import ClaFi.Controls.Base.StackBase;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Scaler;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    struct GetPageControlEvent : Event
    {
        PageControl* pages{};
    };

    void PageControl::setPageSizing(const PageSizing value)
    {
        if (m_pageSizing == value)
            return;
        m_pageSizing = value;
        m_measuredScale.reset();
        invalidateFormAlign();
    }

    PageControl* PageControl::parentOf(Control& child)
    {
        GetPageControlEvent event{};
        child.emitEvent(event);
        return event.pages;
    }

    void PageControl::controlAdded(Control& control)
    {
        StackBase::controlAdded(control);
        control.connectEvent([this](GetPageControlEvent& event) {
            event.pages = this;
        });
        suppressChild(control, true);
        m_measuredScale.reset();
    }

    void PageControl::nestedControlDeleted(Control* control)
    {
        StackBase::nestedControlDeleted(control);
        m_measuredScale.reset();
    }

    void PageControl::childVisibilityChanged(Control& control)
    {
        StackBase::childVisibilityChanged(control);
        m_measuredScale.reset();
    }

    bool PageControl::isChildSearchable(const Control& child) const
    {
        return &child == currentItem();
    }

    void PageControl::revealChild(Control& child)
    {
        recordCurrentItem(child);
    }

    // A page can be selected even though PageControl is outside the navigation order.
    bool PageControl::defaultCanFocusItem(Control&)
    {
        return true;
    }

    void PageControl::currentItemChanged(CurrentItemChangeEvent& event)
    {
        const bool hadFocus = isFocused();
        StackBase::currentItemChanged(event);
        if (event.previousItem)
            suppressChild(*event.previousItem, true);
        if (Control* page = currentItem())
        {
            suppressChild(*page, false);
            if (hadFocus && page->shown())
                FocusNavigator{ form() }.enterShown(*page);
        }
    }

    void PageControl::calculateChildren(FormBase& form)
    {
        Control* current = currentItem();
        if (isNotNullAndShown(current))
            calculateControl(*current, form);

        if (m_pageSizing == PageSizing::CurrentPage)
            return;

        const ScaleFactor scale = form.scaler().factor();
        const std::uint64_t generation = Control::textEngine().layoutGeneration();
        if (m_measuredScale == scale && m_measuredGeneration == generation)
            return;

        for (const ControlPtr& page : controls())
        {
            if (page.get() != current && page->visible())
                calculateControl(*page, form);
        }
        m_measuredScale = scale;
        m_measuredGeneration = generation;
    }

    ScaledSize PageControl::calculateContent(AlignEvent& event)
    {
        ScaledSize result = StackBase::calculateContent(event);
        if (m_pageSizing == PageSizing::CurrentPage)
        {
            if (const Control* page = currentItem(); Control::isNotNullAndShown(page))
            {
                result = result.componentMax(page->scaledSize());
                event.composedMinSize = page->composedMinSize();
            }
            return result;
        }

        for (const ControlPtr& page : controls())
        {
            if (!page->visible())
                continue;
            result = result.componentMax(page->scaledSize());
            event.composedMinSize = event.composedMinSize.componentMax(page->composedMinSize());
        }
        return result;
    }

    void PageControl::alignContent(AlignEvent& event, ScaledPosition, ScaledSize& contentDimensions)
    {
        if (Control* page = currentItem(); isNotNullAndShown(page))
        {
            alignControl(page, event, { 0, 0 }, contentDimensions);
            contentDimensions = page->scaledSize();
        }
    }

    void PageControl::paintChildren(PaintEvent& event)
    {
        if (Control* page = currentItem())
            event.paintChild(*page);
    }
}
