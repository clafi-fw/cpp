module ClaFi.Core.Foundation;

import :ContextMessage;
import :Tooltip;
import :Control;
import :Form;
import :Input;

import :TooltipForm;
import :PaintEvent;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.ShadowPainter;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.Scaler;
import ClaFi.Core.System.Animation;

import ClaFi.StdLib;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Timer;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.Context.FormContext;

namespace ClaFi
{
    Tooltip::Tooltip(FormBase& ownerForm)
        :
        m_ownerForm{ ownerForm },
        // **A tooltip has no tooltip of its own.** Every form builds one with itself and a tooltip
        // window is a form like any other, so this is where that recursion ends.
        //
        // Built here rather than at the first hover, because a form owning its own window is what
        // this is for and there is nothing to wait for: the owner's window is standing by the time
        // its last member is initialized, which is what makes this the last member.
        m_form{
            ownerForm.windowRole() == WindowRole::Tooltip
                ? nullptr
                : std::make_unique<TooltipForm>(ownerForm)
        },
        // The overflown text has a window of its own, built and taken down with the tooltip.
        m_overTextForm{
            ownerForm.windowRole() == WindowRole::Tooltip
                ? nullptr
                : std::make_unique<OverTextForm>(ownerForm)
        },
        m_timer{ OnEvent{ [this](TimerEvent&) { showOrHide(nullptr); } } },
        m_linkHandoffTimer{ OnEvent{ [this](TimerEvent&) {
            if (s_current == this)
            {
                pointedControlChanged(false);
            }
        } } },
        m_overTextTimer{ OnEvent{ [this](TimerEvent&) { showOrHideOverText(); } } }
    {
    }

    Tooltip::~Tooltip()
    {
        destroyForm();
    }

    // Called from the **top** of ~FormBase rather than left to the member teardown below it. The
    // window this one is owned by is about to go, and the system destroys an owned window along
    // with its owner - a tooltip taken down after that would be destroying a handle that had
    // already been taken. Reaching the owner form from here also reaches it while it is whole.
    void Tooltip::destroyForm()
    {
        m_timer.stop();
        m_linkHandoffTimer.stop();
        m_overTextTimer.stop();
        if (s_current == this)
            s_current = nullptr;
        if (s_overTextCurrent == this)
            s_overTextCurrent = nullptr;
        m_form.reset();
        m_overTextForm.reset();
    }

    void Tooltip::forgetControl(const Control* value)
    {
        // A control that is going takes with it anything raised about it: a message names the
        // control it stands under, and this one is about to stop being anywhere.
        if (ContextMessage::control() == value)
            ContextMessage::forget();
        if (control() == value)
            stopAndHide();
        if (s_overTextCurrent && s_overTextCurrent->m_overTextControl == value)
            s_overTextCurrent->stopOverText();
    }

    // **Asked again in place**, as a tooltip is when the pointer crosses into another zone of its
    // control: a new answer is measured and placed afresh, and no answer at all takes it down.
    void Tooltip::controlTooltipChanged(Control& value)
    {
        if (s_overTextCurrent && s_overTextCurrent->m_overTextControl == &value)
            overTextChanged();
        // An asynchronous answer can arrive after the delay expired with no text to show.
        // Leave a running delay, a dismissed tooltip and another control's answer alone.
        const Control* shown = control();
        if (shown == &value || (!shown && s_current && !s_current->m_timer.isActive()
            && pointedControl() == &value && &s_current->m_ownerForm == &value.form()))
        {
            s_current->showOrHide(&value);
        }
    }

    // **The hover has its say while the mouse drives.** The hover moves without the pointer moving:
    // a window put up under a still pointer is handed a move for it and the form beneath a leave
    // - see FormBase::wnd_mouseMove - and a hit-test after a scroll or an edit lands wherever the
    // pointer was left. None of that is the user pointing at anything, so nothing standing comes
    // down for it and nothing starts waiting. A tooltip a key raised beside a list that opened
    // under the pointer went down the frame it came up, taken for the pointer leaving.
    void Tooltip::hoveredControlChanged()
    {
        if (!Input::mouse().active())
            return;
        pointedControlChanged();
        overTextChanged();
    }

    void Tooltip::hoveredZoneChanged()
    {
        if (!Input::mouse().active() || draggingSnapshot())
            return;
        if (holdLinkedTooltipUnderPointer())
        {
            return;
        }
        Control* hovered = Input::hoveredControl();
        const Control* shown = control();
        // A tooltip on screen about the hovered control, or about one it stands in, is asked again
        // in place. An unchanged answer keeps the window where it stands, and an answer the new
        // zone ends - the control's own text shown over it - takes it down.
        if (shown && shown->containsNested(hovered))
            s_current->showOrHide(hovered);
        else
            pointedControlChanged();
        overTextChanged();
    }

    void Tooltip::restartHoverDelay()
    {
        if (draggingSnapshot() || holdLinkedTooltipUnderPointer())
        {
            return;
        }
        stopAndHide();
        hoveredControlChanged();
    }

    // **The focus has its say while the keyboard alone drives.** A click lands the focus as well,
    // and the pointer's tooltip is the one for that: the hover it reads is where the click went.
    void Tooltip::focusedControlChanged()
    {
        if (Input::mouse().active())
            return;
        if (s_overTextCurrent)
            s_overTextCurrent->stopOverText();
        pointedControlChanged();
    }

    // Wherever the pointer was left - unless it rests on the very item the focus is on, where
    // nothing has changed hands: a tooltip about that item is the hover's answer as much as the
    // focus's.
    void Tooltip::mouseTookOver()
    {
        Control* delegate = Input::focusDelegate();
        if (!(delegate && delegate == Input::hoveredControl()))
            pointedControlChanged();
        overTextChanged();
    }

    Control* Tooltip::pointedControl()
    {
        if (Input::mouse().active())
            return Input::hoveredControl();
        // The item the key landed on, which a container holds the focus for.
        return Input::focusDelegate();
    }

    bool Tooltip::holdLinkedTooltipUnderPointer()
    {
        if (!Input::mouse().active() || !s_current)
        {
            return false;
        }
        const TooltipForm& form = *s_current->m_form;
        if (!form.visible() || !form.hasLinkInput() || !form.window().pointerOver(form.geometry()))
        {
            return false;
        }

        // Movement across the transparent body may leave the underlying control's hover unchanged.
        if (!s_current->m_linkHandoffTimer.isActive())
        {
            s_current->m_linkHandoffTimer.start(MilliSeconds{ 50u });
        }
        return true;
    }

    bool Tooltip::draggingSnapshot()
    {
        return s_current && s_current->m_form->hasDragPreview()
            && (Input::isMouseDown() || s_current->m_ownerForm.rightButtonDown());
    }

    void Tooltip::pointedControlChanged(const bool allowLinkHandoff)
    {
        if (draggingSnapshot())
        {
            return;
        }
        Control* pointed = pointedControl();
        if (pointed && pointed->form().windowRole() == WindowRole::Tooltip)
        {
            if (s_current && &pointed->form() == s_current->m_form.get())
                s_current->m_linkHandoffTimer.stop();
            return;
        }

        if (holdLinkedTooltipUnderPointer())
        {
            return;
        }

        // **A message stands while what is pointed at is still the control it is about** - crossing
        // between two zones of one control is not the pointer going anywhere, and the window is
        // left exactly as it stands rather than taken down and put back up a moment later.
        //
        // Nor does a change arriving right after the message went up move it: the window the
        // message was raised from has gone down under a still pointer, and the move that hands
        // the pointer to this form says where it already was - see ContextMessage::justRaised.
        const Control* about = ContextMessage::control();
        if (about && (about == pointed || ContextMessage::justRaised()))
            return;

        // A tooltip already up about the control pointed at stands as it is: the mouse takes over
        // with the pointer resting on the item the focus is on, or the pointer comes to a control
        // whose tooltip was put up without the wait.
        // Nor does one about a control the pointer has gone further into: crossing children that
        // leave the answer to their container is not leaving the container.
        if (pointed && (control() == pointed || answersFor(*pointed)))
        {
            s_current->m_linkHandoffTimer.stop();
            return;
        }

        // The pointer can cross a gap where the hint passes input through.
        if (allowLinkHandoff && Input::mouse().active() && s_current
            && s_current->m_form->hasLinkInput())
        {
            if (!s_current->m_linkHandoffTimer.isActive())
                s_current->m_linkHandoffTimer.start(MilliSeconds{ 250u });
            return;
        }

        // The user has gone to something else, so the window goes - and the message goes with
        // it rather than waiting to be pointed at again, which is what makes a message a thing
        // said once.
        ContextMessage::forget();

        // **The one coming down is not always the one about to wait.** Each form has a tooltip of
        // its own, and the pointer crosses from one form to another - a menu raised over the form
        // it was raised from is two windows. The one to take down is named by s_current rather than
        // looked for under the pointer, because it is the form the pointer has **left** that is
        // holding a window up and a timer running, and a timer left running there would put a
        // tooltip up over a control the pointer is nowhere near.
        //
        // s_current **is not cleared here.** A hidden window goes on being painted for the whole of
        // its fade, and while it has pixels it is still the tooltip on screen - which is what
        // Escape answers by dismissing. It stops being the one only when another takes over
        // below, or when stopAndHide finishes it off.
        //
        // The **control** is let go of, which is what hides the window. The label keeps the words
        // it went out with, and the fade paints them. A tooltip the pointer has left is about
        // nothing from here on, exactly as one dismissed is.
        if (s_current)
        {
            s_current->m_timer.stop();
            s_current->m_linkHandoffTimer.stop();
            s_current->m_form->setControl(nullptr);
        }

        if (!pointed)
            return;
        Tooltip& tooltip = pointed->form().tooltip();
        // The short wait is for a window still on screen: crossing a row of buttons reads as one
        // tooltip following the pointer rather than as a tooltip per button. It is this form's own
        // window that has to still be there - crossing from one window into another is not that
        // gesture, and answers with the full wait.
        tooltip.startWaiting(tooltip.stillVisible() ? MilliSeconds{ 110 } : MilliSeconds{ 1000 });
    }

    bool Tooltip::askControl(Control& control, AdjustTooltipEvent& event)
    {
        event.text.clear();
        if (!ContextMessage::answer(control, event))
            control.nestedAdjustTooltip(event);
        return !event.text.empty() || !event.header.empty();
    }

    bool Tooltip::answersFor(Control& pointed)
    {
        const Control* shown = control();
        if (!shown || !shown->containsNested(pointed, CheckSelf::No))
            return false;
        // Asked as showOrHide asks it. A control between them with a tooltip of its own says that
        // instead, and the tooltip's own control may answer differently from where the pointer is.
        const TooltipForm& form = *s_current->m_form;
        Text text{};
        for (Control* it = &pointed; it; it = it->parent())
        {
            AdjustTooltipEvent event{ form.context(), *it, text, EventPhase::Paint };
            if (askControl(*it, event) || it == shown)
            {
                return it == shown && form.shows(event);
            }
        }
        return false;
    }

    void Tooltip::startWaiting(MilliSeconds delay)
    {
        s_current = this;
        m_timer.start(delay);
    }

    void Tooltip::updatePosition(Control& control, const FloatRect& anchorRect)
    {
        TooltipForm& form = *m_form;
        if (form.hasDragPreview())
        {
            // During a desktop drag the drop target receives positions instead of mouse moves.
            const FloatPoint pointer = anchorRect.empty() ? anchorRect.topLeft() : m_ownerForm.mousePos();
            const FloatPoint origin = pointer - form.dragHotspot();
            form.setPlacementRect(FloatRect::FromDimensions(origin, {}));
            return;
        }
        // Where the control comes to rest rather than where a glide has carried it so far - see
        // TooltipForm::placementTargetBounds.
        FloatRect restingRect = anchorRect;
        restingRect.offset(-control.viewTravelRemaining());
        form.setPlacementRect(restingRect);
    }

    void Tooltip::showRightNow(Control& target)
    {
        // Whatever is up about anything else goes first, and it is not always this form's: a
        // message is raised by something the user did, and a tooltip may stand over another
        // window at the time. One already up about this control is asked again in place - a
        // thumb being dragged with its value on the tooltip.
        if (control() != &target)
            stopAndHide();
        showOrHide(&target);
    }

    Tooltip::DragPreview Tooltip::captureDragPreview(const Control& source, const PointInForm press)
    {
        const Graphics::IBackend* backend = source.formContext().canvas().backend();
        IntRect rect = source.visibleRectInForm().rounded();
        if (!backend || !rect.intersectWith(IntRect::FromSize(backend->size())))
            return {};
        return { backend->capturePixels(rect), press - rect.topLeft().toFloat() };
    }

    void Tooltip::showDragPreview(Control& target, Graphics::Bitmap snapshot, const FloatPoint hotspot)
    {
        stopAndHide();
        m_form->setDragSnapshot(std::move(snapshot), hotspot);
        showOrHide(&target);
    }

    bool Tooltip::stopAndHide()
    {
        bool result = false;
        if (s_current)
        {
            Tooltip& tooltip = *s_current;
            s_current = nullptr;
            tooltip.m_timer.stop();
            tooltip.m_linkHandoffTimer.stop();
            result = tooltip.m_form->stillVisible();
            tooltip.m_form->setControl(nullptr);
        }
        if (s_overTextCurrent)
        {
            Tooltip& overText = *s_overTextCurrent;
            result = overText.m_overTextForm->stillVisible() || result;
            overText.stopOverText();
        }
        return result;
    }

    void Tooltip::handleUserInput(const FormBase* source)
    {
        // The overflown text is a tooltip as any other is: the user doing something takes it down.
        if (s_overTextCurrent)
            s_overTextCurrent->stopOverText();
        if (!s_current || source == s_current->m_form.get())
            return;
        if (!s_current->m_form->hideOnUserInput())
            return;
        // The message was raised by the last thing the user did, and this is the next one.
        ContextMessage::forget();
        stopAndHide();
    }

    Control* Tooltip::control()
    {
        if (!s_current)
            return nullptr;
        TooltipForm& form = *s_current->m_form;
        if (!form.visible())
            return nullptr;
        return form.control();
    }

    void Tooltip::showOrHide(Control* it)
    {
        if (!it)
            it = pointedControl();
        if (!it)
            return;

        // **The control is one of this form's.** The timer runs only while this tooltip is the one
        // in play, and the one in play is the pointed control's form's - see pointedControlChanged;
        // the other way in is showRightNow, which a control reaches through its own form.
        TooltipForm& form = *m_form;

        Text tmpText{};

        while (it)
        {
            AdjustTooltipEvent event{ form.context(), *it, tmpText, EventPhase::Paint };
            if (askControl(*it, event))
            {
                // A control is free to answer differently from one hover to the next - a toggle
                // names what a press would do now, and that changes when it is pressed. The form
                // holds the layout it was given, not the one it would be given, so a moved answer
                // has to re-place it exactly as a moved control does: the text is what the size
                // was measured from.
                if (form.control() != it || !form.shows(event))
                {
                    form.setControl(*it, event);
                }
                updatePosition(*it, event.anchorRect);
                form.show();
                s_current = this;
                break;
            }
            it = it->parent();
        }
        if (!it)
        {
            form.setControl(nullptr);
        }

        // The overflow delay may already have expired when a tooltip arrives or changes.
        if (m_overTextControl && (!m_overTextTimer.isActive() || m_overTextForm->control() == m_overTextControl))
        {
            showOrHideOverText();
        }
    }

    bool Tooltip::stillVisible() const
    {
        return m_form->stillVisible();
    }

    // **The overflown text is a window of its own, and an answer of its own.** It is not asked
    // through the tooltip event: the control states what it withholds through overTextAnswer, and
    // the window repeats that over the words. See Control-Foundation#tooltip
    void Tooltip::overTextChanged()
    {
        Control* hovered = Input::mouse().active() && !draggingSnapshot() ? Input::hoveredControl() : nullptr;
        OverTextAnswer answer{};
        if (!hovered || !hovered->overTextAnswer(answer))
        {
            if (s_overTextCurrent)
                s_overTextCurrent->stopOverText();
            return;
        }
        Tooltip& tooltip = hovered->form().tooltip();
        if (!tooltip.m_overTextForm)
            return;
        if (s_overTextCurrent && s_overTextCurrent != &tooltip)
            s_overTextCurrent->stopOverText();
        // **The same words over the same control stand as they are.** A control asked again while
        // its lines have not moved leaves the window where it is.
        if (tooltip.m_overTextForm->control() == hovered
            && tooltip.m_overTextText == answer.text
            && tooltip.m_overTextForm->stillVisible())
            return;
        tooltip.m_overTextText = std::move(answer.text);
        tooltip.startOverTextWaiting(*hovered);
    }

    void Tooltip::startOverTextWaiting(Control& control)
    {
        m_overTextControl = &control;
        // The short wait is for a window still on screen, as the tooltip's own is: crossing a run
        // of cut words reads as one window following the pointer, not a window per word.
        m_overTextTimer.start(
            m_overTextForm->stillVisible() ? MilliSeconds{ 110 } : MilliSeconds{ 1000 });
        s_overTextCurrent = this;
    }

    void Tooltip::showOrHideOverText()
    {
        Control* control = m_overTextControl;
        if (!control || !m_overTextForm)
            return;
        // If this timer ran first, showOrHide will finish the decision after the rich tooltip answers.
        if (m_timer.isActive())
        {
            m_overTextForm->setControl(nullptr);
            return;
        }
        OverTextAnswer answer{};
        if (!control->overTextAnswer(answer))
        {
            stopOverText();
            return;
        }
        if (m_form->showsText(*control, answer.text))
        {
            // Keep the hover target so a changed tooltip can reveal the text again.
            m_overTextForm->setControl(nullptr);
            return;
        }
        // **The control's own layout, uncut**, broken where the control broke it. A text that has
        // moved since the wait began is set again; one that has not keeps the window it has.
        if (m_overTextForm->control() != control || m_overTextText != answer.text)
        {
            m_overTextText = answer.text;
            m_overTextForm->setAnswer(*control, answer.text, answer.anchorRect,
                answer.format, answer.textAnchor, answer.wordWrap);
        }
        // Where the control comes to rest rather than where a glide has carried it so far.
        FloatRect restingRect = answer.anchorRect;
        restingRect.offset(-control->viewTravelRemaining());
        m_overTextForm->setPlacementRect(restingRect);
        m_overTextForm->show();
        s_overTextCurrent = this;
    }

    void Tooltip::stopOverText()
    {
        m_overTextTimer.stop();
        m_overTextControl = nullptr;
        m_overTextText.clear();
        if (m_overTextForm)
            m_overTextForm->setControl(nullptr);
        if (s_overTextCurrent == this)
            s_overTextCurrent = nullptr;
    }

    ScaledSize TooltipLabel::calculateContent(AlignEvent& event)
    {
        const ScaledSize text = FormControlBase::calculateContent(event);
        if (m_snapshot.empty())
        {
            return text;
        }

        const FloatPoint padding = event.scale(m_badgePadding);
        const FloatPoint badgeSize = text + padding * 2.0f;
        const FloatPoint inset = snapshotInset();
        m_badge = FloatRect::FromDimensions(inset + badgePosition(), badgeSize);
        const Graphics::ShadowPainter::Reach reach = form().wnd_shadowPainter().reach();
        const FloatPoint allowance = FloatPoint{ reach.right, reach.bottom }.ceiled();
        return {
            std::max(inset.x + m_snapshot.width(), m_badge.right + allowance.x),
            std::max(inset.y + m_snapshot.height(), m_badge.bottom + allowance.y)
        };
    }

    void TooltipLabel::adjustTextRect(AdjustTextRectEvent& event) const
    {
        if (!m_snapshot.empty())
        {
            FloatRect text{ m_badge, -event.scale(m_badgePadding) };
            text.offset(event.textBounds.topLeft());
            event.textBounds = text;
        }
    }

    void TooltipLabel::paintSurface(PaintEvent& event)
    {
        if (m_snapshot.empty())
        {
            FormControlBase::paintSurface(event);
            return;
        }
        event.canvas().drawBitmap(m_snapshot, event.topLeft() + snapshotInset(), 0.55f);
        FloatRect badge = m_badge;
        badge.offset(event.topLeft());
        const Graphics::ShadowPainter& shadow = form().wnd_shadowPainter();
        shadow.draw(event.canvas(), badge);
        const float radius = shadow.design().radii.topLeft;
        event.canvas().fillRoundedRectangle(badge, radius, radius, event.surfaceRgb());
        event.canvas().drawRoundedRectangle(badge, radius, radius, event.textRgb(InkGrade::Faint), event.scale(1.0f));
    }

    void TooltipLabel::paintFrame(PaintEvent& event)
    {
        if (m_snapshot.empty())
        {
            FormControlBase::paintFrame(event);
        }
    }

    FloatPoint TooltipLabel::badgePosition() const
    {
        return { m_hotspot.x, m_snapshot.height() + scaler().scale(3.0f) };
    }

    FloatPoint TooltipLabel::snapshotInset() const
    {
        const FloatPoint badge = badgePosition();
        const Graphics::ShadowPainter::Reach reach = form().wnd_shadowPainter().reach();
        const FloatPoint inset = (FloatPoint{ reach.left, reach.top } - badge).ceiled();
        return { std::max(0.0f, inset.x), std::max(0.0f, inset.y) };
    }

    FloatPoint TooltipWindow::dragHotspot() const
    {
        return m_hotspot + snapshotInset();
    }

    void TooltipWindow::setDragSnapshot(Graphics::Bitmap snapshot, const FloatPoint hotspot)
    {
        m_snapshot = std::move(snapshot);
        m_hotspot = hotspot;
    }

    void TooltipWindow::updateVisibility()
    {
        if (visible())
        {
            updatePlacement();
        }
        updateLinkInput();
        if (hasDragPreview())
        {
            appContext().animator().stop(this);
            window().setAlpha(visible() ? m_alpha : 0);
            if (!visible())
            {
                window().hide();
                return;
            }
        }
        else
        {
            startAlphaAnimation();
        }
        window().show();
    }
}
