export module ClaFi.Core.Foundation :TooltipForm;

// A partition rather than a module beside Foundation. Control.cppm says
// `friend class TooltipLabel;`, which declares TooltipLabel attached to
// ClaFi.Core.Foundation - so the class has to be defined in that same module, not in a
// second one that imports it. Nothing outside Foundation names TooltipForm: Tooltip.cpp
// and Form.cpp import it, and both are implementation units of this module.
import :Control;
import :Form;
import :WithTextLayout;
import :Tooltip;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.AppTheme_AnimationSlots;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.System.Animation;
import ClaFi.Core.TextEngine.Layout;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi
{
    export class TooltipWindow;
    export class TooltipForm;
    export class OverTextForm;

    // Holding its own layout rather than sharing the engine's cache. A tooltip over a slider being
    // dragged says something different on every frame of the drag, and a text nothing says twice
    // is a cache entry nothing will ever hit again - see WithTextLayout.
    class TooltipLabel : public WithTextLayout<FormControlBase>
    {
        friend TooltipWindow;
        friend TooltipForm;
        friend OverTextForm;
    public:
        using WithTextLayout::WithTextLayout;
    protected:
        [[nodiscard]] float lineBreakWidth() const override { return m_breakWidth; }
        // The line limit applies at the width the tooltip actually uses.
        ScaledSize measureText(AlignEvent&, ScaledSize maxDimensions, const Text&) override;
        ScaledSize calculateContent(AlignEvent&) override;
        void adjustTextRect(AdjustTextRectEvent&) const override;
        void paintSurface(PaintEvent&) override;
        void paintFrame(PaintEvent&) override;
        void followLink(const LinkSpan&, InputStamp) override;
    private:
        [[nodiscard]] FloatPoint badgePosition() const;
        [[nodiscard]] FloatPoint snapshotInset() const;
    private:
        // The width the words this tooltip repeats were broken at, and zero for a tooltip repeating
        // none - see OverTextForm::setAnswer.
        float m_breakWidth{ 0.0f };
        std::size_t m_maxLines{ Tooltip::k_maxLines };
        Graphics::Bitmap m_snapshot{};
        FloatPoint m_hotspot{};
        Padding m_badgePadding{};
        FloatRect m_badge{};
    };

    // The window a tooltip is shown in. A form builds two. See Control-Foundation#tooltip
    export class TooltipWindow : public Form<TooltipLabel>
    {
        friend Tooltip;
    public:
        explicit TooltipWindow(FormBase& ownerForm, bool linkInput = false);
        ~TooltipWindow() override;
        [[nodiscard]] Control* control() { return m_control; }
        void setControl(Control* control);
        void placeOver(Control&, FloatRect anchorRect);
        void startAlphaAnimation();
        [[nodiscard]] bool stillVisible() const;
        [[nodiscard]] bool hideOnUserInput() const { return m_hideOnUserInput; }
        [[nodiscard]] bool hasLinkInput() const { return !m_linkRects.empty(); }
        [[nodiscard]] bool hasDragPreview() const { return !m_snapshot.empty(); }
        [[nodiscard]] FloatPoint dragHotspot() const;
        void setDragSnapshot(Graphics::Bitmap snapshot, FloatPoint hotspot);
    protected:
        void setBreakWidth(const float value) { content().m_breakWidth = value; }
        void setBalancedWrapStart(std::size_t position) { content().setBalancedWrapStart(position); }
        void setHideOnUserInput(const bool value) { m_hideOnUserInput = value; }
        void updateVisibility() override;
        HitTest wnd_hitTest(PointInForm) override;
        // The control the tooltip is about, which the window goes along with as a popup does.
        [[nodiscard]] const Control* placementTarget() const override { return m_control; }
        // Where the control comes to rest, which is where a tooltip about it is placed.
        [[nodiscard]] FloatRect placementTargetBounds(const Control&) const override;
    private:
        void updateLinkInput();
    private:
        static constexpr ColorByte m_alpha = 255; // a bit of transparency looks good only when bg is blurred
    private:
        bool m_hideOnUserInput{ true };
        Control* m_control{ nullptr };
        std::vector<FloatRect> m_linkRects{};
    };

    // The window a caption and a body are shown in, and the only one the tooltip event reaches.
    export class TooltipForm : public TooltipWindow
    {
        friend Tooltip;
    public:
        explicit TooltipForm(FormBase& ownerForm);
        using TooltipWindow::setControl;
        [[nodiscard]] bool shows(const AdjustTooltipEvent&) const;
        void setControl(Control&, const AdjustTooltipEvent&); // the answer becomes the label's text
    private:
        [[nodiscard]] bool showsText(const Control&, const Text&);
        [[nodiscard]] Text composeText(const AdjustTooltipEvent&) const;
    private:
        TooltipHeader m_header{};
        Text m_body{};
    };

    // The window a control's cut text is repeated in, over it. See Control-Foundation#tooltip
    export class OverTextForm : public TooltipWindow
    {
        friend Tooltip;
    public:
        explicit OverTextForm(FormBase& ownerForm);
        [[nodiscard]] bool shows(const Control&, const OverTextAnswer&);
        void setAnswer(Control&, const OverTextAnswer&);
    };


    //-------------------------------------------------------------------------


    // TooltipLabel

    ScaledSize TooltipLabel::measureText(AlignEvent& event, ScaledSize maxDimensions,
        const Text& text)
    {
        // A tooltip the screen alone bounds runs a long sentence out as one line from the pointer
        // to the edge. The window is then sized to the widest line, so a short tooltip stays short.
        if (m_breakWidth == 0.0f)
            maxDimensions.x = std::min(maxDimensions.x, event.scaleF(Tooltip::k_lineWidth));
        TextLayout& layout = syncedLayout(event.formContext(),
            FloatRect::FromSize(maxDimensions), text);
        maxDimensions.y = std::min(maxDimensions.y, layout.linesHeight(m_maxLines));
        return WithTextLayout<FormControlBase>::measureText(event, maxDimensions, text);
    }

    void TooltipLabel::followLink(const LinkSpan& link, const InputStamp stamp)
    {
        if (FormBase* owner = form().popupTargetForm())
        {
            std::wstring target{ link.value };
            Tooltip::stopAndHide();
            dispatchLink(std::move(target), *owner, stamp);
        }
    }

    // TooltipWindow

    TooltipWindow::TooltipWindow(FormBase& ownerForm, const bool linkInput)
        :
        Form{
            ownerForm.appContext(),
            WindowRole::Tooltip,
            // **The form it stands over, named directly.** Every other popup names the **control**
            // it was opened on and its form is read off that; this one is a member of the form it
            // belongs to and is built with it, before it is about any control at all. Owning the
            // window to that form is what keeps it above that form - a menu's tooltip over the
            // menu - and is why the window carries no always-on-top bit of its own.
            ownerForm,
            linkInput ? ClickTarget::Self : ClickTarget::Parent,
            MouseFocus::Keep,
            Elements::Tooltip
        }
    {
        content().setLinksEnabled(linkInput);
        onAligned(this, &TooltipWindow::updateLinkInput);
        window().setAlpha(0);
        // A tooltip is sized by what is in it, and its text changes under it: the same control
        // answers differently as its state moves, and a control it never left can hand it a
        // longer line than the window it is already showing in. Without this, an alignment lays
        // that line out inside the old bounds and it is cut; with it, every alignment is a
        // placement and the bounds come from the content.
        setAutoFit(AutoFit::Yes);
    }

    void TooltipWindow::placeOver(Control& control, FloatRect anchorRect)
    {
        // Anchor at the end of the glide. See placementTargetBounds.
        anchorRect.offset(-control.viewTravelRemaining());
        setPlacementRect(anchorRect);
    }

    TooltipWindow::~TooltipWindow()
    {
        appContext().animator().stop(this);
    }

    void TooltipWindow::setControl(Control* control)
    {
        m_control = control;
        if (!control)
        {
            // The window is about nothing from here on. The words stay in the label, since the
            // pixels they were laid out for are on screen for the whole of the fade.
            hide();
            m_snapshot = {};
            return;
        }
        content().invalidate();
    }

    void TooltipWindow::startAlphaAnimation()
    {
        const float currentValue = static_cast<float>(window().alpha());
        const float targetValue = static_cast<float>(visible()) * m_alpha;
        appContext().animator().start(this, AnimationSlots::FormAlpha, currentValue, targetValue,
            [this](const AnimateParams& params) {
                window().setAlpha(static_cast<ColorByte>(params.value));
            });
    }

    bool TooltipWindow::stillVisible() const
    {
        return window().alpha();
    }

    HitTest TooltipWindow::wnd_hitTest(const PointInForm point)
    {
        const bool linkHit = std::ranges::any_of(m_linkRects, [point](const FloatRect& rect) {
            return rect.contains(point);
        });
        return linkHit ? HitTest::Client : HitTest::Transparent;
    }

    FloatRect TooltipWindow::placementTargetBounds(const Control& target) const
    {
        // A glide carries the control there without moving the place, so the tooltip stands still.
        FloatRect bounds = target.boundsInForm();
        bounds.offset(-target.viewTravelRemaining());
        return bounds;
    }

    void TooltipWindow::updateLinkInput()
    {
        if (visible() && m_control && !hasDragPreview())
            m_linkRects = content().linkRectsInForm();
        else
            m_linkRects.clear();
        window().setTooltipLinkRects(m_linkRects);
    }

    // TooltipForm

    TooltipForm::TooltipForm(FormBase& ownerForm)
        :
        TooltipWindow{ ownerForm, true }
    {
    }

    bool TooltipForm::shows(const AdjustTooltipEvent& event) const
    {
        return m_maxLines == event.maxLines && m_header == event.header && m_body == event.text;
    }

    bool TooltipForm::showsText(const Control& target, const Text& text)
    {
        if (!visible() || !control() || hasDragPreview() || text.empty())
        {
            return false;
        }
        // A container can answer for the control under the pointer.
        if (!control()->containsNested(target))
        {
            return false;
        }

        const TooltipLabel& label = content();
        const std::wstring_view words = text.plainText();
        const std::wstring_view shown = label.text().plainText();
        std::size_t start = shown.find(words);
        if (words.empty() || start == std::wstring_view::npos)
        {
            return false;
        }
        // A tooltip updated in place may still have the previous answer's bounds.
        wnd_beforePaint();
        // A preview can end before the matching words, or fade its final line.
        const FloatRect bounds = label.textBounds(context(), label.boundsInForm());
        TextLayout& layout = label.syncedLayout(context(), bounds);
        do
        {
            if (layout.isRangeFullyVisible({ start, words.size() }))
            {
                return true;
            }
            start = shown.find(words, start + 1);
        } while (start != std::wstring_view::npos);
        return false;
    }

    void TooltipForm::setControl(Control& control, const AdjustTooltipEvent& event)
    {
        TooltipWindow::setControl(&control);
        // Taken here too - a rect stated equal to the last one records nothing.
        rememberPlacementTarget();
        m_maxLines = event.maxLines;
        m_header = event.header;
        m_body = event.text;
        Text text = composeText(event);
        const std::size_t bodyStart = text.plainText().size() - m_body.plainText().size();
        setBalancedWrapStart(bodyStart);
        content().text() = std::move(text);
        content().m_badgePadding = styleMetrics(indices().tooltip).padding;
        content().setPadding(hasDragPreview() ? Padding{} : content().m_badgePadding);
        content().setWordWrap(WordWrap::Yes);
        setPlacement(hasDragPreview() ? FormPlacement::DragPreview : event.placement);
        setHideOnUserInput(event.hideOnUserInput);
        invalidateAlign();
    }

    // **A tooltip says a caption and a body, and either may stand alone.** The caption and its key
    // are one bold line, the body follows after a short gap - see Control-Foundation#tooltip.
    Text TooltipForm::composeText(const AdjustTooltipEvent& event) const
    {
        if (event.header.empty())
            return event.text;

        Text headerLine{ event.header.caption };
        if (!event.header.shortcut.empty())
        {
            if (!event.header.caption.empty())
                headerLine << L" (";
            headerLine << event.header.shortcut;
            if (!event.header.caption.empty())
                headerLine << L")";
        }

        Text answer;
        answer << BoldText{ std::move(headerLine) };
        if (!event.text.empty())
        {
            answer << L"\n" << VSpace{ Tooltip::k_partSpacing } << L"\n" << event.text;
        }
        return answer;
    }

    // OverTextForm

    OverTextForm::OverTextForm(FormBase& ownerForm)
        :
        TooltipWindow{ ownerForm }
    {
    }

    // **The control's own lines, broken where the control broke them.** The anchor rect is the box
    // that text was drawn in, so the window is sized to the whole of the text instead of to the part
    // that fitted, and its first glyph lands where the drawn text's did - see
    // FormControlBase::textOrigin.
    bool OverTextForm::shows(const Control& target, const OverTextAnswer& answer)
    {
        return control() == &target && content().text() == answer.text
            && answer.format.matches(content().textFormat())
            && content().horizontalTextAnchor() == answer.textAnchor
            && content().wordWrap() == answer.wordWrap
            && content().m_breakWidth == answer.anchorRect.width();
    }

    void OverTextForm::setAnswer(Control& control, const OverTextAnswer& answer)
    {
        setControl(&control);
        // Taken here too - a rect stated equal to the last one records nothing.
        rememberPlacementTarget();
        content().text() = answer.text;
        content().setTextFormat(answer.format);
        setBreakWidth(answer.anchorRect.width());
        content().setWordWrap(answer.wordWrap ? WordWrap::Yes : WordWrap::No);
        content().setHorizontalTextAnchor(answer.textAnchor);
        setPlacement(FormPlacement::OverText);
        invalidateAlign();
    }

}
