module ClaFi.Controls.Base.DropdownControlBase;

import ClaFi.Controls.Button;

import ClaFi.Icons.Chevron;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.AppTheme_AnimationSlots;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.System.Animation;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;

import ClaFi.StdLib;

namespace ClaFi::Controls
{
    bool isDropdownKey(const KeyDownEvent& event)
    {
        return event.key == Keys::F4 || (event.key == Keys::Down && event.modifiers.alt);
    }

    // DropdownPart

    DropdownPart::DropdownPart(const CreateParams& params, DropdownControlBase& owner,
        const SecondaryPartPlacement placement)
        :
        ToolButton{ params,
            NavigationReach::No,
            MouseFocus::Parent,
            // **The mark is the strip's icon where the strip has nothing else to show.** IconOnly
            // centers it in the content box, which is the whole of the strip - carried as text it
            // would be placed by the text anchor instead, and a run narrower than the strip leaves
            // all of the slack on one side.
            //
            // A ribbon strip has the owner's text on it, so there the mark goes back into the run
            // as its last glyph and the two are centered as one line. The owner is complete this
            // far - its own constructor body is what creates the part - so its config answers.
            owner.textOnDropdown() ? ButtonViewMode::TextLabel : ButtonViewMode::IconOnly,
            IconSize{ DropdownControlBase::k_markBox },
            VerticalTextAnchor::Center,
            HorizontalTextAnchor::Center,
            placement == SecondaryPartPlacement::Bottom ? Padding{ 4.0f } : Padding{ 0.0f }
        },
        m_owner{ owner }
    {
    }

    bool DropdownPart::enabled(const bool deep) const
    {
        if (!m_owner.dropdownActsAlone())
            return Control::enabled(deep);

        // Both depths are answered by the state, because it already carries what the strip
        // stands on as well as what it stands for - see getControlState. One question, one
        // answer, so that the strip never paints live and refuses the press.
        return state().enabled;
    }

    Control& DropdownPart::popupOwner()
    {
        return m_owner;
    }

    void DropdownPart::getControlState(GetStateEvent& event) const
    {
        ToolButton::getControlState(event);
        // A strip that is half of one command is as available as the control, and the walk that
        // reaches the owner is what says so.
        if (&event.control != this || !m_owner.dropdownActsAlone())
            return;

        // Otherwise answered here, and the walk ends here, so that it never reaches the owner and
        // reads the state of the command on its **face**. What the owner stands on is folded in
        // instead - and left alone is whatever already answered for the strip itself, which is
        // the command behind it where a dropdown action put one there.
        event.state.enabled = event.state.enabled && enabledAlone();
        event.stopPropagation();
    }

    void DropdownPart::adjustText(AdjustTextEvent& event) const
    {
        m_owner.adjustDropdownPartText(event);
    }

    void DropdownPart::drawIcon(DrawIconEvent& event)
    {
        ToolButton::drawIcon(event);
        m_owner.drawDropdownMark(event);
    }

    void DropdownPart::adjustPaint(AdjustPaintEvent& event)
    {
        ToolButton::adjustPaint(event);
        // The same division getControlState makes, on the side that paints. A paint event
        // takes its enabled factor from the one above it, which for the strip is the owner -
        // the command on the button's face, and a strip that acts alone does not stand for
        // that one. Its own factor is the whole answer here, because what the owner stands
        // on is already folded into it.
        if (m_owner.dropdownActsAlone())
            event.dropInheritedEnabled();
    }

    /// Whether a strip that stands for a command of its own is available.
    ///
    /// @note **The owner is stepped over, and everything above it is not.** The owner is the one
    /// control on the chain whose answer is about the **other** command - a Save with nothing to
    /// write over says nothing about the Save as behind the strip - so its answer is skipped and
    /// the climb resumes above it. A page turned off still turns this off.
    bool DropdownPart::enabledAlone() const
    {
        const Control* above = m_owner.parent();
        return !above || above->enabled(true);
    }

    // DropdownControlBase

    void DropdownControlBase::setDropdownWidth(const float value)
    {
        if (m_config.dropdownWidth == value)
            return;

        m_config.dropdownWidth = value;
        invalidateFormAlign();
    }

    bool DropdownControlBase::canDropDown() const
    {
        return secondaryPart()->visible();
    }

    void DropdownControlBase::dropDown()
    {
        if (!canDropDown())
            return;

        Control* part = shownSecondaryPart();
        runDropdown(part ? *part : *this);
    }

    void DropdownControlBase::adjustMainText(AdjustTextEvent& event) const
    {
        RichControl::adjustText(event);
    }

    void DropdownControlBase::drawDropdownMark(DrawIconEvent& event) const
    {
        // The mark is lit while the popup is up: it is the one part of the control that says so
        // wherever the press landed, and a muted mark over an open popup reads as a control at
        // rest. A mark already taking the normal color stays as it is.
        Color color = Color::between(
            event.inkRgb(dropdownMarkInk()),
            event.textRgb(InkGrade::Strongest),
            m_droppedDownFactor
        );
        const DropdownMarkTurn turn = dropdownMarkTurn();
        ChevronPainter::draw(
            event.canvas(),
            event.iconCenter(),
            color,
            std::lerp(turn.closed, turn.open, m_droppedDownFactor),
            event.scaleFactor()
        );
    }

    SecondaryPartPlacement DropdownControlBase::secondaryPartPlacement() const
    {
        return m_config.placement;
    }

    void DropdownControlBase::placeSecondaryPart(ScaledSize childArea)
    {
        // The strip spans the whole of the cross axis rather than sitting at its own size on it:
        // it is one half of the control's face, and a gap along either side of it would read as
        // two controls that happen to touch.
        Control* part = shownSecondaryPart();
        ScaledSize size = part->scaledSize();
        if (m_config.placement == SecondaryPartPlacement::Bottom)
        {
            setControlPlacement(*part, { 0.0f, childArea.y - size.y }, { childArea.x, size.y });
            return;
        }
        const float left = m_config.placement == SecondaryPartPlacement::Left
            ? 0.0f
            : childArea.x - size.x;
        setControlPlacement(*part, { left, 0.0f }, { size.x, childArea.y });
    }

    void DropdownControlBase::secondaryClicked(NestedClickEvent&)
    {
        runDropdown(*shownSecondaryPart());
    }

    void DropdownControlBase::adjustChildInset(AdjustChildInsetEvent& event) const
    {
        // Without a strip nothing needs to reach the edge, and the children stay where every other
        // control puts them.
        if (!shownSecondaryPart())
            return;

        // The strip runs out past the control's content padding, but not over its border: a
        // focused control thickens that stroke, and a strip laid across it would cover the focus
        // ring on the side it reaches. So the children begin at the widest border the control can
        // paint, and no further in.
        float border = event.scaledStrokeWidth(ThemeMetrics::FocusedBorder);
        event.inset = { border, border };
    }

    bool DropdownControlBase::showsCaption() const
    {
        return SplitButtonBase::showsCaption() || (textOnDropdown() && shownSecondaryPart());
    }

    void DropdownControlBase::adjustText(AdjustTextEvent& event) const
    {
        adjustMainText(event);
    }

    void DropdownControlBase::calculateChildren(FormBase& form)
    {
        // Sizes the selection indicator and calculates the strip.
        SplitButtonBase::calculateChildren(form);
        Control* part = shownSecondaryPart();
        if (!part || m_config.placement == SecondaryPartPlacement::Bottom)
            return;

        // A strip at either side is as wide as the caller asked for. Its own content would only
        // size it to the mark.
        float zoneWidth = form.scaler().scale(m_config.dropdownWidth);
        setControlPlacement(*part, part->topLeft(), { zoneWidth, part->scaledHeight() });
    }

    void DropdownControlBase::adjustChildMetrics(AdjustMetricsEvent& event) const
    {
        SplitButtonBase::adjustChildMetrics(event);
        if (&event.control != secondaryPart())
            return;

        // The strip is part of this control's outline, so it rounds with it. Left to itself it
        // would take ToolButton's radius, which agrees only by coincidence.
        //
        // Concentric, not equal: the strip sits one inset inside the host, so matching the host's
        // radius would leave the two curves parallel along the straight edges and then spreading
        // apart around the corner. Taking the inset off keeps the gap between them the same the
        // whole way round, which is what the eye actually reads as even.
        event.metrics.radius = std::max(metrics().radius - strokeWidth(ThemeMetrics::FocusedBorder), 0.0f);
    }

    void DropdownControlBase::adjustChildPaint(AdjustPaintEvent& event)
    {
        SplitButtonBase::adjustChildPaint(event);
        if (&event.control() != secondaryPart())
            return;

        // All below is for the dropdown strip, whose hover and press states are its own.

        // The seam side is square, so the two halves meet flush and only the control's outer
        // corners stay rounded.
        switch (m_config.placement)
        {
            case SecondaryPartPlacement::Right:
                event.setCornerRadius(Corner::TopLeft, 0.0f);
                event.setCornerRadius(Corner::BottomLeft, 0.0f);
                break;
            case SecondaryPartPlacement::Bottom:
                event.setCornerRadius(Corner::TopLeft, 0.0f);
                event.setCornerRadius(Corner::TopRight, 0.0f);
                break;
            case SecondaryPartPlacement::Left:
                event.setCornerRadius(Corner::TopRight, 0.0f);
                event.setCornerRadius(Corner::BottomRight, 0.0f);
                break;
        }
    }

    // A click refused the list goes on up, left alone here.
    void DropdownControlBase::click(ClickEvent& event)
    {
        if (dropOnPrimaryPress() && canDropDown())
        {
            if (!mayDropPopupImplicitly(event))
                return;
            event.stopPropagation();
            runDropdown(*this);
            return;
        }
        SplitButtonBase::click(event);
    }

    // A press on the strip is the base's business - it stops the click and calls
    // secondaryClicked(). The strip asks first, and a click it is refused goes on up.
    void DropdownControlBase::nestedClick(NestedClickEvent& event)
    {
        if (pressedSecondary(&event.clickedControl) && !shownSecondaryPart()->mayDropPopup(event))
            return;
        SplitButtonBase::nestedClick(event);
    }

    void DropdownControlBase::nestedKeyDown(KeyDownEvent& event)
    {
        // The two Windows conventions for dropping a list open. Alt+Down has to be claimed here,
        // ahead of FocusNavigator, or the arrow moves the focus instead.
        // A control with nothing to drop leaves both keys alone, so Alt+Down goes back to being
        // the arrow FocusNavigator reads.
        if (canDropDown() && isDropdownKey(event))
        {
            event.handled = true;
            dropDown();
            return;
        }
        SplitButtonBase::nestedKeyDown(event);
    }

    ButtonViewMode DropdownControlBase::mainViewMode(const Config& config)
    {
        // The text has moved to the strip, so the top half is left with the icon alone.
        if (config.textOnDropdown)
            return ButtonViewMode::IconOnly;

        return config.viewMode;
    }

    void DropdownControlBase::adjustDropdownPartText(AdjustTextEvent& event) const
    {
        // **A strip that carries no text states none.** Its mark is its icon, and ButtonBase asks
        // an icon-only control for its text to fill an empty tooltip - a chevron is not what a
        // tooltip says.
        if (!m_config.textOnDropdown)
            return;

        // The mark is the last glyph of the run, so the label and the mark are centered together as
        // one line rather than the label being centered and the mark hung off its end. TextAlign
        // centers the line inside the layout; centering the layout inside the strip is the part's
        // horizontal text anchor, which is the other half of it.
        adjustMainText(event);
        Text line = event.text;
        if (!line.plainText().empty())
            line << Space{ k_markSpacing };
        appendDropdownMark(line);
        event.text = Text{ TextAlign::Center, line };
    }

    void DropdownControlBase::appendDropdownMark(Text& text) const
    {
        text << InTextIcon{
            k_markBox,
            k_markBox,
            k_markBox * 0.85f,
            [](DrawIconEvent& event)
            {
                // Reached through the tag rather than captured, because text layouts are cached.
                // A text run carries no state factors of its own, so everything the mark is drawn
                // from comes off the control it belongs to.
                event.tag().get<DropdownControlBase*>()->drawDropdownMark(event);
            },
            Tag{ this }
        };
    }

    void DropdownControlBase::runDropdown(Control& initiator)
    {
        setDroppedDown(true);
        showDropdown(initiator);
        setDroppedDown(false);
    }

    void DropdownControlBase::setDroppedDown(const bool value)
    {
        if (m_droppedDown == value)
            return;

        m_droppedDown = value;
        float target = value ? 1.0f : 0.0f;
        animate(AnimationSlots::DropdownMark, m_droppedDownFactor, target,
            [this](AnimateParams& params) {
                m_droppedDownFactor = params.value;
                secondaryPart()->invalidate();
            });
    }

}
