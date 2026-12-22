module;
#include "../System/EventBindings.h"

export module ClaFi.Core.Foundation :RichControl;

import :Control;
import :PaintEvent;

import ClaFi.Core.Context.AppContext;
import ClaFi.Core.TextEngine.Text;

import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Props;

import ClaFi.Core.AppTheme_Baked;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;

import ClaFi.StdLib;

namespace ClaFi
{
    //// fighting the red wiggles
    //export class HoverEnterEvent;
    //export class HoverLeaveEvent;
    //export class MouseMoveEvent;
    //export class AdjustTextEvent;
    //export class AdjustChildTextEvent;
    //export class AdjustTooltipEvent;
    //export class DoubleClickEvent;
    //export class PressDownEvent;
    //export struct CreateParams;
    //export class AdjustMetricsEvent;
    //export class ContextPopupEvent;
    //export class ClickEvent;
    //export class GetStateEvent;
    ////

    // How much of the display to update after a change.
    export enum class InvalidationScope
    {
        Paint,  // Repaint within the current bounds.
        Layout  // Recalculate the form layout.
    };

    // Uses the dialog style for the radius and window shadow.
    export struct DialogFrame {};

    // Sets the focus scope, keyboard navigation and mouse focus together.
    export enum class FocusPolicy
    {
        Own,
        Parent
    };

    namespace Props
    {
        template<typename T, typename... Args>
            requires (std::same_as<T, FocusScope> || std::same_as<T, NavigationReach>
                || std::same_as<T, MouseFocus>)
                && (std::same_as<std::decay_t<Args>, FocusPolicy> || ...)
        T get(T fallback, Args&&... args)
        {
            const auto expand = [](const auto& value) -> decltype(auto) {
                if constexpr (!std::same_as<std::decay_t<decltype(value)>, FocusPolicy>)
                    return value;
                else if constexpr (std::same_as<T, FocusScope>)
                    return value == FocusPolicy::Own ? FocusScope::Yes : FocusScope::No;
                else if constexpr (std::same_as<T, NavigationReach>)
                    return value == FocusPolicy::Own ? NavigationReach::Yes : NavigationReach::No;
                else
                    return value == FocusPolicy::Own ? MouseFocus::Self : MouseFocus::Parent;
            };
            return get(fallback, expand(args)...);
        }
    }

    // Adds to Control the stored properties See Control-Foundation
    export class RichControl : public Control
    {
        friend class Action;
    public:
        template <typename... Args>
        explicit RichControl(const CreateParams& params, Args&&... args);
    public:
        // Whether Tab and the arrows can land on the control. See UI-Types
        DECLARE_PROPERTY_STORAGE(NavigationReach, navigationReach, NavigationReach::No)
        // What a mouse press on the control does with the focus. See UI-Types
        DECLARE_PROPERTY_STORAGE(MouseFocus, mouseFocus, MouseFocus::Parent)
        // Whether a mouse press is aimed at the control or at its parent. See UI-Types
        DECLARE_PROPERTY_STORAGE(ClickTarget, clickTarget, ClickTarget::Parent)
        // Whether the control holds the focus for its current item. See UI-Types
        DECLARE_PROPERTY_STORAGE(FocusScope, focusScope, FocusScope::No)
    public:
        // The style the control wears: its rules in paint, its sizes in layout. See Control-Foundation
        [[nodiscard]] OptionalElementIndex style() const { return m_style; }
        void setStyle(OptionalElementIndex); // clearing the style keeps the current sizes
        void setStyle(ElementId);
        // The control's own text, handed out live. See Control-Foundation#control-text
        ControlText& text() { return m_text; }
        const ControlText& text() const { return m_text; }
        void setDisplayText(Text, InvalidationScope);
        // Replaces the words and keeps the parent style sheet. See Control-Foundation#control-text
        void setPlainDisplayText(std::wstring text, InvalidationScope);
        TooltipText& tooltipText() { return m_tooltipText; }
        // What the control's text is laid out over, or none.
        [[nodiscard]] const TextFormat* textFormat() const override;
        void setTextFormat(const TextFormat& value) { m_textFormat = value; }
        // metrics
        const ControlMetrics& metrics() const { return m_metrics; }
        // Sizes the control by a block of its own: every size stated, so no theme switch touches it.
        void setMetrics(const ControlMetrics&);
        // The sizes the control's properties and setters stated. See AppTheme#metricsfields
        [[nodiscard]] MetricsFields statedMetrics() const { return m_statedMetrics; }
        //
        [[nodiscard]] Padding padding() const { return m_metrics.padding; }
        void setPadding(Padding);
        void setPadding(const float x, const float y) { setPadding({ x, y }); }
        void setPadding(const float value) { setPadding({ value, value }); }
        //
        [[nodiscard]] Spacing spacing() const { return m_metrics.spacing; }
        void setSpacing(Spacing);
        void setSpacing(const float x, const float y) { setSpacing({ x, y }); }
        void setSpacing(const float value) { setSpacing({ value, value }); }
        //
        [[nodiscard]] MinSize minSize() const { return m_metrics.minSize; }
        void setMinSize(MinSize);
        void setMinSize(const float x, const float y) { setMinSize({ x, y }); }
        void setMinSize(const float value) { setMinSize({ value, value }); }
        //
        [[nodiscard]] PreferredSize preferredSize() const { return m_metrics.preferredSize; }
        void setPreferredSize(PreferredSize);
        void setPreferredWidth(float value);
        void setPreferredHeight(float value);
        //
        [[nodiscard]] MaxSize maxSize() const { return m_metrics.maxSize; }
        void setMaxSize(MaxSize);
        //
        void setFixedWidth(float value);
        void setFixedHeight(float value);
        void setFixedSize(FixedSize);
        //
        [[nodiscard]] Thickness border() const { return m_metrics.border; }
        void setBorder(Thickness);
        //
        [[nodiscard]] float radius() const { return m_metrics.radius; }
        void setRadius(float value);
        //
        [[nodiscard]] const WindowShadow& windowShadow() const { return m_metrics.shadow; }
        void setWindowShadow(const WindowShadow&);
        //
        [[nodiscard]] NavigationReach navigationReach() const final { return m_navigationReach; }
        void setNavigationReach(const NavigationReach value) { m_navigationReach = value; }
        [[nodiscard]] MouseFocus mouseFocus() const final { return m_mouseFocus; }
        void setMouseFocus(const MouseFocus value) { m_mouseFocus = value; }
        [[nodiscard]] ClickTarget clickTarget() const final { return m_clickTarget; }
        void setClickTarget(const ClickTarget value) { m_clickTarget = value; }
        [[nodiscard]] FocusScope focusScope() const final { return m_focusScope; }
        void setFocusScope(const FocusScope value) { m_focusScope = value; }
    protected:
        // Handles a click for an attached action. See Control-Foundation#action-presenter-words
        virtual void invokeActionOnClick(Action&, const ClickEvent&);
        // Whether the editor stays open until the action runs. See Control-Foundation
        [[nodiscard]] virtual bool keepsInPlaceEditForAction() const { return true; }

        // Each override adds the state RichControl stores, then lets the base emit the event.
        void adjustMetrics(AdjustMetricsEvent&) const override;
        void adjustPaint(AdjustPaintEvent&) override;
        void adjustText(AdjustTextEvent&) const override;
        void nestedAdjustTooltip(AdjustTooltipEvent&) override;
        void styleMetricsChanged() override;
    private:
        void invalidateAfterTextChange(InvalidationScope);
        // Takes the style's sizes, with the stated ones kept over them.
        void takeStyleMetrics(const ControlMetrics& resolved);
        void applyFixedWidth(FixedWidth size);
        void applyFixedHeight(FixedHeight size);
    private:
        OptionalElementIndex m_style{};
        ControlMetrics m_metrics{}; // the style's sizes, with the stated ones over them
        MetricsFields m_statedMetrics{};
        ControlText m_text{};
        TextFormat m_textFormat{};
        TooltipText m_tooltipText{};
    };

    export template<typename T>
        concept IsRichControl = std::derived_from<T, RichControl>;

    // Takes an action given to a control as a construction property. Declared here and defined
    // in the implementation unit, so this interface needs no more than the action's name.
    export void attachAction(Action&, RichControl&);


    template<typename ...Args>
    RichControl::RichControl(const CreateParams& params, Args&& ...args)
        :
        Control{ params, std::forward<Args>(args)... },
        INIT_PROPERTY(navigationReach),
        INIT_PROPERTY(mouseFocus),
        INIT_PROPERTY(clickTarget),
        INIT_PROPERTY(focusScope)
    {
        // A resolved index takes precedence over an identifier supplied by the control.
        BIND_PROPERTY_MEMBER(ElementIndex, m_style);
        if (!m_style)
        {
            std::optional<ElementId> id{};
            // Resolve the last identifier in the application's table.
            BIND_PROPERTY_MEMBER(ElementId, id);
            if (id)
            {
                m_style = params.appContext().elements().indexOf(*id);
            }
            else
            {
                // The default style when the caller supplies no ElementId or ElementIndex.
                BIND_PROPERTY_MEMBER(OptionalElementIndex, m_style);
            }
        }
        // The style's sizes are the floor every size stated below lands on.
        if (m_style)
            takeStyleMetrics(params.styleMetrics(*m_style));
        // The whole metric block at once, the control's own.
        BIND_PROPERTY_CALL(ControlMetrics, setMetrics);
        BIND_PROPERTY_CALL(MaxSize, setMaxSize); // the largest the control may be made
        BIND_PROPERTY_CALL(MinSize, setMinSize); // the smallest the control may be made
        // What the control asks for when it is free to choose.
        BIND_PROPERTY_CALL(PreferredSize, setPreferredSize);
        BIND_PROPERTY_CALL(FixedWidth, applyFixedWidth); // a fixed width and the allowed heights
        BIND_PROPERTY_CALL(FixedHeight, applyFixedHeight); // a fixed height and the allowed widths
        // Both bounds at once, pinning the control to one size.
        BIND_PROPERTY_CALL(FixedSize, setFixedSize);
        // Space kept inside the control's border, around its content.
        BIND_PROPERTY_CALL(Padding, setPadding);
        BIND_PROPERTY_CALL(Spacing, setSpacing); // space kept between the control's children
        BIND_PROPERTY_VALUE(Border, setBorder); // how heavy the control's border is
        const auto applyDialogFrame = [&](DialogFrame) {
            const ControlMetrics& metrics = params.styleMetrics(params.indices().dialog);
            setRadius(metrics.radius);
            setWindowShadow(metrics.shadow);
        };
        // Use the dialog radius and shadow. See Control-Foundation#richcontrol
        BIND_PROPERTY_CALL(DialogFrame, applyDialogFrame);
        BIND_PROPERTY_VALUE(Radius, setRadius); // corner radius of the control's box
        // The shadow the control's window casts, where the control is a window's root.
        BIND_PROPERTY_CALL(WindowShadow, setWindowShadow);

        auto appendText = [&](const auto& p) { m_text << p; };
        // An empty text takes a Text whole, its sheet with it. See Control-Foundation#control-text
        const auto takeText = [&](const Text& p) {
            if (m_text.empty())
                m_text = p;
            else
                m_text << p;
        };
        BIND_PROPERTY_ACTION(Text, takeText(p)); // the control's own text
        // What the text is laid out over. See Control-Foundation#richcontrol-textformat
        BIND_PROPERTY_ACTION(TextFormat, m_textFormat << p);
        BIND_PROPERTY_ACTION(TooltipText, m_tooltipText = p); // the control's own tooltip
        // The control's own text, as a view.
        BIND_PROPERTY_ACTION(std::wstring_view, appendText(p));
        // The control's own text, as a literal.
        BIND_PROPERTY_ACTION(const wchar_t*, appendText(p));
        // The action supplies a caption only if the control has none. See Control-Foundation
        BIND_PROPERTY_ACTION(Action, attachAction(p, *this));

        // The On... handler properties are bound by Control's constructor.
    }

}
