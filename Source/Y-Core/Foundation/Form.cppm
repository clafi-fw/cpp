module;
#include "../System/EventBindings.h"

export module ClaFi.Core.Foundation :Form;

import :Control;
import :RichControl;
import :Action;
import :PaintEvent;
import :Tooltip;

import ClaFi.Core.Context.FormContext;

import ClaFi.Core.TextEngine.StyleSheet;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Theme;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.AppTheme_Baked;

import ClaFi.Core.Graphics.ShadowPainter;
import ClaFi.Core.Graphics.Canvas;

import ClaFi.Core.System.Events;
import ClaFi.Core.System.Scaler;
import ClaFi.Core.System.UiTypes;

import ClaFi.Core.Context.AppContext;
import ClaFi.Core.System.Utils;
import ClaFi.Core.System.Timer;
import ClaFi.StdLib;
import ClaFi.Core.Graphics.Types;


namespace ClaFi
{
    struct SearchControlResult
    {
        Control* control{};
        FloatPoint relativePt{};
        HitTest hitZone{ HitTest::Client };
        // The pointer stands on the control's own text.
        bool overText{};
        operator bool() { return control; }
    };

    /// @brief The form is closing. sender() is the form.
    export class FormCloseEvent : public EventOf<FormBase>
    {
    public:
        using EventOf<FormBase>::EventOf;
    };

    // The form is asked to close from outside, and may be refused. See Control-Foundation
    export class FormClosingEvent : public EventOf<FormBase>
    {
    public:
        using EventOf<FormBase>::EventOf;
    public:
        // Keeps the window up. The press or the request that asked does nothing else either.
        void refuse() { m_refused = true; }
        [[nodiscard]] bool refused() const { return m_refused; }
    private:
        bool m_refused{ false };
    };

    /// @brief The form gained or lost the window focus. sender() is the form.
    export class FormFocusChangeEvent : public EventOf<FormBase>
    {
    public:
        using EventOf<FormBase>::EventOf;
    };

    /// @brief The form was moved, resized, maximized or restored. sender() is the form.
    export class FormPositionChangeEvent : public EventOf<FormBase>
    {
    public:
        using EventOf<FormBase>::EventOf;
    };

    // The form's window has entered or left fullscreen. See Control-Foundation
    export class FormFullscreenChangeEvent : public EventOf<FormBase>
    {
    public:
        using EventOf<FormBase>::EventOf;
    };

    // The form's content is laid out and nothing asked for another pass. See Control-Foundation
    export class FormAlignedEvent : public EventOf<FormBase>
    {
    public:
        using EventOf<FormBase>::EventOf;
    };

    // Runs the latest request on a later UI turn with a settled layout.
    export class LayoutRequest
    {
    public:
        LayoutRequest();
    public:
        void post(FormBase& form, std::function<void()> task);
        void cancel();
        [[nodiscard]] bool pending() const { return static_cast<bool>(m_task); }
    private:
        void deliver();
    private:
        FormBase* m_form{};
        std::function<void()> m_task{};
        ScopedEventConnection m_aligned{};
        UiTimer m_timer{};
    };

    // A form has taken the root loop and is about to be shown. See Control-Foundation
    export class RootLoopEvent : public EventOf<FormBase>
    {
    public:
        using EventOf<FormBase>::EventOf;
    };

    // The form has painted: the rect, and when the paint began and ended. See Control-Foundation
    export class FormPaintedEvent : public EventOf<FormBase>
    {
    public:
        using TimePoint = std::chrono::steady_clock::time_point;
        FormPaintedEvent(FormBase&, const IntRect& dirtyRect, TimePoint startedAt, TimePoint finishedAt);
        /// @brief What was painted, in surface pixels: the whole surface for a frame of the
        /// window, one control's rect for a repaint of that control.
        [[nodiscard]] const IntRect& dirtyRect() const { return m_dirtyRect; }
        [[nodiscard]] TimePoint startedAt() const { return m_startedAt; }
        [[nodiscard]] TimePoint finishedAt() const { return m_finishedAt; }
    private:
        IntRect m_dirtyRect;
        TimePoint m_startedAt;
        TimePoint m_finishedAt;
    };

    // What closing a form does to it.
    export enum class CloseAction {
        Close,   // the form is destroyed
        Hide     // the form stays alive and leaves the screen
    };

    // Placement and minimum width of a popup anchored to a control or rect. See Control-Foundation
    export struct DropdownPlacement
    {
        FormPlacement placement{ FormPlacement::BottomLeft };
        float clearance{ 1.0f };
        bool matchAnchorWidth{ true };
        float minWidth{};
    };

    // The root control of a form, and the other half of the FormBase pair. See Control-Foundation
    export class FormControlBase : public RichControl
    {
        // The other half of the pair. FormBase holds its root as one of these and asks it for
        // Control::focusDelegate, which is protected: a friend of this class reaches an
        // inherited protected member through an object of this class, and Control's own
        // friendship with FormBase does not.
        friend FormBase;
    public:
        template<typename ...Args>
        FormControlBase(const CreateParams& params, Args&& ...args);
        // **Stops the root's animations while it can still name its form.** Control's own
        // destructor stops them too, but by then getForm is Control's, which walks the parents -
        // and a root has none - so the root's are stopped here, where getForm still answers m_form.
        ~FormControlBase() override;
    public:
        // Where this root's text begins, measured from **this root's** top left. A form placed
        // OverText is placed so that this point lands on the text it covers, which is what puts
        // the two texts on top of each other.
        //
        // The root's top left, not the form's: the root is laid out into the window's geometry,
        // and the geometry is what the platform places. The form's origin is the surface's, a
        // frame margin outside the geometry, and a point measured from it lands the window that
        // margin up and to the left of the text.
        //
        // A root that paints its own text answers with its content padding, since that is where
        // its text starts. A root showing a **child's** text - an in-place editor holds a text
        // box - answers for the child: the child sits inside this control's inset and adds an inset
        // of its own, and neither of those is in this control's padding.
        [[nodiscard]] virtual FloatPoint textOrigin() const;
    protected:
        using RichControl::getForm;
        FormBase* getForm() override;
        // A control under this root is gone, and the form forgets it where this is its top layer.
        void nestedControlDeleted(Control*) override;
        // Where this is the top layer, the form keeps the content control the focus comes from.
        void nestedControlFocusing(FocusEvent&) override;
    private:
        FormBase& m_form;
    };

    export template<typename ControlClass>
        concept ClassOfFormControl = std::derived_from<ControlClass, FormControlBase>;

    export template <ClassOfFormControl ControlClass> class Form;

    export class FormBase : public IForm
    {
        // The root control reports itself as the content while it is being constructed.
        friend FormControlBase;
        // Keeps the line a run of arrow presses holds - see m_navigationLine.
        friend class FocusNavigator;
    public:
        // The role is what kind of window this is, and it is named by whoever builds the form.
        // Nothing about the root is read to arrive at it: what the **window** does with activation
        // and how the **root control** takes part in focus and selection are separate questions,
        // and the root answers its own with its FocusScope and the other input answers. A popup
        // list whose root tracks a current item is the case that needs them apart -
        // WindowRole::Menu, root FocusScope::Yes - and neither can be inferred from the other.
        FormBase(AppContext&, WindowRole, FormControlBase&, Control* popupTarget, FormPlacement);
        // The form this one's window is **owned by**, named outright rather than read off a
        // control. A popup stands on a control and its form is whatever holds that control; a
        // tooltip is a member of the form it belongs to and is built with it, before it is about
        // any control at all - so it has a form to name and no control to name it through.
        FormBase(AppContext&, WindowRole, FormControlBase&, FormBase& ownerForm, FormPlacement);
        ~FormBase() override;
    public:
        DECLARE_EVENT(FormCloseEvent, OnClose, onClose)
        DECLARE_EVENT(FormClosingEvent, OnClosing, onClosing)
        DECLARE_EVENT(FileDragEvent, OnFileDrag, onFileDrag)
        DECLARE_EVENT(FormFocusChangeEvent, OnFocusChange, onFocusChange)
        DECLARE_EVENT(FormPositionChangeEvent, OnPositionChange, onPositionChange)
        DECLARE_EVENT(FormFullscreenChangeEvent, OnFullscreenChange, onFullscreenChange)
        DECLARE_EVENT(FormAlignedEvent, OnAligned, onAligned)
    public:
        // A form has no dispatcher of its own. Its root control is the other half of the same
        // object - Form<T> derives from both - so a form raises its events on the control's
        // dispatcher. That is what lets a handler given as a construction property reach a form
        // event: the pack goes to the root control, and this is the dispatcher it went into.
        //
        template<IsEvent... TEvent, typename... Args>
            requires (sizeof...(TEvent) <= 1)
        EventConnection connectEvent(Args&&... args)
        {
            return m_content.connectEvent<TEvent...>(std::forward<Args>(args)...);
        }
        template<IsEvent TEvent, typename... Args>
        void emitEvent(Args&&... args) const
        {
            m_content.emitEvent<TEvent>(std::forward<Args>(args)...);
        }
        template <IsEvent TEvent>
        void emitEvent(TEvent& event) const { m_content.emitEvent(event); }
        FormContext& context() { return m_context; }
        const FormContext& context() const { return m_context; }
        AppContext& appContext() { return m_appContext; }
        const AppContext& appContext() const { return m_appContext; }
        const AppTheme& theme() const { return m_context.theme(); }
        [[nodiscard]] const ControlIndices& indices() const { return m_context.indices(); }
        const ControlMetrics& styleMetrics(ElementIndex element) const { return m_context.styleMetrics(element); }
        const BakedColors& bakedColors() const { return m_context.bakedColors(); }
        // **The scale this form is drawn at**, and it is read-only from the outside: what a form
        // is drawn at is decided by the monitor it was placed on, or by the form it stands on,
        // and by nothing that merely holds it - see m_scaler.
        const Scaler& scaler() const { return *m_scaler; }
        // Stops this form following the scale of the form under it - see the definition.
        void holdScale();
        // Puts it back to being drawn at the scale of the form under it - see the definition.
        void followScale();
        [[nodiscard]] Control& content() { return m_content; }
        // Drawn over the root, inside the window and in the root's box. See Control-Foundation
        [[nodiscard]] FormControlBase* topLayer() const { return m_topLayer.get(); }
        // Puts a control over the root, or takes the one standing there away.
        void setTopLayer(std::unique_ptr<FormControlBase>);
        // A stack root's current item, else the root - Control keeps focusDelegate protected.
        [[nodiscard]] Control* rootFocusDelegate() { return m_content.focusDelegate(); }
        // The actions whose shortcuts this form answers, asked before the application's and
        // both only after the focused control has had the key.
        [[nodiscard]] Actions& actions() { return m_actions; }
        [[nodiscard]] float contentHeight() const;
        IPlatformWindow& window() const { return *m_window; }
        // How far this form's window holds the focus, from 0 to 1. See Control-Foundation
        [[nodiscard]] float windowFocusedFactor() const;
        // Whether it holds the focus now, which the factor is on its way to.
        [[nodiscard]] bool isWindowFocused() const;
        // A shadow as the rule set colors a window's at that focus. See Control-Foundation
        [[nodiscard]] Graphics::ShadowPainter::Design shadowDesign(OptionalElementIndex colorRules,
            const WindowShadow& shadow, float radius, float windowFocusedFactor) const;
        // A painter baked for the design, kept among the last few asked for. See Control-Foundation
        [[nodiscard]] const Graphics::ShadowPainter& shadowPainter(
            const Graphics::ShadowPainter::Design&);
        // The frame the window is wearing - what the platform applies, not what the root states.
        [[nodiscard]] const WindowFrame& frame() const { return m_frame; }
        // Where the window stands inside its surface: the surface less the frame's margins and
        // its overhang, in surface coordinates - what the screen shows. The root is laid out into
        // it, or into as much of it as the content asked for - see contentExtent.
        [[nodiscard]] FloatRect geometry() const;
        // What kind of window this is. It says nothing about the root control, which answers for
        // itself with Control::focusScope() and the other input answers.
        [[nodiscard]] WindowRole windowRole() const { return m_windowRole; }
        // This form's tooltip. A control raises one about itself through the form it is in -
        // control.form().tooltip().showRightNow(control) - because the window a tooltip shows in is
        // owned by the window holding the control, and the form is what knows which that is.
        [[nodiscard]] Tooltip& tooltip() { return m_tooltip; }
        void focusOnShow(Control&); // reveals, scrolls to, and focuses a control on the next show
        void invalidateAlign();
        // Brings a control into view once the alignment it is waiting for has run. A control
        // that has just been shown, or one whose host has just grown, still measures as it did
        // before, so a scroll asked for now would ask for a rect that no longer applies. Every
        // request made before the pass is answered by the first pass whose layout stands - one
        // laying the content into the window, that no control put back in question - in the
        // order made: a view that picks an item in a list and then shows the page for it asks
        // twice, and both are answered.
        // Laying the form out on the spot instead is what this exists to avoid - a view holding
        // a million items is aligned once per frame, not once per change.
        void scrollIntoViewOnAlign(Control&);
        // The pass being run. A control asks for another through AlignEvent::invalidatePass.
        [[nodiscard]] LayoutPass& layoutPass() { return m_layoutPass; }
        void validateAlign();
        bool contentAligned() const { return m_aligned; }
        // Whether the pass running is measuring to **ask** for a window rather than laying out into
        // the one this form has - its align included. A bound a control carries over from the
        // last layout does not hold over this pass, and a width this pass lays out at is not one
        // to carry over - it is the one the form finds out what it wants in.
        [[nodiscard]] bool isMeasuringPlacement() const { return m_measuringPlacement; }
        void invalidate() const;
        // The content has moved or been laid out again, so anything holding a picture of where it
        // was is holding a picture of somewhere else. An alignment pass says this for itself; a
        // scroll has to say it, because moving the content by its top invalidates the paint and
        // nothing more - see ScrollBox::clientScrolled.
        void contentMoved(const Control&) const;
        // A control has been hidden: the focus leaves it, and a popup standing on it closes.
        void controlHidden(const Control&);
        void invalidateControl(const Control*) const;
        void invalidateRect(const FloatRect& value) const { m_window->invalidateRect(value); }
        // Where a control's own box starts in form space, and where its children start. Both are
        // summed from the root down, which is the order the paint traversal sums them in.
        // Float addition does not associate, so the same terms added from the leaf up land on a
        // different pixel once the coordinates run into the millions - and an invalidated rect
        // that disagrees with the bounds the control then paints at shaves whatever falls
        // outside it. Everything that needs a form-space position goes through here.
        [[nodiscard]] FloatPoint boundsOriginOfControl(const Control*) const;
        [[nodiscard]] FloatPoint contentOriginOfControl(const Control*) const;
        [[nodiscard]] FloatRect rectOfControl(const Control*, bool clipIntoParents = false) const;
        // **The window is a ceiling, not a setting.** What the root may grow to is the window it
        // has, and Control::doAdjustMetrics asks this of the form because a root is the one control
        // with no parent to adjust its metrics. MaxSize is left alone - it is what the form was
        // **built** with, and nothing in the framework writes it. See the definition.
        void adjustRootMetrics(AdjustMetricsEvent&) const;
        [[nodiscard]] Control* popupTarget() const { return m_popupTarget; }
        // What held the focus when its popup came up. See Control-Foundation#control-isfocused
        [[nodiscard]] Control* focusBeforePopup() const { return m_focusBeforePopup; }
        [[nodiscard]] FormBase* popupTargetForm();
        [[nodiscard]] FormBase& rootForm();
        FormBase* activePopup() const { return m_activePopup; }
        // The text control handling commands while this popup edits in place. See Control-Foundation
        [[nodiscard]] virtual Control* inPlaceEditor() { return nullptr; }
        void closeActivePopup();
        bool isKeyboardClick() const { return m_isKeyboardClick; }
        void close();
        // Closes where readyToClose allows - how the window's close button and the system ask.
        void requestClose();
        [[nodiscard]] CloseAction closeAction() const { return m_closeAction; }
        void setCloseAction(CloseAction value) { m_closeAction = value; }
        int execute();
        // Whether this form's loop is the one the application stands on.
        [[nodiscard]] bool holdsRootLoop() const;
        void setPlacementRect(const FloatRect&);
        const FormPlacement placement() const { return m_placement; }
        void setPlacement(FormPlacement);
        void setPlacement(FormPlacement, const FloatRect&);
        void placeUnder(const Control& anchor, DropdownPlacement = {});
        void placeUnder(const FloatRect& anchor, DropdownPlacement = {});
        float dropdownClearance() const { return m_dropdownClearance; }
        void setDropdownClearance(float);
        // The least width the window takes, in design units - a dropdown states the width of the
        // control it fell from. Zero states nothing. Written into the root as a MinSize, which is
        // the floor the placement reads - see adjustRootMetrics.
        [[nodiscard]] float minWidth() const { return m_minWidth; }
        void setMinWidth(float);
        // Whether the window is sized by what is in it. Under AutoFit::Yes every alignment of
        // this form is a placement: the bounds are recomputed from the content each time instead
        // of the content being cut to fit what the window already is.
        [[nodiscard]] AutoFit autoFit() const { return m_autoFit; }
        void setAutoFit(AutoFit value) { m_autoFit = value; }
        // Asked before something **outside** this form closes it - a click on the form behind a
        // popup, the window's own close button. False keeps the window up, and the press that
        // asked does nothing else either.
        //
        // **It is allowed to act**, which is why it is not spelled canClose(): a form holding work
        // the user has not finished settles that work here and answers by whether it could. That
        // is what lets an in-place editor whose value nothing will take stay open and say so,
        // rather than losing the edit to a click somewhere else. close() does not ask - Escape
        // has to work whatever state the form is in. The answer as it stands is the handlers' -
        // see FormClosingEvent - and a form with an answer of its own overrides it.
        [[nodiscard]] virtual bool readyToClose();
    public:
        // Builds a popup window over this form and gives it back to the caller to run. What the
        // root control is - a list that tracks a current item, a panel that tracks nothing - is
        // the root's own business; this names the **window**, and the pack reaches the root
        // untouched.
        template <ClassOfFormControl ControlClass, typename... Args>
        Form<ControlClass> createPopup(Control* ownerButton, Args&&... args);
        void maximize();
        void restore();
        void minimize() { m_window->minimize(); }
        [[nodiscard]] bool isMaximized() { return m_window->isMaximized(); }
        [[nodiscard]] bool isMinimized() { return m_window->isMinimized(); }
        // Asks for the whole screen, or for the placement left for it. See Control-Foundation
        void setFullscreen(bool value) { m_window->setFullscreen(value); }
        [[nodiscard]] bool isFullscreen() const { return m_window->isFullscreen(); }
        // Keeps the screen on while the form's window has the focus. See Control-Foundation
        void setKeepsScreenOn(bool value);
        [[nodiscard]] bool keepsScreenOn() const { return m_keepsScreenOn; }
        // Held above the other windows. Stored with the placement where the platform can set it.
        [[nodiscard]] bool canSetAlwaysOnTop() const { return m_window->canSetAlwaysOnTop(); }
        [[nodiscard]] bool isAlwaysOnTop() const { return m_window->isAlwaysOnTop(); }
        void setAlwaysOnTop(bool value) { m_window->setAlwaysOnTop(value); }
        // The title the window wears, as this form last stated it. Kept here because the platform
        // window takes a title and does not answer for it.
        [[nodiscard]] std::wstring_view windowTitle() const { return m_windowTitle; }
        void setWindowTitle(std::wstring_view);
        // The name this form's placement is kept under, set before show(). See Control-Foundation
        [[nodiscard]] std::wstring_view configName() const { return m_configName; }
        void setConfigName(std::wstring_view value) { m_configName = value; }
        void update();
        [[nodiscard]] Control* controlAtPoint(PointInForm);
        [[nodiscard]] bool rightButtonDown() const { return m_rightButtonTarget != nullptr; }
        [[nodiscard]] Control* controlUnderPointer(); // hit-tests the current pointer position
        [[nodiscard]] PointInForm mousePos() const { return m_mousePos; }
        [[nodiscard]] PointInForm mouseDownPos() const { return m_mouseDownPos; }
        [[nodiscard]] InputStamp mouseDownStamp() const { return m_mouseDownStamp; }
        void setMouseDownPos(PointInForm value) { m_mouseDownPos = value; }
        void offsetMouseDownPos(FloatPoint value) { m_mouseDownPos += value; }
        // Hit-tests the pointer where the form last saw it, which is no act of the mouse's.
        void mouseTick(bool allowDrag = true);
        void mouseTick(PointInForm, bool allowDrag = true);

        // Shows a hidden form or restores and focuses a visible one.
        void showOrActivate(InputStamp);
        void show() { setVisible(true); }
        void hide() { setVisible(false); }
        bool visible() const { return m_visible; }
        void setVisible(bool value);
    public:
        // The layout laid out on the spot, for code whose subject **is** the alignment pass - a
        // page measuring what one costs, with a wait cursor over it. Work that merely needs a
        // finished layout asks for a pass instead: invalidateAlign, or
        // Control::scrollIntoViewOnAlign for a scroll. One pass answers every invalidation made
        // before it, and forcing one here turns N changes into N layouts.
        //void reAlign()
        //{
        //    invalidateAlign();
        //    updateAlign(false);
        //}
    public:
        // IForm ->
        IPlatformWindow& wnd_window() override;
        void wnd_beforePaint() override;
        void wnd_paint(void* nativeContext, IntRect& dirtyRect, Graphics::Bitmap*&) override;
        HitTest wnd_hitTest(PointInForm) override;
        bool wnd_rightButton(PointInForm, InputStamp, bool down) override;
        void wnd_dragModifiersChanged() override;
        void wnd_fileDrag(FileDragEvent&) override;
        void wnd_mouseMove(PointInForm) override;
        void wnd_ncMouseDown(PointInForm, InputStamp) override;
        bool wnd_systemMouseDown() override;
        void wnd_userFrameStarted() override;
        void wnd_userFrameEnded() override;
        void wnd_framePress() override;
        void wnd_frameRelease() override;
        void wnd_mouseDown(PointInForm, InputStamp, bool& handled) override;
        void wnd_mouseUp(PointInForm) override;
        void wnd_middleButton(PointInForm, InputStamp, bool down) override;
        void wnd_doubleClick(PointInForm, InputStamp) override;
        void wnd_tripleClick(PointInForm, InputStamp) override;
        void wnd_mouseLeave() override;
        void wnd_contextMenu(PointInForm*, InputStamp) override;
        void wnd_mouseWheel(PointInForm, float wheelDelta) override;
        void wnd_mouseHWheel(PointInForm, float wheelDelta) override;
        void mouseWheelOrHwheel(PointInForm, float wheelDelta, bool h);
        void wnd_sideButton(PointInForm, SideButton, InputStamp) override;
        void wnd_keyDown(KeyCode, KeyModifiers, bool isRepeat, bool& handled, InputStamp) override;
        void wnd_keyUp() override;
        void wnd_char(wchar_t value) override;
        // Whether a form is this form's popup or one nested on it at any depth.
        [[nodiscard]] bool isNestedPopup(const FormBase*) const;
        void wnd_resize(IntSize surface, const WindowFrame&) override;
        const Graphics::ShadowPainter& wnd_shadowPainter() const override;
        void wnd_posChanged() override;
        void wnd_focusChanged() override;
        void wnd_fullscreenChanged() override;
        void wnd_minimize() override;
        void wnd_maximize() override;
        void wnd_restore() override;
        void wnd_setScalePercent(int) override;
        void wnd_closeRequested() override;
        // <- IForm
    protected:
        void forgetControl(Control*);
        // How much of the monitor's work area this form may take, top to bottom. Nothing reads
        // it: a form is cut to the room its side has, and only when neither side holds it.
        // TODO: this is a share of something only the placement can see. Should it go into
        // WindowPlacement, so a long list scrolls on any screen rather than only where it does
        // not fit?
        virtual float monitorHeightShare() { return 1.0f; }
        void updatePlacement();
        virtual void updateVisibility(); // overriden in TooltipForm for alpha animation
        void clearPopupTarget() { m_popupTarget = nullptr; }
        // The control this form is placed on, and moves along with - see followPopupTarget2.
        [[nodiscard]] virtual const Control* placementTarget() const { return m_popupTarget; }
        // Where that control stands, which the placement rect is carried against.
        [[nodiscard]] virtual FloatRect placementTargetBounds(const Control& target) const
            { return target.boundsInForm(); }
        [[nodiscard]] virtual bool keepsPopupOpenForClick(const Control&) const { return false; }
        // Whether the owner can dismiss this popup on an outside press or a focus change.
        [[nodiscard]] virtual bool dismissOnOutsideClick() const { return true; }
        void rememberPlacementTarget();
        // Whether the user may size this window and drag it by its title while it is still sized
        // by its content. See Control-Foundation
        [[nodiscard]] bool userResizable() const { return m_userResizable; }
        void setUserResizable(bool);
    private:
        using ShadowPainters = std::vector<std::unique_ptr<Graphics::ShadowPainter>>;
        // The line a run of arrow presses keeps, as an offset from the stop it was written on.
        struct NavigationLine
        {
            const Control* holder{ nullptr };   // the stop, compared and never read
            FloatPoint offset{};
        };
    private:
        // What both of the above delegate to. They differ in nothing but how the owner form was
        // arrived at - through the control the popup stands on, or named outright.
        FormBase(AppContext&, WindowRole, FormControlBase&, FormBase* ownerForm, Control* popupTarget, FormPlacement);
        [[nodiscard]] Control* dragOrigin() const;
        void initPlacement();
        void setAnchoredPlacement(FormPlacement, const FloatRect&, float clearance, float minWidth);
        // A setter moved what the placement reads. See Control-Foundation#formalignedevent
        void placementChanged();
    protected:
        void initialize();
    private:
        // Enters the root as a show enters a control, for every role that takes the focus at all.
        void focusEntryPoint();
        [[nodiscard]] bool tryFocusEntry(Control* target);
        // Keeps the content control the focus is leaving for the top layer, to hand it back.
        void rememberContentFocus();
        template<typename Click>
        void dispatchMultiClick(PointInForm, InputStamp, bool (Control::*dispatch)(Click&));
        // Walks nestedKeyDown from `from` up to `until`, exclusive, while the key is unhandled.
        void dispatchKey(Control* from, const Control* until, KeyDownEvent&);
        // The frame this form asks for: the root's, at the scale the form is drawn at. Stated to
        // the window whenever either changes; the window answers through wnd_resize.
        [[nodiscard]] WindowFrame designFrame() const;
        // The border the root states, in whole real pixels - the window draws it around the root.
        [[nodiscard]] int borderWidth() const;
        // The shadow the root states, at the scale the form is drawn at.
        [[nodiscard]] Graphics::ShadowPainter::Design shadowDesign() const;
        void stateFrame();
        // Puts the backend the application is on into the canvas - see the definition for why
        // this is called where it is.
        void stateBackend();
        [[nodiscard]] ScaledPosition frameOrigin() const;
        // What the root is laid out into: the window, cut to what the content measured on a form
        // sized by its content - a grant past that is the platform's rounding.
        [[nodiscard]] ScaledSize contentExtent() const;
        [[nodiscard]] FloatRect rootRect() const; // where the root stands in the surface
        // The root's rect grown by the border drawn around it, which the shadow is cast around.
        [[nodiscard]] FloatRect borderRect() const;
        // Everything one wnd_paint paints: the dirty rect, and the corner squares it touches
        // painted again under a clip - see the definition.
        void paintWindow(void* nativeContext, const IntRect& dirtyRect, Graphics::Bitmap*&);
        // One paint into a rect of the surface, the root's content under the clip path if given.
        void paintPass(void* nativeContext, const IntRect& rect, const Graphics::PixelPath* contentClip, Graphics::Bitmap*&);
        void paintShadow(const FloatRect& dirtyRect, bool cornerPass);
        void paintBorder();
        void scaleFactorChanged(ScaleFactorChangeEvent&);
        void themeSwitched(ThemeSwitchEvent&);
        void styleMetricsSwitched(StyleMetricsSwitchEvent&);
        // Tells the control and every control under it that the theme's sizes have moved.
        static void tellStyleMetricsChanged(Control&);
        void backendSwitched(BackendSwitchEvent&);
        void scaleSwitched(ScaleSwitchEvent&);
        void inputSwitched(InputSwitchEvent&);
        void focusVisibilitySwitched(FocusVisibilitySwitchEvent&);
        void stylesEdited(StylesEditedEvent&);
        // The focused control's chain re-reads its state, to the root form, where that control
        // stands in this form.
        void invalidateFocusedState();
        // The control tree, painted in whatever the application is wearing - over the image it is
        // crossing from while it is between two themes. See the definition.
        void paintContent(const FloatRect& dirtyRect, const Graphics::PixelPath* contentClip);
        void reAlign(bool initPlacementMode);
        void updateAlign(bool initPlacementMode);
        // What this form is placed on, in the parent form's coordinates: the rect it was given,
        // or the pointer itself for a menu the pointer raised.
        [[nodiscard]] FloatRect placementAnchor() const;
        // Tells the window the range a drag is held inside, when a measurement has changed it.
        void stateSizeRange();
        // Takes this form off the scaler it is being drawn at, called on it by the form that
        // owns that scaler as that form goes down. What is left is a scaler of this form's own,
        // carrying the factor that was on screen: the picture stands still, and it stops
        // following anything. A form drawn at a scaler further up is not affected, which is what
        // the comparison inside is for.
        void detachScaler(const Scaler& goingDown);
        // Which scaler this form is drawn at from now on - see the definition.
        void stateScaler(Scaler&);
        void stateWindowFocus();
        void stateScreenHold(); // tells the window whether the screen is held on now
        // Whether this form has taken a scale of its own while still standing on another form -
        // see holdScale.
        [[nodiscard]] bool holdingScale() const
            { return m_popupTargetForm && m_scaler == &m_ownScaler; }
        void followPopupTarget2();
        // Whether this form, or a popup nested on it, is being moved or sized by the user.
        [[nodiscard]] bool holdsFramePopup() const;
        // Takes the active popup down with the control it stood on - see forgetControl.
        void dropActivePopup();
        SearchControlResult controlAt(Control&, PointInControl, FloatRect clipRect);
        SearchControlResult controlAt(PointInForm);
        // Whether a press behind the active popup can proceed. The popup can veto dismissal.
        [[nodiscard]] bool allowPopupPress(const Control* hit);
        // Where the search meets the pointer: held in from a maximized or fullscreen window's edge.
        [[nodiscard]] PointInForm searchPoint(PointInForm) const;
    private:
        // How many designs shadowPainter keeps baked.
        static constexpr std::size_t k_keptShadowPainters{ 4 };
        FormControlBase& m_content;

        // **A form with a parent has no scale of its own.** It stands inside the picture the form
        // under it is drawn in, so it is drawn at that form's scale and takes nothing from the
        // monitor it lands on or from the system - a menu at one scale over a window at another
        // is two sizes of the same design on one screen. m_scaler names whichever scaler this
        // form is drawn at, and a stack of popups all name the one the root carries.
        //
        // m_ownScaler is that scaler for a form with nobody under it, and nothing else reads it:
        // it is also what a child is left holding if the form it stands on goes down first. Every
        // place a scale is stated writes to it by name and is gated on having nobody under it, so
        // none of them can reach a parent's - initPlacement and wnd_setScalePercent for the
        // machine's, initialize and scaleSwitched for the application's.
        Scaler m_ownScaler{ Platform::globalScaleFactor() };
        Scaler* m_scaler;
        // **Scoped**, because a child form is connected to another form's scaler: a connection left
        // in that form's dispatcher would be dispatched to this form after it has gone.
        ScopedEventConnection m_scalerConnection;
        WindowRole m_windowRole;
        FormPlacement m_placement;
        // **What the window got**, as a size: the geometry, inside the frame's margins.
        PlacedWindow m_placed{};
        // The frame the root states, and the frame the platform applies - see WindowFrame.
        WindowFrame m_frameDesign{};
        WindowFrame m_frame{};
        // The shadow around this window's geometry, baked once per design.
        Graphics::ShadowPainter m_shadowPainter;
        // The shadows the content casts, one painter per design - see shadowPainter.
        ShadowPainters m_shadowPainters{};
        // **Two links back, and they go down at different times.** The form is where this popup
        // de-registers itself, and it must still be reachable then; the target is only who gets
        // the focus back, and it may be deleted while the popup is still up - a list rebuilt
        // under an open in-place editor does exactly that. Reading the form out of the target,
        // as one line, means losing the target loses the de-registration with it, and the owner
        // is left holding a pointer to a popup that has gone.
        FormBase* m_popupTargetForm;
        Control* m_popupTarget;
        // **What this form is placed on, in the parent form's coordinates** - see FormPlacement.
        // Under OverText it is the target's text rect, otherwise the target's bounds. A form with
        // no target has none, and Default is placed without reading one.
        FloatRect m_placementRect;
        // Where the target stood when m_placementRect was measured off it. The **difference**
        // between this and where the target stands now is what carries the popup along with it -
        // see followPopupTarget. Recorded rather than the rect being derived again, because an
        // opener places on something **smaller** than the target as often as not: the run of text
        // inside a tile, a cell inside a grid. Only a shift keeps a rect like that intact.
        //
        // In the parent form's coordinates, as the rect itself is, so a step is what the target
        // moved **inside** that form: the form's own window moving leaves it at zero and the rect
        // standing.
        FloatRect m_placementTargetBounds{};
        float m_dropdownClearance{ 4.0f };
        float m_minWidth{ 0.0f };
        // Whether the pass running is measuring to **ask** for a window rather than laying out into
        // the one this form has. Read by adjustRootMetrics, and true only inside updateAlign.
        bool m_measuringPlacement{};
        // What the content measured in the last pass, before it was laid out into anything - see
        // initPlacement and contentExtent, which read it.
        ScaledSize m_calculatedSize{};
        // Which axes the placement gave less on than the content asked for. Only those are a
        // bound on a form whose window came from its content - see adjustRootMetrics.
        bool m_placedShortX{};
        bool m_placedShortY{};
        // The range last given to the window. Negative until one has been, so the first
        // measurement states it whatever it comes to.
        ScaledSize m_statedMinSize{ -1.0f, -1.0f };
        ScaledSize m_statedMaxSize{ -1.0f, -1.0f };
        AutoFit m_autoFit{ AutoFit::No };
        // **The user may take the frame.** Such a form opens its size range while AutoFit still
        // keeps the window around its content, and the first frame gesture fixes both the size and
        // the place. See setUserResizable.
        bool m_userResizable{};
        // The form follows the control it was placed on until the user moves or sizes it.
        bool m_followsTarget{ true };
        // **The popup this form is holding through a frame gesture.** The system's move or size
        // loop takes the focus and gives it back, and that is not the user going elsewhere - see
        // wnd_focusChanged and wnd_userFrameStarted.
        FormBase* m_frameHeldPopup{};
        bool m_visible{};
        bool m_keepsScreenOn{};
        float m_windowFocusedFactor{ 0.0f };
        // The form is where the application context stops being carried down. FormContext below it
        // holds only the theme, so that the TextEngine and everything above it stay clear of the
        // config and DOM stack that AppContext brings with it.
        AppContext& m_appContext;
        std::unique_ptr<IPlatformWindow> m_window{
            m_appContext.platform().createWindow(*this, m_windowRole, popupTargetForm())
        };
        std::wstring m_windowTitle{};
        std::wstring m_configName{};
        Graphics::Canvas m_canvas;
        FormContext m_context;
        ScopedEventConnection m_themeSwitchConnection;
        ScopedEventConnection m_styleMetricsSwitchConnection;
        ScopedEventConnection m_backendSwitchConnection;
        ScopedEventConnection m_scaleSwitchConnection;
        ScopedEventConnection m_inputSwitchConnection;
        ScopedEventConnection m_focusVisibilitySwitchConnection;
        ScopedEventConnection m_stylesEditConnection;
        // The application has moved to another backend and this form has not taken it yet.
        bool m_backendPending{ false };

        Actions m_actions{};

        FormBase* m_activePopup{ nullptr };
        Control* m_focusOnShow{ nullptr };
        CloseAction m_closeAction{ CloseAction::Close };
        //
        bool m_aligned{ false };
        std::vector<Control*> m_scrollIntoViewOnAlign{};
        LayoutPass m_layoutPass{};
        bool m_placementValid{ false };
        // The stored placement is given to the window once, ahead of the first placement.
        bool m_placementRestored{ false };
        // m_layoutInProgress is true by default, so during the construction stage
        // the controlInvalidate() is suppresed.
        bool m_layoutInProgress{ true };
        //
        PointInForm m_mousePos{ k_maxFloat, k_maxFloat };
        bool m_pointerInside{ false }; // a move has placed the pointer here since it last left
        PointInForm m_mouseDownPos{ k_maxFloat, k_maxFloat };
        // What the display server called the press the pointer is still down from. A drag is
        // weighed against the press that began it and never against the move that carries it, so
        // this is taken where the press arrives and read where a request needs it.
        InputStamp m_mouseDownStamp{};
        Control* m_downItem{};
        Control* m_rightButtonTarget{};
        bool m_rightDragged{};
        Control* m_middleButtonTarget{};
        InputStamp m_middleButtonStamp{};
        bool m_isKeyboardClick{};
        // What the next arrow press reads. See Control-Foundation#navigationstep
        NavigationLine m_navigationLine{};
        // A press this form handed to a popup. **The character of a press is queued before the
        // press is answered** - TranslateMessage runs ahead of the dispatch - so if that popup goes
        // down on the press, its character still arrives here, at the control the focus has just
        // been handed back to, and marking the press handled cannot stop it. It stands for one
        // press and no other; see wnd_keyDown, which raises it and clears it, and wnd_char, which
        // spends it once the popup has had its chance at the character.
        bool m_popupTookKey{};
        Control* m_contentFocusBeforeTopLayer{ nullptr };
        // The control holding the focus when this form's popup came up - see updateVisibility.
        Control* m_focusBeforePopup{ nullptr };
        // Declared after everything its controls read, so it goes down before any of it.
        std::unique_ptr<FormControlBase> m_topLayer{};
        // **The last member, and it has to stay last.** It is a form of its own that takes this
        // form's window as its owner, so it is built once everything that window is made of is
        // standing - and it goes down before any of that, which is why ~FormBase takes it down at
        // the top of its body rather than leaving it to the teardown that follows.
        Tooltip m_tooltip{ *this };
    };

    // A form called like the control it hosts - its root is a base. See Control-Foundation#form
    export template <ClassOfFormControl ControlClass>
        class Form : public FormBase, public ControlClass
    {
    public:
        // Where FormBase and Control declare the same name, the window meaning wins. The root
        // control fills the client area and has no sibling to be hidden against, so its own
        // visibility, invalidation and update carry nothing the window's do not. A control that
        // later declares one of these names would be silently overridden here rather than
        // ambiguous, so the list is exhaustive by intent.
        using FormBase::show;
        using FormBase::hide;
        using FormBase::visible;
        using FormBase::setVisible;
        using FormBase::invalidate;
        using FormBase::update;
        // Both bases declare connectEvent and emitEvent - FormBase's are the forwarders that
        // reach the root control's dispatcher, which is the one the control declares for real.
        // They arrive at the same place, so this only says which of the two spellings to take,
        // and the direct one is cheaper to read.
        using ControlClass::connectEvent;
        using ControlClass::emitEvent;
        // Reached through either base, same value both ways.
        using FormBase::appContext;
        using FormBase::theme;
        using FormBase::bakedColors;
        using FormBase::indices;
        using FormBase::styleMetrics;
        using FormBase::scaler;
    public:
        // A form takes the focus unless it says otherwise, so the role is optional and a dialog
        // is what leaving it out means.
        template <typename... Args>
        Form(AppContext& appContext, Control* ownerButton, Args&&... args)
            :
            Form{ appContext, WindowRole::Dialog, ownerButton, std::forward<Args>(args)... }
        {
        }

        template <typename... Args>
        Form(AppContext& appContext, WindowRole windowRole, Control* ownerButton, Args&&... args)
            :
            // Where the window is put when it is first shown.
            FormBase{ appContext, windowRole, content(), ownerButton, READ_PROPERTY(FormPlacement, FormPlacement::Default) },
            ControlClass{ CreateParams{ static_cast<FormBase&>(*this) }, std::forward<Args>(args)... }
        {
            initialize();
        }

        template <typename... Args>
        Form(AppContext& appContext, WindowRole windowRole, FormBase& ownerForm, Args&&... args)
            :
            // Where the window is put when it is first shown.
            FormBase{ appContext, windowRole, content(), ownerForm, READ_PROPERTY(FormPlacement, FormPlacement::Default) },
            ControlClass{ CreateParams{ static_cast<FormBase&>(*this) }, std::forward<Args>(args)... }
        {
            initialize();
        }
    public:
        [[nodiscard]] ControlClass& content() { return static_cast<ControlClass&>(*this); }
    protected:
        void nestedControlDeleted(Control* value) override
        {
            ControlClass::nestedControlDeleted(value);
            forgetControl(value);
        }
    };

    //-------------------------------------------------------------------------

    // FormControlBase

    template<typename ...Args>
    FormControlBase::FormControlBase(const CreateParams& params, Args && ...args)
        :
        RichControl{ params, std::forward<Args>(args)... },
        m_form{ params.form }
    {
    }

    template<ClassOfFormControl ControlClass, typename... Args>
    Form<ControlClass> FormBase::createPopup(Control* ownerButton, Args&&... args)
    {
        // A popup without an anchor still needs an owner to forward input and dismiss it.
        if (!ownerButton)
            return Form<ControlClass>{
                appContext(),
                WindowRole::Menu,
                *this,
                std::forward<Args>(args)...
            };

        return Form<ControlClass>{
            appContext(),
            WindowRole::Menu,
            ownerButton,
            std::forward<Args>(args)...
        };
    }

}
