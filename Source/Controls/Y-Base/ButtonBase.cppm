module;
#include "../Y-Core/System/EventBindings.h"
export module ClaFi.Controls.Base.ButtonBase;

import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.AppTheme_Theme;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::Controls
{

    // A button surface with a caption, an icon and a selection indicator. See Controls-Base
    export class ButtonSurface : public RichControl
    {
    protected:
        template <typename... Args>
        explicit ButtonSurface(const CreateParams&, Args&&... args);
    public:
        ~ButtonSurface() override;
    public:
        // Whether the button shows its selection indicator, and when.
        DECLARE_WRITABLE_PROPERTY(IndicatorVisibility, indicatorVisibility, setIndicatorVisibility, IndicatorVisibility::None)
        // What that indicator is drawn as.
        DECLARE_WRITABLE_PROPERTY(IndicatorStyle, indicatorStyle, setIndicatorStyle, IndicatorStyle::Check)
        // Whether the selection is shown on the button's surface as well.
        DECLARE_WRITABLE_PROPERTY(ShowSelectionOnSurface, showSelectionOnSurface, setShowSelectionOnSurface, ShowSelectionOnSurface::No)
        // Where the indicator sits.
        DECLARE_PROPERTY(IndicatorPlacement, indicatorPlacement, IndicatorPlacement::LeftCenter)
        DECLARE_PROPERTY(IconSize, iconSize, 16.0f) // the icon size in design units
        // How the button lays its icon out against its text.
        DECLARE_PROPERTY(ButtonLayout, buttonLayout, ButtonLayout::TextOnly)
        // The icon at the end of the line. See Controls-Base
        DECLARE_WRITABLE_PROPERTY(EndIcon, endIcon, setEndIcon, EndIcon::None)
    public:
        std::wstring_view diagnosticText() const override { return  L"ButtonSurface"; }
        void setIndicatorVisibility(const IndicatorVisibility value);
        void setIndicatorStyle(const IndicatorStyle value);
        void setShowSelectionOnSurface(const ShowSelectionOnSurface value);
        void setEndIcon(EndIcon);
    protected:
        void applyButtonLayout(ButtonLayout layout, IconSize size, IndicatorPlacement placement);
        void applyOptionalIconLayout(ButtonLayout layout, IconSize size);
        ControlSpan controls() override;
        // The selection indicator, and nullptr while none has been asked for.
        [[nodiscard]] const Control* indicator() const { return m_indicator; }

        void adjustChildMetrics(AdjustMetricsEvent& event) const override;
        void adjustChildPaint(AdjustPaintEvent&) override;
        void paintChildSurface(PaintEvent&) override;
        void paintChildFrame(PaintEvent&) override;
        void adjustPaint(AdjustPaintEvent&) override;
        void paintSurface(PaintEvent&) override;
        // Draws the icon over whatever the surface left behind. It is reachable on its own so
        // that a control painting a surface of its own - a tab draws a silhouette instead of
        // the rounded rect Control paints - can still put an icon on top of it.
        void paintIconLayer(PaintEvent&);
        void paintOwnText(PaintEvent&) override;
        // The text where it is drawn, which on a button showing its icon alone it is not.
        void visitSearchTexts(const SearchTextVisitor&) override;
        virtual FloatRect iconRect(const PaintEvent&) const;
        void adjustTextRect(AdjustTextRectEvent&) const override;
        void adjustText(AdjustTextEvent&) const override;
        [[nodiscard]] float endIconSize() const;
        static void drawEndIcon(DrawIconEvent&, EndIcon);
        [[nodiscard]] virtual bool showsCaption() const;
        void nestedAdjustTooltip(AdjustTooltipEvent&) override;
        ScaledSize measureText(AlignEvent&, ScaledSize maxDimensions, const Text&) override;
        void calculateChildren(FormBase& form) override;
        ScaledSize calculateContent(AlignEvent&) override;
        ScaledSize contentAroundText(AlignEvent&, ScaledSize text) const override;
        void alignContent(AlignEvent&, ScaledPosition, ScaledSize&) override;
        void nestedPressDown(PressDownEvent&) override;
        void nestedPressUp(PressUpEvent&) override;
        void click(ClickEvent&) override;
        void nestedClick(NestedClickEvent&) override;
        void nestedDoubleClick(NestedDoubleClickEvent&) override;
        void nestedControlFocusing(FocusEvent&) override;
        // Registers a child owned by a derived class. It shares one array with the selection
        // indicator, so controls() can hand out both in a single contiguous span. There is room
        // for exactly one - a button is not a container.
        Control& addChild(ControlPtr&&);
    private:
        Control& insertIndicator();
        void applyIndicatorVisibility();
        void injectCtrl(ClickEventBase&);
        // Whether the mouse is over the indicator, which is what tells a press on it apart.
        [[nodiscard]] bool indicatorPointedAt() const;
        void adjustForIndicator(ScaledSpacing spacing, FloatRect& rect) const;
        // Takes the indicator and a left icon off the box the text stands in, with their gaps.
        void adjustForSideParts(ScaledSpacing spacing, float iconWidth, FloatRect& rect) const;
        [[nodiscard]] bool showsIcon() const { return m_buttonLayout != ButtonLayout::TextOnly; }
    private:

        // Both of them depend on text size - making them const is wrong:
        // How large the end icon is drawn, in design units.
        static constexpr float k_endIconSize = 18.0f;
        static constexpr float k_listMarkSize = 12.0f;   // the list mark, which is a chevron
        // The least room left between the caption and the end icon.
        static constexpr float k_endIconGap = 8.0f;

        static constexpr std::size_t k_maxChildren = 2;
        using ChildArray = std::array<ControlPtr, k_maxChildren>;
        // Occupied slots always form a prefix, so controls() never hands out an empty ControlPtr.
        // The indicator holds the first slot because it paints to the left of everything else.
        ChildArray m_children{};
        std::size_t m_childCount{ 0 };
        // Non-owning view into m_children.
        Control* m_indicator{ nullptr };
    };


    //-------------------------------------------------------------------------


    // A button whose owner can change its icon layout. See Controls-Base
    export class ButtonBase : public ButtonSurface
    {
    public:
        template<typename... Args>
        explicit ButtonBase(const CreateParams&, Args&&...);
    public:
        void setButtonLayout(ButtonLayout layout);
        void setIconSize(IconSize);
        void setIndicatorPlacement(IndicatorPlacement);
        template<typename Selected>
        void bindChoiceState(Selected selected, std::function<bool()> enabled = {},
            StatePropagation propagation = StatePropagation::Continue);
        // Binds selection and activation. See Controls-Base#buttonbase-bindchoice
        template<typename Selected, typename Pick>
        void bindChoice(Selected selected, Pick pick, ChoiceBindingOptions options = {});
        void bindAlwaysOnTop(FormBase& target);
    };

    template<typename ...Args>
    ButtonSurface::ButtonSurface(const CreateParams& params, Args&& ...args)
        :
        RichControl{ params, std::forward<Args>(args)... },
        INIT_PROPERTY(indicatorVisibility),
        INIT_PROPERTY(indicatorStyle),
        INIT_PROPERTY(showSelectionOnSurface),
        INIT_PROPERTY(indicatorPlacement),
        INIT_PROPERTY(iconSize),
        INIT_PROPERTY(buttonLayout),
        INIT_PROPERTY(endIcon)
    {
        applyIndicatorVisibility();
    }

    template<typename... Args>
    ButtonBase::ButtonBase(const CreateParams& params, Args&&... args)
        :
        ButtonSurface{ params, std::forward<Args>(args)... }
    {
    }

    template<typename Selected>
    void ButtonBase::bindChoiceState(Selected selected, std::function<bool()> enabled,
        const StatePropagation propagation)
    {
        onGetState([selected = std::move(selected), enabled = std::move(enabled), propagation](GetStateEvent& event) {
            event.state.selected = selected();
            if (enabled)
                event.state.enabled = enabled();
            if (propagation == StatePropagation::Stop)
                event.stopPropagation();
        });
    }

    template<typename Selected, typename Pick>
    void ButtonBase::bindChoice(Selected selected, Pick pick, ChoiceBindingOptions options)
    {
        bindChoiceState(selected, options.enabled, options.propagation);
        const bool pickOnContextClick = options.pickOnContextClick;
        const auto activate = [this, selected = std::move(selected), pick = std::move(pick),
            options = std::move(options)](ClickEventBase& event) {
            const ChoiceRefresh refresh = options.refresh;
            ButtonBase* button = this;
            ScopedEventConnection destroyConnection;
            if (refresh != ChoiceRefresh::Manual)
            {
                destroyConnection = onDestroy([&button](DestroyEvent&) {
                    button = nullptr;
                });
            }
            if ((!options.enabled || options.enabled()) && (options.repeat == RepeatChoice::Pick || !selected()))
            {
                if constexpr (std::invocable<Pick, ClickEventBase&>)
                    pick(event);
                else
                    pick();
            }
            if (!button || refresh == ChoiceRefresh::Manual)
                return;
            if (refresh == ChoiceRefresh::Self)
                button->invalidateState();
            else
                button->invalidateSiblingStates();
        };
        onClick(activate);
        if (pickOnContextClick)
        {
            onContextPopup([activate](ContextPopupEvent& event) {
                if (event.mousePos)
                    activate(event);
            });
        }
    }
}
