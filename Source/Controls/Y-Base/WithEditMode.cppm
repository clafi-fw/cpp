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
        // The mode has turned off; accepted is false for Escape alone.
        virtual void editModeLeft(bool /*accepted*/) {}
        // Whether Return is a line break the host types, which the mode then leaves to it.
        [[nodiscard]] virtual bool takesLineBreaks() const { return false; }
        // A field with a separate in-place editor leaves Enter to the keyboard click.
        [[nodiscard]] virtual bool returnSwitchesEditMode() const { return true; }
        // Whether a mouse press turns the mode on - yes where it places a caret, no where it drags.
        [[nodiscard]] virtual bool mousePressEntersEditMode() const { return true; }
        void adjustPaint(AdjustPaintEvent&) override;
        void paintFrame(PaintEvent&) override;
        // The mode's indicator, its tips in tipColor. A host overriding paintFrame calls it there.
        void paintEditModeIndicator(PaintEvent&, Color tipColor);
        void nestedKeyDown(KeyDownEvent&) override;
        void charPress(CharPressEvent&) override;
        void nestedPressDown(PressDownEvent&) override;
        void nestedContextPopup(ContextPopupEvent&) override;
        void focusChanged() override;
        void enterEditMode(EditModeTrigger trigger);
    private:
        void leaveEditMode(bool accepted);
        void animateEditModeIndicator();
    private:
        // The Return that turned the mode on has its character still to come.
        bool m_entryCharPending{ false };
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
        m_entryCharPending = false;
        HostClass::nestedKeyDown(event);
        if (event.handled || event.propagationStopped())
            return;
        if (!isInEditMode())
        {
            if (Shortcut{ Keys::Return }.matches(event) && returnSwitchesEditMode())
            {
                enterEditMode(EditModeTrigger::ReturnKey);
                m_entryCharPending = true;
                event.handled = true;
            }
            return;
        }
        editModeKeyDown(event);
        if (event.handled || event.propagationStopped())
            return;
        if (m_editModeSwitching == EditModeSwitching::No)
            return;
        switch (event.key)
        {
        case Keys::Return:
            if (!returnSwitchesEditMode() || takesLineBreaks())
                break;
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

    // A character typed outside the mode is not the host's, and neither is the one the Return
    // that turned the mode on leaves behind.
    template <IsControl HostClass>
    void WithEditMode<HostClass>::charPress(CharPressEvent& event)
    {
        if (m_entryCharPending)
        {
            m_entryCharPending = false;
            return;
        }
        if (!isInEditMode())
            return;
        HostClass::charPress(event);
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

    // Leaving accepts. A popup opened on the control - an edit menu, a link's menu - keeps it on
    // the focus path, and the mode with it.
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
        if (!HostClass::isPainted() || !HostClass::visible())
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
