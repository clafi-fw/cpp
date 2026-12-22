module;
#include "../System/EventBindings.h"

export module ClaFi.Core.Foundation :Control;

import :PaintEvent;

import ClaFi.Core.Context.DrawIconEvent;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Theme;
import ClaFi.Core.AppTheme_Baked;
import ClaFi.Core.AppTheme_Metrics;

import ClaFi.Core.System.Animation;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.Scaler;
import ClaFi.Core.System.Utils;

import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.TextEngine;

import ClaFi.StdLib;
import ClaFi.Core.Context.ControlContext;
import ClaFi.Core.Context.AppContext;

namespace ClaFi
{
    export class FormBase;
    export class Control;
    export class AlignEvent;
    export class TraversalContext;
    export class Action;
    // Defined in :Action, which imports this partition. A control carries the connectors for
    // them; a connector's body is instantiated at the call site, where the definitions are.
    export class GetActionStateEvent;
    export class ActionClickEvent;
    export class GetShortcutEvent;

    // The commands a menu shows, in order. A null entry is a separator.
    export using ActionList = std::vector<Action*>;

    export using ControlPtr = std::unique_ptr<Control>;
    export using ControlSpan = std::span<ControlPtr>;
    export using ControlSpanC = std::span<const ControlPtr>;
    export using ControlCollection = std::vector<ControlPtr>;
    // A container's children in an order of its own keeping, which cannot be the control
    // collection: these do not own, and an entry may be null. See Control::navigationSlots.
    export using ControlSlots = std::span<Control* const>;

    // How a container orders its children, for narrowing a viewport range. See Control-Foundation
    export struct TraversalOrder
    {
        bool x{};
        bool y{};
        // Distance from a child's leading edge to the far edge of the lane holding it.
        // Zero means the container has a single lane, so a child's own trailing edge
        // is the exact cull key. A wrapping container reports its widest lane, which
        // bounds every child's trailing edge from above: a child's own trailing edge
        // is not usable there, because items sharing a lane are aligned individually
        // within it and so end at different offsets.
        float laneExtent{};
    };

    // Which way a navigation step travels.
    export enum class NavigationDirection
    {
        Left,
        Right,
        Up,
        Down
    };

    export [[nodiscard]] std::optional<NavigationDirection> arrowDirection(KeyCode key);

    // What a navigation step stands for.
    export enum class NavigationSource
    {
        Key,   // an arrow press, which every control on the focus path has had first
        Page   // one of the steps a page press is made of
    };

    // A step of the focus along an arrow, as a container reads it. See Control-Foundation
    export struct NavigationStep
    {
        NavigationDirection direction{};
        NavigationSource source{};
        FloatPoint line{};   // in form space; a vertical step reads x, a horizontal one y
        [[nodiscard]] bool vertical() const;
        [[nodiscard]] bool forward() const;   // to the right or down
        [[nodiscard]] FloatPoint lineInContent(const Control&) const;
    };

    export template<typename T>
        concept IsControl = std::derived_from<T, Control>;

    // Takes one text a control shows: which of its texts, the text, and the selection in it.
    export using SearchTextVisitor = std::function<void(std::size_t part, std::wstring_view,
        const TextRange* selection)>;

    export class AdjustMetricsEvent : public ControlEventBaseC
    {
    public:
        AdjustMetricsEvent(const FormContext&, const Control&, ControlMetrics&);
        const Control& control;
        ControlMetrics& metrics;
    };

    export struct AdjustViewportEvent : public ControlEventBaseC
    {
    public:
        AdjustViewportEvent(const FormContext&, const Control& control, FloatRect& viewport);
        const Control& control;
        FloatRect& viewport;
        bool clipIntoParent{ true };
    private:
        using ControlEventBaseC::stopPropagation;
        using ControlEventBaseC::propagationStopped;
    };

    // One layout pass, and the channel a control asks for another. See Control-Foundation
    export class LayoutPass
    {
        friend FormBase;
        friend AlignEvent;
    public:
        // Whether everything laid out so far stands at a size this pass measured it against.
        [[nodiscard]] bool valid() const { return m_valid; }
    private:
        void invalidate() { m_valid = false; }
        void revalidate() { m_valid = true; }
    private:
        bool m_valid{ true };
    };

    export class AlignEvent : public ControlEventBase
    {
    public:
        AlignEvent(FormContext&, LayoutPass&, const ControlMetrics&);
        AlignEvent(AlignEvent&, const ControlMetrics&);
    public:
        void scaleMetrics(const ControlMetrics&);
    public:
        // Says this pass laid a control out at a size it never measured. See Control-Foundation
        void invalidatePass() const { m_pass.invalidate(); }
        // Whether nothing has said that yet.
        [[nodiscard]] bool passValid() const { return m_pass.valid(); }
        // The pass this event belongs to, for an event built out of this one.
        [[nodiscard]] LayoutPass& pass() const { return m_pass; }
    public:
        const ScaledControlMetrics& scaledMetrics() const { return m_scaledMetrics; } // Stated
        ScaledPadding scaledPadding() const { return m_scaledMetrics.padding; }
        float scaledPaddingX() const { return m_scaledMetrics.padding.x; }
        float scaledPaddingY() const { return m_scaledMetrics.padding.y; }
        ScaledSpacing scaledSpacing() const { return m_scaledMetrics.spacing; }
        float scaledSpacingX() const { return m_scaledMetrics.spacing.x; }
        float scaledSpacingY() const { return m_scaledMetrics.spacing.y; }
        ScaledSize scaledMinSize() const { return m_scaledMetrics.minSize; }
        float scaledMinWidth() const { return m_scaledMetrics.minSize.x; }
        float scaledMinHeight() const { return m_scaledMetrics.minSize.y; }
        // Zero on an axis means the content decides it - see ControlMetrics::preferredSize.
        ScaledSize scaledPreferredSize() const { return m_scaledMetrics.preferredSize; }
        float scaledPreferredWidth() const { return m_scaledMetrics.preferredSize.x; }
        float scaledPreferredHeight() const { return m_scaledMetrics.preferredSize.y; }
        ScaledSize scaledMaxSize() const { return m_scaledMetrics.maxSize; }
        float scaledMaxWidth() const { return m_scaledMetrics.maxSize.x; }
        float scaledMaxHeight() const { return m_scaledMetrics.maxSize.y; }

        float minContentWidth() const;
        float minContentHeight() const;
        float maxContentWidth() const;
        float maxContentHeight() const;
        float totalSpacingX(std::size_t itemsNum) const;
        float totalSpacingY(std::size_t itemsNum) const;
        [[nodiscard]] ScaledSize addContentSpace(ScaledSize content, ScaledSize extra);
    public:
        // The content's floor, composed out of the children's composedMinSize values.
        ScaledSize composedMinSize{ 0.0f, 0.0f };
    private:
        // Borrowed - the form owns the pass and outlives every event raised inside it.
        LayoutPass& m_pass;
        ScaledControlMetrics m_scaledMetrics; // Stated
    };

    // The pointer has entered the control.
    export class HoverEnterEvent : public Event
    {
    public:
        HoverEnterEvent(Control&);
        Control& control;
    };

    // The pointer has left the control.
    export class HoverLeaveEvent : public Event
    {
    public:
        HoverLeaveEvent(Control&);
        const Control& control;
    };

    export class ClickEventBase : public Event
    {
    public:
        // The second names the input event this click answers. The first is the shorthand for
        // the press the form is acting on, which is what a pointer gesture reaches here as; a
        // click made by a key is not that, and states its own.
        ClickEventBase(Control&, FormBase&);
        ClickEventBase(Control&, FormBase&, InputStamp);
        void closeForm();
        const Scaler& scaler() const;
        float scaleFactor() const;
        PointInForm clickPos() const;
        const AppContext& appContext() const;
    public:
        Control* control;
        FormBase& form;
        KeyModifiers modifiers;
        // **What the user did that led here.** A command run from a button or a menu line is
        // authorised by this, exactly as one run from a key is authorised by the key's.
        InputStamp stamp;
    };

    // A click on the control it is raised on, and on no other. See Control-Foundation
    export class ClickEvent : public ClickEventBase
    {
    public:
        using ClickEventBase::ClickEventBase;
    };

    export using ClickFunc = std::function<void(ClickEvent&)>;


    // What every nested click event carries besides the click. See Control-Foundation
    export class NestedClickEventBase : public ClickEventBase
    {
    public:
        explicit NestedClickEventBase(const ClickEventBase&);
    public:
        Control& clickedControl;   // the control the click is on
    };

    // A click on the control it is raised on or on any control inside it. See Control-Foundation
    export class NestedClickEvent : public NestedClickEventBase
    {
    public:
        using NestedClickEventBase::NestedClickEventBase;
    };

    export struct NestedMiddleClickEvent : Event
    {
        NestedMiddleClickEvent(Control& clickedControl, PointInForm position, InputStamp);

        Control& clickedControl;
        const PointInForm position;
        const InputStamp stamp;
    };

    // The second press of one run of clicks, on the control it is raised on. See Control-Foundation
    export class DoubleClickEvent : public ClickEventBase
    {
    public:
        using ClickEventBase::ClickEventBase;
    };

    // A double click on the control it is raised on or on any control inside it.
    export class NestedDoubleClickEvent : public NestedClickEventBase
    {
    public:
        using NestedClickEventBase::NestedClickEventBase;
    };

    // The third press of one run of clicks, on the control it is raised on. See Control-Foundation
    export class TripleClickEvent : public ClickEventBase
    {
    public:
        using ClickEventBase::ClickEventBase;
    };

    // A triple click on the control it is raised on or on any control inside it.
    export class NestedTripleClickEvent : public NestedClickEventBase
    {
    public:
        using NestedClickEventBase::NestedClickEventBase;
    };

    // Asked what state the control is in, so that whatever draws or reads it agrees.
    export class GetStateEvent : public Event
    {
    public:
        GetStateEvent(const Control&);
        const FormBase& form() const;
        const Control& control;
        ActionState state{};
    };

    // The control was asked for a context menu.
    export class ContextPopupEvent : public ClickEventBase
    {
    public:
        ContextPopupEvent(Control&, FormBase&, FloatPoint* = nullptr);
        FloatPoint* mousePos;
    };

    // A control is about to show its own built-in menu. See Control-Foundation
    export class AdjustContextPopupEvent : public ContextPopupEvent
    {
    public:
        AdjustContextPopupEvent(Control&, FormBase&, ActionList&, FloatPoint* = nullptr);
        // The commands the menu is about to show. Add to it, drop from it or reorder it - what
        // is left is what opens. A separator that would lead, trail or double up is dropped as
        // the menu is built, so an edit here does not have to tidy them.
        ActionList& actions;
    };

    // A side button of the mouse was pressed over the control.
    export class SideClickEvent : public ClickEventBase
    {
    public:
        SideClickEvent(Control&, FormBase&, SideButton, InputStamp);
        SideButton button;
    };

    // The control is being destroyed. See Control-Foundation
    export class DestroyEvent : public Event
    {
    public:
        DestroyEvent(const Control&);
        const Control& control;
    };

    class ControlEventBaseCC : public ControlEventBaseC
    {
    public:
        ControlEventBaseCC(const FormContext&, const Control&);
        const Control& control() { return m_control; }
    private:
        const Control& m_control;
    };

    export class CharPressEvent : public ControlEventBaseCC
    {
    public:
        CharPressEvent(const FormContext&, const Control&, wchar_t);
        const wchar_t& character() const { return m_character; }
    private:
        const wchar_t m_character;
    };


    class AdjustTextEventBase : public ControlEventBaseCC
    {
    public:
        // The buffer a gather builds its answer in. Everything that reads or writes it comes
        // through here, which is what lets a text be **named** rather than copied: a name is put
        // into the buffer by the first access of any kind, so nothing can see a buffer missing it.
        class Buffer
        {
        public:
            explicit Buffer(AdjustTextEventBase& owner) : m_owner{ owner } {}
            // Both of these **replace** what the buffer holds, so a named text is dropped rather
            // than put into it: what was named is no part of the answer any more.
            Buffer& operator=(const Text& text)
            {
                m_owner.discardName();
                m_owner.m_buffer = text;
                return *this;
            }
        public:
            template<typename Arg>
            Buffer& operator<<(Arg&& arg)
            {
                built() << std::forward<Arg>(arg);
                return *this;
            }
            void clear()
            {
                m_owner.discardName();
                m_owner.m_buffer.clear();
            }
            operator Text&() { return built(); }
            [[nodiscard]] bool empty() { return built().empty(); }
            [[nodiscard]] const std::wstring& plainText() { return built().plainText(); }
        private:
            Text& built() const;
        private:
            AdjustTextEventBase& m_owner;
        };
    public:
        AdjustTextEventBase(const FormContext&, const Control&, Text& text, EventPhase);
        AdjustTextEventBase(AdjustTextEventBase& other, bool dummy);
        Buffer text{ *this };
        EventPhase phase() const { return m_phase; }
        // A control whose own text is the whole of its answer **names** it here instead of writing
        // it into the buffer. A name is a pointer where a copy is the plain text and every run in
        // it, and a measurement gathers once for every question it asks.
        //
        // The first contribution to arrive with nothing written yet is the one that can be named.
        // Anything after it - a second contribution, or a handler streaming into `text` - puts the
        // named text into the buffer first, so the answer comes out as it would have anyway.
        void contribute(const Text&);
        // The answer: the named text, or the buffer when one was built. Asked for once, by
        // whoever owns the buffer. A reader that keeps the address and Text::revision of what this
        // returns can tell an unchanged answer from a new one without reading either - a built
        // answer never matches, because the buffer is cleared per gather and that moves it on.
        [[nodiscard]] const Text& result();
        // The buffer holds the whole answer after this, named or not. Every route through Buffer
        // calls it; a caller holding the buffer itself asks for result() instead.
        void materialise();
    private:
        // The name forgotten rather than honored, for a route that replaces the buffer outright.
        void discardName() { m_source = nullptr; }
    private:
        Text& m_buffer;
        EventPhase m_phase;
        // Where a name is kept, and the slot it is kept in. A child event names into the event it
        // was built from: Control::adjustChildText asks the child through one of its own, and the
        // handlers that follow write into the buffer both of them share, so the name has to
        // outlive the child event.
        const Text* m_ownSource{ nullptr };
        const Text*& m_source;
    };

    // The text a control supplies for measurement or painting. See Control-Foundation
    export class AdjustTextEvent : public AdjustTextEventBase {
    public:
        using AdjustTextEventBase::AdjustTextEventBase;
    };

    // A child's text about to be laid out, adjusted by the parent after the child has answered.
    export class AdjustChildTextEvent : public AdjustTextEventBase {
    public:
        using AdjustTextEventBase::AdjustTextEventBase;
    };

    // The caption and the key a tooltip states over its body. See Control-Foundation#tooltip
    export struct TooltipHeader
    {
        Text caption{};
        std::wstring shortcut{};
        [[nodiscard]] bool empty() const { return caption.empty() && shortcut.empty(); }
        bool operator==(const TooltipHeader&) const = default;
    };

    // What a control withholds under the pointer: its cut words and the box they were broken in.
    export struct OverTextAnswer
    {
        Text text{};
        FloatRect anchorRect{};
        TextFormat format{};
        HorizontalTextAnchor textAnchor{ HorizontalTextAnchor::None };
        bool wordWrap{ false };

        void setAnchor(const FloatRect& bounds, ScaledSize drawn, TextAnchor anchor);
    };

    // TODO: derive AdjustTooltipEvent from AdjustTextEventBase, as the text events are.
    // The tooltip about to stand over the control: its own tooltip text, adjusted the same way.
    export class AdjustTooltipEvent : public ControlEventBaseC
    {
    public:
        AdjustTooltipEvent(const FormContext&, const Control&, Text&, EventPhase);
    public:
        const Control& control;
        Text& text;
        // The caption and the key the presenter states over it. See Control-Foundation#tooltip
        TooltipHeader header{};
        // Where the tooltip stands: the control's bounds in the form it stands in, or a rect a
        // handler states for a tooltip of its own.
        FloatRect anchorRect{};
        TooltipPlacement placement{ TooltipPlacement::Mouse };
        std::size_t maxLines;   // the height limit, in laid-out lines
        const EventPhase phase;
        bool hideOnUserInput{ true };
    public:
        // Appends the text and sets the preview height limit. See Control-Foundation
        void writePreview(const Text& preview);
        void placeDragHint(FloatPoint point, TooltipPlacement where = TooltipPlacement::Mouse);
    };

    export struct HitTestEvent
    {
        const FormContext& formContext;
        const PointInControl point;
        HitTest zone{ HitTest::Client };
    };

    // Where a control's children begin, as an inset from its top left. See Control-Foundation
    export struct AdjustChildInsetEvent : ControlEventBaseC
    {
        AdjustChildInsetEvent(const FormContext&, const Control& control, ScaledPadding contentPadding);
        const Control& control;
        // The content padding this started from, kept so an override can measure against it.
        const ScaledPadding contentPadding;
        ScaledPadding inset;
    };

    export struct AdjustTextRectEvent : ControlEventBaseC
    {
        AdjustTextRectEvent(const Control& control, PaintEvent&);
        AdjustTextRectEvent(const FormContext&, const Control& control, const FloatRect&);
        const Control& control;
        const FloatPoint padding;
        const FloatPoint spacing;
        FloatRect textBounds;
    private:
        AdjustTextRectEvent(const FormContext&, const Control& control, const ControlMetrics&, const FloatRect&);
    };

    export class MouseInputEvent: public Event
    {
    public:
        MouseInputEvent(const FormBase& form, Control& control, PointInControl posOnControl, PointInForm posOnForm);
        const FormBase& form;
        Control& control;
        const PointInControl posOnControl{};
        const PointInForm posOnForm{};
    };
    // The pointer moved over the control.
    export class MouseMoveEvent : public MouseInputEvent
    {
    public:
        using MouseInputEvent::MouseInputEvent;
    };

    export struct MouseWheelEvent
    {
        const FormBase& form;
        const Control& control;
        const float delta;
        bool handled{};
        const PointInForm posOnForm{};
    };

    // A button went down on the control, before any click is settled.
    export class PressDownEvent : public ClickEventBase
    {
    public:
        using ClickEventBase::ClickEventBase;
    public:
        void updateDownControl() { m_downControlDirty = true; }
        bool downControlDirty() { return m_downControlDirty; }
    private:
        bool m_downControlDirty{};
    };

    export struct FocusEvent : public ClickEventBase
    {
        using ClickEventBase::ClickEventBase;
        bool byMouse{ false };   // moved by a mouse press, whose place and gesture containers read
    };

    // A click is about to open a popup on the control. See Control-Foundation
    export struct PopupOpeningEvent : public ClickEventBase
    {
        using ClickEventBase::ClickEventBase;
        bool implicit{ false };   // the click implies opening a popup
    };

    // TODO: should these three flags live on the event, as every other input result does?
    export struct PressUpHandled {
        bool propagationStopped{};
        bool preventClick{};
        bool downControlDirty{};
    };

    export struct PressUpEvent
    {
        const FormBase& form;
        Control& control;
        PressUpHandled& handled;
        bool& scrollIntoView;
        KeyModifiers modifiers;
    };

    export class DragEvent : public Event
    {
    public:
        DragEvent(Control& control, FormBase& form, PointInForm startPos, PointInForm currentPos,
            KeyModifiers modifiers, InputStamp stamp);
        Control& control() { return m_control; }
        FormBase& form() { return m_form; }
        FloatRect selectionRect() const;
        const PointInForm startPos() const { return m_startPos; }
        const PointInForm currentPos() const { return m_currentPos; }
        // The keys held at this update. They can change while the button stays down.
        [[nodiscard]] KeyModifiers modifiers() const { return m_modifiers; }
        // What the display server called the **press** this drag started from, which is what a
        // request made on the strength of the gesture is weighed against.
        [[nodiscard]] InputStamp stamp() const { return m_stamp; }
        float scaledDistance() const;
        float unscaledDistance() const;
        // Whether the pointer has left the slack a click is allowed, which is where a drag begins.
        [[nodiscard]] bool pastThreshold() const;
        void offsetStartPos(FloatPoint) const;
        void lockHoveredControl() { m_hoveredControlLocked = true; }
        bool hoveredControlLocked() const {return m_hoveredControlLocked; }
    private:
        Control& m_control;
        FormBase& m_form;
        const PointInForm m_startPos;
        const PointInForm m_currentPos;
        const KeyModifiers m_modifiers;
        const InputStamp m_stamp;
        bool m_hoveredControlLocked{};
        // TODO: move the drag threshold to the application accessibility settings
        static constexpr float k_threshold{ 16.0f };
    };

    // Whether a change animates or takes effect at once.
    export enum class AnimationMode {
        On,
        Off
    };

    // Whether a programmatic selection requests scrolling on the next alignment.
    export enum class ScrollIntoView
    {
        Yes,
        No
    };

    // Whether a walk over a control's subtree counts the control itself.
    export enum class CheckSelf
    {
        Yes,
        No
    };

    // Why a run of states is invalidated, and what each control hears. See Control-Foundation
    export enum class InvalidateEvent {
        None,
        HoverEnter,
        HoverLeave,
        FocusEnter,
        FocusLeave,
        PressUp,
        PressDown,
        InputController
    };

    export struct CreateParams
    {
        explicit CreateParams(Control& parent);
        explicit CreateParams(FormBase& form);
        Control* parent;
        FormBase& form;
        const AppTheme& theme() const;
        [[nodiscard]] const ControlIndices& indices() const { return appContext().indices(); }
        // The sizes an element's style resolves to, as the layout reads them. See Context
        const ControlMetrics& styleMetrics(ElementIndex) const;
        const BakedColors& bakedColors() const;
        const AppContext& appContext() const;
    };

    // Core control functionality, with a minimal memory footprint. See Control-Foundation
    export class Control : public EventComponent
    {
        friend FormBase;
        friend class Input;
        friend TraversalContext;
        friend PaintEvent;
        friend class Tooltip;
        friend class TooltipLabel;
        friend class FocusNavigator;
        friend SearchResult;
    public:
        template <typename... Args>
        explicit Control(const CreateParams& params, Args&&... args)
            :
            EventComponent{ args... },
            INIT_PROPERTY(tag),
            m_parent{ params.parent }
        {
            // Where the control sits across the space its parent gives it.
            BIND_PROPERTY_CALL(HorizontalAlign, storeHorizontalAlign);
            // Where the control sits down the space its parent gives it.
            BIND_PROPERTY_CALL(VerticalAlign, storeVerticalAlign);
            // Where the control's text sits down its own box.
            BIND_PROPERTY_CALL(VerticalTextAnchor, setVerticalTextAnchor);
            // Where the control's text sits across its own box.
            BIND_PROPERTY_CALL(HorizontalTextAnchor, setHorizontalTextAnchor);
            // Whether the control's text wraps rather than being trimmed.
            BIND_PROPERTY_CALL(WordWrap, setWordWrap);
        }
        virtual ~Control();
        Control(const Control&) = delete;
        Control(Control&&) = delete;
        Control& operator=(const Control&) = delete;
        Control& operator=(Control&&) = delete;
    public:
        // Whatever the caller hangs on this control, and nothing the framework reads.
        DECLARE_PROPERTY_STORAGE(Tag, tag, Tag{})
    public:
        DECLARE_EVENT(ClickEvent, OnClick, onClick)   // a click on this control
        // A click on this control or on any control inside it.
        DECLARE_EVENT(NestedClickEvent, OnNestedClick, onNestedClick)
        // A middle-button click on this control or one of its descendants.
        DECLARE_EVENT(NestedMiddleClickEvent, OnNestedMiddleClick, onNestedMiddleClick)
        // The second press of a run of clicks on this control.
        DECLARE_EVENT(DoubleClickEvent, OnDoubleClick, onDoubleClick)
        // A double click on this control or on any control inside it.
        DECLARE_EVENT(NestedDoubleClickEvent, OnNestedDoubleClick, onNestedDoubleClick)
        // The third press of a run of clicks on this control.
        DECLARE_EVENT(TripleClickEvent, OnTripleClick, onTripleClick)
        // A triple click on this control or on any control inside it.
        DECLARE_EVENT(NestedTripleClickEvent, OnNestedTripleClick, onNestedTripleClick)
        // A button going down on this control.
        DECLARE_EVENT(PressDownEvent, OnPressDown, onPressDown)
        // The pointer entering this control.
        DECLARE_EVENT(HoverEnterEvent, OnHoverEnter, onHoverEnter)
        // The pointer leaving this control.
        DECLARE_EVENT(HoverLeaveEvent, OnHoverLeave, onHoverLeave)
        // The pointer moving over this control.
        DECLARE_EVENT(MouseMoveEvent, OnMouseMove, onMouseMove)
        // The control being asked for a context menu.
        DECLARE_EVENT(ContextPopupEvent, OnContextPopup, onContextPopup)
        // The control about to show its own built-in menu.
        DECLARE_EVENT(AdjustContextPopupEvent, OnAdjustContextPopup, onAdjustContextPopup)
        // A side button of the mouse pressed over this control.
        DECLARE_EVENT(SideClickEvent, OnSideClick, onSideClick)
        // The control being asked what state it is in.
        DECLARE_EVENT(GetStateEvent, OnGetState, onGetState)
        // Raised when the control gathers text for the current phase. See Control-Foundation
        DECLARE_EVENT(AdjustTextEvent, OnAdjustText, onAdjustText)
        // A child's text about to be laid out, adjusted by this control after the child.
        DECLARE_EVENT(AdjustChildTextEvent, OnAdjustChildText, onAdjustChildText)
        // The tooltip about to stand over the control - its own, adjusted.
        DECLARE_EVENT(AdjustTooltipEvent, OnAdjustTooltip, onAdjustTooltip)
        DECLARE_EVENT(PaintEvent, OnPaint, onPaint)   // the control painting itself
        // The paint being set up, before anything is drawn.
        DECLARE_EVENT(AdjustPaintEvent, OnAdjustPaint, onAdjustPaint)
        // Painting an icon is not a button's privilege - see drawIcon, which emits it.
        DECLARE_EVENT(DrawIconEvent, OnDrawIcon, onDrawIcon)
        DECLARE_EVENT(DestroyEvent, OnDestroy, onDestroy)   // the control being destroyed
        // An action asking whether this control is its subject. See Control-Foundation
        DECLARE_EVENT(GetActionStateEvent, OnGetActionState, onGetActionState)
        // An action running on this control as its subject.
        DECLARE_EVENT(ActionClickEvent, OnActionClick, onActionClick)
        // What key runs this control, for a control that shows the key beside the command.
        DECLARE_EVENT(GetShortcutEvent, OnGetShortcut, onGetShortcut)
    public:
        void deleteSelf();
        // Container interface
        virtual void deleteControl(Control&);
        // Takes `control` into this control's overlay list, and answers whether there was a list
        // to take it into. Only a container holds one; everything else answers no, which is how a
        // control looking for a host learns to keep looking or to host the entry itself.
        //
        // The control named may sit at any depth below this one - see ContainerBase for what an
        // entry buys, and Control::floatOffset for what it deliberately does not.
        virtual bool addOverlayControl(const Control&, ClippingMode) { return false; }
        virtual void removeOverlayControl(const Control&) {}
        // Whether this control's overlay list names `control`.
        bool hasInOverlayControls(const Control&) const;
    public:
        Control* parent() const { return m_parent; }
        template <IsControl ControlClass>
        const ControlClass& parentAs() const { return *static_cast<ControlClass*>(m_parent); }
        template <IsControl ControlClass>
        ControlClass& parentAs() { return *static_cast<ControlClass*>(m_parent); }
        bool isFirstInParent() const { return &*m_parent->controls().front() == this; }
        // This control fills its parent's body slot, so its size is the parent's to give. A
        // control that is not a body owns its own, and may grow past what it was offered.
        [[nodiscard]] bool isHostedAsBody() const { return m_parent && m_parent->isChildBody(*this); }
        // **Whose answer this control's width is**: what holds it, or what is in it. A control laid
        // across its parent's lane or into a slot is handed a width and has to live in it; one
        // whose parent measures it and then gives it back exactly that - a panel's left bar, a
        // control with no parent at all - is as wide as what it contains, and nothing outside it
        // has an opinion.
        //
        // The difference matters wherever a control would state its own width as a bound on what
        // is inside it: on a control that is measured **from** its content, such a bound is derived
        // from the thing it bounds, and anything that narrows the content once narrows it for
        // good. See ScrollBox::adjustChildMetrics, which is what asked for this.
        [[nodiscard]] bool isWidthGivenByParent() const
            { return m_parent && m_parent->isChildWidthGiven(*this); }
        // Whose answer this control's height is, read the same way as its width.
        [[nodiscard]] bool isHeightGivenByParent() const
            { return m_parent && m_parent->isChildHeightGiven(*this); }
        // Whether the host scrolls this control along the axis, so its extent there is its own.
        [[nodiscard]] bool isScrolledByParent(ScrollAxis axis) const
            { return m_parent && m_parent->scrollsChild(*this, axis); }
        // The scroll destination in scaled units, when this control owns a viewport. See Browser#visit
        [[nodiscard]] virtual std::optional<FloatPoint> scrollPosition() const { return {}; }
        // Sets both axes immediately and ends any scroll in flight. See Browser#visit
        virtual void setScrollPosition(FloatPoint) {}
        [[nodiscard]] bool isFormMeasuringPlacement() const;
        // **The same question, asked all the way up**, and the one a bound carried over from the
        // last pass has to answer. One level is not enough: a lane handed down through five stacks
        // is still the content's own answer where the form at the top is measured from what it
        // holds, and a bound stated under one of those narrows the very thing it came from. The
        // walk ends at the first control that is not handed its width - that one's content
        // decides it, unless a preference states it - and at the root, where the window does,
        // unless the window was asked for out of the content too. See Control::wrapLimit
        [[nodiscard]] bool isWidthGivenFromOutside() const;
        // The same walk for the height. See Item-Containers
        [[nodiscard]] bool isHeightGivenFromOutside() const;
        virtual std::wstring_view diagnosticText() const { return {}; }
        FormBase& form();
        const FormBase& form() const;
        FormContext& formContext();
        const FormContext& formContext() const;
        AppContext& appContext();
        const AppContext& appContext() const;
        // The application's animation controller, or null while this control stands in no
        // form - there is no application to reach then. See Control-Foundation
        [[nodiscard]] AnimationController* animator();
        // Runs this control's animation on the slot, from the current value to the end value,
        // through the application's controller. A control standing in no form has nothing to
        // run it on and takes the end value outright: nobody sees it, and the value is what it
        // is drawn from once it is seen. See Control-Foundation
        void animate(const AnimationSlot&, float currentValue, float endValue, const OnAnimate&);
        void stopAnimation(const AnimationSlot&);
        void stopAnimations();
        const AppTheme& theme() const;
        [[nodiscard]] const ControlIndices& indices() const { return appContext().indices(); }
        // The sizes an element's style resolves to, as the layout reads them. See Context
        const ControlMetrics& styleMetrics(ElementIndex) const;
        const BakedColors& bakedColors() const;
        const Scaler& scaler() const;
        //
        ActionState state() const;
        const StateFactors& factors() const { return m_factors; }
        void setStateFactor(VisualStateIndex, float value, bool triggerInvalidate = true);
        float hotFactor() const { return m_factors.hot(); }
        float selectedFactor() const { return m_factors.selected(); }
        float pressedFactor() const { return m_factors.pressed(); }
        float enabledFactor() const { return m_factors.enabled(); }
        float focusedFactor() const { return m_factors.focused(); }
        float currentFactor() const { return m_factors.current(); }
        // How far the control is in edit mode. See Controls-Base#witheditmode
        [[nodiscard]] virtual float editFactor() const { return 0.0f; }
        //
        template<typename Predicate>
        [[nodiscard]] static auto enabledWhen(Predicate enabled,
            StatePropagation propagation = StatePropagation::Continue);
        template<typename Predicate>
        void bindEnabled(Predicate enabled, StatePropagation propagation = StatePropagation::Continue);
        void invalidateState(AnimationMode = AnimationMode::On);
        static void invalidateStates(std::span<Control* const>, AnimationMode = AnimationMode::On);
        static void invalidateStates(std::initializer_list<Control*>, AnimationMode = AnimationMode::On);
        void invalidateChildrenStates();
        void invalidateSiblingStates() const;
        void update();
        void invalidate() const;
        void invalidateFormAlign();
        void invalidateTooltip();   // its tooltip's words moved: one up about it is asked again
        void invalidateSearchMatches();   // Refresh the nearest search result on its next use.

        // Whether Tab and the arrows can land on this control. See UI-Types
        [[nodiscard]] virtual NavigationReach navigationReach() const { return NavigationReach::No; }
        // What a mouse press on this control does with the focus. See UI-Types
        [[nodiscard]] virtual MouseFocus mouseFocus() const { return MouseFocus::Parent; }
        // Whether a mouse press is aimed at this control or at its parent. See UI-Types
        [[nodiscard]] virtual ClickTarget clickTarget() const { return ClickTarget::Parent; }
        // Whether this control holds the focus for its current item. See UI-Types
        [[nodiscard]] virtual FocusScope focusScope() const { return FocusScope::No; }
        // **Whether this control takes what its lane has over.** A stack places its items at the
        // sizes they measured and the room left sits at the lane's end; a control answering true
        // is handed that room instead, shared evenly with any other item in the lane that asked.
        // It is what puts the items **after** it at the end of the lane - see FlexSpacer. A
        // wrapping stack answers nothing here: a lane it broke to fit has no room left by
        // definition.
        [[nodiscard]] virtual bool fillsLane() const { return false; }
        // The pointer shape over this control. It stands for what a press here would do, so a
        // control that takes text answers IBeam and everything else keeps the arrow. Asked of the
        // control the pointer is actually over - the deepest one hit - so a child answers for
        // itself rather than inheriting whatever its host would say.
        [[nodiscard]] virtual CursorShape cursor() const { return CursorShape::Arrow; }
        [[nodiscard]] bool canTakeFocus() const; // enabled, and a key or a mouse press can focus it
        [[nodiscard]] bool takesFocusOnPress() const; // enabled, and MouseFocus::Self
        [[nodiscard]] bool isNavigationStop() const; // enabled, and NavigationReach::Yes
        [[nodiscard]] bool isInteractive() const; // anything but a label or a plain container
        // Whether Tab or an arrow can land on this control or on something inside it.
        [[nodiscard]] bool holdsNavigationStop() const;
        // Moves the focus to this control, which must be able to take it. See Control-Foundation
        void setFocus();
        // Asks parents to reveal this control before focusing it. See Control-Foundation#control-trysetfocus
        bool trySetFocus(ScrollIntoView = ScrollIntoView::No);
        // Makes this control the current item of the container above it. The focus stays put.
        void makeCurrentItem(ScrollIntoView = ScrollIntoView::Yes);
        // The nearest focus scope reports membership in its multi-selection. See Control-Foundation
        [[nodiscard]] MultiSelectionState multiSelectionState() const;
        //
        // Dispatches a keyboard click if the control accepts clicks.
        void clickFromKeyboard(FormBase&, InputStamp);
        // Checks an explicit popup request. See Control-Foundation#control-canopenpopup
        [[nodiscard]] bool canOpenPopup(const ClickEventBase&);
        // Checks an implicit popup request. See Control-Foundation#control-canopenpopupimplicitly
        [[nodiscard]] bool canOpenPopupImplicitly(const ClickEventBase&);
        // The control a popup opened from this one belongs to. See Control-Foundation#popup-owner
        [[nodiscard]] virtual Control& popupOwner() { return *this; }
        //
        // The visibility set by the caller. See Control-Foundation#control-visible
        [[nodiscard]] bool visible() const { return !(cfHidden & m_flags); }
        // Includes the parent's visibility adjustment. See Control-Foundation#control-shown
        [[nodiscard]] bool shown() const { return m_visibilityOverride.value_or(visible()); }
        static bool isNotNullAndShown(const Control* item) { return item && item->shown(); }
        // Checks shown() up to but excluding until. See Control-Foundation#control-shownintree
        [[nodiscard]] bool shownInTree(const Control* until = nullptr) const;
        void setVisible(const bool value);
        void toggleVisible() { setVisible(!visible()); }
        void show() { setVisible(true); }
        void hide() { setVisible(false); }
        //
        // **What is held is not scrolled to.** A control carried by its parent's float offset
        // stands where the viewport is rather than where it was laid out, and that offset is
        // measured off the scroll: a scroll made to reveal it hands the whole distance back to the
        // hold, and what moves is the content behind it. Both requests below answer nothing for a
        // held control, and nothing for anything inside one - a child is held with its host.
        //
        // Brings this control's scrollHotspot() into view.
        void scrollIntoView();
        // Brings one rectangle of this control into view rather than the whole of it. A control
        // larger than the viewport is fully visible the moment any part of it is, so a control
        // that paints its own addressable parts - grid cells, text lines - names the part it
        // wants seen, in its own coordinates.
        void scrollIntoView(const FloatRect& rectInControl);
        // The same, once the alignment this control is waiting for has run. A control that has
        // just been shown, or one whose host has just grown, still measures as it did before, so
        // asking now would scroll to a rect that no longer applies.
        void scrollIntoViewOnAlign();
        // Opens every holder between this control and the host that hides it, as a search shows
        // a match; answers whether one was opened. See Control-Foundation
        bool reveal(const Control& host);
        //
        // data driven states
        //
        // Virtual for the one control that is not disabled by what disables its parent: a
        // dropdown strip is a second command beside the button it sits on, and the button having
        // nothing to do says nothing about it. Every other control takes this as it stands.
        [[nodiscard]] virtual bool enabled(const bool deep = false) const;
        [[nodiscard]] bool selected() const { return state().selected; }
        // framework driven states
        // The pointer is on this control or on something inside it.
        [[nodiscard]] bool isHovered() const;
        [[nodiscard]] bool isDirectlyHovered() const;
        [[nodiscard]] bool isFocusDelegate() const;
        // Whether this control has reached its first paint. Anything that moves from what is on
        // screen has nothing to move from until it has.
        [[nodiscard]] bool isPainted() const { return m_flags2 & cfPainted; }
        [[nodiscard]] bool isTextDrawn() const { return m_flags2 & cfTextDrawn; }
        [[nodiscard]] bool isTextHovered() const;
        [[nodiscard]] bool isPressed() const;
        // The focus path passes through this control. See Control-Foundation#control-isfocused
        [[nodiscard]] bool isFocused() const;
        // The active popup was opened on this control.
        [[nodiscard]] bool isActivePopupTarget() const;
        //
        [[nodiscard]] float left() const { return m_topLeft.x; }
        [[nodiscard]] float top()   const { return m_topLeft.y; }
        [[nodiscard]] FloatPoint topLeft() const { return m_topLeft; }
        [[nodiscard]] float scaledWidth() const { return m_scaledSize.x; }
        [[nodiscard]] float scaledHeight() const { return m_scaledSize.y; }
        [[nodiscard]] ScaledSize scaledSize() const { return m_scaledSize; }
        // **The least this control may be made.** Answered by the measuring pass beside the size
        // itself, out of the MinSize this control was given and the floor its content composed
        // from its children's. Never larger than the size it came to.
        //
        // **A measurement never raises it.** A control is as wide as it is because of what it holds
        // today, and cutting it back is what leaves a strip of tabs or a run of columns the room
        // to fit itself into a narrower box. So the floor is a MinSize somebody set, here or
        // below: a control that must not lose what it shows states one and is held up by it, and
        // a tree nobody set one in can be cut to nothing.
        //
        // What reads it is whoever divides space and has less of it than was asked for - today
        // the placement, which cuts a window to the room its side has and no further than this.
        [[nodiscard]] ScaledSize composedMinSize() const { return m_composedMinSize; }

        [[nodiscard]] float right() const { return m_topLeft.x + m_scaledSize.x; }
        [[nodiscard]] float bottom() const { return m_topLeft.y + m_scaledSize.y; }
        [[nodiscard]] FloatPoint bottomRight() const { return m_topLeft + m_scaledSize; }
        //
        [[nodiscard]] FloatRect boundsInParent() const
        {
            return FloatRect::FromDimensions(m_topLeft, m_scaledSize);
        }
        // How far this control is drawn from where it was laid out. Zero unless its parent
        // answers overlayChildOffset with something - a grid whose header stays at the top of the
        // viewport does.
        //
        // Asked of the **parent**, and of nothing else. Where a control is drawn is a question
        // about the space its topLeft is measured in, which is its parent's content space and no
        // one else's. Which container holds the overlay entry naming it is a separate question -
        // that one says when the control is painted and what clips it, and its answer may be an
        // ancestor several levels up.
        //
        // Everything that says where the control **is** carries it: form space, through
        // FormBase::boundsOriginOfControl; the bounds the paint traversal builds; and the hit
        // test. Everything that says where the control **belongs** does not: topLeft() and
        // boundsInParent(), what the layout writes and what the content extent is read off, and
        // the leading edges firstChildInViewport and isViewportEnd compare. Those last two are
        // the reason the offset is not simply written into topLeft: they range over children
        // sorted by that edge, and a child moved out of that order leaves the range partitioned
        // by nothing, so the binary search over it answers arbitrarily rather than merely
        // conservatively.
        [[nodiscard]] FloatPoint floatOffset() const;
        // Whether this control is drawn away from where it was laid out, which is what a container
        // holding a control against the viewport does to it - a grid's header, for as long as the
        // rows it heads are scrolled past it. The place it is held away from says nothing about
        // where it is drawn, and it is where a request to show the control is answered - see
        // scrollIntoView.
        [[nodiscard]] bool isHeldInView() const { return floatOffset() != FloatPoint{}; }
        // Carries the view this control is scrolled in by `delta`, applied at once rather than as
        // a glide: what stood on one line of the view now stands `delta` further along the
        // content. Nothing when nothing scrolls this control. See ExpanderHeader::setExpanded,
        // which keeps a held header on the line it was collapsed on.
        void scrollViewBy(FloatPoint delta);
        // The point this control's own topLeft is measured from, in form space: the parent's
        // content origin, or the form origin when there is no parent.
        [[nodiscard]] FloatPoint parentContentOrigin() const;
        // The layout position includes the parent's displacement and excludes the control's own.
        [[nodiscard]] PointInForm layoutOriginInForm() const;
        // **Which part of this control a menu is about**, in form coordinates. A menu raised by the
        // keyboard has no pointer to drop at, and the whole control is the wrong answer for
        // anything that has a place inside itself: a text box's menu belongs at the caret, which
        // is where every command in it acts. The default is the whole control, which is what a
        // menu under a button wants.
        //
        // The same distinction scrollHotspot draws, and asked the same way - of the control, at
        // the moment the menu opens.
        [[nodiscard]] virtual FloatRect contextMenuAnchor() const { return boundsInForm(); }
        [[nodiscard]] PointInForm boundsOriginInForm() const;
        [[nodiscard]] PointInControl toControl(PointInForm point) const;
        [[nodiscard]] PointInForm toForm(PointInControl point) const;
        [[nodiscard]] FloatRect boundsInForm() const;
        [[nodiscard]] FloatRect boundsInForm(const FormBase&) const;
        // The viewport in form coordinates, before clipping to ancestor viewports.
        [[nodiscard]] virtual FloatRect viewportInForm(FormBase& form) const;
        // The part of this control that lies inside every viewport it sits in, so a control
        // larger than the viewport scrolling it is measured by what is on screen. A clip that
        // would leave nothing is skipped: a control scrolled out of view keeps the innermost
        // rect that still had an area, which is the position a search from it starts at.
        [[nodiscard]] FloatRect visibleRectInForm() const;
        [[nodiscard]] FloatRect visibleRectInForm(FormBase&) const;
        [[nodiscard]] FloatRect visibleRectInControl() const;
        // The rect every viewport above this control leaves open, whether or not this control
        // reaches into it. visibleRectInForm is this narrowed by the control's own bounds, and is
        // the wrong rect to measure how far a control has been carried past an edge by: that edge
        // is exactly what the narrowing clamps away.
        [[nodiscard]] FloatRect windowInForm() const;
        [[nodiscard]] FloatRect windowInForm(FormBase&) const;
        // Where the content of the nearest box that scrolls this control begins, as an inset from
        // the view that box shows it through. Zero when nothing scrolls it. It is where the first
        // item sits while nothing has been scrolled, so a control that holds itself against the
        // top of the view holds the place it already had rather than moving to a line of its own.
        [[nodiscard]] ScaledPadding scrollContentInset() const;
        // How far the box that scrolls this control has yet to carry it before it comes to
        // rest. Zero when nothing scrolls it, and zero while nothing is gliding. A distance
        // measured on screen and acted on across a press has to add it: the view the press
        // reads is still on its way to where the press before it sent it, and measuring from
        // the view alone asks a second time for ground the previous press already claimed.
        [[nodiscard]] FloatPoint viewTravelRemaining() const;
        // What the headers held over this control take off the top of the view it is scrolled
        // in: the strip of every holder between it and the scrolled body, stacked - see
        // heldHeaderStrip. A holder's own header stands in that strip rather than under it.
        [[nodiscard]] float heldStackStrip() const;
        // How the box scrolling this control carries it. See Controls#control-scrollmetrics
        [[nodiscard]] virtual ScrollMetrics scrollMetrics() const { return {}; }
        //
        [[nodiscard]] ControlMetrics designMetrics() const;
        [[nodiscard]] ControlMetrics designMetrics(const FormContext&) const;
        [[nodiscard]] Padding designPadding() const;
        [[nodiscard]] ScaledPadding scaledPadding(const Scaler&) const;
        [[nodiscard]] ScaledPadding scaledPadding() const;
        // Where this control's children begin, as an inset from its top left. The content padding
        // unless the control moves it, so text, icons and children stay together for everything
        // that does not separate them. A control that wants a child closer to its edge - a split
        // button's dropdown strip, a header's close box - moves this alone and leaves its own
        // content inset intact.
        // Everything that converts between child and parent coordinates goes through here:
        // traversal, hit testing, rectOfControl, scrollChildIntoView and align.
        [[nodiscard]] ScaledPadding childInset(const FormContext&, ScaledPadding contentPadding) const;
        //
        [[nodiscard]] HorizontalAlign horizontalAlign() const;
        void setHorizontalAlign(HorizontalAlign value);
        //
        [[nodiscard]] VerticalAlign verticalAlign() const;
        void setVerticalAlign(VerticalAlign);
        //
        [[nodiscard]] VerticalTextAnchor verticalTextAnchor() const;
        void setVerticalTextAnchor(VerticalTextAnchor);
        //
        [[nodiscard]] HorizontalTextAnchor horizontalTextAnchor() const;
        void setHorizontalTextAnchor(HorizontalTextAnchor);
        //
        [[nodiscard]] bool wordWrap() const { return !(m_flags2 & cfNoWordWrap); }
        void setWordWrap(WordWrap);
        // The pair, which is what the text engine asks for: anything that draws this control's
        // text or measures a position in it needs both axes to name the same block.
        [[nodiscard]] TextAnchor textAnchor() const;

        [[nodiscard]] Tag tag() const { return m_tag; }

        template <typename T>
        [[nodiscard]] T tag() const { return m_tag.get<T>(); }

        template <typename T>
        [[nodiscard]] T tag() { return m_tag.get<T>(); }

        template <std::size_t N, std::size_t Total, typename T>
        [[nodiscard]] T tag() const { return m_tag.get<N, Total, T>(); }

        void setTag(const Tag value) { m_tag = value; }
        // **Puts a range of this control's text on the clipboard**, as plain text. What a control
        // has in hand here is plain text, and the framework's rich format is declared above this
        // layer, so a control wanting to put one there builds the package itself - see TextBox.
        //
        // The stamp is the input event that asked for the copy. A display server that authorises
        // the request refuses one naming no event.
        void copyText(TextRange, InputStamp);
        //
        bool containsNested(const Control&, const CheckSelf = CheckSelf::Yes) const;
        // null safe
        bool containsNested(const Control*, const CheckSelf = CheckSelf::Yes) const;
        // Search from the descendant itself up to, but excluding, this container.
        template<typename T, typename Predicate>
        requires std::same_as<std::remove_const_t<T>, Control>
        [[nodiscard]] T* findAncestor(T* descendant, Predicate&& matches) const
        {
            if (!containsNested(descendant))
                return nullptr;
            for (T* part = descendant; part != this; part = part->parent())
            {
                if (matches(*part))
                    return part;
            }
            return nullptr;
        }
        // The immediate child on the path from this control to the hit, if any.
        template<typename T>
        requires std::same_as<std::remove_const_t<T>, Control>
        [[nodiscard]] T* directChildContaining(T* descendant) const
        {
            return findAncestor(descendant, [this](const Control& part) {
                return part.parent() == this;
            });
        }
        //
        virtual TraversalOrder traversalOrder() const { return {}; }
        virtual bool isLeaf() const { return true; }
        ControlSpan::iterator firstChildInViewport(const FloatRect&);
        // Whether this child and every child after it lie past the viewport, read on the axis the
        // container orders its children on - the one firstChildInViewport partitioned. The order
        // is the container's and is asked once per range, not once per child. A wrapping
        // container's lanes restart at the leading edge of the other axis, so a child past the
        // viewport there says nothing about the children after it, and a container with no order
        // has no end to find.
        [[nodiscard]] bool isViewportEnd(const TraversalOrder&, const FloatRect& viewport) const;
        //
        static TextEngine& textEngine() { return s_textEngine; }
    protected:
        explicit Control(Control* parent);
        [[nodiscard]] static Control* nextVisibleSiblingOf(Control&);
        // Container interface
        virtual ControlSpan controls() { return {}; }
        ControlSpanC controls() const { return const_cast<Control*>(this)->controls(); }
        [[nodiscard]] static ControlSpanC childrenOf(const Control& control) { return control.controls(); }
        // The children in the order navigation reads them, for a container that keeps them in
        // an order of its own. Empty - the default - says it does not, and the control
        // collection is already that order.
        //
        // A container that places its children in named slots is what this is for. It holds
        // them in layout order, which the collection cannot be: the collection owns, and its
        // order is whichever order the code building the container happened to ask for them in.
        // A slot may be unfilled, so an entry may be null.
        [[nodiscard]] virtual ControlSlots navigationSlots() const { return {}; }
        // The child a step from `child` lands in, null where it leaves. See Control-Foundation
        [[nodiscard]] virtual Control* navigationNeighbor(const Control& child,
            const NavigationStep&);
        // The child a step entering this control lands in, null where none. See Control-Foundation
        [[nodiscard]] virtual Control* navigationEntry(const NavigationStep&);
        // The first step always fits, even when a single row fills the viewport.
        template<typename NextStop>
        [[nodiscard]] static Control* lastStopOnPage(Control& item, const NavigationStep& step,
            const float length, NextStop nextStop)
        {
            const bool vertical = step.vertical();
            const bool forward = step.forward();
            const FloatRect source = item.layoutBoundsInForm();
            Control* result = nullptr;
            for (Control* next = nextStop(item); next; next = nextStop(*next))
            {
                const FloatRect reached = next->layoutBoundsInForm();
                const float crossed = vertical
                    ? (forward ? reached.bottom - source.top : source.bottom - reached.top)
                    : (forward ? reached.right - source.left : source.right - reached.left);
                if (result && crossed > length)
                    break;
                result = next;
            }
            return result;
        }
        virtual void nestedControlDeleted(Control*) {};
        // Leave the caller's visible setting intact while the parent suppresses a child.
        static void suppressChild(Control& child, bool suppress);
        // A required part can be forced on. Pass nullopt to follow the caller's setting again.
        static void adjustChildVisibility(Control& child, std::optional<bool> shown);
        virtual void childVisibilityChanged(Control&) {}
        virtual void childShownChanged(Control&) {}
        virtual void adjustNestedControlVisualState(const Control&, VisualState&) const {}
        virtual void adjustChildMetrics(AdjustMetricsEvent& event) const { event.control.adjustMetrics(event); }
        virtual void adjustChildViewport(AdjustViewportEvent& event) const { event.control.adjustViewPort(event); }
        // The part of this control's content box the given child is seen through, in the
        // coordinates the child's own topLeft is measured in - the same rect adjustChildViewport
        // states in form coordinates. A control leaves the clip alone unless it shows a child
        // through a window smaller than that child, which is what a box scrolling one does: the
        // child's bounds then reach outside the window on every side the content overruns, and
        // the bounds alone would answer for the whole of it. The hit test asks this so it meets
        // a control where the paint drew it. See FormBase::controlAt.
        virtual void adjustChildClip(const Control&, FloatRect&) const {}
        // Where a child's surface and frame stand, if not on its bounds. See Control-Foundation
        [[nodiscard]] virtual std::optional<FloatRect> childSurfaceBounds(const Control&) const
            { return std::nullopt; }
        // May narrow the box a child is handed to align in. The event is this control's own.
        virtual void adjustChildBox(const AlignEvent&, const Control&, ScaledPosition&,
            ScaledSize&) const {}
        virtual void adjustChildPaint(AdjustPaintEvent& event);

        bool hasOverlayControls() const;
        // Whether any overlay control here is allowed to paint outside its own bounds. What that
        // costs is stated on Control::invalidate, which is the one caller.
        [[nodiscard]] bool hasUnboundedOverlayControls() const;
        [[nodiscard]] std::optional<ClippingMode> overlayClippingMode(const Control&) const;
        virtual std::span<const OverlayEntry> overlayControls() const { return {}; }
        // The control an entry names. OverlayEntry keeps the pointer typed away because UiTypes
        // cannot see Control; every entry was a Control* on the way in, so the cast back is exact.
        [[nodiscard]] static Control* overlayControlOf(const OverlayEntry&);
        // Where one of this container's overlay controls is drawn, as an offset from where it was
        // laid out. Zero - the default - is a container whose overlay controls only reorder the
        // painting and stay where the layout put them.
        //
        // Asked of the container each time the answer is needed rather than written onto the
        // child, so a scroll that moves the viewport needs to tell nobody: the offset is a
        // function of where the viewport is now. See Control::floatOffset for what reads it.
        [[nodiscard]] virtual FloatPoint overlayChildOffset(const Control&) const { return {}; }
        // **The child this control holds against the top of the view** for as long as what it heads
        // is scrolled under it - a grid's header row, an expander's header strip. Null - the
        // default - is a container that holds nothing, and a holder answers null too while the
        // header or what it heads is hidden: nothing is under it then. What reads it is
        // restLineInForm on the containers below, which is what stacks one header on another, and
        // heldHeaderStrip.
        [[nodiscard]] virtual const Control* heldHeader() const { return nullptr; }
        // **The line a header held over this control's content comes to rest on**, in form space:
        // where the first item of the scrolled content sits while nothing has been scrolled - the
        // slot of the box scrolling this control plus the inset its body lays that content in, see
        // scrollContentInset - so a header holds the place it had rather than moving to a line of
        // its own; the top of the window this control is seen through, where that is lower; or,
        // where an ancestor already holds a header there, the bottom edge of that header as drawn.
        // That last line is the whole stack: a nested header rests on the one above it, and when
        // that one is being pushed away its bottom moves up and takes the nested header under it.
        // The window still wins where the ancestor's header stands above it: a box scrolling
        // inside a held section shows its content from its own top edge.
        //
        // Asked by the container holding a header, for that header, so the walk starts above the
        // container and its own header is not the answer. windowInForm rather than
        // visibleRectInForm: the edge measured from is the one visibleRectInForm would clamp into
        // this control, and how far the control has been carried past it is what is measured.
        [[nodiscard]] float restLineInForm() const;
        // Where a control held against the bottom of the view comes to rest, in form space:
        // restLineInForm read from the bottom. Nothing is held at the bottom, so nothing stacks.
        [[nodiscard]] float footLineInForm() const;
        // Where this control's held header is drawn, as the offset from where it was laid out
        // that overlayChildOffset answers with. It comes to rest on restLineInForm and holds there
        // for as long as what it heads is still under it, then leaves with the bottom edge of the
        // last of that - `headedBottom`, in the space the header's own topLeft is measured in - so
        // a header never stands with nothing under it. Zero until the scroll has carried the
        // header to its rest line.
        [[nodiscard]] FloatPoint heldHeaderOffset(const Control& header, float headedBottom) const;
        // What this control's held header takes off the top of the view: its own height, and the
        // inset it rests at where no container above this one - within the same scroll - holds a
        // header of its own, since the inset is the first header's to add and every header below
        // rests on the one above it. Nothing that reaches the top of the view can be read through
        // the strip, so a scroll has to clear it and a page press must not count a stop standing
        // behind it as one the eye has read.
        //
        // Not asked whether the header is being held at the moment. A header at rest sits at the
        // top of what it heads and covers the same strip, and a scroll that is about to carry the
        // content past the window's edge is exactly what puts the header there - measuring first
        // and scrolling second would answer for the view being left rather than the one arriving.
        [[nodiscard]] float heldHeaderStrip() const;
        // The control a held header's entry goes on - the body of the box scrolling this one, so
        // that every header held over one body is listed by one host and every shadow lands on
        // one clip; the box itself where this control is that body, and the parent where no box
        // scrolls it. One host keeps the stack in order by itself: a holder paints its children
        // before its own header, so a nested header is painted before the one it slides under,
        // and registers its header before anything is built inside it, so the hit test meets the
        // outer header first.
        [[nodiscard]] Control* heldHeaderHost();

        // TODO: are both of these needed?
        virtual void paintChildSurface(PaintEvent& event);
        virtual void paintChildFrame(PaintEvent& event);
        virtual void childPainted(PaintEvent&) {}

        virtual void scrollChildIntoView(Control&, FloatRect);
        // TODO: does this need to be virtual?
        virtual bool isChildPopupTarget(const Control&) const;
        // Whether a child fills this control's body slot. Only a host with a body slot answers
        // yes - see PanelBase. Asked through isHostedAsBody() above rather than read directly,
        // so the answer stays with the host that owns the slot.
        virtual bool isChildBody(const Control&) const { return false; }
        // Whether this control decides that child's width rather than reading it off the child.
        // A container that lays its children across a lane or into a slot does - which is the
        // usual case, and the default.
        virtual bool isChildWidthGiven(const Control&) const { return true; }
        // Whether this control decides that child's height rather than reading it off the child.
        [[nodiscard]] virtual bool isChildHeightGiven(const Control&) const { return true; }
        virtual void adjustChildText(AdjustChildTextEvent& event) const;
        virtual void childHoverEnter(Control&) {}
        virtual void childHoverLeave(Control&) {}
        virtual bool isScrollBody(Control&) { return false; }
        // Whether this control scrolls that child along the axis - a scroll box, for its body.
        [[nodiscard]] virtual bool scrollsChild(const Control&, ScrollAxis) const { return false; }
        // Moves what this control scrolls by `delta`, at once. A host that scrolls answers from its
        // bars; everything else moves nothing. Reached through Control::scrollViewBy.
        virtual void scrollBy(FloatPoint) {}
        // What this control's own scrolling has yet to carry its content by. A host that
        // scrolls answers from its bars; everything else carries nothing.
        [[nodiscard]] virtual FloatPoint scrollTravelRemaining() const { return {}; }
    protected:
        virtual FormBase* getForm();
        const FormBase* getForm() const;
        Control* navigationContainer(CheckSelf);
        virtual void shownChanged() {}
        // The control this one answers for while it holds the focus. A focus scope answers with the
        // item inside it; everything else answers with itself, which is the default. It is what
        // Input::focusDelegate() answers, and where isFocused() walks up from.
        virtual Control* focusDelegate();
        // Where showing this control enters it, null where it keeps no item.
        [[nodiscard]] virtual Control* currentItem() const { return nullptr; }
        // makeCurrentItem's question: a container keeping a current item takes it and answers yes.
        [[nodiscard]] virtual bool takeCurrentItem(Control&, ScrollIntoView) { return false; }
        // Reports the item's state in this scope's multi-selection. See Control-Foundation
        [[nodiscard]] virtual MultiSelectionState multiSelectionStateFor(const Control& item) const;
        // A container above moved its current item out of here, to currentItem (null where none).
        virtual void nestedCurrentItemChange(Control* /*currentItem*/) {}
        // Tells what the item left, from previousItem up to the first control holding currentItem.
        void raiseCurrentItemChange(Control* previousItem, Control* currentItem);
        // The nearest container's current item, else nullptr; CheckSelf::Yes counts this control.
        [[nodiscard]] Control* containerCurrentItem(CheckSelf);
        // The focus is on its way to event.control. This walks from the target up to the root,
        // and any control on that path may retarget the event - a container that owns its items
        // points it at itself - so the write at the end of the walk is what settles it. Acting on
        // the way through is expected: this is where a container brings its focused item in line.
        virtual void nestedControlFocusing(FocusEvent&);
        // Stop propagation to prevent the click on event.control from opening a popup.
        virtual void nestedControlOpeningPopup(PopupOpeningEvent&);
        // What the pointer is on has changed, and it is this control or something inside it. Told
        // to **every** ancestor of the new one, which is what tells this apart from
        // childHoverEnter: that pair rides the walk which invalidates state, and that walk stops at
        // the common parent of the control being left and the one being entered. For a pointer
        // crossing from one item to another the common parent is the panel holding them both, so a
        // container standing above that panel - one holding its items in groups - hears nothing at
        // all.
        //
        // hovered is what Input now reports, and is never null: the hover being given up
        // altogether is not a control being hovered, and hoverLeave is what says it.
        virtual void nestedControlHovered(Control* hovered);
        // The focus has arrived at this control - on it or inside it - or left it. Told to every
        // control whose isFocused() answer changed, **after** the move, so that answer is for the
        // control being told whichever side it is on - which is also why nothing is passed in.
        //
        // A control that only looks different while focused needs none of this: the state is
        // invalidated alongside the call and the focused factor animates itself. This is for a
        // control that **does** something - draws a caret, runs a timer - and would otherwise go on
        // doing it, since adjustFocus reports only the arrival.
        virtual void focusChanged() {}
        // The device, the window's focus or Always show focus has moved. See Control-Foundation
        virtual void inputContextChanged() {}
        // The sizes the styles resolve to have moved. See Control-Foundation
        virtual void styleMetricsChanged() {}
        virtual void sizeChanged();
        void setScaledPosition(ScaledPosition);
        void setScaledSize(ScaledSize);
        void setScaledTop(float value);
        void setScaledLeft(float value);
        void setScaledWidth(float value);
        void setScaledHeight(float value);
        //
        virtual void getControlState(GetStateEvent&) const;
        virtual void adjustMetrics(AdjustMetricsEvent&) const {};

        // Input processing
        // What the platform does with a press here. Whether the pointer stands on the control's
        // own text is a separate answer - see Control::isTextHovered.
        virtual void hitTest(HitTestEvent&) const {}
        // The part of this control a scroll has to show, in this control's own coordinates. The
        // whole of it, unless something smaller inside it is what the scroll is for: a control
        // larger than the viewport is fully visible the moment any part of it is, so a request to
        // show a text box taller than the box scrolling it can end anywhere and still count as
        // answered. A text box names its caret instead.
        //
        // Asked at the moment the scroll runs rather than carried with the request, so a deferred
        // one - FormBase::scrollIntoViewOnAlign - is measured against the layout the pass
        // produced. That is what a caret typed past the bottom of the text depends on: the box's
        // new height and the scroll range that follows it are both the alignment's to give.
        [[nodiscard]] virtual FloatRect scrollHotspot() const;
        //
        virtual void mouseMove(MouseMoveEvent&);
        virtual void nestedMouseMove(const MouseMoveEvent&) {};
        virtual void nestedMouseWheel(MouseWheelEvent&) {}
        virtual void nestedMouseHWheel(MouseWheelEvent&) {}
        // A right click still asks for the context menu until a drag claims the press.
        [[nodiscard]] virtual bool acceptsRightDrag() const { return false; }
        virtual void nestedDrag(DragEvent&);
        //virtual void mouseDown(const MouseDownEvent&) {}
        virtual void nestedPressDown(PressDownEvent&);
        virtual void nestedPressUp(PressUpEvent&) {}
        virtual void click(ClickEvent&);
        virtual void nestedClick(NestedClickEvent&);
        virtual void nestedMiddleClick(NestedMiddleClickEvent&);
        virtual void doubleClick(DoubleClickEvent&);
        virtual void nestedDoubleClick(NestedDoubleClickEvent&);
        virtual void tripleClick(TripleClickEvent&);
        virtual void nestedTripleClick(NestedTripleClickEvent&);
        //
        virtual void hoverEnter();
        virtual void hoverLeave();
        //
        virtual void nestedContextPopup(ContextPopupEvent&);
        virtual void adjustContextPopup(AdjustContextPopupEvent&);
        virtual void nestedSideClick(SideClickEvent&);
        //
        virtual void nestedKeyDown(KeyDownEvent&);
        virtual void nestedKeyUp() {}
        virtual void charPress(CharPressEvent&) {};

        // Painting
        virtual void adjustPaint(AdjustPaintEvent&);
        virtual void adjustViewPort(AdjustViewportEvent&) const {}
        //
        // Text routine (protected)
        virtual void nestedAdjustTooltip(AdjustTooltipEvent&);
        // What this control withholds under the pointer: its own cut text, or a cell's.
        [[nodiscard]] virtual bool overTextAnswer(OverTextAnswer&);
        virtual void adjustText(AdjustTextEvent&) const;
        // Moves where the children begin. The event arrives holding the content padding and
        // carries the scaler with it, so an override states its inset in design units.
        virtual void adjustChildInset(AdjustChildInsetEvent&) const {}
        virtual void adjustTextRect(AdjustTextRectEvent&) const {}
        FloatRect textBounds(const FormContext&, const FloatRect&) const;
        FloatRect textBounds(PaintEvent&) const;

        // Painting an icon is not a button's privilege. The default hands the event to whatever
        // OnDrawIcon was connected, so a control can take an icon as a property; a control that
        // always draws the same mark overrides this instead and pays nothing for it - no member,
        // no connection, just the vtable slot it already has.
        virtual void drawIcon(DrawIconEvent&);
        virtual void paintSurface(PaintEvent&);
        // The outline over the surface, under the children - over them on a root or scrolled body.
        virtual void paintFrame(PaintEvent&);
        virtual void paintChildren(PaintEvent&);
        virtual void paintOverlay(PaintEvent&) {}
        virtual void paintOwnText(PaintEvent&);
        // Draws the text handed in; a control overriding it overrides measureText as well.
        virtual DrawTextResult drawText(PaintEvent&, const FloatRect& textBounds, const Text&);
        DrawTextResult drawTextWithHover(PaintEvent&, const FloatRect& textBounds, const Text&, TextRange hoveredLink);
        DrawTextResult drawTextWithHover(ControlPaintContext&, const FloatRect& textBounds,
            const Text&, TextRange hoveredLink);
        virtual const EditProps* editProps() const { return nullptr; }
        // Visits each text and its selection. See Control-Foundation#control-visitsearchtexts
        virtual void visitSearchTexts(const SearchTextVisitor&);
        // Shows a match a search made current in one of the control's texts.
        virtual void showSearchMatch(std::size_t part, TextRange);
        // Clears the previous match display when the search moves to another text.
        virtual void hideSearchMatch(std::size_t, TextRange) {}
        // Search skips children hidden by the caller. A folded section can still contain matches.
        [[nodiscard]] virtual bool isChildSearchable(const Control&) const { return true; }
        // Opens a folded section or selects a page for focus or a search match.
        virtual void revealChild(Control&) {}
        // Keeps the search over the control and what it holds; only a container keeps one.
        virtual void setSearchResult(SearchResult*);
        // The search every text painted inside the control is drawn with; none keeps its host's.
        [[nodiscard]] virtual SearchResult* searchResult() const { return nullptr; }
        // What the control's text is laid out over, or none. See Control-Foundation#text-format
        [[nodiscard]] virtual const TextFormat* textFormat() const { return nullptr; }
        //
        void calculate(FormBase&);
        ScaledSize measureOwnText(AlignEvent&, ScaledSize box);
        // Measures the text handed in; a control overriding it overrides drawText as well.
        virtual ScaledSize measureText(AlignEvent&, ScaledSize maxDimensions, const Text&);
        [[nodiscard]] bool canUseWrapLimit(ScrollAxis) const;
        [[nodiscard]] float wrapLimit(const AlignEvent&, ScrollAxis, float lengthInDesign,
            float maximum = k_maxFloat) const;
        void rememberWrapLimit(AlignEvent&, ScrollAxis, float length, float& lengthInDesign);
        // The width the own text is measured at. See Control-Foundation#remembered-text-width
        [[nodiscard]] float textWidthLimit(const AlignEvent&) const;
        // Keeps the width an align broke the own text at, and asks for a pass where it changed.
        void rememberTextWidth(AlignEvent&, float width);
        void calculateChildrenSequentially(FormBase&);
        virtual void calculateChildren(FormBase&);
        virtual ScaledSize calculateContent(AlignEvent&);
        // The content a text measured at this size comes to. See Control-Foundation
        [[nodiscard]] virtual ScaledSize contentAroundText(AlignEvent&,
            ScaledSize text) const;
        virtual void alignContent(AlignEvent&, ScaledPosition, ScaledSize&);
        virtual void adjustPlacement(const Scaler&, ScaledPosition&, ScaledSize&) {}
        void align(FormContext&, LayoutPass&, ScaledPosition, ScaledSize);
        //
    protected:
        //
        // helpers to lay out children from a container
        static void setControlScaledSize(Control& control, ScaledSize value) { control.setScaledSize(value); }
        static void setControlScaledPosition(Control& control, ScaledPosition value) { control.setScaledPosition(value); }
        static void setControlScaledWidth(Control& control, float value) { control.setScaledWidth(value); };
        static void setControlScaledHeight(Control& control, float value) { control.setScaledHeight(value); };
        static void setControlScaledTop(Control& control, float value) { control.setScaledTop(value); };
        static void setControlScaledLeft(Control& control, float value) { control.setScaledLeft(value); };

        // Sizes one child. A host whose calculateChildren() does not walk controls() - ButtonBase
        // places its indicator by hand rather than calculating it - has to size the rest itself,
        // and calculate() is protected, so it cannot be reached through a Control& without this.
        static void calculateControl(Control& control, FormBase& form) { control.calculate(form); }

        // The focus moved by a mouse press on pressed, to what its MouseFocus names. See UI-Types
        static void setFocusByPress(Control& pressed);
        // The focus moved to target by a key, whose modifiers a container reads as its gesture.
        static void setFocusByKey(Control& target, KeyModifiers);
        // A key press, and the character it produced, for a child whose focus this host holds.
        static void forwardKeyDown(Control& control, KeyDownEvent& event) { control.nestedKeyDown(event); }
        static void forwardCharPress(Control& control, CharPressEvent& event) { control.charPress(event); }
        // A menu the keyboard asked of this host, for the same child.
        static void forwardContextPopup(Control& control, ContextPopupEvent& event) { control.nestedContextPopup(event); }

        // A lane breaks on its count, or past the stated maximum or the length handed in here.
        static ScaledSize calculateRows(AlignEvent&, ControlSpan, const bool autoWrap,
            std::size_t wrapCount = k_maxSize, float maxContentWidth = k_maxFloat);
        static ScaledSize calculateColumns(AlignEvent&, ControlSpan, const bool autoWrap,
            std::size_t wrapCount = k_maxSize, float maxContentHeight = k_maxFloat);

        static void alignControl(Control*, AlignEvent& parentEvent, ScaledPosition, ScaledSize);
        // What a lane has over what its items measured, divided among those that asked for it.
        static float laneSurplusShare(ControlSpan::iterator begin, ControlSpan::iterator end,
            float laneExtent, float spacing, float (Control::*extent)() const);
        static void alignSingleRow(AlignEvent&, ControlSpan::iterator rowBegin, ControlSpan::iterator rowEnd,
            ScaledPosition, ScaledSize rowSize, ScaledSize& contentDimensions);
        static void alignSingleColumn(AlignEvent&, ControlSpan::iterator colBegin, ControlSpan::iterator colEnd,
            ScaledPosition, ScaledSize colSize, ScaledSize& contentDimensions);

        static void placeControlToHorizontalCenter(Control&, float boundsLeft, float boundsRight);
        static void placeControlToVerticalCenter(Control&, float boundsTop, float boundsBottom);
        static void setControlPlacement(Control&, ScaledPosition, ScaledSize);
        static void offsetControl(Control*, FloatPoint);
        static void setControlParent(Control& control, Control* newParent) { control.m_parent = newParent; }

        // Tells the ancestors above this control that everything inside it is going, deepest
        // first, then detaches those children. The destructor of every class that owns controls
        // is this call and nothing else, and it is the only way a holder above hears about a
        // child: ~Control announces a control while it still has a parent, and the detach here
        // is what takes that parent away.
        //
        // The detach is what the announcement buys. A child announcing itself from inside a
        // half-destroyed owner dispatches nestedControlDeleted on a vtable whose derived
        // overrides are already gone; silencing the child and announcing the subtree from the
        // owner keeps that out and still reaches every holder.
        //
        // The children come from controls(), so the override that answers is the one belonging
        // to the class being destroyed - each owner announces the storage it owns and no other.
        // An owner that detaches on its own leaves its children dying unheard, and a form root's
        // current item or a stack's is left naming freed memory.
        void releaseChildren();

        // **How the control reads**, which is not always where the framework's pointers are: a
        // control with a popup of its own open is still the one being acted on, and this says so
        // while Input::focusHolder names something inside that popup. state() is the other
        // half - what the control **is** - and the two meet here.
        //
        // Reachable by a derived class because a control drawing something the focus decides
        // has to ask the same question the ring and the fill are drawn from, rather than
        // assembling its own answer beside it.
        [[nodiscard]] VisualState visualState() const;

        // **Every control from** `from` **up to but not including** `upTo`, told its visual state
        // may have changed. This is for a state that belongs to a **path** rather than to one
        // control: the pointer entering a control enters everything that control stands in, and a
        // grid's selected cell is in effect in its own row and in every row that row stands in.
        //
        // Reachable by a derived class for the second of those. A control that is on the path
        // without carrying the state answers the same before and after, so it costs the walk
        // one invalidation and nothing else - a grid standing between two rows is walked
        // through like anything else.
        static void invalidateStateUp(Control* from, const Control* upTo, InvalidateEvent);
        // The same walk carried on to the root form: at a popup's root it steps to the control the
        // popup was opened on.
        static void invalidateStateToRoot(Control* from, InvalidateEvent);
        // The text the framework would draw for this control, gathered through the parent so that
        // a host supplying its children's text is asked. Reachable by a control that holds a
        // layout of its own: it has to build that layout from the same text paintOwnText hands to
        // drawText, or it measures one text and shows another.
        // The text this control answers with, gathered into the caller's buffer. What comes back
        // is the answer, which is the buffer only when one had to be built - see
        // AdjustTextEventBase::contribute.
        [[nodiscard]] const Text& adjustedText(const FormContext&, Text&, EventPhase) const;
    protected:
        static constexpr float k_wrapEpsilon{ 0.5f };
    private:
        // A held header can be drawn away from the row that navigation must use.
        [[nodiscard]] FloatRect layoutBoundsInForm() const;
        ControlFlags flags() const { return m_flags; }
        // A pass of its own, so that every handler it runs sees a whole tree. A handler reads the
        // tree - hiding an item, asking a control for its form - and a detach interleaved with
        // the announcements would hand one a sibling whose form is unreachable.
        //
        // The recursion keeps the same ancestors. An owner nested inside this one is going too,
        // so a pointer it holds is one nothing reads again.
        static void announceControlsDeleted(Control& container, Control* ancestors);
        // Every animation running on the container's subtree, stopped through the controller
        // the container can still reach - see releaseChildren.
        static void stopNestedAnimations(Control& container, AnimationController&);
        // The flag bits alone. The constructor binds through these, with nothing laid out yet to
        // ask a layout for; the setters ask on top of them.
        void storeHorizontalAlign(HorizontalAlign);
        void storeVerticalAlign(VerticalAlign);
        void doShownChanged();
        bool revealPath(const Control* until, bool& revealed);
        // Keeps cfChildHidden as the children stand - see firstChildInViewport.
        void noteChildVisibility(const Control& child);
        void doPressUp(PressUpEvent&);
        void doPressDown(PressDownEvent&);
        // Runs own on this control, then nested from here up. True when either was stopped.
        template <typename OwnEvent, typename NestedEvent>
        bool raiseClick(OwnEvent&, void (Control::*own)(OwnEvent&),
            void (Control::*nested)(NestedEvent&));
        void doClick(ClickEvent&);
        [[nodiscard]] bool canOpenPopup(const ClickEventBase&, bool implicit);
        // True when the press was spent - see FormBase::wnd_doubleClick.
        [[nodiscard]] bool doDoubleClick(DoubleClickEvent&);
        // True when the press was spent - see FormBase::wnd_tripleClick.
        [[nodiscard]] bool doTripleClick(TripleClickEvent&);
        [[nodiscard]] bool canClick() const { return enabled(true); }
        // The nearest control at or above this one that is its own ClickTarget, else this one.
        [[nodiscard]] Control& clickReceiver();
        void doHoverEnter();
        void doHoverLeave();
        [[nodiscard]] static FloatRect clipToViewports(FormBase& form, FloatRect area,
            const Control* ancestor);
        void doContextPopup(ContextPopupEvent&);
        void doAdjustMetrics(AdjustMetricsEvent&) const;
        // Paint routine (private)
        void doPaintInitialization();
        void doPaintTextInitialization();
        void doAdjustViewport(AdjustViewportEvent&) const;
        void doAdjustPaint(AdjustPaintEvent&);
        void doPaintSurface(PaintEvent&);
        void doPaintFrame(PaintEvent&);
        void doPainted(PaintEvent&) const;
        bool isScrollBoxBody();
        [[nodiscard]] Control* nearestScrolledChild() const;
        [[nodiscard]] const Control* firstNavigableChild() const;
        // How many children navigation reads - see navigationSlots.
        [[nodiscard]] std::size_t navigationSlotsCount() const;
        // The child at a place in that order, null for an unfilled slot.
        [[nodiscard]] Control* navigationSlot(std::size_t index);
        [[nodiscard]] const Control* navigationSlot(std::size_t index) const
            { return const_cast<Control*>(this)->navigationSlot(index); }
        // Walks event up from this control and settles the focus where the walk leaves it.
        void offerFocus(FocusEvent&);
        // Offers the focus here with no gesture, and no check that this control can take it.
        void setFocusUnchecked();
    private:
        inline static TextEngine s_textEngine{};
        static OnAnimate s_onAnimateState;
    private:
        Control* m_parent{};
        StateFactors m_factors{};
        ControlFlags m_flags{};
        ControlFlags2 m_flags2{ cfDefaultFlags2 };
        std::optional<bool> m_visibilityOverride{};
        float m_textWidthInDesign{}; // the width the last align broke the own text at, zero before
        FloatPoint m_topLeft{};
        ScaledSize m_scaledSize{};
        ScaledSize m_composedMinSize{};
    };

    template<typename Predicate>
    auto Control::enabledWhen(Predicate enabled, const StatePropagation propagation)
    {
        return OnEvent{ [enabled = std::move(enabled), propagation](GetStateEvent& event) {
            event.state.enabled = enabled();
            if (propagation == StatePropagation::Stop)
                event.stopPropagation();
        } };
    }

    template<typename Predicate>
    void Control::bindEnabled(Predicate enabled, const StatePropagation propagation)
    {
        enabledWhen(std::move(enabled), propagation).connectTo(*this);
    }
}
