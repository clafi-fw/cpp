module ClaFi.Core.Foundation;

import :Form;
import :Control;
import :Action;
import :Input;
import :Navigation;
import :Tooltip;
import :TooltipForm;

import ClaFi.Diagnostic.Log;
import ClaFi.Diagnostic.Options;

import ClaFi.Core.TextEngine;
import ClaFi.Core.TextEngine.StyleSheet;
import ClaFi.Core.TextEngine.Text;

import ClaFi.Core.System.Animation;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Scaler;
import ClaFi.Core.System.Utils;

import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.AppTheme_AnimationSlots;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.AppTheme_Baked;
import ClaFi.Core.Graphics.ShadowPainter;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.StdLib;


namespace ClaFi
{
    // **How many passes one frame may spend.** A pass that asks for another converges on the next
    // one, which hands back the width it was measured against, and a box above a wrapping panel
    // can ask once more on top of that. Past this the layout is not converging, and the frame
    // goes out on what the last pass produced rather than the application stopping.
    constexpr int k_maxAlignPasses{ 3 };

    // How deep a maximized window's edge is met, in design pixels. See Control-Foundation
    constexpr float k_edgeReach{ 8.0f };

    namespace
    {
        // The parts of rect outside hole - above it, below it, and beside it between those.
        [[nodiscard]] std::array<FloatRect, 4> partsOutside(const FloatRect& rect,
            const FloatRect& hole)
        {
            const FloatRect gap = {
                std::clamp(hole.left, rect.left, rect.right),
                std::clamp(hole.top, rect.top, rect.bottom),
                std::clamp(hole.right, rect.left, rect.right),
                std::clamp(hole.bottom, rect.top, rect.bottom)
            };
            return { {
                { rect.left, rect.top, rect.right, gap.top },
                { rect.left, gap.bottom, rect.right, rect.bottom },
                { rect.left, gap.top, gap.left, gap.bottom },
                { gap.right, gap.top, rect.right, gap.bottom }
            } };
        }
    }

    namespace
    {
        // **One crossing to a line, one pair to a tick**: how long the frame was on the screen, and
        // how much of that the application spent making it. A frame that was on the screen for
        // two refreshes having worked for three milliseconds waited on something this process
        // does not do - the compositor, the driver; one that worked for twenty-five was busy.
        // Those two answers want opposite fixes, and the period alone cannot tell them apart.
        //
        // The forms of one tick paint back to back, so the work is the whole run of them: the
        // first form's start to the last form's end. Both numbers are therefore known only once
        // the **next** tick begins, which is where the pair is written. The count of forms rides
        // the last pair of the line.
        //
        // A gathered line is written when the next crossing starts, because a line costs a
        // control and a layout of its own, which inside a crossing would be measuring the
        // measurement. A stall longer than the rest between two previews therefore starts a new
        // line, and a line too short to be a crossing is that stall.
        void logCrossingFrame(std::chrono::steady_clock::time_point startedAt)
        {
            using Clock = std::chrono::steady_clock;
            // The forms of one tick follow each other within a fraction of a millisecond, and
            // the shortest tick is four form paints long. Anything between the two is neither.
            constexpr double k_tickGap = 2.0;
            static Clock::time_point s_previous{};
            static Clock::time_point s_tickStartedAt{};
            static std::wstring s_line{};
            static std::size_t s_count{};
            static std::size_t s_forms{};

            // The end of the form before this one, which for the first form of a tick is the end
            // of the whole tick before it.
            const Clock::time_point lastFormEnded = s_previous;
            const Clock::time_point now = Clock::now();
            const double since = lastFormEnded == Clock::time_point{}
                ? 0.0
                : std::chrono::duration<double, std::milli>(startedAt - lastFormEnded).count();
            s_previous = now;

            // Nothing measurable since the last form is that form's own tick carrying on.
            if (since < k_tickGap and s_forms)
            {
                ++s_forms;
                return;
            }

            const double period = s_tickStartedAt == Clock::time_point{}
                ? 0.0
                : std::chrono::duration<double, std::milli>(startedAt - s_tickStartedAt).count();
            const double worked = s_tickStartedAt == Clock::time_point{}
                ? 0.0
                : std::chrono::duration<double, std::milli>(
                    lastFormEnded - s_tickStartedAt).count();
            s_tickStartedAt = startedAt;

            if (s_count and (period > 100.0 or s_count >= 40ull))
            {
                diagnosticLog(Text{ s_line + std::format(L"[{} forms]", s_forms) });
                s_line.clear();
                s_count = 0ull;
            }

            s_forms = 1ull;
            s_line += std::format(L"{:.0f}/{:.1f} ", period, worked);
            ++s_count;
        }
    }

    // Whether a control and every holder between it and the host listing it are shown. An
    // overlay entry stays registered while the holder in between is hidden, and the paint walk
    // reaches a control through its parent's children, so a rect taken from inside a hidden
    // holder stands where no frame has drawn anything.
    [[nodiscard]] static bool shownUpTo(const Control& control, const Control& host)
    {
        for (const Control* item = &control; item && item != &host; item = item->parent())
        {
            if (!item->visible())
                return false;
        }
        return true;
    }
    // FormPaintedEvent

    FormPaintedEvent::FormPaintedEvent(FormBase& form, const IntRect& dirtyRect, TimePoint startedAt,
                                       TimePoint finishedAt)
        :
        EventOf<FormBase>{ form },
        m_dirtyRect{ dirtyRect },
        m_startedAt{ startedAt },
        m_finishedAt{ finishedAt }
    {
    }

    // FormControlBase

    FormControlBase::~FormControlBase()
    {
        stopAnimations();
    }

    FloatPoint FormControlBase::textOrigin() const
    {
        return scaledPadding();
    }

    FormBase* FormControlBase::getForm()
    {
        return &m_form;
    }

    // **The content root is forgotten through Form**, which overrides this and asks the form
    // itself; a top layer has no Form above it, so it asks here.
    void FormControlBase::nestedControlDeleted(Control* control)
    {
        RichControl::nestedControlDeleted(control);
        if (m_form.m_topLayer.get() == this)
            m_form.forgetControl(control);
    }

    // Asked before the walk ends at this root, while Input still names the control the focus is
    // leaving.
    void FormControlBase::nestedControlFocusing(FocusEvent& event)
    {
        if (m_form.m_topLayer.get() == this)
            m_form.rememberContentFocus();
        RichControl::nestedControlFocusing(event);
    }

    // FormBase

    FormBase::FormBase(AppContext& appContext, WindowRole windowRole, FormControlBase& content, Control* popupTarget,
                       FormPlacement placement)
        :
        FormBase{ appContext, windowRole, content, popupTarget ? &popupTarget->form() : nullptr, popupTarget,
                  placement }
    {
    }

    FormBase::FormBase(AppContext& appContext, WindowRole windowRole,
        FormControlBase& content, FormBase& ownerForm, FormPlacement placement)
        :
        FormBase{ appContext, windowRole, content, &ownerForm, nullptr, placement }
    {
    }

    FormBase::~FormBase()
    {
        // **First**, and not left to the member teardown that follows this body. The tooltip is a
        // form of its own whose window this form's window **owns**, and the system destroys an
        // owned window along with its owner - so a tooltip taken down after m_window would be
        // destroying a handle that had already been taken. It also reads this form on its way down.
        m_tooltip.destroyForm();

        // What the form runs under its own key; FormControlBase stops what the root runs.
        m_appContext.animator().stop(this);

        if (m_popupTargetForm && m_popupTargetForm->m_activePopup == this)
            m_popupTargetForm->m_activePopup = nullptr;
        // The owner must not be left holding a popup that is going down.
        if (m_popupTargetForm && m_popupTargetForm->m_frameHeldPopup == this)
            m_popupTargetForm->m_frameHeldPopup = nullptr;
        // Both directions. A popup normally goes first, but nothing enforces it - a popup is a
        // value the caller holds - and a popup left behind reads its owner on the way down.
        if (m_activePopup)
        {
            m_activePopup->m_popupTargetForm = nullptr;
            m_activePopup->m_popupTarget = nullptr;
            m_activePopup->detachScaler(m_ownScaler);
            m_activePopup = nullptr;
        }
    }

    // **The picture stands still and stops following.** The percents are copied over first, so what
    // this form is left drawn at is what it was already showing, and every route that reads the
    // scaler is pointed at the form's own.
    //
    // A form already on its own scaler is left alone rather than re-pointed at it, so asking for
    // a scale it is already holding costs nothing.
    void FormBase::holdScale()
    {
        if (m_scaler == &m_ownScaler)
            return;
        m_ownScaler.setSystemPercent(m_scaler->systemPercent());
        m_ownScaler.setAppPercent(m_scaler->appPercent());
        stateScaler(m_ownScaler);
    }

    // **The form underneath owns the scale again**, which is the state every popup is built in -
    // see m_scaler. A form with nobody under it has nothing to follow and keeps its own.
    //
    // **A placement and not an alignment.** A popup's window is as big as what was in it when the
    // window was placed - see initPlacement, where the size asked for is the content's own - so
    // a scale that has to be measured again is a placement. An alignment lays the content out
    // inside the window that is already there, which cuts it to a size taken at the scale being
    // left, and nothing would ever ask for another: a popup is placed again when the control it
    // stands on moves, and the form underneath is standing still by the time this runs.
    //
    // **Asked for where nothing is being steered.** The press point a drag measures its travel from
    // is not moved here, the way a scaler's own change moves it - see scaleFactorChanged - so a
    // form brought back under a held pointer would answer that pointer at the wrong scale.
    void FormBase::followScale()
    {
        if (!m_popupTargetForm)
            return;
        if (m_scaler == m_popupTargetForm->m_scaler)
            return;
        stateScaler(*m_popupTargetForm->m_scaler);
        stateFrame();
        initPlacement();
        invalidate();
    }

    // **What the form holds of the layer going is let go first** - the press it was given and a
    // scroll waiting on a pass. The layer is replaced before it is destroyed, so its controls are
    // not forgotten one at a time on the way down.
    void FormBase::setTopLayer(std::unique_ptr<FormControlBase> layer)
    {
        if (m_topLayer)
        {
            const FormControlBase& going = *m_topLayer;
            if (m_downItem && going.containsNested(m_downItem))
                m_downItem = nullptr;
            if (m_rightButtonTarget && going.containsNested(m_rightButtonTarget))
            {
                m_rightButtonTarget = nullptr;
                m_rightDragged = false;
            }
            if (m_middleButtonTarget && going.containsNested(m_middleButtonTarget))
            {
                m_middleButtonTarget = nullptr;
            }
            if (m_focusOnShow && going.containsNested(m_focusOnShow, CheckSelf::Yes))
                m_focusOnShow = nullptr;
            std::erase_if(m_scrollIntoViewOnAlign, [&going](const Control* control) {
                return going.containsNested(control);
            });
        }
        m_topLayer = std::move(layer);
        invalidateAlign();
    }

    float FormBase::contentHeight() const
    {
        return m_content.scaledHeight();;
    }

    float FormBase::windowFocusedFactor() const
    {
        // A popup's window never takes the focus, so it reads as the window it stands on.
        if (m_windowRole != WindowRole::Dialog && m_popupTargetForm)
            return m_popupTargetForm->windowFocusedFactor();
        return m_windowFocusedFactor;
    }

    bool FormBase::isWindowFocused() const
    {
        if (m_windowRole != WindowRole::Dialog && m_popupTargetForm)
            return m_popupTargetForm->isWindowFocused();
        return m_window->isFocused();
    }

    FloatRect FormBase::geometry() const
    {
        return FloatRect::FromDimensions(frameOrigin(), m_placed.size);
    }

    void FormBase::invalidateAlign()
    {
        m_aligned = false;
        invalidate();
    }

    void FormBase::focusOnShow(Control& target)
    {
        if (&target.form() != this)
            noReach("focusOnShow: the control belongs to another form");
        m_focusOnShow = &target;
    }

    void FormBase::scrollIntoViewOnAlign(Control& control)
    {
        m_scrollIntoViewOnAlign.push_back(&control);
        // The request needs a pass to answer it. Asking for one costs a flag and a repaint, and
        // an alignment already pending swallows it.
        invalidateAlign();
    }

    void FormBase::validateAlign()
    {
        m_aligned = true;
    }

    void FormBase::invalidate() const
    {
        // wrong: if the client is empty rect then paint and update never called
        //if (m_client)
        //  invalidateControl(&*m_client);

        //
        window().invalidateRect(nullptr);
    }

    void FormBase::contentMoved(const Control& movedControl) const
    {
        if (m_activePopup && movedControl.containsNested(m_activePopup->placementTarget()))
            m_activePopup->followPopupTarget2();
        // A tooltip stands on the control it is about the same way.
        TooltipForm* tooltip = m_tooltip.m_form.get();
        if (tooltip && movedControl.containsNested(tooltip->control()))
            tooltip->followPopupTarget2();
        // The overflown text stands on the words, and travels with them.
        OverTextForm* overText = m_tooltip.m_overTextForm.get();
        if (overText && movedControl.containsNested(overText->control()))
            overText->followPopupTarget2();
    }

    void FormBase::controlHidden(const Control& control)
    {
        // **The focus a hidden top layer control held goes back to the content**, to the control
        // it came from, or where showing the form would put it when that control cannot take it.
        // A notice answered from the keyboard hides its card under the focus.
        if (m_topLayer && m_topLayer->containsNested(&control)
            && control.containsNested(Input::focusHolder()))
        {
            Control* origin = std::exchange(m_contentFocusBeforeTopLayer, nullptr);
            if (!origin || !origin->trySetFocus())
                focusEntryPoint();
        }

        // **A hidden target is as gone as a deleted one.** The popup was placed on where the
        // control stood, and a hidden control stands nowhere: followPopupTarget2 has no rect to
        // carry it to, so the window stays over the place the control left, with its loop running.
        // A strip that hides the tab an editor is over - WhatsClip, when the copy made inside that
        // editor changes the clipboard - is the case that showed it.
        //
        // The whole subtree is asked, since hiding a container hides what is in it without any
        // of it being told. The same way down as a deletion: the target is cleared and nothing is
        // offered.
        const bool popupDropped = m_activePopup
            && control.containsNested(m_activePopup->m_popupTarget);
        if (popupDropped)
            dropActivePopup();

        // **The focus is only ever on something on screen**, so the focus a hidden control holds
        // leaves it - MillScene hiding its title bar for fullscreen under a focused button is the
        // case that showed it. It goes to the nearest control over the hidden one that can take
        // it - the tree a folded row stands in, the strip a hidden tab stands in - and so does the
        // focus a dropped popup hands back, which cannot go to its hidden target. Where nothing
        // over it can, the focus the hidden control holds goes to nobody, and the next key starts
        // at the root.
        const bool focusHidden = control.containsNested(Input::focusHolder());
        if (!popupDropped && !focusHidden)
            return;
        for (Control* over = control.parent(); over; over = over->parent())
        {
            if (over->trySetFocus())
                return;
        }
        if (focusHidden)
            Input::setFocusHolder(nullptr);
    }

    void FormBase::invalidateControl(const Control* control) const
    {
        if (m_layoutInProgress)
            return;
        FloatRect rectOnForm = rectOfControl(control, true);
        AdjustViewportEvent event{ m_context, *control, rectOnForm };
        control->doAdjustViewport(event);
        // **The surface a parent states for the control is repainted with it** - a scrolled body's
        // frame runs round the box's bars, outside the slot the viewport above is narrowed to.
        if (const Control* controlParent = control->m_parent)
        {
            if (const std::optional<FloatRect> surface = controlParent->childSurfaceBounds(*control))
            {
                FloatRect surfaceOnForm = *surface;
                surfaceOnForm.offset(contentOriginOfControl(controlParent));
                surfaceOnForm.intersectWith(rectOfControl(controlParent, true));
                rectOnForm.unionWith(surfaceOnForm);
            }
        }
        window().invalidateRect(rectOnForm.roundedOut());
    }

    FloatPoint FormBase::boundsOriginOfControl(const Control* control) const
    {
        const Control* controlParent = control->m_parent;
        if (!controlParent)
            return control->topLeft();

        // The one place a float offset enters form space, so every rect built from this
        // accumulation - the control's bounds, the part of it still visible, the rect an
        // invalidation covers - names where the control is drawn. See Control::floatOffset.
        return control->topLeft() + control->floatOffset() + contentOriginOfControl(controlParent);
    }

    FloatPoint FormBase::contentOriginOfControl(const Control* control) const
    {
        return boundsOriginOfControl(control)
            + control->childInset(m_context, control->scaledPadding(m_context.scaler()));
    }

    FloatRect FormBase::rectOfControl(const Control* control, bool clipIntoParents) const
    {
        FloatRect outRect = FloatRect::FromDimensions(boundsOriginOfControl(control), control->scaledSize());

        // Clamping reads each parent's box in form space rather than in that parent's own
        // coordinates. The two say the same thing - a shift applies to a bound and to the value
        // compared against it alike - and this way every position in this function comes from the
        // one accumulation order.
        if (clipIntoParents)
        {
            for (const Control* controlParent = control->m_parent;
                 controlParent;
                 controlParent = controlParent->m_parent)
            {
                const FloatPoint origin = boundsOriginOfControl(controlParent);
                outRect.left = std::max(outRect.left, origin.x);
                outRect.top = std::max(outRect.top, origin.y);
                outRect.right = std::min(outRect.right, origin.x + controlParent->scaledWidth());
                outRect.bottom = std::min(outRect.bottom, origin.y + controlParent->scaledHeight());
            }
        }
        return outRect;
    }

    void FormBase::adjustRootMetrics(AdjustMetricsEvent& event) const
    {
        // **The window is the ceiling** - the size the placement granted, or the size the user
        // dragged the frame to. A root measured against more than that is measured for a window
        // nobody has, and the overflow is what ScrollBars::Auto reads in the measuring pass,
        // which is why the window has to be stated here rather than in the align.
        //
        // A ceiling, not a maximum: this is what the form **has**, and MaxSize is what it was asked
        // to be. The two are different facts and the second is not the framework's to write.
        //
        // **On the axes the window actually bounds, and no others.**
        //
        // An axis the placement **refused** bounds every pass that follows it, the pass measuring
        // what to ask for next included. That is the one that matters: a list too long for the
        // room is measured against the room, which is where ScrollBars::Auto sees the overrun and
        // puts the bar up - so the width that placement is then asked for is the width **with** the
        // bar. Leave the ask unbounded and the bar can only ever be discovered afterwards, by
        // which time the window has been sized without it, and the strip comes out of the body:
        // every item stands past the view by exactly that width with its tail under the bar.
        //
        // An axis it granted in full bounds nothing while the form is measuring what to ask for -
        // a form held to the window it is about to replace could never grow, and growing by a
        // scroll bar is exactly what it has to do. Once it is laying content into the window it
        // got, that window bounds both axes if it is the **user's**: a window the user dragged is
        // not an answer to the content, and the content has to fit it or show a bar.
        const bool userSized = m_autoFit == AutoFit::No && !m_measuringPlacement;
        const bool boundX = m_placedShortX || userSized;
        const bool boundY = m_placedShortY || userSized;
        const float clientWidth = scaler().unScale(m_placed.size.x);
        const float clientHeight = scaler().unScale(m_placed.size.y);
        if (boundX && clientWidth > 0.0f)
            event.metrics.maxSize.x = std::min(event.metrics.maxSize.x, clientWidth);
        if (boundY && clientHeight > 0.0f)
            event.metrics.maxSize.y = std::min(event.metrics.maxSize.y, clientHeight);

        // **The floor the window stands on** - the width a dropdown was told to be at least, which
        // is that of the control it fell from. A MinSize, because that is what the placement reads
        // as a floor and what Control::calculate holds the root up by; the ceiling above still
        // wins where the room is short of it. A root stating a wider floor of its own keeps it.
        if (m_minWidth > event.metrics.minSize.x)
            event.metrics.minSize.x = m_minWidth;

        // The corners the window wears: the root's own, or none where the platform squares them.
        event.metrics.radius = scaler().unScale(m_frame.radius);

        // The border is the window's, drawn around the root rather than inside it - see
        // paintBorder.
        event.metrics.border = Thickness::None;
    }

    FormBase* FormBase::popupTargetForm()
    {
        return m_popupTargetForm;
    }

    FormBase& FormBase::rootForm()
    {
        if (m_popupTargetForm)
            return m_popupTargetForm->rootForm();
        return *this;
    }

    void FormBase::closeActivePopup()
    {
        // **A popup being moved or sized is not taken down by the focus change it caused**, even
        // when it stands on a popup of this form. See wnd_userFrameStarted.
        if (holdsFramePopup())
            return;
        if (!m_activePopup)
            return;

        // Innermost first. A popup may have one of its own - a question raised from inside a menu
        m_activePopup->closeActivePopup();
        if (m_activePopup->activePopup())
            // A popup's popup refused to close, so we cannot either
            return;

        // An explicit close request still reaches readyToClose even when outside clicks do not.
        if (!m_activePopup->dismissOnOutsideClick() || !m_activePopup->readyToClose())
        {
            return;
        }

        // Read **afterwards**, both of them. readyToClose is allowed to act, and what it runs may
        // have taken the popup down already - a popup that hides itself clears this pointer on
        // its way out - or deleted the control the focus was to go back to.
        FormBase* popup = m_activePopup;
        if (!popup)
            return;

        // **The target is kept.** The way down hands the focus back to it - see updateVisibility -
        // and that is the whole of what closing a popup from outside owes the form behind it.
        // A menu dismissed by a click on that form, or by the application being deactivated,
        // comes through here and through nothing else, so clearing the target here left the user
        // with nothing focused at all: the next key press had nowhere to go, and the
        // context-menu key had no control to be about.
        //
        // Cleared only where there is a reason to hand the focus to **nobody**, which is
        // forgetControl - the target there is being destroyed.
        Control* target = popup->m_popupTarget;
        popup->close();
        m_activePopup = nullptr;
        if (target)
            target->invalidateState();
    }

    void FormBase::close()
    {
        hide();
        switch (m_closeAction)
        {
        case CloseAction::Close:
            m_window->close();
            break;
        case CloseAction::Hide:
            break;
        default:
            break;
        }
        FormCloseEvent event{ *this };
        emitEvent(event);
    }

    // A form that is not ready stays up, and the request is spent.
    void FormBase::requestClose()
    {
        if (readyToClose())
            close();
    }

    int FormBase::execute()
    {
        const bool claimedRootLoop = appContext().claimRootLoop(*this);
        if (claimedRootLoop)
            appContext().events().emit<RootLoopEvent>(*this);
        show();
        m_window->doLoop();
        if (claimedRootLoop)
            appContext().releaseRootLoop(*this);
        // to use as the exit code from the main func
        // TODO: add and pass an optional param to close()
        return 0;
    }

    bool FormBase::holdsRootLoop() const
    {
        return appContext().rootLoopForm() == this;
    }

    void FormBase::setPlacementRect(const FloatRect& value)
    {
        if (m_placementRect == value)
            return;
        m_placementRect = value;
        rememberPlacementTarget();
        // **A form holding its own scale holds its place.** The rect goes on tracking the control
        // this form stands on, so the placement it comes back to is where that control is by
        // then - but the window is not moved while the hold stands. The hold is there so that a
        // gesture can steer the size of the form underneath without this one moving under the
        // pointer doing the steering, and a form that keeps its size while it walks across the
        // screen is half of that. See followScale, which places it again as the hold ends.
        if (!holdingScale())
            placementChanged();
    }

    void FormBase::setPlacement(FormPlacement value)
    {
        if (m_placement == value)
            return;
        m_placement = value;
        placementChanged();
    }

    void FormBase::setPlacement(const FormPlacement placement, const FloatRect& placementRect)
    {
        setAnchoredPlacement(placement, placementRect, m_dropdownClearance, m_minWidth);
    }

    void FormBase::setAnchoredPlacement(const FormPlacement placement, const FloatRect& anchor,
        const float clearance, const float minWidth)
    {
        const bool moved = m_placement != placement || m_placementRect != anchor;
        if (!moved && m_dropdownClearance == clearance && m_minWidth == minWidth)
            return;

        m_placement = placement;
        m_placementRect = anchor;
        m_dropdownClearance = clearance;
        m_minWidth = minWidth;
        if (moved)
            rememberPlacementTarget();
        placementChanged();
    }

    void FormBase::placeUnder(const Control& anchor, const DropdownPlacement options)
    {
        placeUnder(anchor.boundsInForm(), options);
    }

    void FormBase::placeUnder(const FloatRect& anchor, const DropdownPlacement options)
    {
        const float minWidth = options.matchAnchorWidth
            ? std::max(options.minWidth, scaler().unScale(anchor.width()))
            : options.minWidth;
        setAnchoredPlacement(options.placement, anchor, options.clearance, minWidth);
    }

    void FormBase::setDropdownClearance(const float value)
    {
        setAnchoredPlacement(m_placement, m_placementRect, value, m_minWidth);
    }

    void FormBase::setMinWidth(const float value)
    {
        setAnchoredPlacement(m_placement, m_placementRect, m_dropdownClearance, value);
    }

    // **The range opens before the user asks for it.** A platform offers an edge by the range the
    // window states, so a form that waits for the gesture has nothing to grab: the press that would
    // have started it goes to the control standing there. The window is still fitted to its content
    // until then - see stateSizeRange, which reads this.
    void FormBase::setUserResizable(const bool value)
    {
        if (m_userResizable == value)
            return;
        m_userResizable = value;
        stateSizeRange();
    }

    bool FormBase::readyToClose()
    {
        FormClosingEvent event{ *this };
        emitEvent(event);
        return !event.refused();
    }

    void FormBase::maximize()
    {
        // helps to determine the right monitor
        updatePlacement();
        m_window->maximize();
        
        // stored position is stale anyway
        // mouseTick(true);
    }

    void FormBase::restore()
    {
        m_window->restore();
        
        // stored position is stale anyway
        // mouseTick(true);
    }

    void FormBase::setKeepsScreenOn(const bool value)
    {
        m_keepsScreenOn = value;
        stateScreenHold();
    }

    void FormBase::setWindowTitle(const std::wstring_view value)
    {
        m_windowTitle = value;
        m_window->setTitle(value);
    }

    void FormBase::update()
    {
        m_appContext.animator().externalTimerTick();
        m_window->update();
    }

    Control* FormBase::controlAtPoint(const PointInForm point)
    {
        return controlAt(point).control;
    }

    Control* FormBase::controlUnderPointer()
    {
        return controlAtPoint(m_mousePos);
    }

    Control* FormBase::dragOrigin() const
    {
        if (m_rightButtonTarget)
        {
            return m_rightButtonTarget;
        }
        return Input::isMouseDown() ? m_downItem : nullptr;
    }

    void FormBase::mouseTick(bool allowDrag)
    {
        // to realign stale layout
        wnd_beforePaint();

        Control* pressed = dragOrigin();
        if (allowDrag && pressed)
        {
            DragEvent dragEvent{ *pressed, *this, m_mouseDownPos, m_mousePos, m_mouseDownStamp };
            Control* control = pressed;
            while (control && !dragEvent.propagationStopped())
            {
                control->nestedDrag(dragEvent);
                control = control->m_parent;
                m_appContext.animator().externalTimerTick();
            }
            m_mousePos = dragEvent.currentPos();
            if (dragEvent.hoveredControlLocked())
            {
                if (m_rightButtonTarget)
                {
                    m_rightDragged = true;
                }
                return;
            }
        };

        m_appContext.animator().externalTimerTick();
        if (SearchControlResult searhResult = controlAt(m_mousePos))
        {
            Input::setHoveredControl(
                searhResult.control,
                searhResult.hitZone,
                searhResult.overText
            );
            MouseMoveEvent event{ *this, *searhResult.control, searhResult.relativePt, m_mousePos };
            searhResult.control->mouseMove(event);
            Control* control = searhResult.control;
            do control->nestedMouseMove(event);
            while ((control = control->parent()));
        }
        // The control under the pointer names the shape. The arrow stands in when the pointer is
        // over nothing, which is also what resets it after leaving a control that asked for more.
        const Control* hoveredControl = Input::hoveredControl();
        Platform::setCursor(hoveredControl ? hoveredControl->cursor() : CursorShape::Arrow);
    }

    void FormBase::mouseTick(PointInForm pt, bool allowDrag)
    {
        m_mousePos = pt;
        mouseTick(allowDrag);
    }

    // A theme switch passes over a form nobody can see, so one coming into view states its frame
    // from the theme it comes into - here, because a tooltip replaces updateVisibility.
    void FormBase::setVisible(bool value)
    {
        if (value == m_visible)
        {
            return;
        }
        const bool wasEditor = inPlaceEditor() != nullptr;
        m_visible = value;
        if (m_visible)
        {
            stateFrame();
        }
        updateVisibility();

        // Accepting an edit can move focus while the editor still answers toolbar commands.
        if (m_popupTargetForm && wasEditor != (inPlaceEditor() != nullptr))
        {
            ActionTargetChangeEvent event{};
            m_popupTargetForm->emitEvent(event);
        }
    }

    IPlatformWindow& FormBase::wnd_window()
    {
        return *m_window;
    }

    void FormBase::wnd_beforePaint()
    {
        // **A form nobody can see has no frame to prepare**, and a layout run for one is work for a
        // frame that will never be drawn. A window is sized before it is shown by
        // updateVisibility, which reaches the placement directly and not through here, so
        // nothing that has to happen first happens here.
        if (!m_visible)
            return;

        // **A pass that asked for another is answered before this frame.** The request is raised
        // while the tree is being laid out - a wrapping panel broken at a width the measure never
        // saw, a body handed a viewport the measure ran ahead of - so painting on it shows the very
        // layout the request exists to correct. updateAlign returns at once on a form that is
        // already aligned, so the loop ends the moment nothing asks.
        for (int pass = 0; pass < k_maxAlignPasses; ++pass)
        {
            // A form sized by its content is **placed** again rather than aligned.
            // updateAlign(false) lays the content out inside the window that is already there,
            // which is the wrong way round here: text that has grown would be cut to the old window
            // instead of moving it. initPlacement takes the content's own size and sets the bounds
            // from it.
            if (m_autoFit == AutoFit::Yes && !m_aligned)
            {
                m_placementValid = false;
                updatePlacement();
            }
            else
            {
                updateAlign(false);
            }

            if (m_aligned)
                break;
        }

        // Still asking after the passes allowed. The next frame answers it, which is what keeps a
        // request that cannot converge from holding this one.
        if (!m_aligned)
            invalidate();
    }

    // Timed only while something is connected to FormPaintedEvent - see the event.
    void FormBase::wnd_paint(void* nativeContext, IntRect& dirtyRect, Graphics::Bitmap*& outData)
    {
        // **Ahead of the timing below.** Building a backend is not what a frame costs, and the
        // frame charged with one would stand in the FPS page's worst reading for the rest of the
        // run.
        if (m_backendPending)
            stateBackend();

        const EventDispatcher& appEvents = m_appContext.events();
        if (!appEvents.hasListeners<FormPaintedEvent>())
        {
            paintWindow(nativeContext, dirtyRect, outData);
            return;
        }

        using Clock = std::chrono::steady_clock;
        const Clock::time_point startedAt = Clock::now();
        paintWindow(nativeContext, dirtyRect, outData);
        FormPaintedEvent event{ *this, dirtyRect, startedAt, Clock::now() };
        appEvents.emit(event);
    }

    HitTest FormBase::wnd_hitTest(PointInForm pt)
    {
        SearchControlResult searchResult = controlAt(pt);
        return searchResult.hitZone;
    }

    bool FormBase::wnd_rightButton(const PointInForm point, const InputStamp stamp, const bool down)
    {
        if (down)
        {
            Control* target = controlAtPoint(point);
            if (!target || !target->acceptsRightDrag() || Input::isMouseDown() || m_activePopup)
            {
                return false;
            }
            Tooltip::handleUserInput(this);
            Input::mouseActed(m_appContext);
            m_rightButtonTarget = target;
            m_rightDragged = false;
            m_mouseDownPos = point;
            m_mouseDownStamp = stamp;
            m_mousePos = point;
            return true;
        }

        Control* target = std::exchange(m_rightButtonTarget, nullptr);
        if (!target)
        {
            return false;
        }
        m_mousePos = point;
        if (!std::exchange(m_rightDragged, false))
        {
            PointInForm anchor = m_mouseDownPos;
            wnd_contextMenu(&anchor, m_mouseDownStamp);
            return true;
        }

        // A right drag never runs the left press that can change the selection.
        PressUpHandled handled{ .preventClick = true };
        bool scroll = false;
        PressUpEvent event{
            .form = *this,
            .control = *target,
            .handled = handled,
            .scrollIntoView = scroll,
            .modifiers = Platform::keyModifiers()
        };
        target->doPressUp(event);
        mouseTick(point, false);
        return true;
    }

    void FormBase::wnd_dragModifiersChanged()
    {
        if (Control* source = dragOrigin(); source && source->acceptsRightDrag())
        {
            mouseTick();
        }
    }

    void FormBase::wnd_fileDrag(FileDragEvent& event)
    {
        event.action = FileDropAction::None;
        if (event.phase != FileDragPhase::Leave)
        {
            if (event.phase == FileDragPhase::Drop && event.ask)
            {
                m_mousePos = event.position;
                Input::mouseActed(m_appContext);
            }
            wnd_beforePaint();
        }
        emitEvent(event);
    }

    // **The first move since the pointer came in is an entry.** Win32 sends a window that appears
    // under a still pointer a move all the same, and a Wayland enter arrives as one, so that move
    // says where the pointer is and not that it moved: it hit-tests, and the mouse is left as it
    // is. A dropdown a key opened under the pointer keeps the keyboard on. Every move after it
    // is the mouse driving, whatever is held down.
    void FormBase::wnd_mouseMove(PointInForm pt)
    {
        const bool entering = !m_pointerInside;
        m_pointerInside = true;
        const bool posChanged = m_mousePos != pt;
        m_mousePos = pt;
        if (!posChanged and !entering)
            return;
        if (!entering)
            Input::mouseActed(m_appContext);
        mouseTick();
    }

    void FormBase::wnd_ncMouseDown(PointInForm pt, InputStamp stamp)
    {
        bool handled{};
        wnd_mouseDown(pt, stamp, handled);
        //Tooltip::handleUserInput();
        //closeActivePopup();
    }

    // The system takes this press for itself - it drags the window by its caption and sizes it
    // from its frame - so the framework sees nothing else of it, and a popup standing over this
    // form learns here that the user has gone elsewhere. A menu left up while the window it is
    // about is dragged out from under it is a menu about nothing.
    //
    // A popup that will not go keeps the press, which is the rule a press in the client area
    // follows too - see wnd_mouseDown. What it is refusing to lose is a value the user has still
    // to correct, and moving or sizing the form underneath takes the question with it.
    bool FormBase::wnd_systemMouseDown()
    {
        Tooltip::handleUserInput();
        closeActivePopup();
        return !m_activePopup;
    }

    // **The user has taken the frame.** The window stops following what it was placed on and keeps
    // the size it has, so the drag can carry it where the user takes it. The range it drags inside
    // was opened by setUserResizable, before there was an edge to take hold of.
    //
    // **The owner holds the popup for the length of the gesture.** A move or size loop takes the
    // focus and gives it back, and the owner would otherwise take the popup down on the first of
    // those changes - see wnd_focusChanged.
    void FormBase::wnd_userFrameStarted()
    {
        if (!m_userResizable)
            return;
        if (m_popupTargetForm)
            m_popupTargetForm->m_frameHeldPopup = this;
        if (!m_followsTarget)
            return;
        m_followsTarget = false;
        setAutoFit(AutoFit::No);
    }

    void FormBase::wnd_userFrameEnded()
    {
        if (m_popupTargetForm && m_popupTargetForm->m_frameHeldPopup == this)
            m_popupTargetForm->m_frameHeldPopup = nullptr;
    }

    // **A press on the frame is held before it is a move.** The focus change it causes otherwise
    // takes the popup down before the drag has traveled - see wnd_userFrameStarted.
    void FormBase::wnd_framePress()
    {
        if (m_popupTargetForm)
            m_popupTargetForm->m_frameHeldPopup = this;
    }

    void FormBase::wnd_frameRelease()
    {
        if (m_popupTargetForm && m_popupTargetForm->m_frameHeldPopup == this)
            m_popupTargetForm->m_frameHeldPopup = nullptr;
    }

    void FormBase::wnd_mouseDown(PointInForm pt, InputStamp stamp, bool& /*handled*/)
    {
        // Tricky: instead of capturing the mouse by ourself we let Windows do it
        // by not touching the handled arg here
        //::SetCapture(window().handle());
        PressUpHandled handled = {};

        m_mouseDownPos = pt;
        m_mouseDownStamp = stamp;
        m_downItem = controlAt(m_mouseDownPos).control;

        Tooltip::handleUserInput(this);

        Input::mouseActed(m_appContext);
        mouseTick(pt);
        if (Control* firstHotItem = Input::hoveredControl())
        {
            if (m_activePopup && m_activePopup->m_popupTarget != &firstHotItem->popupOwner()
                && !allowPopupPress(firstHotItem))
            {
                // Refusing dismissal drops both halves of the click.
                m_downItem = nullptr;
                return;
            }
            Input::setMouseDown(*this, handled);
            if (handled.propagationStopped)
                return;
            mouseTick(pt, false);
            if (firstHotItem != Input::hoveredControl())
            {
                if (handled.downControlDirty)
                    m_downItem = Input::hoveredControl();
                Input::setMouseDown(*this, handled, true);
            }
        }
    }

    void FormBase::wnd_mouseUp(PointInForm pt)
    {
        m_mousePos = pt;
        PressUpHandled handled{};
        bool scrollIntoView = true;
        Input::setMouseUp(*this, m_downItem, handled, scrollIntoView);

        Input::mouseActed(m_appContext);
        mouseTick(pt);

        Control* const hit = controlAt(m_mousePos).control;
        // Each press has one release, even when a double click consumes the next press.
        Control* const downItem = std::exchange(m_downItem, nullptr);
        if (!downItem || hit != downItem)
            return;

        if (m_activePopup && m_activePopup->m_popupTarget == &downItem->popupOwner()
            && !m_activePopup->keepsPopupOpenForClick(*downItem))
        {
            // The second press on the popup's owner, on any part of it, closes the popup
            // and does nothing else.
            closeActivePopup();
            return;
        }

        // A mouse button release brings the **interactive** control into view;
        // a press on decoration, a label, or on a container's own surface does nothing.
        if (!handled.propagationStopped && scrollIntoView && downItem->clickTarget() == ClickTarget::Self)
            downItem->scrollIntoView();

        if (!handled.preventClick)
        {
            Control& target = downItem->clickReceiver();
            if (target.canClick())
            {
                ClickEvent clickParams{ target, *this };
                target.doClick(clickParams);
            }
        }
        // do not place any code here because this may be killed in the nestedClick()
    }

    void FormBase::wnd_middleButton(PointInForm pt, const InputStamp stamp, const bool down)
    {
        if (down)
        {
            m_middleButtonTarget = nullptr;
            Tooltip::handleUserInput(this);
            Input::mouseActed(m_appContext);
            if (!m_activePopup)
            {
                if (Control* hit = controlAt(pt).control)
                {
                    m_middleButtonTarget = &hit->clickReceiver();
                    m_middleButtonStamp = stamp;
                }
            }
            return;
        }

        Control* target = std::exchange(m_middleButtonTarget, nullptr);
        if (!target || m_activePopup)
        {
            return;
        }
        Control* hit = controlAt(pt).control;
        if (!hit || &hit->clickReceiver() != target || !target->canClick())
        {
            return;
        }

        NestedMiddleClickEvent event{ *target, pt, m_middleButtonStamp };
        for (Control* control = target; control && !event.propagationStopped();)
        {
            Control* parent = control->parent();
            control->nestedMiddleClick(event);
            control = parent;
        }
    }

    void FormBase::wnd_doubleClick(PointInForm pt, InputStamp stamp)
    {
        // The same question a single press asks, and for the same reason. A double click that
        // reached the form behind an open popup would act on a control the popup is sitting on
        // top of; one the popup refuses to go for is the whole of the gesture.
        if (m_activePopup && !allowPopupPress(controlAt(pt).control))
        {
            return;
        }

        bool handled = false;
        if (SearchControlResult searhResult = controlAt(pt))
            if (searhResult.control == Input::hoveredControl())
            {
                Control& target = searhResult.control->clickReceiver();
                if (target.canClick())
                {
                    DoubleClickEvent event{ target, *this };
                    handled = target.doDoubleClick(event);
                }
            }
        if (!handled)
            wnd_mouseDown(pt, stamp, handled);
    }

    void FormBase::wnd_tripleClick(PointInForm pt, InputStamp stamp)
    {
        // The third press is a press whatever else it is, so everything the second one settles is
        // settled here the same way - see wnd_doubleClick.
        if (m_activePopup && !allowPopupPress(controlAt(pt).control))
        {
            return;
        }

        bool handled = false;
        if (SearchControlResult searhResult = controlAt(pt))
            if (searhResult.control == Input::hoveredControl())
            {
                Control& target = searhResult.control->clickReceiver();
                if (target.canClick())
                {
                    TripleClickEvent event{ target, *this };
                    handled = target.doTripleClick(event);
                }
            }
        // Most controls have nothing to say about a third press, and one that does not read it
        // gets the press it also is - so a run of clicks on a button is a run of clicks.
        if (!handled)
            wnd_mouseDown(pt, stamp, handled);
    }

    void FormBase::wnd_mouseLeave()
    {
        m_middleButtonTarget = nullptr;
        m_pointerInside = false;
        if (Input::hoveredControl() && &Input::hoveredControl()->form() == this)
            Input::setHoveredControl(nullptr);
    }

    void FormBase::wnd_contextMenu(PointInForm* pt, InputStamp stamp)
    {
        if (!pt)
        {
            Input::keyActed(m_appContext);
            if (m_activePopup)
            {
                m_activePopup->wnd_contextMenu(nullptr, stamp);
                return;
            }
        }
        closeActivePopup();
        // A popup that would not go keeps the form: opening a menu over it would overwrite the
        // registration that is the only way back to it, leaving it on screen and reachable by
        // nothing - not the next click, and not Escape.
        if (m_activePopup)
            return;

        if (pt)
        {
            m_mouseDownPos = *pt;
            // The stamp goes with the position: the press that raised this menu where the
            // platform names one, and nothing where it does not - never a press this one is not.
            m_mouseDownStamp = stamp;
            Input::mouseActed(m_appContext);
            mouseTick(m_mouseDownPos);
        }
        update();

        // **The pointer names the control a right-click is about; the keyboard names the focused
        // one.** The hover is where the pointer is and nothing else, so a menu the keyboard raised
        // reads the focus, and a container answering for an item hands the item over.
        Control* it;
        if (pt)
        {
            it = Input::hoveredControl();
            // A right click focuses what a left click would, before the control under it answers
            // - a control showing a menu of its own stops the walk, and nothing above it is told.
            if (it)
                Control::setFocusByPress(*it);
        }
        else
        {
            it = Input::focusHolder();
            // One focus per application: a form that never took it sees a control in another
            // window, and that control is not what this form's key was about.
            if (it && &it->form() != this)
                it = nullptr;
            if (it)
                it = it->focusDelegate();
        }
        // Nothing to raise a menu for - an empty form, or a focus dropped with the control that
        // held it.
        if (!it)
            return;

        ContextPopupEvent event{ *it , *this, pt };
        while (it && !event.propagationStopped())
        {
            it->doContextPopup(event);
            it = it->parent();
        };

        // **A right click on the title bar that nothing claimed is the window's own menu** - the
        // system's, as on every title bar the system draws itself.
        if (pt && !event.propagationStopped() && wnd_hitTest(*pt) == HitTest::Title)
            m_window->showWindowMenu(*pt, stamp);
    }

    void FormBase::wnd_mouseWheel(PointInForm pt, const float wheelDelta)
    {
        mouseWheelOrHwheel(pt, wheelDelta, false);
    }

    void FormBase::wnd_mouseHWheel(PointInForm pt, const float wheelDelta)
    {
        mouseWheelOrHwheel(pt, wheelDelta, true);
    }

    void FormBase::mouseWheelOrHwheel(const PointInForm pt, const float wheelDelta, bool h)
    {
        Tooltip::handleUserInput();
        Input::mouseActed(m_appContext);
        Control* control = Input::hoveredControl();
        if (!control)
            return;
        MouseWheelEvent event{ .form = *this, .control = *control, .delta = wheelDelta, .posOnForm = pt };
        while (control && !event.handled)
        {
            if (h)
                control->nestedMouseHWheel(event);
            else
                control->nestedMouseWheel(event);
            control = control->parent();
        };
    }

    // Walked from the hovered control, as the wheel is. The next step is read before the handler
    // runs, as the key walk reads it: a side button goes back, and going back frees the page.
    void FormBase::wnd_sideButton(PointInForm, const SideButton button, const InputStamp stamp)
    {
        Tooltip::handleUserInput();
        Input::mouseActed(m_appContext);
        Control* control = Input::hoveredControl();
        if (!control)
            return;

        SideClickEvent event{ *control, *this, button, stamp };
        while (control && !event.propagationStopped())
        {
            Control* nextControl = control->parent();
            control->nestedSideClick(event);
            control = nextControl;
        }
    }

    void FormBase::dispatchKey(Control* from, const Control* until, KeyDownEvent& event)
    {
        Control* control = from;
        while (control && control != until && !event.handled)
        {
            // The next step is read **before** the handler runs. A key handler is allowed to do
            // something that outlives the press - open a menu, run an in-place editor - and
            // whatever it opens pumps messages, so the control the walk is standing on may
            // be deleted before it returns. Reading its parent afterwards would be reading a
            // control that has gone.
            //
            // TODO: the parent may go the same way, and this walk has no answer for that.
            // Should a handler that opens something modal be run after the walk unwinds
            // instead of inside it?
            Control* nextControl = control->parent();
            control->nestedKeyDown(event);
            control = nextControl;
        }
    }

    void FormBase::wnd_keyDown(KeyCode key, KeyModifiers modifiers, bool isRepeat, bool& handled, InputStamp stamp)
    {
        // Cleared first, and unconditionally. The flag stands for one press; a press the system
        // translates to no character at all would otherwise leave it standing for the next one,
        // and that one would lose a character it was owed.
        m_popupTookKey = false;

        if (m_activePopup)
        {
            // **Set before the forward**, and never cleared after it. Two reasons, and each on its
            // own is enough:
            //
            // **A nested pump may spend the character inside this call.** A menu item runs its
            // command before it closes the menu, and a command is free to open a dialog or an
            // in-place editor - that runs a message loop of its own, on this stack, and it
            // dispatches the character this press already queued. Set afterwards, the flag would
            // be set too late to be read.
            //
            // **And nothing here may read** `this` **once the forward returns.** A command is
            // allowed to take this form down with it, which is the same hazard the focused-control
            // walk below names.
            //
            // Left standing costs nothing. wnd_char spends it only after declining to forward
            // the character to a popup that is still up, and the next press clears it at the top
            // of this function.
            m_popupTookKey = true;
            m_activePopup->wnd_keyDown(key, modifiers, isRepeat, handled, stamp);
            return;
        }

        KeyDownEvent event{ m_context, key, modifiers, isRepeat, handled, stamp };

        // A held key carries the animations this form is running, the same way a pointer move
        // carries them in mouseTick. UiTimer is WM_TIMER, the lowest priority message there
        // is, so it arrives only when nothing else is queued: a key repeating streams presses
        // and the repaint each one causes, and the timer is held off for as long as the key is
        // held. A glide already in flight - a caret scrolled into view by the previous press -
        // stands still until the key is let go without this.
        //
        // Ticked **before** the press is dispatched, so a handler that asks for a new glide is
        // measuring from where the last one has actually reached.
        m_appContext.animator().externalTimerTick();

        switch (event.key)
        {
        case Keys::Return:
        case Keys::Space:
            m_isKeyboardClick = true;
            break;
        }
        // Every key turns the keyboard on, modifiers included. Reaching for Ctrl or Shift is
        // reaching for the keyboard as much as reaching for a letter is, and the focus has to be
        // visible by the time the key that acts on it arrives - which for a modifier is the whole
        // point of pressing it first.
        //
        // A key still down is not a reach for anything: the system repeats a held key many times
        // a second, and each repeat would turn the keyboard back on under a pointer that is
        // moving, swinging what the two controllers light between the focused item and the item
        // under the pointer for as long as the two are held together.
        //
        // A modifier leaves the mouse on. It names no destination - it qualifies the click or the
        // key that follows.
        if (!event.isRepeat)
        {
            const bool isBareModifier = event.key == Keys::Shift
                || event.key == Keys::Ctrl
                || event.key == Keys::Alt;
            if (isBareModifier)
                Input::modifierActed(m_appContext);
            else
                Input::keyActed(m_appContext);
        }

        if (!event.handled)
        {
            switch (event.key)
            {
            case Keys::Return:
                Tooltip::handleUserInput();
                break;
            }
        }

        // **Escape is the focused control's before it is the tooltip's.** Dismissing a tooltip is
        // what Escape means when nothing else wants it, and the same test below says so once the
        // walk has passed. Answering it here as well took Escape away from any control with a
        // meaning of its own for it, but only while a tooltip happened to be up - an in-place
        // editor showing why a value was refused is exactly that state, and canceling took two
        // presses.

        // **A key pressed during a drag goes along the pressed control's chain first.** The
        // gesture is what the key is aimed at - Escape cancels a carry - whichever control holds
        // the focus. What that walk reached is not told a second time.
        Control* pressed = dragOrigin();
        if (!event.handled && pressed)
        {
            dispatchKey(pressed, nullptr, event);
        }

        // processing focused item
        if (!event.handled)
        {
            Control* control = Input::focusHolder();
            if (!control)
                control = &m_content;
            if (control)
                control = control->focusDelegate();
            Control* until = nullptr;
            pressed = dragOrigin();
            if (pressed)
            {
                until = control;
                while (until && !until->containsNested(pressed))
                    until = until->parent();
            }
            dispatchKey(control, until, event);
        }

        if (!event.handled)
        {
            switch (event.key)
            {
            case Keys::Space:
            case Keys::Return:
                Tooltip::handleUserInput();
                break;
            case Keys::Escape:
                event.handled = Tooltip::stopAndHide();
                break;
            }
        }

        // A shortcut is what a key means when nothing else wants it: the control holding the
        // focus has already had its walk, and the navigator has not seen the key yet. This form
        // answers first, then the application. An open popup never reaches here - the forward at
        // the top of this function hands the key to the popup, which runs the same pipeline and
        // so consults its own scope and then the application's.
        if (!event.handled)
            event.handled = m_actions.runShortcut(event, *this)
                || AppActions::get().runShortcut(event, *this);

        // **Escape closes a window whose closing ends nothing.** The form holding the root loop is
        // what the application stands on, so the key reaches the navigator there instead.
        if (!event.handled)
        {
            switch (event.key)
            {
            case Keys::Escape:
                if (!holdsRootLoop())
                {
                    if (!Tooltip::stopAndHide())
                        close();
                    event.handled = true;
                    return;
                }
                break;
            }

            // Tab can close a drop list during the key walk. Continue from the restored
            // focus in the owner, without delivering the key to its controls a second time.
            FormBase* scope = this;
            if (event.key == Keys::Tab && !visible() && m_windowRole == WindowRole::Menu)
            {
                const Control* focused = Input::focusHolder();
                if (focused && &focused->form() == m_popupTargetForm)
                    scope = m_popupTargetForm;
            }
            FocusNavigator{ *scope }.formKeyDown(event);
        }
    }

    void FormBase::wnd_keyUp()
    {
        // Cleared **before** the forward. A key that opened a popup on its way down has its way up
        // forwarded to that popup, and the flag would otherwise stay set here for as long as the
        // popup is open - Control::isPressed reads it, so the focused item would read pressed.
        // Enter starting an in-place edit is exactly that key.
        m_isKeyboardClick = false;
        if (m_activePopup)
        {
            m_activePopup->wnd_keyUp();
            return;
        }

        Control* control = Input::focusHolder();
        if (!control)
            control = &m_content;
        if (!control)
            return;
        control = control->focusDelegate();

        while (control)
        {
            control->nestedKeyUp();
            if (control->navigationReach() == NavigationReach::Yes
                && control->focusScope() == FocusScope::No)
                control->invalidateState();
            control = control->parent();
        };
    }

    // The device is the key-down's to name, not the character's: a character arrives from the
    // key press that produced it, and that press has already been read. Naming it again here
    // would undo the repeat filter, because a held letter repeats its character too.
    void FormBase::wnd_char(wchar_t character)
    {
        // A menu-class popup never takes the activation, so the characters typed into it arrive
        // at the form that opened it, exactly as its key presses do. The event carries a
        // FormContext, and a control in the popup must be given the popup's own: every form owns
        // its Direct2D device, and a resource made against one form is not valid on another.
        //
        // The forward is conditional on where the focus actually is, which the walk below is
        // conditional on too. The focus is one per application rather than one per window, so a
        // popup can be up with the focus outside it - clicking the control a popup was opened
        // over leaves it open and moves the focus - and forwarding then hands the **popup's**
        // context to a control of this form, which is the thing the paragraph above forbids.
        //
        // **The whole chain**, not this form's own popup alone. Popups stack - a prompt raised from
        // inside a dialog stands on it and registers on **its** form - and a key press reaches the
        // innermost by being forwarded at every level. A character has to travel the same way, or
        // the focus two levels down never matches here, the forward is declined, and the flag
        // below spends the character the press already handed on.
        Control* control = Input::focusHolder();
        if (m_activePopup && control && isNestedPopup(&control->form()))
        {
            m_activePopup->wnd_char(character);
            return;
        }

        // **The character of a press is queued before the press is answered**, so a key this form
        // handed to a popup that the key then **closed** produced nothing for the control behind
        // it: the Enter that chose Select All is the **menu's**, and the box the focus has just
        // come back to must not be given a newline by it. Marking the press handled cannot say
        // this - TranslateMessage has already run by the time anything answers - so the press
        // leaves a flag instead.
        //
        // **Tested after the forward**, so that a popup still up and still holding the focus is
        // given its characters as usual. Reading the flag clears it, so exactly one character
        // is dropped - and only where the popup has gone. A popup still up that does not hold
        // the focus took nothing: its walk started from the control that holds it, which is a
        // control of this form, and the character belongs where the press already went. An
        // in-place editor with its suggestion list up is that shape on every key typed.
        if (m_popupTookKey)
        {
            m_popupTookKey = false;
            if (!m_activePopup)
                return;
        }

        if (!control)
            control = &m_content;
        if (!control)
            return;
        if ((control = control->focusDelegate()))
        {
            CharPressEvent event{ m_context, *control, character };
            control->charPress(event);
        }
    }

    // Whether that form is this form's popup, or one nested on it at any depth. Each level
    // registers on the form below it, so the chain is walked rather than compared.
    bool FormBase::isNestedPopup(const FormBase* form) const
    {
        for (const FormBase* popup = m_activePopup; popup; popup = popup->m_activePopup)
        {
            if (popup == form)
                return true;
        }
        return false;
    }

    void FormBase::wnd_resize(IntSize surface, const WindowFrame& frame)
    {
        // The overhang is taken off like the margins: the content is laid out on the screen.
        const IntSize taken = frame.margins.total() + frame.overhang.total();
        const ScaledSize placed =
            IntSize{ surface.x - taken.x, surface.y - taken.y }.toFloat();

        // **A resize that moved nothing is not a resize.** A window's position is stated whether or
        // not it has changed - see Window::place - and the message stating it arrives here all
        // the same, so a placement pass that agreed with the window would throw away the
        // alignment it had just made. A Wayland configure can confirm a size already granted
        // by placement while the canvas is still waiting for its first resize.
        if (frame == m_frame && placed == m_placed.size
            && surface.x == m_canvas.width() && surface.y == m_canvas.height())
        {
            return;
        }

        m_frame = frame;
        m_placed.size = placed;
        m_canvas.resize(surface);

        // **The pass is left to the frame, and the frame is asked for at once.** On Win32 update()
        // paints inside this call, which is inside SetWindowPos: a sizing loop takes pointer
        // input ahead of anything posted, so a frame left to the queue waits for the pointer to
        // stop. On Wayland update() only marks the window, and the idle drains every queued
        // configure before it paints, so a drag costs one pass at the last size rather than one
        // per pointer step for sizes already gone.
        invalidateAlign();
        update();
    }

    const Graphics::ShadowPainter& FormBase::wnd_shadowPainter() const
    {
        return m_shadowPainter;
    }

    void FormBase::wnd_posChanged()
    {
        FormPositionChangeEvent event{ *this };
        emitEvent(event);
    }

    void FormBase::wnd_focusChanged()
    {
        stateWindowFocus();
        stateScreenHold();
        FormFocusChangeEvent event{ *this };
        emitEvent(event);

        // A focus change is not always the user going elsewhere. A popup being moved or sized
        // takes the focus and gives it back, and the owner held it from the start of that gesture;
        // taking it down here closed a message box on the very click that began to move it.
        if (m_frameHeldPopup && m_activePopup != m_frameHeldPopup)
        {
            m_frameHeldPopup = nullptr;
        }

        // Wayland can restore focus after the owner has opened a popup with a dialog's result.
        if (!isWindowFocused())
        {
            closeActivePopup();
        }
    }

    void FormBase::wnd_fullscreenChanged()
    {
        FormFullscreenChangeEvent event{ *this };
        emitEvent(event);
    }

    void FormBase::wnd_minimize()
    {
    }

    void FormBase::wnd_maximize()
    {
    }

    void FormBase::wnd_restore()
    {
    }

    void FormBase::wnd_setScalePercent(int value)
    {
        // The platform tells every window its own DPI, and a form standing on another is not
        // free to take it: it is drawn at that form's scale - see m_scaler - and follows the
        // change through the scaler it shares when the form underneath takes it.
        if (m_popupTargetForm)
            return;
        m_ownScaler.setSystemPercent(value);
    }

    void FormBase::wnd_closeRequested()
    {
        requestClose();
    }

    void FormBase::forgetControl(Control* item)
    {
        if (m_downItem == item)
            m_downItem = nullptr;
        if (m_rightButtonTarget == item)
        {
            m_rightButtonTarget = nullptr;
            m_rightDragged = false;
        }
        if (m_middleButtonTarget == item)
        {
            m_middleButtonTarget = nullptr;
        }
        if (m_contentFocusBeforeTopLayer == item)
            m_contentFocusBeforeTopLayer = nullptr;
        if (m_focusBeforePopup == item)
            m_focusBeforePopup = nullptr;
        if (m_focusOnShow == item)
            m_focusOnShow = nullptr;
        std::erase(m_scrollIntoViewOnAlign, item);
        // **The popup goes with the control it is over.** A list rebuilt under an open in-place
        // editor deletes the item being edited, and a popup is placed, sized and aimed by that
        // control: what would be left is a window standing over nothing, with a modal loop still
        // running underneath it. Nothing else would ever take it down - the user cannot reach it,
        // and every ending it has runs through a control that no longer exists. Each rebuild
        // would leave one more on screen.
        //
        // **Not through** closeActivePopup: that asks readyToClose, and there is nothing left to
        // argue about. A popup refuses to close in order to keep a value the user must correct,
        // and the place that value was going has just gone.
        //
        // The target and the focus it was taken from are cleared **first**, so the way down hands
        // the focus to nobody rather than to a control being destroyed - the popup reads both
        // there. m_popupTargetForm carries the de-registration and is untouched by this.
        if (m_activePopup && m_activePopup->m_popupTarget == item)
            dropActivePopup();
    }

    void FormBase::updatePlacement()
    {
        if (m_placementValid)
            return;

        m_placementValid = true;
        // **Before the first placement**, which is what reads it - a platform that names a window
        // to the display server has to do so before that window is first placed.
        if (!m_placementRestored && !m_configName.empty())
        {
            m_placementRestored = true;
            m_appContext.restoreFormPlacement(m_configName, *this);
        }
        initPlacement();
    }

    void FormBase::updateVisibility()
    {
        FormBase* popupTargetForm = nullptr;
        if (m_windowRole == WindowRole::Menu)
            popupTargetForm = this->popupTargetForm();

        if (visible())
        {
            // A form holds one popup, and the registration below is the only way back to it - so
            // the one it holds goes down first, the way a click outside takes it.
            if (popupTargetForm && popupTargetForm->m_activePopup != this)
                popupTargetForm->closeActivePopup();

            // **Where the focus stays**, taken before anything here moves it: the path runs on
            // through it while the popup is up, and the focus goes back to it as the popup goes.
            if (popupTargetForm)
            {
                Control* holder = Input::focusHolder();
                const bool inOwner = holder && &holder->form() == popupTargetForm;
                popupTargetForm->m_focusBeforePopup = inOwner ? holder : nullptr;
            }

            if (Control* target = m_focusOnShow; target && target->canTakeFocus())
            {
                target->reveal(m_content);
                if (m_focusOnShow == target)
                    target->scrollIntoViewOnAlign();
            }
            updatePlacement();

            m_window->show();

            // **Registered before the focus moves**, so that the path the focus moves onto
            // already runs through the control the focus is taken from - see Control::isFocused.
            // That control and everything it stands in are on the path before and after, so none
            // of them is told the focus left: a text box keeps its caret blinking for as long as
            // the menu is up, its own or one a tool button dropped.
            if (popupTargetForm)
            {
                popupTargetForm->m_activePopup = this;
                // The target is tested apart from the form it lives in. A popup may outlive the
                // control that opened it, and the two links go down separately - see
                // m_popupTargetForm.
                if (m_popupTarget)
                    m_popupTarget->invalidateState();
            }

            // **Every window but a tooltip is entered as it comes up**, at its root's current item -
            // which is how a dialog opens on its default answer. The focus cannot already be
            // inside: it lands only on a control in a window that is up.
            if (m_windowRole != WindowRole::Tooltip)
                focusEntryPoint();
        }
        else
        {
            // **While the window is still up**, which is the only time its placement can be read.
            if (!m_configName.empty() && m_placementRestored)
                m_appContext.storeFormPlacement(m_configName, *this);
            m_window->hide();
            // **Handed back while the popup is still registered**, the way it went in: the control
            // the focus was taken from is on the focus path before and after, and only the popup's
            // own controls are told the focus left. It is cleared only once the popup is no longer
            // registered, which is what keeps it on the path through the hand-back.
            //
            // **Back where it was when the popup came up**, so a tool button pressed without taking
            // the focus leaves it on the work it was on, and a control that opened its menu from
            // the keys gets it back. The target stands in where that control cannot take it - or
            // where no control of the form held it - and **unchecked**, so a target that takes no
            // focus is handed it too.
            Control* origin = popupTargetForm ? popupTargetForm->m_focusBeforePopup : nullptr;
            if (!origin || !origin->trySetFocus())
            {
                if (m_popupTarget)
                    m_popupTarget->setFocusUnchecked();
            }
            if (popupTargetForm)
            {
                if (popupTargetForm->m_activePopup == this)
                {
                    popupTargetForm->m_activePopup = nullptr;
                    popupTargetForm->m_focusBeforePopup = nullptr;
                }
                if (m_popupTarget)
                    m_popupTarget->invalidateState();
            }
        }
    }

    FormBase::FormBase(AppContext& appContext, WindowRole windowRole, FormControlBase& content,
        FormBase* ownerForm, Control* popupTarget, FormPlacement placement)
        :
        m_content{ content },
        // **The form underneath owns the scale.** Its own pointer is taken rather than its scaler,
        // so a popup opened from a popup is drawn at the same scale the whole stack is, and a
        // form with nobody underneath is drawn at its own.
        m_scaler{ ownerForm ? ownerForm->m_scaler : &m_ownScaler },
        // Connected to whichever that is: a change to the scale this form is drawn at is a
        // change to this form, whether or not the scaler belongs to it.
        m_scalerConnection{ m_scaler->connectEvent<ScaleFactorChangeEvent>(this, &FormBase::scaleFactorChanged) }, // red squiggles in declaration

        m_windowRole{ windowRole },

        // The backend type belongs to the application - see WindowApplication<Platform, Backend>. It
        // reaches here as a factory on the AppContext, so this stays a single non-template
        // construction whatever the application chose. m_window is declared before m_canvas and is
        // built by then; the parameter is used rather than m_appContext, which is declared after.
        m_canvas{ appContext.createBackend(*m_window, m_placed.size.roundOut()) },

        m_appContext{ appContext },
        m_context{ appContext.platform(), appContext.indices(), appContext.theme(),
            appContext.bakedColors(), appContext.styleMetrics(), m_canvas, *m_scaler },
        m_themeSwitchConnection{
            appContext.events().connect<ThemeSwitchEvent>(this, &FormBase::themeSwitched)
        },
        m_styleMetricsSwitchConnection{
            appContext.events().connect<StyleMetricsSwitchEvent>(this,
                &FormBase::styleMetricsSwitched)
        },
        m_backendSwitchConnection{
            appContext.events().connect<BackendSwitchEvent>(this, &FormBase::backendSwitched)
        },
        m_scaleSwitchConnection{
            appContext.events().connect<ScaleSwitchEvent>(this, &FormBase::scaleSwitched)
        },
        m_inputSwitchConnection{
            appContext.events().connect<InputSwitchEvent>(this, &FormBase::inputSwitched)
        },
        m_focusVisibilitySwitchConnection{
            appContext.events().connect<FocusVisibilitySwitchEvent>(this,
                &FormBase::focusVisibilitySwitched)
        },
        m_stylesEditConnection{
            StyleSheet::events().connect<StylesEditedEvent>(this, &FormBase::stylesEdited)
        },
        m_popupTargetForm{ ownerForm },
        // Whichever part of its face the popup was opened on. See Control-Foundation#popup-owner
        m_popupTarget{ popupTarget ? &popupTarget->popupOwner() : nullptr },
        m_placement{ placement },

        // red squiggles in declaration
        m_placementRect{ m_popupTarget ? m_popupTarget->boundsInForm() : FloatRect{} }

    {
        setWindowTitle(appContext.appName().plainText());
        // The rect above and where the target stood when it was measured travel together from here
        // on - see followPopupTarget.
        rememberPlacementTarget();
    }

    void FormBase::initPlacement()
    {

        // A window standing on the pointer hangs off the point itself; one dropped from a control
        // stands clear of what it dropped from.
        const bool onPointer = Input::mouse().active() &&
            (m_placement == FormPlacement::ContextMenu || m_placement == FormPlacement::Mouse);

        WindowPlacement request{};
        request.placement = m_placement;
        request.anchorRect = placementAnchor();

        // **A fresh negotiation every time.** What the last placement refused says nothing about
        // what this one will, and a form still held to it could not grow back when what is in it
        // shrank - see adjustRootMetrics, which is the only reader.
        m_placedShortX = false;
        m_placedShortY = false;

        // **What this placement starts from**: the scale the content is about to be measured at,
        // and the window standing from the last one. The two disagree wherever a form has been
        // handed a scale since it was placed - see adjustRootMetrics, which reads the window in the
        // factor's own units.
        if constexpr (Diagnostic::Options::logFormPlacement())
        {
            diagnosticLog(std::format(
                L"place enter  factor {:.3f}  window {:.0f} {:.0f}  autoFit {}",
                scaler().factor(), m_placed.size.x, m_placed.size.y,
                m_autoFit == AutoFit::Yes),
                &m_content);
        }

        // **Three at most, and each pass is a whole answer**: measure what the content asks for,
        // place the window on it, lay the content out into what it got. Two things send it round
        // again, and neither is knowable before the step that finds it.
        //
        // **The window moving under the pass.** Setting its bounds resizes it, and the resize
        // invalidates the alignment before place() returns; a scale taken from the monitor it
        // landed on does the same. Only a form with nobody underneath sees a scale change at all:
        // a popup is drawn at its parent's scale wherever it lands - see m_scaler.
        //
        // **What the last step measured.** Laying the content out into the window is where a
        // ScrollBox discovers it needs a bar, and a bar makes the content **wider** than the window
        // just granted for it. A form sized by its content is then a scroll bar too narrow: the
        // strip comes out of the body instead, and every Fill item in it stands past the view
        // with its tail under the bar. That pass cannot ask for another placement from inside
        // itself - updateAlign marks the form aligned before it runs, so a request raised in it
        // is lost - so it is asked here, where what was measured and what was granted can be
        // compared.
        for (int pass = 0; pass < 3; ++pass)
        {
            // **The ask pass has to actually run.** updateAlign returns at once on a form that is
            // already aligned, and the pass before this one left it that way - so without this
            // the size asked for is not a measurement at all: it is what the last **align** left on
            // the root, which is the window it was laid out into. The placement is then handed
            // back the window it already granted, agrees with itself, and the content that no
            // longer fits stands past it.
            m_aligned = false;
            updateAlign(true);
            request.size = m_content.scaledSize();
            // **The floor the content states** - the MinSize set on the root or anywhere below it,
            // composed up the tree, and zero where nobody set one. The placement reads it instead
            // of asking whether this form may be shortened.
            request.minSize = m_content.composedMinSize();
            request.maxSize = scaler().scale(m_content.maxSize());
            request.textOrigin = m_content.textOrigin();
            request.clearance = onPointer ? 0.0f : scaler().scale(m_dropdownClearance);
            request.screenMargin = scaler().scaled4;
            m_placed = m_window->place(request);

            // **What the pass asked for and what it got.** An ask that matches the content and a
            // grant short of it is the placement refusing; an ask already short of the content
            // is a measure that was bounded before it ran.
            if constexpr (Diagnostic::Options::logFormPlacement())
            {
                diagnosticLog(std::format(
                    L"place pass {}  ask {:.0f} {:.0f}  got {:.0f} {:.0f}"
                    L"  refused {} {}  aligned {}",
                    pass,
                    request.size.x, request.size.y,
                    m_placed.size.x, m_placed.size.y,
                    m_placed.size.x < request.size.x,
                    m_placed.size.y < request.size.y,
                    m_aligned),
                    &m_content);
            }

            // **The placement moved something this pass was measured against.** Setting the
            // window's bounds resizes it, and the resize invalidates the alignment before place()
            // has even returned; a scale taken from the monitor it landed on does the same. Either
            // way what was just placed was measured against something that no longer holds, so
            // nothing is laid out into it and the next pass measures again.
            if (!m_aligned)
                continue;

            // **Once refused, refused for the rest of the cycle.** The next pass asks for the size
            // that refusal produced - a list measured against the room, with the bar it needs -
            // and being granted **that** is not the placement changing its mind. Recomputed instead
            // of accumulated, the axis would read as granted again, the ceiling would come off,
            // and the next measurement would go back to asking for the height it cannot have.
            m_placedShortX = m_placedShortX || m_placed.size.x < request.size.x;
            m_placedShortY = m_placedShortY || m_placed.size.y < request.size.y;

            // **Laid out against the rect it actually got**, which is not always the one it asked
            // for: the size above came from what the content wanted, and the placement is free to
            // give it less - the room the side it took had, or what the work area could hold. A
            // window that could not grow has to wrap its text rather than cut it, and one that
            // was made shorter has to show what fell past the cut, which is the scroll bar coming
            // up. Only a pass measured against the window does either - see adjustRootMetrics.
            // A grant past the ask is not laid out into - see contentExtent.
            //
            // The alignment is put back in question deliberately: the pass above left it valid,
            // and its own guard would otherwise return before doing anything.
            m_aligned = false;
            updateAlign(false);

            // A form whose window is the **user's** stands at whatever its content came to, and
            // this is the end of it. A form whose window came from its content asks again while
            // what it measured in that window differs from what it asked for - which is how the bar
            // that pass put up gets a window wide enough to hold it. A grant past the ask is the
            // platform's rounding and asks for nothing.
            if (m_autoFit == AutoFit::No || m_calculatedSize == request.size)
                break;
        }
        // Aligned unless the last pass asked for another, which the frame answers - see
        // wnd_beforePaint.
        m_aligned = m_layoutPass.valid();
    }

    // **A form nobody can see is placed by** show(). A pass run here would raise its
    // FormAlignedEvent while the form is hidden, and show() would then find the placement valid and
    // run none. See Control-Foundation#formalignedevent
    void FormBase::placementChanged()
    {
        if (!m_placementValid)
            return;
        if (!m_visible)
        {
            m_placementValid = false;
            return;
        }
        initPlacement();
    }

    void FormBase::initialize()
    {
        // **The size the application is at**, so a window opened after a change matches the windows
        // already up. A form standing on another takes nothing here: it is drawn at that form's
        // scale and follows through the scaler it shares - see m_scaler.
        if (!m_popupTargetForm)
            m_ownScaler.setAppPercent(m_appContext.scalePercent());
        stateFrame();
    }

    // **A form is entered, not stepped through**, the way any shown control is: at the root's
    // current item - a dropdown's selected entry, a dialog's default answer - and at the first stop
    // where it has none. A Tab emulated from the entry would land one item past it.
    void FormBase::focusEntryPoint()
    {
        if (Control* target = std::exchange(m_focusOnShow, nullptr); target && target->trySetFocus())
        {
            m_navigationLine = {};
            target->scrollIntoView();
            return;
        }
        FocusNavigator{ *this }.enterShown(m_content);
    }

    // A move between the layer's own controls keeps the one the focus first came in from. Focus
    // coming from nowhere, or from another window, keeps none.
    void FormBase::rememberContentFocus()
    {
        Control* holder = Input::focusHolder();
        if (holder && m_topLayer->containsNested(holder))
            return;
        const bool fromContent = holder && m_content.containsNested(holder);
        m_contentFocusBeforeTopLayer = fromContent ? holder : nullptr;
    }

    WindowFrame FormBase::designFrame() const
    {
        if (m_placement == FormPlacement::DragPreview)
        {
            return {};
        }
        const ControlMetrics& metrics = m_content.metrics();
        const WindowShadow& shadow = metrics.shadow;
        const Scaler& scaler = this->scaler();

        WindowFrame result{};
        result.radius = scaler.scaleF(metrics.radius);
        result.border = borderWidth();

        // **The margins hold the border, and the shadow past it** - the painter's reach, read after
        // stateFrame has handed it the design.
        const int border = result.border;
        result.margins = { border, border, border, border };
        if (shadow.opacity > 0.0f && shadow.blur > 0.0f)
        {
            const Graphics::ShadowPainter::Reach reach = m_shadowPainter.reach();
            result.margins.left += static_cast<int>(std::ceil(reach.left));
            result.margins.top += static_cast<int>(std::ceil(reach.top));
            result.margins.right += static_cast<int>(std::ceil(reach.right));
            result.margins.bottom += static_cast<int>(std::ceil(reach.bottom));
        }
        return result;
    }

    // Whole pixels, as a stroke is drawn.
    int FormBase::borderWidth() const
    {
        return static_cast<int>(scaler().scaledStrokeWidth(m_content.metrics().border));
    }

    // **Colored as the rule set colors a window's shadow**, at the focus it is given: the root's
    // rule set at its window's focus for the window's own, a card's own for a card over it.
    Graphics::ShadowPainter::Design FormBase::shadowDesign(const OptionalElementIndex colorRules,
        const WindowShadow& shadow, const float radius, const float windowFocusedFactor) const
    {
        const Scaler& scaler = this->scaler();
        const Color rgb = bakedColors().windowShadow(colorRules, windowFocusedFactor).toColor();
        const ColorByte alpha = static_cast<ColorByte>(std::lround(shadow.opacity * 255.0f));
        return {
            .shadow = {
                .color = Color{ rgb.red, rgb.green, rgb.blue, alpha },
                .blur = scaler.scaleF(shadow.blur),
                .offset = scaler.scaleF(shadow.offset),
                .spread = scaler.scaleF(shadow.spread)
            },
            .radii = CornerRadii::Uniform(scaler.scaleF(radius))
        };
    }

    // **The last asked for first**, and a design not among them is baked into the painter asked
    // for longest ago. A painter stays where it is as the list turns, so one handed out holds
    // until k_keptShadowPainters other designs have been asked for.
    const Graphics::ShadowPainter& FormBase::shadowPainter(
        const Graphics::ShadowPainter::Design& design)
    {
        ShadowPainters::iterator found = std::ranges::find_if(m_shadowPainters,
            [&design](const std::unique_ptr<Graphics::ShadowPainter>& painter) {
                return painter->design() == design;
            });
        if (found == m_shadowPainters.end())
        {
            if (m_shadowPainters.size() < k_keptShadowPainters)
                m_shadowPainters.push_back(std::make_unique<Graphics::ShadowPainter>());
            found = std::prev(m_shadowPainters.end());
            (*found)->setDesign(design);
        }
        std::rotate(m_shadowPainters.begin(), found, std::next(found));
        return *m_shadowPainters.front();
    }

    // **Cast around the border**, whose corners are concentric with the root's - the border of a
    // square root is square.
    Graphics::ShadowPainter::Design FormBase::shadowDesign() const
    {
        const float radius = m_content.metrics().radius;
        const float borderRadius = radius > 0.0f
            ? radius + scaler().unScale(static_cast<float>(borderWidth()))
            : 0.0f;
        return shadowDesign(m_content.style(), m_content.metrics().shadow, borderRadius,
            windowFocusedFactor());
    }

    // **Whether the frames start from nothing** follows the window's answer, and the answer can
    // change with the design: a window is composited once it has a corner to round, or a border or
    // a shadow to draw around it.
    void FormBase::stateFrame()
    {
        m_shadowPainter.setDesign(shadowDesign());
        m_frameDesign = designFrame();
        m_window->setFrame(m_frameDesign);
        if (Graphics::IBackend* backend = m_canvas.backend())
            backend->setTransparentBase(m_window->wantsAlphaChannel());
    }

    // **The top of a frame is the one place a backend may be changed.** One frame is up to five
    // beginPaint/endPaint pairs - the dirty rect, and each corner square it touches painted again
    // under a clip - so a backend put in between two of them would leave the passes drawing into
    // different surfaces and hand back a bitmap only one of them wrote.
    //
    // Everything the old backend held goes with it - its brushes, its geometries, the images it
    // kept - which is what a resize already drops, so nothing above the canvas has to be told.
    // The whole surface is dirty by the time this runs, backendSwitched having asked for it, so
    // the frame this stands at the top of draws all of it again.
    void FormBase::stateBackend()
    {
        m_backendPending = false;
        m_canvas.setBackend(m_appContext.createBackend(*m_window,
            { m_canvas.width(), m_canvas.height() }));
    }

    ScaledPosition FormBase::frameOrigin() const
    {
        return {
            static_cast<float>(m_frame.margins.left + m_frame.overhang.left),
            static_cast<float>(m_frame.margins.top + m_frame.overhang.top)
        };
    }

    ScaledSize FormBase::contentExtent() const
    {
        if (m_autoFit == AutoFit::No)
            return m_placed.size;
        return {
            std::min(m_calculatedSize.x, m_placed.size.x),
            std::min(m_calculatedSize.y, m_placed.size.y)
        };
    }

    FloatRect FormBase::rootRect() const
    {
        return FloatRect::FromDimensions(frameOrigin(), m_content.scaledSize());
    }

    FloatRect FormBase::borderRect() const
    {
        return rootRect().inflated(static_cast<float>(m_frame.border));
    }

    // **A corner is painted twice.** A rect reaching into a corner square leaves the notch outside
    // the arc to whatever a child draws there - the root's own rect does, on any change of its
    // state - while the main pass lays no shadow inside the border's rectangle. So each square the
    // dirty rect touches is cleared, given its shadow back and painted again: the root's content
    // under a clip shaped like the root's corner - a square with its outer corner rounded - and
    // the border over it, outside the clip. Outside the border's arc the shadow alone stands,
    // whatever a child draws there. The squares stand at the border's corners, its arcs concentric
    // with the root's. A popup's padding keeps its children inside the arc, and it pays the pass
    // for the notch alone. The clip is that small on purpose: a path clip costs a mask the size of
    // its bounds, and a mask the size of the window would be paid on every resize.
    void FormBase::paintWindow(void* nativeContext, const IntRect& dirtyRect, Graphics::Bitmap*& outData)
    {
        paintPass(nativeContext, dirtyRect, nullptr, outData);
        if (m_frame.radius <= 0.0f)
            return;

        const float radius = m_frame.radius;
        const FloatRect root = rootRect();
        const IntRect bounds = borderRect().roundedOut();
        const float borderRadius = radius + static_cast<float>(m_frame.border);
        const int side = static_cast<int>(std::ceil(borderRadius)) + 1;
        struct Corner
        {
            FloatPoint point;
            FloatPoint direction;
            IntRect square;
        };
        const std::array<Corner, 4> corners{ {
            { root.topLeft(), { 1.0f, 1.0f },
                { bounds.left, bounds.top, bounds.left + side, bounds.top + side } },
            { root.topRight(), { -1.0f, 1.0f },
                { bounds.right - side, bounds.top, bounds.right, bounds.top + side } },
            { root.bottomRight(), { -1.0f, -1.0f },
                { bounds.right - side, bounds.bottom - side, bounds.right, bounds.bottom } },
            { root.bottomLeft(), { 1.0f, -1.0f },
                { bounds.left, bounds.bottom - side, bounds.left + side, bounds.bottom } }
        } };

        // A quarter circle as one cubic - the usual 0.5523 of the radius on each handle.
        constexpr float k_handle = 0.5522847f;
        for (const Corner& corner : corners)
        {
            const IntRect rect = IntRect::intersection(corner.square, dirtyRect);
            if (rect.empty())
                continue;

            const FloatPoint at = corner.point;
            const FloatPoint d = corner.direction;
            const float extent = static_cast<float>(side);
            Graphics::PixelPath clip;
            clip.moveTo({ at.x, at.y + d.y * radius });
            clip.cubicTo(
                { at.x, at.y + d.y * (radius - k_handle * radius) },
                { at.x + d.x * (radius - k_handle * radius), at.y },
                { at.x + d.x * radius, at.y });
            clip.lineTo({ at.x + d.x * extent, at.y });
            clip.lineTo({ at.x + d.x * extent, at.y + d.y * extent });
            clip.lineTo({ at.x, at.y + d.y * extent });
            clip.close();
            paintPass(nativeContext, rect, &clip, outData);
        }
    }

    // **The children cover the root's rectangle inside its padding**, so an ordinary pass leaves
    // the pixels there as they stand rather than clearing them first; only the padding ring and
    // the margins start from nothing. A corner pass clears its whole square, notch included.
    void FormBase::paintPass(void* nativeContext, const IntRect& rect, const Graphics::PixelPath* contentClip,
        Graphics::Bitmap*& outData)
    {
        m_canvas.beginPaint(nativeContext, rect);
        const FloatRect floatRect = rect.toFloat();
        paintShadow(floatRect, contentClip != nullptr);
        paintContent(floatRect, contentClip);
        paintBorder();
        m_canvas.endPaint(nativeContext, rect, outData);
    }

    // **The shadow lives in the margins and in the corner notches.** The children and the border
    // cover the border's rectangle, notches included, so a paint lays the shadow only on the parts
    // of its rect outside the rectangle, a strip at a time. A paint inside the rectangle lays none,
    // and that is every paint but a resize. The corner pass is the exception: it clears its square
    // and paints only inside the arc, so it lays the shadow over the square first, and the notch
    // outside the arc is shadow again. The shadow is cast around the whole silhouette, corners
    // included, which is why it goes on before any clip.
    void FormBase::paintShadow(const FloatRect& dirtyRect, bool cornerPass)
    {
        if (m_frame.margins.empty())
            return;
        // On whole pixels, where the painter places its tiles, so two parts meet on a pixel edge
        // rather than both painting the row a fractional edge falls in.
        const FloatRect windowRect = borderRect().rounded().toFloat();
        // The painter skips the tiles the clip does not reach and reads the clip off the canvas,
        // whose own stack stands at the whole surface until a part is pushed.
        auto paintPart = [&](const FloatRect& part) {
            if (part.empty())
                return;
            m_canvas.pushClip(part);
            m_shadowPainter.draw(m_canvas, windowRect);
            m_canvas.popClip();
        };
        if (cornerPass)
        {
            paintPart(dirtyRect);
            return;
        }
        for (const FloatRect& part : partsOutside(dirtyRect, windowRect))
            paintPart(part);
    }

    // **The border stands around the root, in the margins**, so a window that has none - one
    // filling the screen - shows no border. It is colored as the root's rule set colors a
    // window's stroke at its focus, and drawn over the shadow, which is cast around its outer edge.
    void FormBase::paintBorder()
    {
        if (m_frame.border <= 0)
            return;
        const Color color = bakedColors().windowStroke(m_content.style(), windowFocusedFactor());
        if (!color.alpha)
            return;
        const float width = static_cast<float>(m_frame.border);
        // Concentric with the root's corners.
        const float radius = m_frame.radius > 0.0f ? m_frame.radius + width : 0.0f;
        const RoundedRectangleParts shape{
            .bounds = borderRect(),
            .radii = CornerRadii::Uniform(radius)
        };
        m_canvas.drawPartialRoundedRectangle(shape, color, width);
    }

    void FormBase::scaleFactorChanged(ScaleFactorChangeEvent& event)
    {
        // Important: use the event's scaler and not m_scaler,
        // because it's called from constructor when no vmt yet expanded.
        // mouseDownPos adjusting is needed when dragging the window between displays,
        // so the cursor stays at the same point of the form
        const Scaler& scaler = event.sender();
        float k = scaler.factor() / scaler.prevFactor();
        m_mouseDownPos.x *= k;
        m_mouseDownPos.y *= k;
        stateFrame();
        invalidateAlign();
    }

    // **An animation is not an invalidation**: every tick of a crossing is a frame someone is
    // meant to see, so a form that is on the screen paints the tick it was given rather
    // than scheduling one. A scheduled paint is one posted message for any number of
    // invalidations - see FormWindow::schedulePaint - and a moving pointer's own messages
    // are dispatched ahead of it, so every tick but the last is swallowed and the window
    // arrives at the end of the crossing in one step. A preview is asked for by the
    // pointer, so it is the case that always meets a full queue.
    //
    // **A set taken outright waits for the scheduled paint.** It is raised inside
    // AppContext::takeTheme, and so inside whatever called that - a page being built, a view
    // state being restored - where a frame made on the spot shows that work half done.
    //
    // The invalidation comes first either way: a paint takes the dirty rect the invalidation
    // left and does nothing without one. A form nobody can see has no frame worth making.
    void FormBase::themeSwitched(ThemeSwitchEvent& event)
    {
        if (!visible())
            return;

        // Taken before the work rather than around it, so what is measured is the frame this
        // call makes and not the call. See Diagnostic::Options::logThemeCrossing
        const std::chrono::steady_clock::time_point startedAt =
            Diagnostic::Options::logThemeCrossing()
                ? std::chrono::steady_clock::now()
                : std::chrono::steady_clock::time_point{};

        stateFrame();
        invalidate();
        if (event.kind() == ThemeSwitchKind::Taken)
            return;

        update();

        if constexpr (Diagnostic::Options::logThemeCrossing())
            logCrossingFrame(startedAt);
    }

    // **A hidden form takes the sizes too**, so that it shows in them when it is shown. The frame
    // follows the root's style, and the layout follows every control's.
    void FormBase::styleMetricsSwitched(StyleMetricsSwitchEvent&)
    {
        tellStyleMetricsChanged(m_content);
        if (m_topLayer)
            tellStyleMetricsChanged(*m_topLayer);
        stateFrame();
        invalidateAlign();
    }

    void FormBase::tellStyleMetricsChanged(Control& control)
    {
        control.styleMetricsChanged();
        for (ControlPtr& child : control.controls())
            tellStyleMetricsChanged(*child);
    }

    // **Marked here and taken at the next frame** - see stateBackend, which is where the canvas is
    // allowed to change what it draws through. A window nobody can see keeps the mark and swaps
    // on the paint its next showing asks for.
    void FormBase::backendSwitched(BackendSwitchEvent&)
    {
        m_backendPending = true;
        invalidate();
    }

    // **Taken at once**, and by a form with nobody under it alone. Every other form is drawn at the
    // scale of the form it stands on and follows through the scaler they share - except one
    // holding a scale of its own, which is gated out here by still naming the form under it.
    // See holdScale
    void FormBase::scaleSwitched(ScaleSwitchEvent&)
    {
        if (m_popupTargetForm)
            return;
        m_ownScaler.setAppPercent(m_appContext.scalePercent());
    }

    // The whole window, since the form cannot know which controls read the factors. See Context
    void FormBase::inputSwitched(InputSwitchEvent&)
    {
        if (!visible())
            return;
        invalidate();
    }

    void FormBase::focusVisibilitySwitched(FocusVisibilitySwitchEvent&)
    {
        invalidateFocusedState();
    }

    // A style sheet's edit can change any text's size, and the texts drawn here are not known.
    void FormBase::stylesEdited(StylesEditedEvent&)
    {
        invalidateAlign();
    }

    // Wherever the focus path passes through this form's root - the focus in it, or in a popup
    // opened on one of its controls.
    void FormBase::invalidateFocusedState()
    {
        Control* delegate = Input::focusDelegate();
        for (Control* step = delegate; step; step = Input::focusPathParent(*step))
        {
            if (step == &m_content)
            {
                Input::invalidateFocusPath(delegate, nullptr, InvalidateEvent::InputController);
                return;
            }
        }
    }


    // A theme change is one set of colors coming over another rather than replacing it, and the
    // coming over is made in the colors themselves: every control resolves its own once per theme
    // still on the screen and mixes what each comes to - see ControlPaintContext. So the tree is
    // laid out and painted **once** a frame, in whatever the crossing has reached by then, and what
    // the window shows part way through is live rather than a still of the frame before it.
    void FormBase::paintContent(const FloatRect& dirtyRect, const Graphics::PixelPath* contentClip)
    {
        ControlTreePainter::paint(m_content, &dirtyRect, contentClip);
        if (m_topLayer)
            ControlTreePainter::paint(*m_topLayer, &dirtyRect, contentClip);
    }

    void FormBase::reAlign(bool initPlacementMode)
    {
        m_aligned = true;
        {
            const ScopedPushPop<bool> layoutInProgress{ m_layoutInProgress, true };
            m_layoutPass.revalidate();
            // The root measures a new window without bounds and aligns it at the size it requested.
            const ScopedPushPop<bool> measuringPlacement{ m_measuringPlacement, initPlacementMode };
            // Keep the measured layouts for the paint pass. See TextEngine::evict.
            Control::textEngine().beginPass();
            // Every align pass depends on a preceding calculation.
            m_content.calculate(*this);
            m_calculatedSize = m_content.scaledSize();
            const ScaledSize newSize = initPlacementMode ? m_calculatedSize : contentExtent();
            m_content.align(m_context, m_layoutPass, frameOrigin(), newSize);
            // The top layer takes no part in sizing the window.
            if (m_topLayer && !initPlacementMode)
            {
                m_topLayer->calculate(*this);
                m_topLayer->align(m_context, m_layoutPass, frameOrigin(), m_content.scaledSize());
            }
            m_aligned = true;
        }
        stateSizeRange();
        contentMoved(m_content);
        if (m_topLayer)
            contentMoved(*m_topLayer);
        // **A scroll is measured against a layout that stands.** A pass measuring what to ask a
        // window for lays the content out at its own size, and a pass a control has put back in
        // question is laid out again before the frame goes out; in either, a row that wraps once
        // the viewport is known still stands on one line, and a scroll answered there lands short
        // of it. The requests stand for the pass that follows.
        //
        // Taken whole before the first scroll rather than one by one: scrolling moves controls
        // and can ask for another alignment, and a request left standing would be answered again
        // by the pass it caused.
        if (!initPlacementMode && m_layoutPass.valid())
        {
            for (Control* scrollTarget : std::exchange(m_scrollIntoViewOnAlign, {}))
                scrollTarget->scrollIntoView();
        }
        // **A control laid out at a width the pass did not measure it against.** Put back in
        // question here, where the alignment has already been marked valid - a request raised
        // inside the pass is wiped by the line above the align. The window is not invalidated with
        // it: the caller runs the pass this asks for before the frame goes out, so a repaint asked
        // for here would be a second frame drawing what the first one already shows. See
        // AlignEvent::invalidatePass
        if (!m_layoutPass.valid())
            m_aligned = false;
        // **What a request for a settled layout waits on.** Only a pass that leaves the form
        // aligned says so: a scroll asked for above may have asked for another pass, and a pass
        // measuring what to ask a window for lays nothing out into one.
        if (m_aligned && !initPlacementMode)
        {
            FormAlignedEvent event{ *this };
            emitEvent(event);
        }
    }

    void FormBase::updateAlign(bool initPlacementMode)
    {
        if (m_aligned)
            return;
        ScopedWaitCursor waitCursor{};
        reAlign(initPlacementMode);
    }

    FloatRect FormBase::placementAnchor() const
    {
        // **A menu the pointer raised stands on the pointer**, not on a control: an empty rect
        // where the pointer is, held clear of the arrow by what the cursor takes below its hot spot
        // so the first line is not underneath it. Read here rather than by the placement, which
        // runs again every time the target moves, by which time the pointer has gone elsewhere.
        if (Input::mouse().active() &&
            (m_placement == FormPlacement::ContextMenu || m_placement == FormPlacement::Mouse))
        {
            FloatPoint pt = m_popupTargetForm->m_mousePos;
            if (m_placement == FormPlacement::Mouse)
            {
                const CursorInfo cursorInfo = Platform::getCursorInfo(CursorShape::Arrow);
                pt.offset(0.0f, static_cast<float>(cursorInfo.size.y - cursorInfo.hotSpot.y));
            }
            return FloatRect::FromDimensions(pt, {});
        }
        // **A menu the keyboard raised stands on the part of its target that is on screen.** The
        // rect is the target's own statement and reaches wherever the target does - a scrolled
        // tree's bounds run past the window - and a placement weighing the room under an edge that
        // is off the screen drops the menu above it, clamped to the screen's top. Clipped into what
        // the viewports over the target leave open; a target scrolled clear of them puts the rect
        // on the edge it left by, which is as near the control as a menu can stand.
        if (m_placement == FormPlacement::ContextMenu)
        {
            if (const Control* target = placementTarget())
            {
                FloatRect rect = m_placementRect;
                const FloatRect window = target->windowInForm();
                if (!window.empty())
                    rect.clipTo(window);
                return rect;
            }
        }
        return m_placementRect;
    }

    void FormBase::stateSizeRange()
    {
        // **What the user may drag this window to** is the floor its content states and the maximum
        // it was given - the same range the placement gives way inside. A window is held up by
        // the MinSizes set inside it and by nothing else, so one that states none is held only by
        // whatever default the system keeps for a window nothing was stated for.
        //
        // **A form its content sizes leaves the user nothing to drag**, unless it says the user may
        // frame it - see setUserResizable. That form states the floor and the ceiling its content
        // asks for while AutoFit still places the window around what it measured, so there is an
        // edge to take hold of and a range the drag is held inside.
        const bool contentSized = m_autoFit == AutoFit::Yes && !m_userResizable;
        const ScaledSize minSize = contentSized
            ? m_calculatedSize
            : m_content.composedMinSize();
        const ScaledSize maxSize = contentSized
            ? m_calculatedSize
            : scaler().scale(m_content.maxSize());
        if (minSize == m_statedMinSize && maxSize == m_statedMaxSize)
            return;
        m_statedMinSize = minSize;
        m_statedMaxSize = maxSize;
        m_window->setSizeRange(minSize, maxSize);
    }

    void FormBase::detachScaler(const Scaler& goingDown)
    {
        // A form drawn at a scaler further up the stack keeps it: the one going down is not the
        // one it reads.
        if (m_scaler != &goingDown)
            return;
        holdScale();
    }

    // Both the connection and the context named the scaler being left: the assignment drops the
    // old connection, and the context reads through a pointer for this one case.
    void FormBase::stateScaler(Scaler& scaler)
    {
        m_scaler = &scaler;
        m_scalerConnection = m_scaler->connectEvent<ScaleFactorChangeEvent>(
            this, &FormBase::scaleFactorChanged);
        m_context.setScaler(*m_scaler);
    }

    void FormBase::stateWindowFocus()
    {
        const float endValue = m_window->isFocused() ? 1.0f : 0.0f;
        // The focused control's hot has the window's focus in it - see Control::visualState.
        invalidateFocusedState();
        // A form not painted yet has nothing on screen to fade.
        if (!m_content.isPainted())
        {
            m_windowFocusedFactor = endValue;
            m_shadowPainter.setDesign(shadowDesign());
            return;
        }
        // The whole window, since the form cannot know who reads the factor. See Control-Foundation
        // The shadow is one of the readers, and a design that has not changed is not baked again.
        m_appContext.animator().start(this, AnimationSlots::WindowFocused, m_windowFocusedFactor,
            endValue, [this](AnimateParams& params) {
                m_windowFocusedFactor = params.value;
                m_shadowPainter.setDesign(shadowDesign());
                invalidate();
            });
    }

    void FormBase::stateScreenHold()
    {
        m_window->setScreenHeldOn(m_keepsScreenOn && m_window->isFocused());
    }

    void FormBase::followPopupTarget2()
    {
        // The user has moved or sized this window: it stands where they left it from now on.
        if (!m_followsTarget)
            return;
        const Control* target = placementTarget();
        if (!target)
            return;
        if (rectOfControl(target, true).empty())
            return;
        if (m_placement == FormPlacement::Mouse || m_placement == FormPlacement::ContextMenu
            || m_placement == FormPlacement::DragPreview)
            return;

        // **The rect follows the target's box**, both where it is and how big it is. A placement
        // reads the rect's edges - Bottom drops the form below it - so a rect that tracks the
        // top-left and keeps its first size anchors to an edge the target no longer has: a
        // control that grew leaves the form over it, one that shrank leaves a gap. A scale
        // change moves both at once, which is where it shows.
        //
        // **Carried as a change** rather than taken from the target, because the rect is not always
        // the target's bounds - a caller is free to state one - and what it states should move
        // and grow with the control rather than be replaced by it.
        const FloatRect targetBounds = placementTargetBounds(*target);
        const FloatPoint step = targetBounds.topLeft() - m_placementTargetBounds.topLeft();
        const FloatPoint grew = {
            targetBounds.width() - m_placementTargetBounds.width(),
            targetBounds.height() - m_placementTargetBounds.height()
        };
        if (step == FloatPoint{} and grew == FloatPoint{})
            return;

        FloatRect rect = m_placementRect;
        rect.offset(step);
        rect.right += grew.x;
        rect.bottom += grew.y;
        setPlacementRect(rect);
        if (m_activePopup)
            m_activePopup->followPopupTarget2();
    }

    void FormBase::rememberPlacementTarget()
    {
        const Control* target = placementTarget();
        m_placementTargetBounds = target ? placementTargetBounds(*target) : FloatRect{};
    }

    // **A frame gesture holds the whole stack.** The popup being moved or sized is held by the
    // form it stands on, and that form may stand on another - a message box raised from the
    // Settings page of the app menu. A focus change reaches the top of the stack, which has to
    // find the hold before closeActivePopup walks down and takes the message box with the menu.
    bool FormBase::holdsFramePopup() const
    {
        for (const FormBase* form = this; form; form = form->m_activePopup)
        {
            if (form->m_frameHeldPopup)
                return true;
        }
        return false;
    }

    void FormBase::dropActivePopup()
    {
        FormBase* popup = m_activePopup;
        popup->m_popupTarget = nullptr;
        m_focusBeforePopup = nullptr;
        popup->close();
        m_activePopup = nullptr;
    }

    SearchControlResult FormBase::controlAt(Control& currentControl, PointInControl pt0, FloatRect clipRect)
    {
        // Only the child padding is needed here - the search descends into children and never
        // touches the control's own text.
        const ScaledPadding padding = currentControl.childInset(m_context, currentControl.scaledPadding(scaler()));
        // What the parent leaves open for this control, which for a scrolled child is a window
        // narrower than the child. Asked before the bounds are met, so a point the parent does
        // not show this control through belongs to whatever else lies under it.
        if (const Control* controlParent = currentControl.m_parent)
            controlParent->adjustChildClip(currentControl, clipRect);
        // Where the control is drawn, which is where the pointer meets it. See
        // Control::floatOffset - the search runs against the same rect the paint used.
        FloatRect baseRect = currentControl.boundsInParent();
        baseRect.offset(currentControl.floatOffset());
        clipRect.intersectWith(baseRect);
        if (!clipRect.contains(pt0))
            return { nullptr, {} };
        HitTestEvent hit{ .formContext = m_context, .point = pt0 };
        currentControl.hitTest(hit);
        if (hit.zone == HitTest::Transparent)
            return { nullptr, {}, HitTest::Transparent };

        const PointInControl parentPt = pt0;
        pt0 = pt0 - baseRect.topLeft();
        if (ControlSpan children = currentControl.controls(); !children.empty())
        {
            clipRect.offset(-padding);
            clipRect.offset(-baseRect.topLeft());
            PointInControl pt = pt0 - padding;

            // An overlay control is painted over its siblings, so the pointer meets it first. It
            // is also the only control that may be drawn away from where it was laid out, and the
            // range below is entered by the laid-out leading edge, so it is reached by hand: a
            // floating control is not in that range at all once the view has scrolled past where
            // it belongs.
            //
            // An entry may name a control at any depth, so the point is carried from this
            // control's content space into the one that control's own topLeft is measured in.
            // Both are translations of form space, so the step between them is the difference of
            // the two content origins - and those already carry any float offset above.
            for (const OverlayEntry& entry : currentControl.overlayControls())
            {
                Control& item = *Control::overlayControlOf(entry);
                if (!item.m_parent || !shownUpTo(item, currentControl))
                    continue;
                const FloatPoint step = contentOriginOfControl(item.m_parent) - contentOriginOfControl(&currentControl);
                FloatRect itemClip = clipRect;
                itemClip.offset(-step);
                if (SearchControlResult result = controlAt(item, pt - step, itemClip))
                    return result;
            }

            const ControlSpan::iterator rangeBegin = currentControl.firstChildInViewport(clipRect);
            const TraversalOrder order = currentControl.traversalOrder();
            for (ControlSpan::iterator it = rangeBegin; it != children.end(); ++it)
            {
                if (Control& item = **it; item.visible())
                {
                    if (item.isViewportEnd(order, clipRect))
                        break;
                    if (SearchControlResult result = controlAt(item, pt, clipRect))
                        return result;
                }
            }
        }
        // Asked here and nowhere else on the way down: a text rect costs an AdjustTextRectEvent,
        // and only the control the search comes to rest on is asked about its own text.
        // baseRect is where the control was drawn, which is what parentPt was met against above.
        const bool overText = currentControl.textBounds(m_context, baseRect).contains(parentPt);
        return { &currentControl, pt0, hit.zone, overText };
    }

    // **The top layer meets the pointer first.** A point it meets nothing in but itself - the open
    // space around what stands in it - belongs to the content under it.
    SearchControlResult FormBase::controlAt(PointInForm pt)
    {
        // conversion not needed, assuming that m_content->boundsInParent() is at {0, 0}
        const PointInForm searched = searchPoint(pt);
        if (m_topLayer)
        {
            SearchControlResult over =
                controlAt(*m_topLayer, searched, m_topLayer->boundsInParent());
            if (over.control && over.control != m_topLayer.get())
                return over;
        }
        return controlAt(m_content, searched, m_content.boundsInParent());
    }

    bool FormBase::allowPopupPress(const Control* hit)
    {
        if (hit && m_activePopup->keepsPopupOpenForClick(*hit))
        {
            return true;
        }
        closeActivePopup();
        return !m_activePopup;
    }

    // **A pointer pushed against the edge of a maximized or fullscreen window meets what stands
    // k_edgeReach in.** A point outside the window is left where it is, so a drag carried past the
    // edge keeps its course.
    PointInForm FormBase::searchPoint(PointInForm pt) const
    {
        if (!window().isMaximized() && !window().isFullscreen())
            return pt;
        const FloatRect area = geometry();
        if (!area.contains(pt))
            return pt;
        const float reach = scaler().scale(k_edgeReach);
        return {
            std::clamp(pt.x, area.left + reach, area.right - reach),
            std::clamp(pt.y, area.top + reach, area.bottom - reach)
        };
    }

}
