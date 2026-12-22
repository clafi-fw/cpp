export module ClaFi.Controls.PageControl;

import ClaFi.Controls.Base.StackBase;
import ClaFi.Core.Foundation;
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
    public:
        std::wstring_view diagnosticText() const override { return L"PageControl"; }
        // Which pages contribute to this control's size.
        [[nodiscard]] PageSizing pageSizing() const { return m_pageSizing; }
        void setPageSizing(PageSizing);
        // The page control that owns this direct child, or null.
        [[nodiscard]] static PageControl* parentOf(Control& child);
    protected:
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
        void paintChildren(PaintEvent&) override;
    private:
        PageSizing m_pageSizing{ PageSizing::CurrentPage };
        std::optional<ScaleFactor> m_measuredScale{};
        std::uint64_t m_measuredGeneration{ 0 };
    };
}
