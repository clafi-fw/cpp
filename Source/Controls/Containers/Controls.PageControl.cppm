export module ClaFi.Controls.PageControl;

import ClaFi.Controls.Base.StackBase;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine;
import ClaFi.Core.System.Scaler;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    // Which pages contribute to the control's size. See Item-Containers#pagesizing
    export enum class PageSizing
    {
        CurrentPage,   // the current page when shown
        AllPages       // maximum width and height across pages the caller has left visible
    };

    // A stack showing one of its pages at a time. See Item-Containers
    export class PageControl : public StackBase
    {
    public:
        using StackBase::StackBase;
        using StackBase::add;
        using StackBase::currentItem;
        using StackBase::setCurrentItem;

        std::wstring_view diagnosticText() const override { return L"PageControl"; }
        // Which pages contribute to this control's size.
        [[nodiscard]] PageSizing pageSizing() const { return m_pageSizing; }
        void setPageSizing(PageSizing);
    protected:
        // No page open. The pages are kept whether or not one shows, so the count cannot say.
        [[nodiscard]] bool isEmpty() const override { return !isNotNullAndShown(currentItem()); }
        void controlAdded(Control&) override;
        void nestedControlDeleted(Control*) override;
        void childVisibilityChanged(Control&) override;
        [[nodiscard]] bool isChildSearchable(const Control&) const override;
        void revealChild(Control&) override;
        bool defaultCanFocusItem(Control&) override;
        void currentItemChanged(CurrentItemChangeEvent&) override;
        void calculateChildren(FormBase&) override;
        ScaledSize calculateContent(AlignEvent&) override;
        void alignContent(AlignEvent&, ScaledPosition, ScaledSize&) override;
    private:
        PageSizing m_pageSizing{ PageSizing::CurrentPage };
        // The scale the inactive pages were last measured at. Unset until they have been, and unset
        // again whenever the set of pages changes - see calculateChildren.
        std::optional<ScaleFactor> m_measuredScale{};
        // The text engine's layout generation they were last measured at.
        std::uint64_t m_measuredGeneration{ 0 };
    };


    //----------------------------------------------------------------------------


    void PageControl::setPageSizing(const PageSizing value)
    {
        if (m_pageSizing == value)
            return;
        m_pageSizing = value;
        m_measuredScale.reset();
        invalidateFormAlign();
    }

    void PageControl::controlAdded(Control& control)
    {
        StackBase::controlAdded(control);
        suppressChild(control, true);
        // A page arriving is a page nobody has measured.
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

    // Transfer focus only when the outgoing page had it.
    void PageControl::currentItemChanged(CurrentItemChangeEvent& event)
    {
        const bool focused = isFocused();
        StackBase::currentItemChanged(event);
        if (event.previousItem)
            suppressChild(*event.previousItem, true);
        if (Control* page = currentItem())
        {
            suppressChild(*page, false);
            if (focused && page->shown())
                FocusNavigator{ form() }.enterShown(*page);
        }
    }

    // AllPages measures inactive pages once per scale and text layout generation. Adding,
    // removing or changing the visibility of a page also clears the cached measurement.
    void PageControl::calculateChildren(FormBase& form)
    {
        StackBase::calculateChildren(form);
        if (m_pageSizing == PageSizing::CurrentPage)
            return;

        const ScaleFactor scale = form.scaler().factor();
        const std::uint64_t generation = Control::textEngine().layoutGeneration();
        if (m_measuredScale == scale && m_measuredGeneration == generation)
            return;

        for (const ControlPtr& page : controls())
            if (page->visible() && !page->shown())
                calculateControl(*page, form);
        m_measuredScale = scale;
        m_measuredGeneration = generation;
    }

    // **The box a page came to, not the floor it can be cut to.** Control::calculate keeps both:
    // the measurement in its scaledSize and the content's floor in composedMinSize, and a floor
    // is what a page survives being squeezed to - a button's text ellipsizes long before its page
    // runs out of room. What this control has to be is the measurement.
    //
    // **Both extents**, under either sizing. Under AllPages that is what keeps turning to another
    // page from resizing what holds this one: the menu is as big as the largest page it can
    // show, whichever it happens to be showing.
    //
    // **The floor is the page's floor**, by the same rule: what the page cannot be cut below, this
    // control cannot be either - a scroll box's bars, a MinSize the page states. Under AllPages
    // it is the largest of them, since any of the pages may be the one showing.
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
        if (isNotNullAndShown(currentItem()))
        {
            alignControl(currentItem(), event, { 0, 0 }, contentDimensions);
            contentDimensions = currentItem()->scaledSize();
        }
    }
}
