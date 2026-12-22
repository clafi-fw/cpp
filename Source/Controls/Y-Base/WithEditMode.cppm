module;
#include "../Y-Core/System/EventBindings.h"
export module ClaFi.Controls.Base.WithEditMode;

import ClaFi.Core.AppTheme_AnimationSlots;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.System.Animation;
import ClaFi.Core.System.Props;
export import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    // A control whose own keys apply in edit mode only. See Controls-Base
    export template <IsControl HostClass>
        class WithEditMode : public HostClass
    {
    public:
        template <typename... Args>
        explicit WithEditMode(const CreateParams&, Args&&...);
    public:
        // The mode the control is in; EditModeSwitching::No holds it at Yes.
        DECLARE_WRITABLE_PROPERTY(EditMode, editMode, setEditMode, EditMode::No)
        // Whether the mode is the user's to switch.
        DECLARE_PROPERTY(EditModeSwitching, editModeSwitching, EditModeSwitching::No)
    public:
        void setEditMode(EditMode);
        [[nodiscard]] bool isInEditMode() const { return m_editMode == EditMode::Yes; }
        [[nodiscard]] float editFactor() const override { return m_editModeIndicatorFactor; }
    protected:
        // The host's keys, asked in edit mode only and ahead of the mode's own answer.
        virtual void editModeKeyDown(KeyDownEvent&) {}
        // The mode has turned on; what Escape puts back is read here.
        virtual void editModeEntered(EditModeTrigger) {}
        // Return, focus loss and a request from code ask before turning the mode off.
        [[nodiscard]] virtual bool tryAcceptEdit() { return true; }
        // The mode has turned off; accepted is false for Escape alone.
        virtual void editModeLeft(bool /*accepted*/) {}
        // Whether Return is a line break the host types, which the mode then leaves to it.
        [[nodiscard]] virtual bool takesLineBreaks(KeyModifiers) const { return false; }
        // Whether a mouse press turns the mode on - yes where it places a caret, no where it drags.
        [[nodiscard]] virtual bool mousePressEntersEditMode() const { return true; }
        void adjustPaint(AdjustPaintEvent&) override;
        void paintFrame(PaintEvent&) override;
        // The mode's indicator, its tips in tipColor. A host overriding paintFrame calls it there.
        void paintEditModeIndicator(PaintEvent&, Color tipColor);
        void nestedKeyDown(KeyDownEvent&) override;
        void charPress(CharPressEvent&) override;
        // A character typed while editing, excluding the Return that switched modes.
        virtual void editModeCharPress(CharPressEvent& event) { HostClass::charPress(event); }
        void nestedPressDown(PressDownEvent&) override;
        void nestedContextPopup(ContextPopupEvent&) override;
        void focusChanged() override;
        void enterEditMode(EditModeTrigger trigger);
    private:
        void leaveEditMode(bool accepted);
        void animateEditModeIndicator();
    private:
        // Only a Return used as a line break should insert its queued character.
        bool m_skipReturnChar{ false };
        float m_editModeIndicatorFactor{ 0.0f }; // stays 0 under EditModeSwitching::No
    };


    //-------------------------------------------------------------------------


    // WithEditMode

    template <IsControl HostClass>
    template <typename... Args>
    WithEditMode<HostClass>::WithEditMode(const CreateParams& params, Args&&... args)
        :
        HostClass{ params, std::forward<Args>(args)... },
        INIT_PROPERTY(editMode),
        INIT_PROPERTY(editModeSwitching)
    {
        if (m_editModeSwitching == EditModeSwitching::No)
            m_editMode = EditMode::Yes;
        else if (isInEditMode())
            m_editModeIndicatorFactor = 1.0f;
    }

    template <IsControl HostClass>
    void WithEditMode<HostClass>::setEditMode(const EditMode value)
    {
        if (value == EditMode::Yes)
            enterEditMode(EditModeTrigger::Programmatic);
        else
            leaveEditMode(true);
    }

    template <IsControl HostClass>
    void WithEditMode<HostClass>::adjustPaint(AdjustPaintEvent& event)
    {
        HostClass::adjustPaint(event);
        event.replaceRing(m_editModeIndicatorFactor);
    }

    // Drawn after the host's frame, so the indicator covers the border along its edge.
    template <IsControl HostClass>
    void WithEditMode<HostClass>::paintFrame(PaintEvent& event)
    {
        HostClass::paintFrame(event);
        paintEditModeIndicator(event, event.strokeRgb());
    }

    // The host's band, thickening as the mode turns on. See AppTheme#controlmetrics-band
    template <IsControl HostClass>
    void WithEditMode<HostClass>::paintEditModeIndicator(PaintEvent& event, const Color tipColor)
    {
        if (m_editModeIndicatorFactor <= 0.0f)
            return;
        const float tipOpacity = tipColor.opacity() * m_editModeIndicatorFactor;
        event.canvas().fillEdgeIndicator(
            { .bounds = event.surfaceBounds(), .radii = event.cornerRadii() },
            RectSide::Bottom,
            event.bandWidth() * m_editModeIndicatorFactor,
            event.bandRgb(),
            tipColor.withOpacity(tipOpacity),
            1.0f
        );
    }

    // The host answers first, so Return on a link at the caret is the host's before it is the
    // mode's. A host that takes line breaks types Return as one, and the mode leaves it alone.
    template <IsControl HostClass>
    void WithEditMode<HostClass>::nestedKeyDown(KeyDownEvent& event)
    {
        m_skipReturnChar = event.key == Keys::Return;
        HostClass::nestedKeyDown(event);
        if (event.handled || event.propagationStopped())
            return;
        if (!isInEditMode())
        {
            if (Shortcut{ Keys::Return }.matches(event))
            {
                enterEditMode(EditModeTrigger::ReturnKey);
                event.handled = true;
            }
            return;
        }
        editModeKeyDown(event);
        if (event.handled || event.propagationStopped())
            return;
        if (event.key == Keys::Return && takesLineBreaks(event.modifiers))
        {
            m_skipReturnChar = false;
            return;
        }
        if (m_editModeSwitching == EditModeSwitching::No)
            return;
        switch (event.key)
        {
        case Keys::Return:
            leaveEditMode(true);
            event.handled = true;
            break;
        case Keys::Escape:
            leaveEditMode(false);
            event.handled = true;
            break;
        default:
            break;
        }
    }

    // A refused Return can leave the mode on when its queued character arrives.
    template <IsControl HostClass>
    void WithEditMode<HostClass>::charPress(CharPressEvent& event)
    {
        if (!isInEditMode() || (m_skipReturnChar && event.character() == Keys::Return))
            return;
        editModeCharPress(event);
    }

    // A mouse press is the pointer's Return, for a host that takes it as one.
    template <IsControl HostClass>
    void WithEditMode<HostClass>::nestedPressDown(PressDownEvent& event)
    {
        HostClass::nestedPressDown(event);
        if (mousePressEntersEditMode())
            enterEditMode(EditModeTrigger::PressOrContextMenu);
    }

    // A menu on the control is about what the mode shows. A host that answers the request ahead
    // of this turns the mode on itself - see TextBox::nestedContextPopup.
    template <IsControl HostClass>
    void WithEditMode<HostClass>::nestedContextPopup(ContextPopupEvent& event)
    {
        enterEditMode(EditModeTrigger::PressOrContextMenu);
        HostClass::nestedContextPopup(event);
    }

    // A popup opened on the control keeps it on the focus path and in edit mode.
    template <IsControl HostClass>
    void WithEditMode<HostClass>::focusChanged()
    {
        HostClass::focusChanged();
        if (!HostClass::isFocused())
            leaveEditMode(true);
    }

    template <IsControl HostClass>
    void WithEditMode<HostClass>::enterEditMode(const EditModeTrigger trigger)
    {
        if (isInEditMode())
            return;
        m_editMode = EditMode::Yes;
        animateEditModeIndicator();
        HostClass::invalidate();
        editModeEntered(trigger);
    }

    template <IsControl HostClass>
    void WithEditMode<HostClass>::leaveEditMode(const bool accepted)
    {
        if (!isInEditMode() || m_editModeSwitching == EditModeSwitching::No)
            return;
        if (accepted && !tryAcceptEdit())
            return;
        m_editMode = EditMode::No;
        animateEditModeIndicator();
        HostClass::invalidate();
        editModeLeft(accepted);
    }

    // An indicator nobody has seen has nothing to grow from.
    template <IsControl HostClass>
    void WithEditMode<HostClass>::animateEditModeIndicator()
    {
        const float target = isInEditMode() ? 1.0f : 0.0f;
        if (!HostClass::isPainted() || !HostClass::shown())
        {
            m_editModeIndicatorFactor = target;
            return;
        }
        HostClass::animate(AnimationSlots::EditMode, m_editModeIndicatorFactor, target,
            [this](AnimateParams& params) {
                m_editModeIndicatorFactor = params.value;
                HostClass::invalidate();
            });
    }

}
