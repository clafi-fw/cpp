module ClaFi.Controls.Base.SliderBase;

import ClaFi.Controls.Panel;

import ClaFi.Core.Foundation;
import ClaFi.Core.AppTheme_Theme;
import ClaFi.Core.AppTheme_AnimationSlots;
import ClaFi.Core.System.Animation;
import ClaFi.Core.System.Scaler;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi::Controls
{
    // SliderChangeEvent

    SliderChangeEvent::SliderChangeEvent(const SliderBase& slider, float newPosition, float previousPosition)
        :
        slider{ slider },
        newPosition{ newPosition },
        previousPosition{ previousPosition }
    {
    }

    SliderSettleEvent::SliderSettleEvent(const SliderBase& slider, float newPosition,
        float pressPosition)
        :
        slider{ slider },
        newPosition{ newPosition },
        pressPosition{ pressPosition }
    {
    }

#pragma region SliderBase::ChildItem

    SliderBase::ChildItem::ChildItem(const CreateParams& params)
        :
        Control(params)
    {
    }

    ScaledSize SliderBase::ChildItem::calculateContent(AlignEvent& event)
    {
        const float sz = event.scale(parent()->buttonSize());
        return { sz, sz };
    }

    void SliderBase::ChildItem::adjustPaint(AdjustPaintEvent& event)
    {
        Control::adjustPaint(event);
        event.setParentHotAmount(0.33f);
    }

#pragma endregion

#pragma region SliderBase::Button

    SliderBase::ScrollButton::ScrollButton(const CreateParams& params, ScrollDirection direction)
        :
        ChildItem{ params },
        m_direction{ direction },
        m_scrollRepeater{ bindEventMethod<RepeatEvent>(this, &ScrollButton::repeat) }
    {
    }

    void SliderBase::ScrollButton::startAutoScroll(float speed)
    {
        m_autoScrolling = true;
        m_autoScrollSpeedFactor = speed;
        m_scrollRepeater.startOrRepeatNow(k_autoScrollInterval);
    }

    void SliderBase::ScrollButton::stopAutoScroll()
    {
        m_autoScrolling = false;
        m_scrollRepeater.stopAndReset();
    }

    void SliderBase::ScrollButton::adjustPaint(AdjustPaintEvent& event)
    {
        ChildItem::adjustPaint(event);
        parent()->adjustButtonPaint(event);
    }

    void SliderBase::ScrollButton::click(ClickEvent&)
    {
        if (!Input::mouse().active())
            scrollOneStep(); // mouse clicks handled in nestedPressDown
    }

    void SliderBase::ScrollButton::nestedPressDown(PressDownEvent& params)
    {
        m_autoScrolling = false;
        m_scrollRepeater.start();
        params.stopPropagation();
    }

    void SliderBase::ScrollButton::nestedPressUp(PressUpEvent&)
    {
        m_scrollRepeater.stop();
    }

    void SliderBase::ScrollButton::paintSurface(PaintEvent& event)
    {
        parent()->paintButton(*this, event);
    }

    void SliderBase::ScrollButton::paintFrame(PaintEvent& event)
    {
        event.defaultPaintFrame(parent()->buttonInset());
    }

    // Clicks and button repeats move by one step. Dragging near an edge uses autoScroll.
    void SliderBase::ScrollButton::scrollOneStep()
    {
        float steps = m_direction == ScrollDirection::ToBegin ? -1.0f : +1.0f;
        if (parent()->glidesToPosition())
            parent()->animatePositionBySteps(steps);
        else
            parent()->offsetPositionBySteps(steps);
    }

    void SliderBase::ScrollButton::repeat(RepeatEvent& event)
    {
        if (m_autoScrolling)
        {
            autoScroll(event.elapsedSeconds);
        }
        else
            scrollOneStep();
    }

    // A fixed rate, covered over however long the repeat actually took. The interval asked of the
    // timer is what a machine keeping up delivers; one that does not delivers fewer, longer moves,
    // and the content travels at the same speed either way.
    void SliderBase::ScrollButton::autoScroll(float elapsedSeconds)
    {
        float sign = m_direction == ScrollDirection::ToBegin ? -1.0f : 1.0f;
        float rate = scaler().scale(k_autoScrollUnitsPerSecond) * m_autoScrollSpeedFactor;
        parent()->offsetPosition(sign * rate * elapsedSeconds);
    }
#pragma endregion

#pragma region SliderBase::Thumb

    void SliderBase::Thumb::getControlState(GetStateEvent& event) const
    {
        ChildItem::getControlState(event);
        // TODO: add the form environment to the event, so the scaler does not have to be
        // reached through the control.
        if (event.state.enabled)
            if (scaledHeight() < scaler().scaled4)
                event.state.enabled = false;
    }

    void SliderBase::Thumb::adjustPaint(AdjustPaintEvent& event)
    {
        ChildItem::adjustPaint(event);
        parent()->adjustThumbPaint(event);
    }

    void SliderBase::Thumb::paintSurface(PaintEvent& params)
    {
        parent()->paintThumb(params);
    }

    void SliderBase::Thumb::paintFrame(PaintEvent& event)
    {
        parent()->paintThumbFrame(event);
    }

    void SliderBase::Thumb::nestedAdjustTooltip(AdjustTooltipEvent& event)
    {
        parent()->adjustThumbTooltip(event);
    }

    void SliderBase::Thumb::nestedPressDown(PressDownEvent& event)
    {
        event.stopPropagation();
        // The pointer owns the position from here, and it takes it over at what is on screen.
        parent()->beginPointerHold();
        parent()->m_thumbPressed = true;
        parent()->stopPositionAnimation();
        if (parent()->m_axis == ScrollAxis::Vertical)
            m_thumbStartAtPress = top();
        else
            m_thumbStartAtPress = left();

        parent()->thumbPressDown();
    }

    // Called off, the drag puts the position back, and the thumb is laid out from it again.
    void SliderBase::Thumb::nestedDrag(DragEvent& event)
    {
        parent()->m_pointerStrayed = parent()->isOutsideDragBounds(event.currentPos());
        if (parent()->m_pointerStrayed)
        {
            parent()->returnToPressPosition();
            parent()->alignThumb();
        }
        else
            dragThumb(event);
        parent()->invalidate();
        event.lockHoveredControl();
        event.stopPropagation();
    }

    void SliderBase::Thumb::dragThumb(const DragEvent& event)
    {
        float delta;
        float thumbLength;
        float trackLength;
        float trackStart;
        float trackEnd;

        const FloatRect area = parent()->bodyRect().inflated(-scaler().scaled2);

        bool isReversed = false;
        if (parent()->m_axis == ScrollAxis::Vertical)
        {
            delta = event.currentPos().y - event.startPos().y;
            thumbLength = scaledHeight();
            trackLength = area.height();
            trackStart = area.top;
            trackEnd = area.bottom;
            isReversed = parent()->verticalDirection() == ScrollDirection::ToBegin;
        }
        else
        {
            delta = event.currentPos().x - event.startPos().x;
            thumbLength = scaledWidth();
            trackLength = area.width();
            trackStart = area.left;
            trackEnd = area.right;
        }

        float thumbStart = m_thumbStartAtPress + delta;
        thumbStart = std::min(std::max(thumbStart, trackStart), trackEnd - thumbLength);

        if (parent()->m_axis == ScrollAxis::Vertical)
            setScaledTop(thumbStart);
        else
            setScaledLeft(thumbStart);

        update();
        const float thumbTravel = trackLength - thumbLength;
        if (thumbTravel)
        {
            // Use the clamped coordinate from this event. Reading the previous position
            // would leave the thumb one event behind the pointer.
            float positionFraction = (thumbStart - trackStart) / thumbTravel;
            const ScrollRange range = parent()->scrollRange();
            if (isReversed)
                positionFraction = 1.0f - positionFraction;

            const float newPosition = range.maxPosition() * positionFraction;
            parent()->setPosition(std::min(newPosition, range.maxPosition()));
        }
    }

#pragma endregion

    // SliderBase

    void SliderBase::setScrollAxis(ScrollAxis value)
    {
        if (m_axis == value)
            return;

        m_axis = value;
        // The left button corresponds to the top of a scroll bar and the bottom of a slider.
        switch (verticalDirection())
        {
            case ScrollDirection::ToEnd:
                swapTopWithLeftAndBottomWithRight();
                break;
            case ScrollDirection::ToBegin:
                swapTopWithRightAndBottomWithLeft();
                break;
        }
    }

    void SliderBase::setScrollButtons(ScrollButtons value)
    {
        suppressChild(m_beginButton, value != ScrollButtons::Yes);
        suppressChild(m_endButton, value != ScrollButtons::Yes);
    }

    // The position itself, now. A glide is a bid for where the position is going to be, so
    // naming the position outright ends it.
    void SliderBase::setPosition(float value, bool triggerChange)
    {
        stopPositionAnimation();
        applyPosition(std::clamp(value, 0.0f, scrollRange().maxPosition()), triggerChange);
        m_positionTarget = m_position;
    }

    // The same destination reached over AnimationSlots::Scroll. Each tick's value is applied as it
    // comes: a position sitting outside the range is what a glide back into the range starts from,
    // and clamping the way in would cover it in one step.
    void SliderBase::animatePosition(float value)
    {
        value = std::clamp(value, 0.0f, scrollRange().maxPosition());
        if (sameFactors(m_positionTarget, value))
            return;
        m_positionTarget = value;
        animate(AnimationSlots::Scroll, m_position, value, [this](AnimateParams& params) {
            applyPosition(params.value, true);
        });
    }

    // One step on from wherever the position is heading, rather than from where it has reached.
    // A held button repeats faster than a glide lasts, so the position trails the target for as
    // long as the button is down, and a step measured from the position would lose that trail on
    // every repeat.
    void SliderBase::animatePositionBySteps(float steps)
    {
        animatePosition(m_positionTarget + steps * stepSize());
    }

    void SliderBase::stopPositionAnimation()
    {
        stopAnimation(AnimationSlots::Scroll);
        m_positionTarget = m_position;
    }

    void SliderBase::offsetPosition(float value)
    {
        float newPosition = m_position + value;
        setPosition(newPosition);
    }

    void SliderBase::offsetPositionBySteps(float steps)
    {
        offsetPosition(steps * stepSize());
    }

    void SliderBase::stepDuringEdit(const float steps)
    {
        if (!m_holdStartPosition)
            m_holdStartPosition = m_position;
        const ScopedPushPop<bool> movingInHold{ m_preserveHoldOnMove, true };
        offsetPositionBySteps(steps);
    }

    // Back where the hold began, the position meets the value the history holds, so the move is
    // held as the steps were. Anywhere else - past a drag in the mode, say - it is an edit.
    void SliderBase::restorePositionOnCancel(const float position)
    {
        {
            const ScopedPushPop<bool> movingInHold{
                m_preserveHoldOnMove, m_holdStartPosition == position
            };
            setPosition(position);
        }
        m_holdStartPosition.reset();
    }

    void SliderBase::paintButton(ScrollButton& btn, PaintEvent& event)
    {
        event.defaultPaintSurface(buttonInset());
        if (enabledFactor() || event.disabledBlendAmount() < 1.0f)
        {
            paintButtonMark(event, event.scaleF(6.0f), btn.direction());
        }
    }

    void SliderBase::positionChanged(SliderChangeEvent& event)
    {
        emitEvent(event);
    }

    void SliderBase::positionSettled(SliderSettleEvent& event)
    {
        emitEvent(event);
    }

    void SliderBase::beginProxyHold()
    {
        if (m_heldByProxy)
            return;
        beginPointerHold();
        m_heldByProxy = true;
    }

    void SliderBase::endProxyHold()
    {
        if (!m_heldByProxy)
            return;
        m_heldByProxy = false;
        settle();
    }

    // A range that has shrunk under the position leaves the target beyond its end, and the glide
    // to the new end is the movement that closes the gap the shrinking opened. A target already
    // inside the range is untouched, so an alignment pass costs nothing here.
    void SliderBase::revalidatePosition()
    {
        const float positionLimit = scrollRange().maxPosition();
        if (m_positionTarget <= positionLimit)
            return;
        animatePosition(positionLimit);
    }

    //BaseSlider2::Button::Button(ContainerControl* parent, const ScrollDirection dir)
    //  :
    //  ChildItem{ parent },
    //  m_direction{ dir }
    //{
    //}

    void SliderBase::refreshThumbAndButtons()
    {
        // The drag handler positions the thumb while it is pressed.
        if (!m_thumb.isPressed())
        {
            alignThumb();
            invalidateChildrenStates();
        }
    }

    void SliderBase::alignContent(AlignEvent& event, ScaledPosition position, ScaledSize& contentSize)
    {
        SliderBaseClass::alignContent(event, position, contentSize);
        setControlScaledSize(m_bodySpacer, { 0, 0 });
        alignThumb();
    }

    void SliderBase::alignThumb() const
    {
        const FloatRect area = slotArea();

        const ScrollRange range = scrollRange();
        const bool isVertical = (m_axis == ScrollAxis::Vertical);
        const bool isScrollBar = (viewMode() == SliderViewMode::ScrollBar);

        // A vertical slider measures its value from the bottom.
        float positionFromStart = position();
        if (isVertical && !isScrollBar)
        {
            positionFromStart = range.maxPosition() - positionFromStart;
        }

        const float slotSize = isVertical ? area.height() : area.width();
        float thumbStart = isVertical ? area.top : area.left;

        // Calculate thumb size with boundaries
        float thumbSize = slotSize;
        if (range.contentExtent > 0)
        {
            thumbSize = std::round(slotSize * range.viewportExtent / range.contentExtent);
        }
        const float minThumbSize = scaler().scale(k_thumbSize);
        thumbSize = std::clamp(thumbSize, std::min(minThumbSize, slotSize), slotSize);

        // Calculate thumb position along the axis
        if (const float positionLimit = range.maxPosition(); positionLimit > 0.0f)
        {
            // A position gliding back into a range that has just shrunk is outside that range
            // until the glide lands, and the thumb stays in its slot the whole way.
            const float ratio = std::clamp(positionFromStart / positionLimit, 0.0f, 1.0f);
            thumbStart += ratio * (slotSize - thumbSize);
        }

        // Determine cross-axis size based on ViewMode
        const float slotCrossSize = isVertical ? area.width() : area.height();
        const float crossSize = isScrollBar ? slotCrossSize : thumbSize;

        // Construct types matching setControlPlacement's signature
        const ScaledPosition position = isVertical
            ? ScaledPosition{ area.centerX() - crossSize / 2.0f, thumbStart }
        : ScaledPosition{ thumbStart, area.centerY() - crossSize / 2.0f };

        const ScaledSize dimensions = isVertical
            ? ScaledSize{ crossSize, thumbSize }
        : ScaledSize{ thumbSize, crossSize };

        // This handles all old/new invalidations safely and returns early if unmoved
        Control::setControlPlacement(m_thumb, position, dimensions);
    }

    void SliderBase::getControlState(GetStateEvent& event) const
    {
        SliderBaseClass::getControlState(event);
        if (event.state.enabled)
            event.state.enabled = scrollRange().maxPosition() > 0;

        event.stopPropagation();
    }

    void SliderBase::nestedPressDown(PressDownEvent& event)
    {
        const FloatPoint pt = formToSlotPoint(event.clickPos());
        if (!slotArea().contains(pt))
            return;
        beginPointerHold();
        m_slotPressed = true;

        float clickScrollTarget = positionAtSlotPoint(pt);
        if (glidesToPosition())
            animatePosition(clickScrollTarget);
        else
            setPosition(clickScrollTarget);
        // A slot press that lands the thumb under the pointer hands the drag to the thumb, which
        // is the route a slider takes. A scroll bar sends the content on a journey instead, so
        // the hit test finds the slot again and the drag below is what steers.
        event.updateDownControl();
    }

    void SliderBase::nestedPressUp(PressUpEvent&)
    {
        const bool held = m_slotPressed || m_thumbPressed;
        m_slotPressed = false;
        m_thumbPressed = false;
        m_pointerStrayed = false;
        if (held)
            settle();
    }

    // The press sent the position to the point under the pointer, and the pointer goes on naming
    // it for as long as it is held. A point outside the slot names the end it is past, the same
    // way a thumb dragged off the end stops at the end.
    void SliderBase::nestedDrag(DragEvent& event)
    {
        if (!m_slotPressed)
            return;
        m_pointerStrayed = isOutsideDragBounds(event.currentPos());
        if (m_pointerStrayed)
            returnToPressPosition();
        else
            setPosition(positionAtSlotPoint(formToSlotPoint(event.currentPos())));
        event.lockHoveredControl();
        event.stopPropagation();
    }

    void SliderBase::applyPosition(float value, bool triggerChange)
    {
        if (m_position == value)
            return;

        // A move outside the hold ends it: a scroll button's step records the held steps with its
        // own, and a setter - an undo landing on a step - puts a recorded value in their place.
        if (!positionHeldByPointer() && !m_preserveHoldOnMove)
            m_holdStartPosition.reset();
        float prevPosition = m_position;
        m_position = value;
        refreshThumbAndButtons();
        if (triggerChange)
        {
            SliderChangeEvent event{ *this, m_position, prevPosition };
            positionChanged(event);
        }
    }

    // A hold that ends where it began raises nothing: the history still stands on that value.
    void SliderBase::settle()
    {
        if (!m_holdStartPosition)
            return;
        const float heldFrom = *m_holdStartPosition;
        m_holdStartPosition.reset();
        if (m_position == heldFrom)
            return;
        SliderSettleEvent event{ *this, m_position, heldFrom };
        positionSettled(event);
    }

    // A press that hands the drag on - a slot press to the thumb it brought under the pointer -
    // is one hold, and keeps the place the first press took it from.
    void SliderBase::beginPointerHold()
    {
        if (positionHeldByPointer())
            return;
        m_pressPosition = m_position;
        if (!m_holdStartPosition)
            m_holdStartPosition = m_position;
        m_pointerStrayed = false;
    }

    // The control's rect grown by its thickness, with a floor so a thin bar reaches as far as a
    // Windows one.
    bool SliderBase::isOutsideDragBounds(const FloatPoint pointOnForm) const
    {
        FloatRect reach = boundsInForm();
        const bool vertical = m_axis == ScrollAxis::Vertical;
        const float ownThickness = vertical ? reach.width() : reach.height();
        const float thickness = std::max(ownThickness, scaler().scale(k_minReachThickness));
        const float across = thickness * k_reachAcross;
        const float along = thickness * k_reachAlong;
        if (vertical)
            reach.inflate(across, along);
        else
            reach.inflate(along, across);
        return !reach.contains(pointOnForm);
    }

    FloatRect SliderBase::slotArea() const
    {
        return bodyRect();
    }

    FloatPoint SliderBase::formToSlotPoint(FloatPoint pointOnForm) const
    {
        return pointOnForm - toForm(scaler().scale(padding()));
    }

    float SliderBase::positionAtSlotPoint(FloatPoint point) const
    {
        FloatRect area = slotArea();
        bool isReversed = false;
        float travel;
        float travelStart;
        float pointOnAxis;
        switch (m_axis)
        {
            case ScrollAxis::Vertical:
                area.inflateY(-m_thumb.scaledHeight() / 2.0f);
                travel = area.height();
                travelStart = area.top;
                pointOnAxis = point.y;
                isReversed = verticalDirection() == ScrollDirection::ToBegin;
                break;
            case ScrollAxis::Horizontal:
            default:
                area.inflateX(-m_thumb.scaledWidth() / 2.0f);
                travel = area.width();
                travelStart = area.left;
                pointOnAxis = point.x;
                break;
        }

        if (travel <= 1.0f)
            return position();

        const ScrollRange range = scrollRange();
        float positionLimit = range.maxPosition();
        if (!positionLimit)
        {
            positionLimit = range.contentExtent;
        }
        float ratio = (pointOnAxis - travelStart) / travel;
        if (isReversed)
            ratio = 1.0f - ratio;
        return std::clamp(positionLimit * ratio, 0.0f, positionLimit);
    }

    // Vertical travel runs the way verticalDirection() names, so the top of the slider is the end
    // that direction does not name. A scroll bar counts downward and takes its begin button at the
    // top; a slider counts upward and takes it at the bottom.
    PanelSlot SliderBase::barSlotFor(ScrollDirection direction) const
    {
        if (m_axis == ScrollAxis::Horizontal)
            return direction == ScrollDirection::ToBegin ? PanelSlot::Left : PanelSlot::Right;

        return direction == verticalDirection() ? PanelSlot::Bottom : PanelSlot::Top;
    }

    float SliderBase::scaledButtonSize(const Scaler& scaler) const
    {
        return scaler.scale(buttonSize());
    }

}
