module ClaFi.Core.Foundation;

import :Form;
import :Action;
import :Tooltip;
import :Input;
import :SearchResult;
import ClaFi.Core.AppTheme_AnimationSlots;
import ClaFi.Core.TextEngine;
import ClaFi.Core.TextEngine.Layout;
import ClaFi.Core.TextEngine.Text;

import ClaFi.Diagnostic.Log;
import ClaFi.Diagnostic.Options;
import ClaFi.Core.AppTheme_Baked;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.AppTheme_Theme;
import ClaFi.Core.Context.ControlContext;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Transfer.Clipboard;
import ClaFi.Core.System.Animation;
import ClaFi.Core.System.Scaler;
import ClaFi.Core.System.Utils;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi
{
    static constexpr std::array<const AnimationSlot*, static_cast<std::size_t>(VisualStateIndex::Count)> k_animationVisualStateSlots{
        &AnimationSlots::Hot,
        &AnimationSlots::Pressed,
        &AnimationSlots::Focused,
        &AnimationSlots::Selected,
        &AnimationSlots::Enabled,
        &AnimationSlots::Current
    };

    namespace
    {
        template <typename MainSize, typename CrossSize, typename AssignMain, typename AccumulateCross, typename TotalSpacingCross>
        ScaledSize calculateLanes(
            ControlSpan controls,
            const bool autoWrap,
            std::size_t wrapCount,
            MainSize mainSize,
            CrossSize crossSize,
            float mainSpacing,
            float maxConstraint,
            AssignMain assignMain,
            AccumulateCross accumulateCross,
            TotalSpacingCross totalSpacingCross)
        {
            ScaledSize result{ 0.0f, 0.0f };
            std::size_t lineCount = 0;

            float currentLineCross = 0.0f;
            float currentLineMain = 0.0f;
            std::size_t itemsOnLineNum = 0;

            for (ControlPtr& item : controls)
            {
                if (!item->shown())
                    continue;

                float sizeWithSpacing = mainSize(item);
                if (currentLineMain > 0.0f)
                    sizeWithSpacing += mainSpacing;

                currentLineMain += sizeWithSpacing;

                // A line holding nothing yet takes the item whatever it measures. Counted rather than
                // compared against the first **child**: the line begins at the first **visible**
                // one.
                const bool breakLine = autoWrap && (itemsOnLineNum == wrapCount ||
                    (currentLineMain > maxConstraint && itemsOnLineNum != 0));

                if (breakLine)
                {
                    ++lineCount;
                    assignMain(result, std::max(0.0f, currentLineMain - sizeWithSpacing));
                    accumulateCross(result, currentLineCross);

                    currentLineCross = crossSize(item);
                    currentLineMain = mainSize(item);
                    itemsOnLineNum = 1;
                }
                else
                {
                    ++itemsOnLineNum;
                    currentLineCross = std::max(currentLineCross, crossSize(item));
                }
            }

            // **The open line is committed where the walk ends**, not on the last child. A walk ending on
            // a hidden child leaves a line nothing closed, and a last child that wrapped opens a line
            // the break did not close - either one reports no size at all while holding items.
            if (itemsOnLineNum != 0)
            {
                ++lineCount;
                assignMain(result, currentLineMain);
                accumulateCross(result, currentLineCross);
            }

            accumulateCross(result, totalSpacingCross(lineCount));
            return result;
        }

        enum class LaneAxis
        {
            Horizontal,
            Vertical
        };
    }

    // **What the children of a lane can be cut to**, composed by the rule the lane composes their
    // sizes by: along the lane the floors add up, across it the largest one stands for all of
    // them. **A lane that wraps adds nothing along itself** - everything past the first item can
    // fall onto a line of its own, so the lane is only as long as its longest item.
    //
    // Across a wrapping lane this is the largest single item rather than the lines that item
    // count breaks into, so a wrapping panel of items that each state a floor under-reports its
    // own across the wrap. What reads this gives way, so an under-report costs room rather than
    // losing anything.
    //
    // **Spacing counts only between items that state a floor.** An item cut to nothing takes the
    // gap beside it with it, and a lane of items that all give way gives way whole - which is what
    // keeps a count of items from standing as a minimum nobody set.
    static ScaledSize composeLaneMinSize(ControlSpan controls, const LaneAxis axis,
                                               const bool autoWrap, float mainSpacing)
    {
        const bool mainIsX = axis == LaneAxis::Horizontal;
        float main = 0.0f;
        float cross = 0.0f;

        for (const ControlPtr& item : controls)
        {
            if (!item->shown())
                continue;
            const ScaledSize itemMin = item->composedMinSize();
            const float itemMain = mainIsX ? itemMin.x : itemMin.y;
            const float itemCross = mainIsX ? itemMin.y : itemMin.x;
            cross = std::max(cross, itemCross);
            if (itemMain <= 0.0f)
                continue;
            if (autoWrap)
            {
                main = std::max(main, itemMain);
                continue;
            }
            if (main > 0.0f)
                main += mainSpacing;
            main += itemMain;
        }

        if (mainIsX)
            return { main, cross };
        return { cross, main };
    }

    std::optional<NavigationDirection> arrowDirection(const KeyCode key)
    {
        switch (key)
        {
            case Keys::Left:
                return NavigationDirection::Left;
            case Keys::Right:
                return NavigationDirection::Right;
            case Keys::Up:
                return NavigationDirection::Up;
            case Keys::Down:
                return NavigationDirection::Down;
            default:
                return std::nullopt;
        }
    }

    // NavigationStep

    bool NavigationStep::vertical() const
    {
        return direction == NavigationDirection::Up || direction == NavigationDirection::Down;
    }

    bool NavigationStep::forward() const
    {
        return direction == NavigationDirection::Right || direction == NavigationDirection::Down;
    }

    FloatPoint NavigationStep::lineInContent(const Control& container) const
    {
        return line - container.form().contentOriginOfControl(&container);
    }

    // AdjustMetricsEvent

    AdjustMetricsEvent::AdjustMetricsEvent(const FormContext& env,
        const Control& control, ControlMetrics& metrics)
        :
        ControlEventBaseC{ env },
        control{ control },
        metrics{ metrics }
    {
    }

    // AdjustViewportEvent

    AdjustViewportEvent::AdjustViewportEvent(
        const FormContext& env,
        const Control& control,
        FloatRect& viewport)
        :
        ControlEventBaseC{ env },
        control{ control },
        viewport{ viewport }
    {
    }

    // AlignEvent

    AlignEvent::AlignEvent(FormContext& formContext, LayoutPass& pass,
        const ControlMetrics& designMetrics)
        :
        ControlEventBase{ formContext },
        m_pass{ pass },
        m_scaledMetrics{ designMetrics, formContext.scaler() }
    {
    }

    AlignEvent::AlignEvent(AlignEvent& parentEvent, const ControlMetrics& designMetrics)
        :
        AlignEvent(parentEvent.formContext(), parentEvent.m_pass, designMetrics)
    {
    }

    void AlignEvent::scaleMetrics(const ControlMetrics& designMetrics)
    {
        m_scaledMetrics = ScaledControlMetrics{ designMetrics, scaler() };
    }

    float AlignEvent::minContentWidth() const
    {
        return std::max(0.0f, scaledMinWidth() - scaledPaddingX() * 2.0f);
    }

    float AlignEvent::minContentHeight() const
    {
        return std::max(0.0f, scaledMinHeight() - scaledPaddingY() * 2.0f);
    }

    float AlignEvent::maxContentWidth() const
    {
        return scaledMaxWidth() - scaledPaddingX() * 2.0f;
    }

    float AlignEvent::maxContentHeight() const
    {
        return scaledMaxHeight() - scaledPaddingY() * 2.0f;
    }

    float AlignEvent::totalSpacingX(std::size_t itemsNum) const
    {
        if (itemsNum == 0)
            return 0;
        return scaledSpacingX() * (itemsNum - 1);
    }

    float AlignEvent::totalSpacingY(std::size_t itemsNum) const
    {
        if (itemsNum == 0)
            return 0;
        return scaledSpacingY() * (itemsNum - 1);
    }

    ScaledSize AlignEvent::addContentSpace(const ScaledSize content, const ScaledSize extra)
    {
        if (composedMinSize.x > 0.0f)
            composedMinSize.x += extra.x;
        if (composedMinSize.y > 0.0f)
            composedMinSize.y += extra.y;
        return content + extra;
    }

    // HoverEnterEvent

    HoverEnterEvent::HoverEnterEvent(Control& control)
        :
        control{ control }
    {
    }

    // HoverLeaveEvent

    HoverLeaveEvent::HoverLeaveEvent(Control& control)
        :
        control{ control }
    {
    }

    // ClickEventBase

    ClickEventBase::ClickEventBase(Control& control, FormBase& form)
        :
        ClickEventBase{ control, form, form.mouseDownStamp() }
    {
    }

    ClickEventBase::ClickEventBase(Control& control, FormBase& form, const InputStamp stamp)
        :
        control{ &control },
        form{ form },
        modifiers{ Platform::keyModifiers() },
        stamp{ stamp }
    {
    }

    void ClickEventBase::closeForm()
    {
        form.close();
        stopPropagation();
    }

    const Scaler& ClickEventBase::scaler() const
    {
        return form.scaler();
    }

    float ClickEventBase::scaleFactor() const
    {
        return form.scaler().factor();
    }

    PointInForm ClickEventBase::clickPos() const
    {
        return form.mouseDownPos();
    }

    const AppContext& ClickEventBase::appContext() const
    {
        return form.appContext();
    }

    // NestedClickEventBase

    NestedClickEventBase::NestedClickEventBase(const ClickEventBase& click)
        :
        ClickEventBase{ *click.control, click.form, click.stamp },
        clickedControl{ *click.control }
    {
        modifiers = click.modifiers;
    }

    NestedMiddleClickEvent::NestedMiddleClickEvent(Control& clickedControl, PointInForm position,
        const InputStamp stamp)
        :
        clickedControl{ clickedControl },
        position{ position },
        stamp{ stamp }
    {
    }

    // GetStateEvent

    GetStateEvent::GetStateEvent(const Control& control)
        :
        control{ control }
    {
    }

    const FormBase& GetStateEvent::form() const
    {
        return control.form();
    }

    // ContextPopupEvent

    ContextPopupEvent::ContextPopupEvent(Control& control, FormBase& form, FloatPoint* mousePos)
        :
        ClickEventBase{ control, form },
        mousePos{ mousePos }
    {

    }

    // AdjustContextPopupEvent

    AdjustContextPopupEvent::AdjustContextPopupEvent(Control& control, FormBase& form,
        ActionList& actions, FloatPoint* mousePos)
        :
        ContextPopupEvent{ control, form, mousePos },
        actions{ actions }
    {
    }

    // SideClickEvent

    SideClickEvent::SideClickEvent(Control& control, FormBase& form, const SideButton button,
        const InputStamp stamp)
        :
        ClickEventBase{ control, form, stamp },
        button{ button }
    {
    }

    // DestroyEvent

    DestroyEvent::DestroyEvent(const Control& control)
        :
        control{ control }
    {
    }

    // ControlEventBaseCC

    ControlEventBaseCC::ControlEventBaseCC(const FormContext& formContext, const Control& control)
        :
        ControlEventBaseC{ formContext },
        m_control{ control }
    {
    }

    // CharPressEvent

    CharPressEvent::CharPressEvent(const FormContext& formContext, const Control& control, wchar_t character)
        :
        ControlEventBaseCC{ formContext, control },
        m_character{ character }
    {
    }

    // Any access to the buffer at all, which is where a named text is put into it.
    Text& AdjustTextEventBase::Buffer::built() const
    {
        m_owner.materialise();
        return m_owner.m_buffer;
    }

    // AdjustTextEventBase

    AdjustTextEventBase::AdjustTextEventBase(const FormContext& formContext, const Control& control, Text& text, EventPhase phase)
        :
        ControlEventBaseCC{ formContext, control },
        m_buffer{ text },
        m_phase{ phase },
        m_source{ m_ownSource }
    {
    }

    // Not delegated to the constructor above: this one shares the other event's name slot as well
    // as its buffer, and delegating would bind the slot to its own.
    AdjustTextEventBase::AdjustTextEventBase(AdjustTextEventBase& other, bool /*dummy*/)
        :
        ControlEventBaseCC{ other.formContext(), other.control() },
        m_buffer{ other.m_buffer },
        m_phase{ other.m_phase },
        m_source{ other.m_source }
    {
    }

    void AdjustTextEventBase::contribute(const Text& contribution)
    {
        if (!m_source && m_buffer.empty())
        {
            m_source = &contribution;
            return;
        }

        materialise();
        m_buffer << contribution;
    }

    const Text& AdjustTextEventBase::result()
    {
        // Something wrote into the buffer after a text was named, so the answer is the two of them.
        if (m_source && !m_buffer.empty())
            materialise();

        return m_source ? *m_source : m_buffer;
    }

    // In **front** of whatever the buffer already holds: a text is named before anything that
    // reaches the buffer afterwards, so that is the order the two go in.
    void AdjustTextEventBase::materialise()
    {
        if (!m_source)
            return;

        const Text& named = *m_source;
        m_source = nullptr;
        if (m_buffer.empty())
        {
            m_buffer << named;
            return;
        }

        Text combined{ named };
        combined << m_buffer;
        m_buffer = std::move(combined);
    }

    void OverTextAnswer::setAnchor(const FloatRect& bounds, const ScaledSize drawn, const TextAnchor anchor)
    {
        anchorRect = FloatRect::FromDimensions(anchoredOrigin(bounds, drawn, anchor),
            { bounds.width(), drawn.y });
    }

    // AdjustTooltipEvent

    AdjustTooltipEvent::AdjustTooltipEvent(const FormContext& formContext, const Control& control, Text& text, EventPhase phase)
        :
        ControlEventBaseC{ formContext },
        control{ control },
        text{ text },
        anchorRect{ control.boundsInForm() },
        maxLines{ Tooltip::k_maxLines },
        phase{ phase }
    {
    }

    void AdjustTooltipEvent::writePreview(const Text& preview)
    {
        maxLines = Tooltip::k_previewLines;
        text << preview;
    }

    void AdjustTooltipEvent::placeDragHint(const FloatPoint point, const TooltipPlacement where)
    {
        placement = where;
        anchorRect = FloatRect::FromDimensions(point, {});
        hideOnUserInput = false;
    }

    // AdjustChildInsetEvent

    AdjustChildInsetEvent::AdjustChildInsetEvent(
        const FormContext& formContext,
        const Control& control,
        ScaledPadding contentPadding)
        :
        ControlEventBaseC{ formContext },
        control{ control },
        contentPadding{ contentPadding },
        inset{ contentPadding }
    {
    }

    // AdjustTextRectEvent

    AdjustTextRectEvent::AdjustTextRectEvent(const Control& control, PaintEvent& event)
        :
        ControlEventBaseC{ event.formContext() },
        control{ control },
        padding{ event.padding() },
        spacing{ event.spacing() },
        textBounds{ event.controlBounds(), -padding }
    {
    }

    AdjustTextRectEvent::AdjustTextRectEvent(
        const FormContext& formContext,
        const Control& control,
        const FloatRect& itemRect)
        :
        AdjustTextRectEvent{ formContext, control, control.designMetrics(formContext), itemRect }
    {
    }

    AdjustTextRectEvent::AdjustTextRectEvent(
        const FormContext& formContext,
        const Control& control,
        const ControlMetrics& metrics,
        const FloatRect& itemRect)
        :
        ControlEventBaseC{ formContext },
        control{ control },
        padding{ scale(metrics.padding) },
        spacing{ scale(metrics.spacing) },
        textBounds{ itemRect, -padding}
    {
    }

    // MouseInputEvent

    MouseInputEvent::MouseInputEvent(const FormBase& form, Control& control, PointInControl posOnControl, PointInForm posOnForm)
        :
        Event{},
        form{ form },
        control{ control },
        posOnControl{ posOnControl },
        posOnForm{ posOnForm }
    {
    }

    // DragEvent

    DragEvent::DragEvent(Control& control, FormBase& form, PointInForm startPos, PointInForm currentPos,
        const KeyModifiers modifiers, InputStamp stamp)
        :
        m_control{ control },
        m_form{ form },
        m_startPos{ startPos },
        m_currentPos{ currentPos },
        m_modifiers{ modifiers },
        m_stamp{ stamp }
    {
    }

    FloatRect DragEvent::selectionRect() const
    {
        FloatRect result = FloatRect::FromPoints(m_startPos, m_currentPos);
        if (result.right == result.left)
            ++result.right;
        if (result.bottom == result.top)
            ++result.bottom;
        return result;
    }

    float DragEvent::scaledDistance() const
    {
        return distanceBetweenPoints(m_startPos, m_currentPos);
    }

    float DragEvent::unscaledDistance() const
    {
        return m_form.scaler().unScale(scaledDistance());
    }

    bool DragEvent::pastThreshold() const
    {
        return unscaledDistance() >= k_threshold;
    }

    void DragEvent::offsetStartPos(FloatPoint value) const
    {
        m_form.offsetMouseDownPos(value);
    }

    // CreateParams

    CreateParams::CreateParams(Control& parent)
        :
        parent{ &parent },
        form{ parent.form() }
    {
    }

    CreateParams::CreateParams(FormBase& form)
        :
        parent{ nullptr },
        form{ form }
    {
    }

    const AppTheme& CreateParams::theme() const
    {
        return form.theme();
    }

    const ControlMetrics& CreateParams::styleMetrics(const ElementIndex element) const
    {
        return form.styleMetrics(element);
    }

    const BakedColors& CreateParams::bakedColors() const
    {
        return form.bakedColors();
    }

    const AppContext& CreateParams::appContext() const
    {
        return form.appContext();
    }

    Control::~Control()
    {
        // First, so that anything holding a pointer to this control drops it before the rest of
        // the teardown runs. A handler may not disconnect: the vector this emit walks is the one
        // disconnect erases from.
        emitEvent<DestroyEvent>(*this);

        stopAnimations();

        Input::forgetControl(this);

        // A control with no parent announces nothing. An owner detaches its children before it
        // destroys them and announces them itself - see releaseChildren.
        if (Control* p = m_parent)
        {
            do p->nestedControlDeleted(this);
            while ((p = p->m_parent));
            if (shown())
                invalidateFormAlign();
        }

        Tooltip::forgetControl(this);
    }

    void Control::deleteSelf()
    {
        m_parent->deleteControl(*this);
    }

    void Control::deleteControl(Control&)
    {
        throw std::logic_error{ "deleteControl can only be used on containers" };
    }

    bool Control::isFormMeasuringPlacement() const
    {
        const FormBase* hostForm = getForm();
        return hostForm && hostForm->isMeasuringPlacement();
    }

    bool Control::isWidthGivenFromOutside() const
    {
        const Control* control = this;
        // **A control that does not fill keeps what it measured**, whatever its host was willing to
        // hand it - align gives the surplus back. Its width is its own content's answer then, and
        // so is the width of everything standing inside it, however freely the hosts between hand
        // one down.
        while (control->horizontalAlign() == HorizontalAlign::Fill
            && control->isWidthGivenByParent())
        {
            control = control->m_parent;
        }
        // **A width a preference states is given too.** It stands in place of what the content
        // measured - a bar the pointer sized, a bar built with a PreferredSize - and a fit states
        // none on the pass that measures the content. See Item-Containers
        if (control->m_flags & cfWidthStated)
            return true;
        // Stopped short of the root, so this control was reached from one that is as wide as what
        // it contains - and everything under that one is inside that measurement.
        if (control->m_parent)
            return false;
        // The root is as wide as the window. A window a form asked for out of its content is the
        // content's own answer once more, and a form that does that is never done asking - see
        // FormBase::autoFit.
        const FormBase* hostForm = control->getForm();
        return hostForm && hostForm->autoFit() == AutoFit::No;
    }

    bool Control::isHeightGivenFromOutside() const
    {
        const Control* control = this;
        while (control->verticalAlign() == VerticalAlign::Fill
            && control->isHeightGivenByParent())
        {
            control = control->m_parent;
        }
        if (control->m_parent)
            return false;
        const FormBase* hostForm = control->getForm();
        return hostForm && hostForm->autoFit() == AutoFit::No;
    }

    FormBase& Control::form()
    {
        return *getForm();
    }

    const FormBase& Control::form() const
    {
        Control* it = const_cast<Control*>(this);
        return it->form();
    }

    FormContext& Control::formContext()
    {
        return form().context();
    }

    const FormContext& Control::formContext() const
    {
        return form().context();
    }

    AppContext& Control::appContext()
    {
        return form().appContext();
    }

    const AppContext& Control::appContext() const
    {
        return form().appContext();
    }

    AnimationController* Control::animator()
    {
        FormBase* form = getForm();
        return form ? &form->appContext().animator() : nullptr;
    }

    void Control::animate(const AnimationSlot& slot, const float currentValue,
        const float endValue, const OnAnimate& onAnimate)
    {
        if (AnimationController* controller = animator())
        {
            controller->start(this, slot, currentValue, endValue, onAnimate);
            return;
        }

        AnimateParams params{ this, slot, endValue };
        onAnimate(params);
    }

    void Control::stopAnimation(const AnimationSlot& slot)
    {
        if (AnimationController* controller = animator())
            controller->stop(this, slot);
    }

    void Control::stopAnimations()
    {
        if (AnimationController* controller = animator())
            controller->stop(this);
    }

    const AppTheme& Control::theme() const
    {
        return form().theme();
    }

    const ControlMetrics& Control::styleMetrics(const ElementIndex element) const
    {
        return form().styleMetrics(element);
    }

    const BakedColors& Control::bakedColors() const
    {
        return form().bakedColors();
    }

    const Scaler& Control::scaler() const
    {
        return form().scaler();
    }

    ActionState Control::state() const
    {
        GetStateEvent event{ *this };

        auto p = this;
        do p->getControlState(event);
        while (!event.propagationStopped() && ((p = p->m_parent)));
        return event.state;
    }

    void Control::setStateFactor(VisualStateIndex index, float value, bool triggerInvalidate)
    {
        const std::size_t i = static_cast<std::size_t>(index);
        const bool changed = triggerInvalidate && !sameFactors(value, m_factors[i]);
        m_factors.set(i, value);
        if (changed)
            invalidate();
    }

    void Control::invalidateState(AnimationMode animationMode)
    {
        VisualState state = visualState();
        const bool painted = isPainted() && shown();
        const bool animates = painted && animationMode == AnimationMode::On;
        for (std::size_t el = 0ull; el != static_cast<std::size_t>(VisualStateIndex::Count); el++)
        {
            const float targetValue = state.asArray()[el] /* 1.0 if true */;
            if (animates)
            {
                const float currValue = factors()[el];
                animate(*k_animationVisualStateSlots[el], currValue, targetValue, s_onAnimateState);
            }
            else
                m_factors.set(el, targetValue);
        }
        if (painted && !animates)
            invalidate();
    }

    void Control::invalidateStates(std::span<Control* const> controls, const AnimationMode animation)
    {
        for (Control* control : controls)
            control->invalidateState(animation);
    }

    void Control::invalidateStates(std::initializer_list<Control*> controls, const AnimationMode animation)
    {
        invalidateStates(std::span<Control* const>{ controls }, animation);
    }

    void Control::invalidateChildrenStates()
    {
        for (ControlPtr& it : controls())
            it->invalidateState();
    }

    void Control::invalidateSiblingStates() const
    {
        m_parent->invalidateChildrenStates();
    }

    void Control::update()
    {
        form().update();
    }

    void Control::invalidate() const
    {
        const FormBase* form = getForm();
        if (!form)
            // when we are in the construction stage
            return;

        // A dirty rect repaints every control the paint walk finds inside it, so an overlay
        // control drawn over this one is redrawn on top without being asked for - as long as the
        // walk still enters it. It enters a control by the bounds the traversal builds, which is
        // where the control is drawn, so a standard-clipped overlay is found by the rect it
        // covers and this control's own rect is the whole cost. An unbounded one has painted
        // outside those bounds, and no rect over what it drew reaches the bounds it is entered
        // by, so its host is the smallest rect that does.
        const Control* controlToInvalidate = this;
        Control* current = m_parent;
        while (current)
        {
            if (current->hasUnboundedOverlayControls())
                controlToInvalidate = current;
            current = current->m_parent;
        }

        form->invalidateControl(controlToInvalidate);
    }

    // **What asks for a new layout asks for a new search too**: a text written, a control added
    // or shown, an edit - each moves what a search over the control finds.
    void Control::invalidateFormAlign()
    {
        invalidateSearchMatches();
        getForm()->invalidateAlign();
    }

    void Control::invalidateTooltip()
    {
        Tooltip::controlTooltipChanged(*this);
    }

    // The innermost search over the control is the one reading it, as it is the one it is
    // painted with.
    void Control::invalidateSearchMatches()
    {
        for (Control* control = this; control; control = control->m_parent)
        {
            if (SearchResult* result = control->searchResult())
            {
                result->invalidateMatches();
                return;
            }
        }
    }

    bool Control::canTakeFocus() const
    {
        return enabled(true)
            && (navigationReach() == NavigationReach::Yes || mouseFocus() == MouseFocus::Self);
    }

    bool Control::takesFocusOnPress() const
    {
        return enabled(true) && mouseFocus() == MouseFocus::Self;
    }

    bool Control::isNavigationStop() const
    {
        return enabled(true) && navigationReach() == NavigationReach::Yes;
    }

    // Keep is left out: on its own it only says where the focus stays, and the press is still the
    // parent's.
    bool Control::isInteractive() const
    {
        return clickTarget() == ClickTarget::Self || navigationReach() == NavigationReach::Yes
            || mouseFocus() == MouseFocus::Self || focusScope() == FocusScope::Yes;
    }

    // Read through the same order navigation enters in, so a container that answers yes always has
    // a child its navigationEntry can name.
    bool Control::holdsNavigationStop() const
    {
        if (!shown() || !enabled(true))
            return false;
        return isNavigationStop() || firstNavigableChild();
    }

    bool Control::shownInTree(const Control* until) const
    {
        for (const Control* level = this; level && level != until; level = level->parent())
        {
            if (!level->shown())
                return false;
        }
        return true;
    }

    void Control::setFocus()
    {
        if (!trySetFocus())
            noReach("setFocus: the control is hidden, disabled, or takes no focus");
    }

    bool Control::trySetFocus(const ScrollIntoView scroll)
    {
        bool revealed = false;
        if (!canTakeFocus() || !form().visible() || !revealPath(nullptr, revealed))
            return false;
        setFocusUnchecked();
        if (scroll == ScrollIntoView::Yes)
        {
            if (revealed || !form().contentAligned())
                scrollIntoViewOnAlign();
            else
                scrollIntoView();
        }
        return true;
    }

    // The first container up the chain that keeps a current item answers, whether or not it took
    // this control - a container that refuses it is still the one the question was for.
    void Control::makeCurrentItem(const ScrollIntoView scroll)
    {
        Control* container = m_parent;
        while (container && !container->takeCurrentItem(*this, scroll))
            container = container->m_parent;
    }

    MultiSelectionState Control::multiSelectionState() const
    {
        const Control* scope = m_parent ? m_parent->navigationContainer(CheckSelf::Yes) : nullptr;
        return scope ? scope->multiSelectionStateFor(*this) : MultiSelectionState::NotApplicable;
    }

    MultiSelectionState Control::multiSelectionStateFor(const Control&) const
    {
        return MultiSelectionState::NotApplicable;
    }

    void Control::clickFromKeyboard(FormBase& form, const InputStamp stamp)
    {
        if (!canClick())
            return;
        ClickEvent event{ *this, form, stamp };
        doClick(event);
    }

    bool Control::canOpenPopup(const ClickEventBase& click)
    {
        return canOpenPopup(click, false);
    }

    bool Control::canOpenPopupImplicitly(const ClickEventBase& click)
    {
        return canOpenPopup(click, true);
    }

    bool Control::canOpenPopup(const ClickEventBase& click, const bool implicit)
    {
        PopupOpeningEvent event{ *this, click.form, click.stamp };
        event.implicit = implicit;
        nestedControlOpeningPopup(event);
        return !event.propagationStopped();
    }

    void Control::setVisible(const bool value)
    {
        if (visible() == value)
            return;
        const bool wasShown = shown();
        setFlag(m_flags, cfHidden, !value);
        if (m_parent)
            m_parent->childVisibilityChanged(*this);
        if (shown() != wasShown)
            doShownChanged();
        else
            invalidateFormAlign();
    }

    void Control::suppressChild(Control& child, const bool suppress)
    {
        adjustChildVisibility(child, suppress ? std::optional{ false } : std::nullopt);
    }

    void Control::adjustChildVisibility(Control& child, const std::optional<bool> shown)
    {
        const bool wasShown = child.shown();
        child.m_visibilityOverride = shown;
        if (child.shown() != wasShown)
            child.doShownChanged();
    }

    void Control::scrollIntoView()
    {
        if (m_parent && m_scaledSize.y && m_scaledSize.x)
            scrollIntoView(scrollHotspot());
    }

    void Control::scrollIntoView(const FloatRect& rectInControl)
    {
        // **A held control is shown where it was laid out**, which is the rect handed up from here:
        // the hold is where the control is drawn, not where it is, and a request to show it - a
        // key landing on it, Home on a tree whose first row heads an open node, a click on the
        // held strip - brings the view to its place, with what it heads under it. For the first
        // row of a tree that is the top of the tree.
        if (!m_parent)
            return;
        FloatRect rectInParent = rectInControl;
        rectInParent.offset(topLeft());
        m_parent->scrollChildIntoView(*this, rectInParent);
    }

    void Control::scrollIntoViewOnAlign()
    {
        form().scrollIntoViewOnAlign(*this);
    }

    bool Control::reveal(const Control& host)
    {
        bool revealed = false;
        revealPath(&host, revealed);
        return revealed;
    }

    // Check the caller's visibility on the way up. Open the outermost container first.
    bool Control::revealPath(const Control* until, bool& revealed)
    {
        if (this == until)
            return true;
        if (!visible() && !shown())
            return false;
        if (!m_parent)
            return shown();
        if (!m_parent->revealPath(until, revealed))
            return false;
        if (!shown())
        {
            m_parent->revealChild(*this);
            if (!shown())
                return false;
            revealed = true;
        }
        return true;
    }

    bool Control::enabled(const bool deep) const
    {
        bool result = state().enabled;
        if (deep && m_parent && result)
            result = m_parent->enabled(true);
        return result;
    }

    bool Control::isHovered() const
    {
        return containsNested(Input::hoveredControl());
    }

    bool Control::isDirectlyHovered() const
    {
        return Input::hoveredControl() == this;
    }

    bool Control::isFocusDelegate() const
    {
        return Input::focusDelegate() == this;
    }

    bool Control::isTextHovered() const
    {
        return isTextDrawn() && isDirectlyHovered() && Input::hoveredOverText();
    }

    // A button press is on what the pointer is over, and a key's press is on the item the focus
    // names - the one Return and Space click.
    bool Control::isPressed() const
    {
        const bool pointerPressed = Input::isMouseDown() && isHovered();
        const bool keyPressed = form().isKeyboardClick()
            && containsNested(Input::focusDelegate(), CheckSelf::Yes);
        return pointerPressed || keyPressed;
    }

    bool Control::isFocused() const
    {
        for (Control* step = Input::focusDelegate(); step; step = Input::focusPathParent(*step))
        {
            if (step == this)
                return true;
        }
        return false;
    }

    bool Control::isActivePopupTarget() const
    {
        return m_parent && m_parent->isChildPopupTarget(*this);
    }

    // Not gated on an overlay entry naming this control. The two are independent: the parent says
    // where its child is drawn, and whichever container holds the entry says when it is painted
    // and what clips it. A grid answers for its own header while the entry naming that header
    // sits on the grid's parent, so that the header's shadow falls on what the grid stands on.
    FloatPoint Control::floatOffset() const
    {
        if (!m_parent)
            return {};
        return m_parent->overlayChildOffset(*this);
    }

    void Control::scrollViewBy(FloatPoint delta)
    {
        if (Control* child = nearestScrolledChild())
            child->m_parent->scrollBy(delta);
    }

    FloatPoint Control::parentContentOrigin() const
    {
        if (!m_parent)
            return { 0.0f, 0.0f };

        Control* it = const_cast<Control*>(this);
        return it->form().contentOriginOfControl(m_parent);
    }

    PointInForm Control::layoutOriginInForm() const
    {
        return parentContentOrigin() + topLeft();
    }

    FloatRect Control::layoutBoundsInForm() const
    {
        return FloatRect::FromDimensions(layoutOriginInForm(), scaledSize());
    }

    PointInForm Control::boundsOriginInForm() const
    {
        return form().boundsOriginOfControl(this);
    }

    PointInControl Control::toControl(const PointInForm point) const
    {
        return point - boundsOriginInForm();
    }

    PointInForm Control::toForm(const PointInControl point) const
    {
        return boundsOriginInForm() + point;
    }

    FloatRect Control::boundsInForm() const
    {
        Control* it = const_cast<Control*>(this);
        return boundsInForm(it->form());
    }

    FloatRect Control::boundsInForm(const FormBase& form) const
    {
        return form.rectOfControl(this);
    }

    FloatRect Control::viewportInForm(FormBase& form) const
    {
        return boundsInForm(form);
    }

    FloatRect Control::visibleRectInForm() const
    {
        Control* it = const_cast<Control*>(this);
        return visibleRectInForm(it->form());
    }

    FloatRect Control::clipToViewports(FormBase& form, FloatRect area, const Control* ancestor)
    {
        for (; ancestor; ancestor = ancestor->parent())
        {
            const FloatRect intersection = FloatRect::intersection(area,
                ancestor->viewportInForm(form));
            if (!intersection.empty())
                area = intersection;
        }
        return area;
    }

    FloatRect Control::visibleRectInForm(FormBase& form) const
    {
        return clipToViewports(form, boundsInForm(form), parent());
    }

    FloatRect Control::visibleRectInControl() const
    {
        FormBase& owner = const_cast<Control*>(this)->form();
        FloatRect view = visibleRectInForm(owner);
        view.offset(-boundsOriginInForm());
        return view;
    }

    FloatRect Control::windowInForm() const
    {
        Control* it = const_cast<Control*>(this);
        return windowInForm(it->form());
    }

    // The same walk visibleRectInForm makes, started one rect earlier: from the nearest viewport
    // rather than from this control's bounds. A control with nothing above it is its own window.
    FloatRect Control::windowInForm(FormBase& form) const
    {
        const Control* ancestor = parent();
        if (!ancestor)
            return boundsInForm(form);

        return clipToViewports(form, ancestor->viewportInForm(form), ancestor->parent());
    }

    // The walk stops at the body itself, which is the control the box scrolls: everything below
    // it moves with it, so it is the only one whose inset is measured from a view that holds
    // still. Answered by asking each parent in turn rather than by looking for a scroll box,
    // because being the scrolled body is the host's to say - see isScrollBody.
    ScaledPadding Control::scrollContentInset() const
    {
        if (Control* child = nearestScrolledChild())
            return child->childInset(formContext(), child->scaledPadding());
        return {};
    }

    // The same walk scrollContentInset makes, and it stops in the same place: the body a box
    // scrolls is the control that moves, so the box holding it is the one with travel to name.
    FloatPoint Control::viewTravelRemaining() const
    {
        if (Control* child = nearestScrolledChild())
            return child->m_parent->scrollTravelRemaining();
        return {};
    }

    float Control::heldStackStrip() const
    {
        float result = 0.0f;
        // The same walk scrollContentInset makes, stopping where it stops.
        for (Control* control = const_cast<Control*>(this); control->m_parent; control = control->m_parent)
        {
            Control* holder = control->m_parent;
            if (holder->heldHeader() != control)
                result += holder->heldHeaderStrip();
            if (control->isScrollBoxBody())
                break;
        }
        return result;
    }

    ControlMetrics Control::designMetrics() const
    {
        return designMetrics(formContext());
    }

    ControlMetrics Control::designMetrics(const FormContext& context) const
    {
        ControlMetrics metrics;
        AdjustMetricsEvent event{ context, *this, metrics };
        doAdjustMetrics(event);
        return metrics;
    }

    Padding Control::designPadding() const
    {
        return designMetrics().padding;
    }

    ScaledPadding Control::scaledPadding(const Scaler& scaler) const
    {
        return scaler.scale(designPadding());
    }

    ScaledPadding Control::scaledPadding() const
    {
        return scaledPadding(scaler());
    }

    ScaledPadding Control::childInset(const FormContext& formContext, ScaledPadding contentPadding) const
    {
        AdjustChildInsetEvent event{ formContext, *this, contentPadding };
        adjustChildInset(event);
        return event.inset;
    }

    HorizontalAlign Control::horizontalAlign() const
    {
        return static_cast<HorizontalAlign>(m_flags & cfHorizontalAlignMask);
    }

    void Control::setHorizontalAlign(const HorizontalAlign value)
    {
        if (horizontalAlign() == value)
            return;
        storeHorizontalAlign(value);
        invalidateFormAlign();
    }

    VerticalAlign Control::verticalAlign() const
    {
        return static_cast<VerticalAlign>(m_flags & cfVerticalAlignMask);
    }

    void Control::setVerticalAlign(const VerticalAlign value)
    {
        if (verticalAlign() == value)
            return;
        storeVerticalAlign(value);
        invalidateFormAlign();
    }

    VerticalTextAnchor Control::verticalTextAnchor() const
    {
        return static_cast<VerticalTextAnchor>(m_flags2 & cfVerticalTextAnchorMask);
    }

    void Control::setVerticalTextAnchor(const VerticalTextAnchor value)
    {
        m_flags2 = static_cast<ControlFlags>((m_flags2 & ~cfVerticalTextAnchorMask) | static_cast<FlagByte>(value));
    }

    HorizontalTextAnchor Control::horizontalTextAnchor() const
    {
        return static_cast<HorizontalTextAnchor>(m_flags2 & cfHorizontalTextAnchorMask);
    }

    void Control::setHorizontalTextAnchor(const HorizontalTextAnchor value)
    {
        m_flags2 = static_cast<ControlFlags>((m_flags2 & ~cfHorizontalTextAnchorMask) | static_cast<FlagByte>(value));
    }

    void Control::setWordWrap(const WordWrap value)
    {
        m_flags2 = static_cast<ControlFlags>((m_flags2 & ~cfNoWordWrap) | static_cast<FlagByte>(value));
    }

    TextAnchor Control::textAnchor() const
    {
        return { verticalTextAnchor(), horizontalTextAnchor() };
    }

    void Control::copyText(const TextRange range, const InputStamp stamp)
    {
        Text tmpText;
        AdjustTextEvent event{ formContext(), *this, tmpText, EventPhase::Paint };
        adjustText(event);
        const std::wstring& text = event.result().plainText();
        const TextRange selection = range.clampedTo(text.size());
        formContext().clipboard().setText(std::wstring{ selection.viewOf(text) }, stamp);
    }

    bool Control::containsNested(const Control& potentialChild, const CheckSelf checkSelf) const
    {
        return containsNested(&potentialChild, checkSelf);
    }

    bool Control::containsNested(const Control* potentialChild, const CheckSelf checkSelf) const
    {
        // The `this &&` that used to open this line was undefined and clang removes it - see
        // getForm below. Of the seven call sites, three test their receiver already and three
        // cannot hold nothing - two call it on themselves, one holds a reference. The seventh
        // was ScrollBox::scrollChildIntoView, reaching through an empty body slot, and it now
        // asks first.
        if (checkSelf == CheckSelf::Yes || potentialChild != this)
            while (potentialChild)
            {
                if (potentialChild == this)
                    return true;
                potentialChild = potentialChild->m_parent;
            }
        return false;
    }

    Control* Control::nextVisibleSiblingOf(Control& item)
    {
        if (!item.parent())
        {
            return nullptr;
        }
        const ControlSpan siblings = item.parent()->controls();
        auto it = std::ranges::find_if(siblings, [&item](const ControlPtr& sibling) {
            return sibling.get() == &item;
        });
        if (it != siblings.end())
        {
            for (++it; it != siblings.end(); ++it)
            {
                if (*it && (*it)->shown())
                {
                    return it->get();
                }
            }
        }
        return nullptr;
    }

    ControlSpan::iterator Control::firstChildInViewport(const FloatRect& viewport)
    {
        ControlSpan span = controls();
        const TraversalOrder order = traversalOrder();
        // Without a sorted axis the children may sit in any order, and a binary search
        // over an unordered range returns an arbitrary position rather than a wrong one
        // that is merely conservative.
        //
        // **A hidden child is not ordered either**, and it is the same fault by another road: it
        // was never laid out, so it stands at the origin with no size, and its key answers "ends
        // before the view" from wherever in the collection it sits. One of those behind a child
        // that does not answer so leaves the range unpartitioned, and the search then reports a
        // position that is not merely early - it can report the end and take every child with it.
        // The walk skips what is not visible anyway, so the whole range is the safe answer.
        if (span.empty() || !(order.x || order.y) || (m_flags & cfChildHidden))
            return span.begin();

        // The children ending before the viewport form a prefix of the range, so
        // lower_bound finds where that prefix ends. The key is the far edge of the lane
        // a child occupies: its own trailing edge in a single lane container, and an
        // upper bound built from laneExtent in a wrapping one.
        // Visibility is deliberately absent from the key. It carries no ordering, so
        // folding it in would leave the range unpartitioned and break the search. The
        // callers walking the returned range skip hidden children themselves.
        const float rangeStart = order.x ? viewport.left : viewport.top;
        return{ std::lower_bound(
            span.begin(), span.end(), rangeStart,
            [order](const ControlPtr& candidate, const float rangeStart)->bool {
                const float leadingEdge = order.x ? candidate->left() : candidate->top();
                const float laneEnd = order.laneExtent > 0.0f
                    ? leadingEdge + order.laneExtent
                    : (order.x ? candidate->right() : candidate->bottom());
                return laneEnd <= rangeStart;
            }
        ) };
    }

    bool Control::isViewportEnd(const TraversalOrder& order, const FloatRect& viewport) const
    {
        if (order.x)
            return m_topLeft.x > viewport.right;
        if (order.y)
            return m_topLeft.y > viewport.bottom;
        return false;
    }

    // ControlBase

    Control::Control(Control* parent)
        :
        m_parent{ parent }
    {
    }

    void Control::adjustChildPaint(AdjustPaintEvent& event)
    {
        event.control().adjustPaint(event);
    }

    bool Control::hasOverlayControls() const
    {
        return !overlayControls().empty();
    }

    bool Control::hasUnboundedOverlayControls() const
    {
        for (const OverlayEntry& entry : overlayControls())
        {
            if (entry.clippingMode == ClippingMode::Unbounded)
                return true;
        }
        return false;
    }

    bool Control::hasInOverlayControls(const Control& control) const
    {
        return overlayClippingMode(control).has_value();
    }

    std::optional<ClippingMode> Control::overlayClippingMode(const Control& control) const
    {
        for (const OverlayEntry& entry : overlayControls())
        {
            if (entry.control == &control)
                return entry.clippingMode;
        }
        return std::nullopt;
    }

    Control* Control::overlayControlOf(const OverlayEntry& entry)
    {
        return static_cast<Control*>(const_cast<void*>(entry.control));
    }

    float Control::restLineInForm() const
    {
        FormBase& form = const_cast<Control*>(this)->form();
        float result = windowInForm(form).top;
        // The inset is laid from the slot of the box doing the scrolling, so it is added to the
        // slot's top and not to the window's: the window is narrowed by every container between,
        // and a container that has not yet reached the slot's top narrows it to its own edge,
        // which is where its content begins.
        if (Control* child = nearestScrolledChild())
        {
            const float slotTop = child->m_parent->viewportInForm(form).top;
            result = std::max(result, slotTop + child->childInset(formContext(), child->scaledPadding()).y);
        }
        for (const Control* ancestor = m_parent; ancestor; ancestor = ancestor->m_parent)
        {
            if (const Control* header = ancestor->heldHeader())
                return std::max(result, header->boundsInForm(form).bottom);
        }
        return result;
    }

    // The walk restLineInForm makes, measured from the other end of the slot.
    float Control::footLineInForm() const
    {
        FormBase& form = const_cast<Control*>(this)->form();
        float result = windowInForm(form).bottom;
        if (Control* child = nearestScrolledChild())
        {
            const float inset = child->childInset(formContext(), child->scaledPadding()).y;
            result = std::min(result, child->m_parent->viewportInForm(form).bottom - inset);
        }
        return result;
    }

    FloatPoint Control::heldHeaderOffset(const Control& header, float headedBottom) const
    {
        const float offset = restLineInForm() - header.layoutOriginInForm().y;
        const float limit = std::max(0.0f, headedBottom - header.bottom());
        return { 0.0f, std::clamp(offset, 0.0f, limit) };
    }

    float Control::heldHeaderStrip() const
    {
        const Control* header = heldHeader();
        if (!header)
            return 0.0f;
        // The same walk scrollContentInset makes, stopping where it stops: a holder further out
        // than the scrolled body holds its header over a different scroll.
        for (Control* control = const_cast<Control*>(this); control->m_parent; control = control->m_parent)
        {
            if (control->m_parent->heldHeader())
                return header->scaledHeight();
            if (control->isScrollBoxBody())
                break;
        }
        return scrollContentInset().y + header->scaledHeight();
    }

    Control* Control::heldHeaderHost()
    {
        if (Control* child = nearestScrolledChild())
            return child == this ? child->m_parent : child;
        return m_parent;
    }

    void Control::paintChildSurface(PaintEvent& event)
    {
        event.control().paintSurface(event);
    }

    void Control::paintChildFrame(PaintEvent& event)
    {
        event.control().paintFrame(event);
    }

    void Control::scrollChildIntoView(Control& control, FloatRect controlRect)
    {
        // The rect is measured from where this control was laid out, whatever hold draws it
        // elsewhere - see scrollIntoView.
        if (!m_parent)
            return;
        controlRect.offset(topLeft());
        controlRect.offset(childInset(formContext(), scaledPadding()));
        m_parent->scrollChildIntoView(control, controlRect);
    }

    bool Control::isChildPopupTarget(const Control& control) const
    {
        FormBase* activePopup = form().activePopup();
        return activePopup && activePopup->popupTarget() == &control;
    }

    void Control::adjustChildText(AdjustChildTextEvent& event) const
    {
        AdjustTextEvent childEvent{ event, true };
        event.control().adjustText(childEvent);
        emitEvent(event);
    }

    FormBase* Control::getForm()
    {
        return m_parent ? m_parent->getForm() : nullptr;
    }

    // No `if (!this)` here. Calling a member function through a null pointer is undefined before
    // the body starts, so a compiler is entitled to assume the test cannot fail - and clang does
    // exactly that, deleting the branch at any optimization level above none. The check was not
    // protecting anything; it was hiding whichever caller passes a null pointer, and it would
    // have stopped hiding it in a release build. No caller needs it today: every one of them
    // either calls this on itself or holds a pointer it has already checked. One that cannot
    // writes `ptr ? ptr->getForm() : nullptr`, which is a test the language defines.
    const FormBase* Control::getForm() const
    {
        return const_cast<Control*>(this)->getForm();
    }

    // Only a container that states how its children are placed moves a step among them. Every
    // other control hands the step on to the one holding it.
    Control* Control::navigationNeighbor(const Control& /*child*/, const NavigationStep&)
    {
        return nullptr;
    }

    const Control* Control::firstNavigableChild() const
    {
        const std::size_t count = navigationSlotsCount();
        for (std::size_t index = 0; index != count; ++index)
        {
            const Control* child = navigationSlot(index);
            if (child && child->holdsNavigationStop())
                return child;
        }
        return nullptr;
    }

    // The default entry follows reading order whichever way the step comes.
    Control* Control::navigationEntry(const NavigationStep&)
    {
        return const_cast<Control*>(firstNavigableChild());
    }

    Control* Control::navigationContainer(CheckSelf checkSelf)
    {
        Control* control = checkSelf == CheckSelf::Yes ? this : m_parent;
        while (control && control->focusScope() != FocusScope::Yes)
            control = control->m_parent;
        return control;
    }

    Control* Control::focusDelegate()
    {
        return this;
    }

    // The item itself hears it first. The walk ends under this control, which is the container
    // that moved the item and so holds the new one.
    void Control::raiseCurrentItemChange(Control* previousItem, Control* currentItem)
    {
        Control* left = previousItem;
        while (left && left != this && !left->containsNested(currentItem))
        {
            left->nestedCurrentItemChange(currentItem);
            left = left->m_parent;
        }
    }

    Control* Control::containerCurrentItem(const CheckSelf checkSelf)
    {
        Control* container = navigationContainer(checkSelf);
        if (!container)
            return nullptr;
        Control* item = container->focusDelegate();
        return item != container ? item : nullptr;
    }

    void Control::nestedControlFocusing(FocusEvent& event)
    {
        if (Control* parent = this->parent())
            parent->nestedControlFocusing(event);
        else
            Input::setFocusHolder(*event.control);
    }

    void Control::nestedControlOpeningPopup(PopupOpeningEvent& event)
    {
        if (Control* parent = this->parent())
            parent->nestedControlOpeningPopup(event);
    }

    void Control::nestedControlHovered(Control* hovered)
    {
        if (Control* parent = this->parent())
            parent->nestedControlHovered(hovered);
    }

    void Control::sizeChanged()
    {
    }

    void Control::setScaledPosition(ScaledPosition value)
    {
        m_topLeft = value;
    }

    void Control::setScaledSize(ScaledSize value)
    {
        if (value != m_scaledSize)
        {
            m_scaledSize = value;
            sizeChanged();
        }
    }

    void Control::setScaledTop(float value)
    {
        if (m_topLeft.y == value)
            return;
        invalidate();
        m_topLeft.y = value;
        invalidate();
    }

    void Control::setScaledLeft(float value)
    {
        if (m_topLeft.x == value)
            return;
        invalidate();
        m_topLeft.x = value;
        invalidate();
    }

    void Control::setScaledWidth(float value)
    {
        if (m_scaledSize.x == value)
            return;
        invalidate();
        m_scaledSize.x = value;
        invalidate();
    }

    void Control::setScaledHeight(float value)
    {
        if (m_scaledSize.y == value)
            return;
        invalidate();
        m_scaledSize.y = value;
        invalidate();
    }

    void Control::getControlState(GetStateEvent& event) const
    {
        // The state event walks up the parent chain, so a control answers only for itself.
        if (&event.control != this)
            return;

        emitEvent(event);

        // A handler of its own makes the control the authority on its own state, and the walk
        // ends here. The only thing above that writes a descendant's state is a container
        // marking its current item, and that is a default for an item with no opinion: a radio
        // button's selected **is** its dot, and no container has any business turning it off.
        if (hasEventListeners<GetStateEvent>())
            event.stopPropagation();
    }

    FloatRect Control::scrollHotspot() const
    {
        return FloatRect::FromSize(m_scaledSize);
    }

    void Control::mouseMove(MouseMoveEvent& event)
    {
        emitEvent(event);
    }

    void Control::nestedDrag(DragEvent&)
    {
    }

    void Control::nestedPressDown(PressDownEvent& event)
    {
        emitEvent(event);
    }

    void Control::click(ClickEvent& event)
    {
        emitEvent(event);
    }

    void Control::nestedClick(NestedClickEvent& event)
    {
        emitEvent(event);
    }

    void Control::nestedMiddleClick(NestedMiddleClickEvent& event)
    {
        emitEvent(event);
    }

    void Control::doubleClick(DoubleClickEvent& event)
    {
        emitEvent(event);
    }

    void Control::nestedDoubleClick(NestedDoubleClickEvent& event)
    {
        emitEvent(event);
    }

    void Control::tripleClick(TripleClickEvent& event)
    {
        emitEvent(event);
    }

    void Control::nestedTripleClick(NestedTripleClickEvent& event)
    {
        emitEvent(event);
    }

    void Control::hoverEnter()
    {
        emitEvent<HoverEnterEvent>(*this);
    }

    void Control::hoverLeave()
    {
        emitEvent<HoverLeaveEvent>(*this);
    }

    void Control::nestedContextPopup(ContextPopupEvent& event)
    {
        emitEvent(event);
    }

    void Control::adjustContextPopup(AdjustContextPopupEvent& event)
    {
        emitEvent(event);
    }

    void Control::nestedSideClick(SideClickEvent& event)
    {
        emitEvent(event);
    }

    void Control::nestedKeyDown(KeyDownEvent& event)
    {
        switch (event.key)
        {
        case Keys::Escape:
            Tooltip::handleUserInput();
            break;

        case Keys::Return:
            break;
        }
    }

    // **The first control up from the pressed one to answer Self or Keep settles it.** Keep leaves
    // the focus where it is: a tool bar's button beside an editor keeps the caret in the editor.
    // Parent hands the question up - a slider's thumb, a check box's mark, a control hosted in a
    // grid cell. The modifiers are the press's own, read while it is being answered.
    void Control::setFocusByPress(Control& pressed)
    {
        Control* target = &pressed;
        while (target && !target->takesFocusOnPress())
            target = target->mouseFocus() == MouseFocus::Keep ? nullptr : target->m_parent;
        if (!target)
            return;
        FocusEvent event{ *target, target->form() };
        event.byMouse = true;
        target->offerFocus(event);
    }

    void Control::setFocusByKey(Control& target, const KeyModifiers modifiers)
    {
        FocusEvent event{ target, target.form() };
        event.modifiers = modifiers;
        target.offerFocus(event);
    }

    void Control::adjustPaint(AdjustPaintEvent& event)
    {
        emitEvent(event);
    }

    void Control::nestedAdjustTooltip(AdjustTooltipEvent& event)
    {
        // **The overflown text is not asked here.** A control's cut text is repeated by a window
        // of its own, which asks the control through overTextAnswer - see Tooltip.
        emitEvent(event);
    }

    bool Control::overTextAnswer(OverTextAnswer& answer)
    {
        // **The words this control has cut stand in for exactly those words**, so the answer
        // starts where they are and nowhere else. isTextHovered names **this** control, so a
        // parent reached by the walk up from the hovered one answers nothing.
        //
        // A scroll body is left out of it. Its text is reached by scrolling rather than withheld,
        // and one row cut against the body's width would be answered with the whole of the text
        // the body holds.
        if (!(cfTextTrimmed & m_flags) || !isTextHovered() || isScrollBoxBody())
            return false;
        const FormContext& context = formContext();
        answer.text = adjustedText(context, answer.text, EventPhase::Paint);
        answer.wordWrap = wordWrap();
        if (const TextFormat* format = textFormat())
            answer.format = *format;
        // The rect below starts at the block an anchor moved, and the lines stand in it.
        if (horizontalTextAnchor() != HorizontalTextAnchor::None)
            answer.textAnchor = HorizontalTextAnchor::Left;
        // **The window stands on the glyphs, not on the box they were given.** An anchor moves the
        // block inside that box - a line centered in a title bar sits half the band below its top -
        // and the placement lands the window's own first glyph on this rect's top left. The width
        // is the box's, which is the width the lines were broken at.
        const FloatRect textRect = textBounds(context, boundsInForm());
        const ScaledSize drawn = s_textEngine.measureText(
            context,
            answer.text,
            textRect.dimensions(),
            editProps() != nullptr,
            wordWrap(),
            textFormat());
        answer.setAnchor(textRect, drawn, textAnchor());
        return !answer.text.empty();
    }

    void Control::adjustText(AdjustTextEvent& event) const
    {
        emitEvent(event);
    }


    FloatRect Control::textBounds(const FormContext& formContext, const FloatRect& itemRect) const
    {
        AdjustTextRectEvent event{ formContext, *this, itemRect  };
        adjustTextRect(event);
        return event.textBounds;
    }

    FloatRect Control::textBounds(PaintEvent& paintEvent) const
    {
        AdjustTextRectEvent event{ *this, paintEvent };
        adjustTextRect(event);
        return event.textBounds;
    }

    void Control::drawIcon(DrawIconEvent& event)
    {
        emitEvent(event);
    }

    void Control::paintSurface(PaintEvent& event)
    {
        event.defaultPaintSurface();

        // The hit zone the pointer stands in, outlined - see Diagnostic::Options::highlightTextAreas.
        if constexpr (Diagnostic::Options::highlightTextAreas())
        {
            if (isTextHovered())
            {
                FloatRect textBounds = this->textBounds(event);
                event.canvas().drawRectangle(
                    textBounds,
                    event.strokeRgb(),
                    event.scale(1.0f)
                );
            }
        }
        emitEvent(event);
    }

    void Control::paintFrame(PaintEvent& event)
    {
        event.defaultPaintFrame();
    }

    void Control::paintChildren(PaintEvent& event)
    {
        event.paintChildren();
    }

    void Control::paintOwnText(PaintEvent& event)
    {
        FloatRect txtRect = textBounds(event);
        if (txtRect.empty())
            return;
        Text text;
        const Text& gathered = adjustedText(event.formContext(), text, EventPhase::Paint);
        event.controlContext().currentMatch = event.currentMatchRangeIn(*this, 0);
        DrawTextResult result = drawText(event, txtRect, gathered);
        if (result.drawn)
            m_flags2 |= cfTextDrawn;
        if (result.trimmed)
        {
            m_flags |= cfTextTrimmed;
        }
    }

    DrawTextResult Control::drawText(PaintEvent& event, const FloatRect& textBounds, const Text& text)
    {
        return drawTextWithHover(event, textBounds, text, {});
    }

    DrawTextResult Control::drawTextWithHover(PaintEvent& event, const FloatRect& textBounds, const Text& text,
        const TextRange hoveredLink)
    {
        return drawTextWithHover(event.controlContext(), textBounds, text, hoveredLink);
    }

    DrawTextResult Control::drawTextWithHover(ControlPaintContext& context, const FloatRect& textBounds,
        const Text& text, const TextRange hoveredLink)
    {
        return s_textEngine.drawText(
            context,
            textBounds,
            text,
            textAnchor(),
            editProps(),
            wordWrap(),
            textFormat(),
            hoveredLink
        );
    }

    // The own text as it is painted, with the selection where the control keeps one and has
    // placed it.
    void Control::visitSearchTexts(const SearchTextVisitor& visit)
    {
        Text buffer;
        const Text& shown = adjustedText(formContext(), buffer, EventPhase::Paint);
        if (shown.empty())
            return;
        const EditProps* edit = editProps();
        const bool placed = edit && edit->hasCaret();
        visit(0, shown.plainText(), placed ? &edit->selRange : nullptr);
    }

    void Control::showSearchMatch(std::size_t, TextRange)
    {
        scrollIntoView();
    }

    void Control::setSearchResult(SearchResult*)
    {
        noReach("Only a container keeps a search result");
    }

    void Control::calculate(FormBase& form)
    {
        const ControlMetrics metrics = designMetrics(form.context());
        // Stated before the children are measured: the walk they ask up through reads it - see
        // isWidthGivenFromOutside.
        const bool fixedSize = metrics.maxSize == metrics.minSize;
        setFlag(m_flags, cfWidthStated, !fixedSize && metrics.preferredSize.x > 0.0f);
        calculateChildren(form);

        if (fixedSize)
        {
            m_scaledSize = form.scaler().scale(metrics.minSize);
            m_composedMinSize = m_scaledSize;
        }
        else
        {
            AlignEvent event{ form.context(), form.layoutPass(), metrics };
            // **The box the content came to**, ceiled and padded here rather than where it is read.
            // It is what this control is, unless a preference stands in its place.
            //
            // TODO: ceiling, padding and the min clamp run only on this calculated-content path,
            // not on the fixed-minSize one above. Should they apply to both?
            ScaledSize measured = calculateContent(event).ceiled();
            if (measured.x != k_maxFloat)
            {
                measured.x += event.scaledPaddingX() * 2.0f;
                measured.x = std::max(measured.x, event.scaledMinWidth());
            }
            measured.x = std::min(measured.x, event.scaledMaxWidth());
            if (measured.y != k_maxFloat)
            {
                measured.y += event.scaledPaddingY() * 2.0f;
                measured.y = std::max(measured.y, event.scaledMinHeight());
            }
            measured.y = std::min(measured.y, event.scaledMaxHeight());

            // **A stated preference stands in place of the measurement, on its own axis.** The
            // content is measured either way - a control preferring a width still finds its height
            // that way, and its children are laid out whatever it comes to - and what a preference
            // states is the whole box, so the padding the measured value is grown by is already
            // inside it. The minimum still holds it up and the maximum still holds it down: a
            // preference is what the control would like, not what it is owed.
            m_scaledSize.x = event.scaledPreferredWidth() > 0.0f
                ? std::min(std::max(event.scaledPreferredWidth(), event.scaledMinWidth()), event.scaledMaxWidth())
                : measured.x;
            m_scaledSize.y = event.scaledPreferredHeight() > 0.0f
                ? std::min(std::max(event.scaledPreferredHeight(), event.scaledMinHeight()), event.scaledMaxHeight())
                : measured.y;

            // **What somebody set, here or below - neither the measurement nor the preference.** A
            // preference is what this control would **like** to be, and a measurement is what it
            // came to holding what it holds today; the least it can be is the MinSize it was given,
            // held up against the floor its content composed out of its children's.
            //
            // FormBase::updateWindowSizeLimits uses the minimum size. Using the measured width
            // here would prevent a wide tab strip from shrinking when the user narrows the form.
            //
            // The content's floor carries this control's padding, the way the measured box does.
            // A floor of zero carries nothing: content that gives way whole leaves no box to pad.
            ScaledSize contentMin = event.composedMinSize;
            if (contentMin.x > 0.0f)
            {
                contentMin.x = std::ceil(contentMin.x);
                contentMin.x += event.scaledPaddingX() * 2.0f;
            }
            if (contentMin.y > 0.0f)
            {
                contentMin.y = std::ceil(contentMin.y);
                contentMin.y += event.scaledPaddingY() * 2.0f;
            }
            m_composedMinSize = contentMin.componentMax(event.scaledMinSize()).componentMin(m_scaledSize);
        }
    }

    ScaledSize Control::measureOwnText(AlignEvent& event, ScaledSize box)
    {
        Text text;
        const Text& gathered = adjustedText(event.formContext(), text, EventPhase::Calculate);
        if (gathered.empty() && !editProps())
            return {};
        // A text that does not wrap is measured against no width at all. What a horizontal scroll
        // has to be told is how wide the text is, and a width to break at is the one thing that
        // would stop it saying so.
        const ScaledSize maxDimensions = wordWrap()
            ? box
            : ScaledSize{ k_maxFloat, box.y };
        ScaledSize result = measureText(event, maxDimensions, gathered);
        return {
            result.x,
            std::min(result.y, event.scaledMaxHeight())
        };
    }

    ScaledSize Control::measureText(AlignEvent& event, ScaledSize maxDimensions,
        const Text& text)
    {
        return s_textEngine.measureText(
            event.formContext(),
            text,
            maxDimensions,
            editProps() != nullptr,
            wordWrap(),
            textFormat()
        );
    }

    bool Control::canUseWrapLimit(const ScrollAxis axis) const
    {
        // A limit derived from the content itself can shrink the next measurement at every pass.
        if (isFormMeasuringPlacement())
            return false;
        return axis == ScrollAxis::Horizontal
            ? isWidthGivenFromOutside()
            : isHeightGivenFromOutside();
    }

    float Control::wrapLimit(const AlignEvent& event, const ScrollAxis axis,
        const float lengthInDesign, const float maximum) const
    {
        if (lengthInDesign <= 0.0f || !canUseWrapLimit(axis))
            return maximum;
        return std::min(maximum, event.scaleF(lengthInDesign));
    }

    void Control::rememberWrapLimit(AlignEvent& event, const ScrollAxis axis, const float length,
        float& lengthInDesign)
    {
        // Use the scale that laid out the control. The next measurement can run at another scale.
        const float aligned = event.unScale(length);
        if (std::abs(aligned - lengthInDesign) < k_wrapEpsilon || !canUseWrapLimit(axis))
            return;
        lengthInDesign = aligned;
        event.invalidatePass();
    }

    float Control::textWidthLimit(const AlignEvent& event) const
    {
        if (!wordWrap())
            return event.maxContentWidth();
        return wrapLimit(event, ScrollAxis::Horizontal, m_textWidthInDesign,
            event.maxContentWidth());
    }

    void Control::rememberTextWidth(AlignEvent& event, const float width)
    {
        rememberWrapLimit(event, ScrollAxis::Horizontal, width, m_textWidthInDesign);
    }

    void Control::calculateChildrenSequentially(FormBase& form)
    {
        ControlSpan span = controls();
        for (ControlPtr& item : span)
            if (item->shown())
                item->calculate(form);
    }

    void Control::calculateChildren(FormBase& form)
    {
        calculateChildrenSequentially(form);
    }

    ScaledSize Control::calculateContent(AlignEvent& event)
    {
        const ScaledSize text =
            measureOwnText(event, { textWidthLimit(event), event.maxContentHeight() });
        return contentAroundText(event, text);
    }

    ScaledSize Control::contentAroundText(AlignEvent&, const ScaledSize text) const
    {
        return text;
    }

    void Control::alignContent(AlignEvent& event, ScaledPosition, ScaledSize& newDimensions)
    {
        // A wrapping text answers a different width with a different height, in both directions:
        // a narrower box breaks more lines out of a paragraph and a wider one joins them, and the
        // box a control is granted is not always the one it was measured against. So it is asked
        // again, without a guard here about whether the question has moved: asking is what holds
        // the answers - TextEngine's cache, and a TextBox's own layout and last measurement - and
        // a question already answered comes back from them without reading a text or shaping one.
        //
        // A text that does not wrap is the width it is whatever it is given, and measuring it
        // again would say so again.
        if (wordWrap())
        {
            // **A fixed size is not measured**, on this pass as on the calculate pass: a control
            // whose minimum and maximum agree is that size whatever its text comes to, so the
            // measurement below would be made and thrown away - and for a list of a million
            // fixed items it is a million shapings the cache cannot hold, on every pass.
            if (event.scaledMaxSize() == event.scaledMinSize())
                return;

            // **An empty measurement is not a size.** measureOwnText answers {0, 0} for a control
            // that holds no text, and this box is what the control's children are laid out in -
            // a grid row hands it to the control standing in every one of its cells. Taking the
            // empty answer gives each of them a slot of no height, and a control with no height
            // paints nothing at all.
            //
            // A control with no text reaches here because a calculated size is **ceiled** while the
            // size it is then given is not, so a box measured at a fractional width arrives a
            // fraction of a pixel narrower than the width it was measured at.
            const ScaledSize measuredText = measureOwnText(event, { newDimensions.x, k_maxFloat });
            if (measuredText.x || measuredText.y)
            {
                rememberTextWidth(event, newDimensions.x);
                newDimensions = contentAroundText(event, measuredText);
            }
        }
        else if (isScrollBoxBody())
        {
            // A scrolled body keeps what it measured. The align pass cuts a control to the slot
            // it was given, and the slot here is the viewport - so a box scrolls to its content
            // only if the content states the size it came to and holds it.
            float calculatedContentHeight = m_scaledSize.y - event.scaledPaddingY() * 2;
            newDimensions.y = std::max(calculatedContentHeight, newDimensions.y);
            // The width the same way, for a text that is not broken to its box: it is as wide as
            // it is, and a viewport narrower than that is what the horizontal bar is for.
            if (!wordWrap())
            {
                float calculatedContentWidth = m_scaledSize.x - event.scaledPaddingX() * 2;
                newDimensions.x = std::max(calculatedContentWidth, newDimensions.x);
            }
        }

    }

    void Control::align(FormContext& formContext, LayoutPass& pass, ScaledPosition position,
        ScaledSize newDimensions)
    {
        const ControlMetrics metrics = designMetrics(formContext);
        AlignEvent event{ formContext, pass, metrics };

        HorizontalAlign adjustedAlignModeX = horizontalAlign();
        VerticalAlign adjustedAlignModeY = verticalAlign();
        bool wasStretchX = adjustedAlignModeX == HorizontalAlign::Fill;
        bool wasStretchY = adjustedAlignModeY == VerticalAlign::Fill;

        bool fitX = scaledWidth() < newDimensions.x;
        bool fitY = scaledHeight() < newDimensions.y;
        if (isScrollBoxBody())
        {
            adjustedAlignModeX = HorizontalAlign::Left;
            adjustedAlignModeY = VerticalAlign::Top;
        }
        HorizontalAlign alignModeX = wasStretchX && fitX ? HorizontalAlign::Fill : adjustedAlignModeX;
        VerticalAlign alignModeY = wasStretchY && fitY ? VerticalAlign::Fill : adjustedAlignModeY;

        bool axisX = true;
        bool axisY = true;
        bool needSecondAlignX = (alignModeX != HorizontalAlign::Fill) && axisX && fitX;
        bool needSecondAlignY = (alignModeY != VerticalAlign::Fill) && axisY && fitY;

        ScaledSize alignedDimensions = newDimensions;
        if (needSecondAlignX)
            alignedDimensions.x = m_scaledSize.x;
        if (needSecondAlignY)
            alignedDimensions.y = m_scaledSize.y;

        const ScaledPadding doublePadding = event.scaledPadding() * 2;
        alignedDimensions -= doublePadding;
        // Children are positioned against the child padding, so alignContent is told where the
        // content box begins in that space. It is {0, 0} unless the control separates the two.
        const ScaledPosition contentOrigin = event.scaledPadding() - childInset(event.formContext(), event.scaledPadding());
        alignContent(event, contentOrigin, alignedDimensions);
        // Rounded the way Control::calculate rounds what **it** measures, and at the same point: on
        // the content, before the padding goes back on. These are the two routes to one number,
        // and a control sized by one of them has to come out the size the other would give it.
        // Where they disagreed, a wrapping text measured to a fraction of a pixel was handed a box
        // a fraction of a pixel short of itself - a text that does not fit by a hundredth of a
        // pixel, which is a text that collapses.
        alignedDimensions = alignedDimensions.ceiled();
        alignedDimensions += doublePadding;

        float x = 0.0f;
        float y = 0.0f;
        if (axisX && alignedDimensions.x < newDimensions.x)
        {
            switch (horizontalAlign())
            {
            case HorizontalAlign::Right:
                x = newDimensions.x - alignedDimensions.x;
                break;
            case HorizontalAlign::Center:
                x = (newDimensions.x - alignedDimensions.x) / 2.0f;
                break;
            case HorizontalAlign::Fill:
            case HorizontalAlign::Left:
                break;
            }
        }

        if (axisY && alignedDimensions.y < newDimensions.y)
        {
            switch (verticalAlign())
            {
            case VerticalAlign::Bottom:
                y = newDimensions.y - alignedDimensions.y;
                break;
            case VerticalAlign::Center:
                y = (newDimensions.y - alignedDimensions.y) / 2;
                break;
            case VerticalAlign::Fill:
            case VerticalAlign::Top:
                break;
            }
        }

        // **A maximum on a fill axis is a caller error.** Fill says take the whole lane and a
        // maximum says never be this big; nothing resolves the two, and no clamp here would make
        // them agree - it would only hide which of them was meant. Fill is what stands.
        //
        // The measuring pass does clamp to the maximum, so a control given both carries a size
        // measured against its cap inside a box that ignores the cap: a wrapping text broken to
        // the capped width, at the height that wrap came to, laid out at the width of the lane.
        if (horizontalAlign() == HorizontalAlign::Fill)
            alignedDimensions.x = std::max(newDimensions.x, alignedDimensions.x);
        if (verticalAlign() == VerticalAlign::Fill)
            alignedDimensions.y = std::max(newDimensions.y, alignedDimensions.y);

        m_topLeft = position + FloatPoint{ x, y };
        setScaledSize(alignedDimensions);

        adjustPlacement(event.scaler(), m_topLeft, m_scaledSize);
    }

    ScaledSize Control::calculateRows(AlignEvent& event, ControlSpan controls, const bool autoWrap,
        std::size_t wrapCount, const float maxContentWidth)
    {
        event.composedMinSize = composeLaneMinSize(controls, LaneAxis::Horizontal, autoWrap, event.scaledSpacingX());
        return calculateLanes(
            controls, autoWrap, wrapCount,
            [](const auto& item) { return item->scaledWidth(); },
            [](const auto& item) { return item->scaledHeight(); },
            event.scaledSpacingX(),
            std::min(event.maxContentWidth(), maxContentWidth),
            [](auto& res, float val) { res.x = std::max(res.x, val); },
            [](auto& res, float val) { res.y += val; },
            [&event](std::size_t lines) { return event.totalSpacingY(lines); }
        );
    }

    ScaledSize Control::calculateColumns(AlignEvent& event, ControlSpan controls, const bool autoWrap,
        std::size_t wrapCount, const float maxContentHeight)
    {
        event.composedMinSize = composeLaneMinSize(controls, LaneAxis::Vertical, autoWrap, event.scaledSpacingY());
        return calculateLanes(
            controls, autoWrap, wrapCount,
            [](const auto& item) { return item->scaledHeight(); },
            [](const auto& item) { return item->scaledWidth(); },
            event.scaledSpacingY(),
            std::min(event.maxContentHeight(), maxContentHeight),
            [](auto& res, float val) { res.y = std::max(res.y, val); },
            [](auto& res, float val) { res.x += val; },
            [&event](std::size_t lines) { return event.totalSpacingX(lines); }
        );
    }

    void Control::alignControl(Control* control, AlignEvent& parentEvent, ScaledPosition position, ScaledSize newDimensions)
    {
        if (const Control* parent = control->m_parent)
            parent->adjustChildBox(parentEvent, *control, position, newDimensions);
        control->align(parentEvent.formContext(), parentEvent.pass(), position, newDimensions);
    }

    // **Nothing is handed out where nobody asked**, which is every lane that has not been told
    // otherwise: the walk runs, counts none, and the placement below is the one it always was.
    float Control::laneSurplusShare(ControlSpan::iterator begin, ControlSpan::iterator end,
        const float laneExtent, const float spacing, float (Control::*extent)() const)
    {
        float taken = 0.0f;
        std::size_t fillCount = 0;
        bool first = true;
        for (ControlSpan::iterator it = begin; it != end; ++it)
        {
            const Control& control = **it;
            if (!control.shown())
                continue;
            // Counted off the items rather than off their number: a filling item measures nothing
            // and the gap before it is real, so a count times the spacing would be a gap short.
            if (!first)
                taken += spacing;
            first = false;
            taken += (control.*extent)();
            if (control.fillsLane())
                ++fillCount;
        }
        if (fillCount == 0)
            return 0.0f;

        return std::max(0.0f, laneExtent - taken) / static_cast<float>(fillCount);
    }

    void Control::alignSingleRow(AlignEvent& event, ControlSpan::iterator rowBegin, ControlSpan::iterator rowEnd,
                                     ScaledPosition position, ScaledSize rowSize, ScaledSize& contentDimensions)
    {
        // Both extents are read off the placement, never off a total accumulated beside it.
        // A row's bottom edge is where this row was put plus the height it was given, and the
        // caller advances to the next row from that same position, so the last row's bottom is
        // the content's bottom however many rows precede it. A running sum of row heights is a
        // second walk over the same numbers, and float rounds each of its steps independently -
        // over hundreds of thousands of rows the two answers separate by pixels, and whichever
        // comes out larger hands the scroll bar a range no item reaches.
        contentDimensions.y = std::max(contentDimensions.y, position.y + rowSize.y);
        // The main axis extent is where the items ended, not the width the calculate pass
        // predicted for them. Both walk the same row, but calculateLanes adds
        // (width + spacing) to its running total while this adds the two separately, so
        // the results drift apart as the row grows. Reporting the larger of the two - as
        // taking rowSize.x here would - leaves a scroll range the last item never reaches.
        const float share = laneSurplusShare(rowBegin, rowEnd, rowSize.x, event.scaledSpacingX(),
            &Control::scaledWidth);
        float lastRight = position.x;
        for (ControlSpan::iterator it2 = rowBegin; it2 != rowEnd; ++it2)
        {
            Control& control = **it2;
            if (!control.shown())
                continue;
            const float width = control.scaledWidth() + (control.fillsLane() ? share : 0.0f);
            const FloatRect itemRect = FloatRect::FromDimensions(position, { width, rowSize.y });
            alignControl(&control, event, itemRect.topLeft(), itemRect.dimensions());
            lastRight = itemRect.right;
            position.x = itemRect.right + event.scaledSpacingX();
        }
        contentDimensions.x = std::max(contentDimensions.x, lastRight);
    }

    void Control::alignSingleColumn(AlignEvent& event, ControlSpan::iterator colBegin, ControlSpan::iterator colEnd,
                                        ScaledPosition position, ScaledSize colSize, ScaledSize& contentDimensions)
    {
        // The right edge of this column, rather than a running total of column widths - see
        // alignSingleRow for why the two separate. The caller advances to the next column from
        // this same position, so the last column's right edge is the content's right edge.
        contentDimensions.x = std::max(contentDimensions.x, position.x + colSize.x);
        // The bottom of the last item, rather than colSize.y or the trailing position.
        // colSize.y is the height the calculate pass predicted, accumulated by a different
        // expression than the one placing items here, and over a long column the two no
        // longer agree - taking the larger hands the scroll bar a range that runs past the
        // last item. position.y carries a trailing spacing that nothing occupies.
        const float share = laneSurplusShare(colBegin, colEnd, colSize.y, event.scaledSpacingY(),
            &Control::scaledHeight);
        float lastBottom = position.y;
        for (ControlSpan::iterator it2 = colBegin; it2 != colEnd; ++it2)
        {
            Control& control = **it2;
            if (!control.shown())
                continue;
            const float height = control.scaledHeight() + (control.fillsLane() ? share : 0.0f);
            const FloatRect itemRect = FloatRect::FromDimensions(position, { colSize.x, height });
            Control::alignControl(&control, event, itemRect.topLeft(), itemRect.dimensions());
            lastBottom = control.bottom();
            position.y = lastBottom + event.scaledSpacingY();
        }
        contentDimensions.y = std::max(contentDimensions.y, lastBottom);
    }

    void Control::placeControlToHorizontalCenter(Control& control, float boundsLeft, float boundsRight)
    {
        float delta = (boundsRight - control.right()) / 2.0f;
        control.setScaledLeft(boundsLeft + std::max(delta, 0.0f));
    }

    void Control::placeControlToVerticalCenter(Control& control, float boundsTop, float boundsBottom)
    {
        float delta = (boundsBottom - control.bottom()) / 2.0f;
        control.setScaledTop(boundsTop + std::max(delta, 0.0f));
    }

    void Control::setControlPlacement(Control& control, ScaledPosition topLeft, ScaledSize dimensions)
    {
        if (control.m_topLeft == topLeft && control.m_scaledSize == dimensions)
            return;
        control.invalidate();
        control.m_topLeft = topLeft;
        control.m_scaledSize = dimensions;
        control.invalidate();
    }

    void Control::offsetControl(Control* control, FloatPoint pt)
    {
        if (control)
            control->m_topLeft.offset(pt);
    }

    // **The subtree's animations are stopped here, while the form is still reachable.** The
    // children go down detached, and a control with no parent cannot find the controller from its
    // own destructor - so it is found here, once, for the whole subtree. A container that is itself
    // detached by now finds none, and has nothing left running: whoever detached it stopped its
    // subtree the same way.
    void Control::releaseChildren()
    {
        if (AnimationController* controller = animator())
            stopNestedAnimations(*this, *controller);

        announceControlsDeleted(*this, m_parent);

        for (ControlPtr& control : controls())
            setControlParent(*control, nullptr);
    }

    VisualState Control::visualState() const
    {
        const ActionState actionState = state();

        // A grid expander depends on this: it wears GridRow and holds its section's rows,
        // so read as hot it would light the whole section.
        // Only the visual state is gated - a tooltip still asks isHovered().
        const bool interactive = isInteractive();

        // **A control with a popup of its own open is still where the user is.** The popup takes
        // the focus so that its items can be walked, and the focus path runs on from the popup's
        // root to the control it was opened on - see isFocused. So that control keeps its ring
        // and its warm fill, and a text box its caret, while every command in the popup names it.
        //
        // **No exceptions**, and the one worth naming is the control an in-place editor covers: it
        // reads live while the editor is over it, because being edited is the same relation. A
        // control that wants to read otherwise dims itself from its own popup's
        // adjustNestedControlVisualState, which runs after this.
        //
        // **The path goes on from what that control answers for**, its focusDelegate: a row whose
        // cell holds the open list is still the row the keys are about, and its cell keeps the
        // ring. Focused alone - the selected look is the opened-on control's own.
        const bool popupOpen = isActivePopupTarget();
        const bool focused = interactive && isFocused();
        // A focus scope wears the ring as a fallback: while the focus path starts at it, or comes
        // into it from a popup opened on it, with no item of its own below it on the path.
        const bool ringsItself = focusScope() != FocusScope::Yes
            || !containsNested(Input::focusPathStepBelow(Input::focusDelegate(), *this));
        // Hot and current carry the input device - see UI-Types#visualstateindex. The window's
        // focus is part of hot and the Always show focus setting of current, so the form
        // re-reads the focused control as either moves - see FormBase::invalidateFocusedState.
        const bool keyboard = Input::keyboard().active();
        const FormBase* form = getForm();
        const bool windowFocused = form && form->isWindowFocused();
        const bool ringShown = keyboard || (form && form->appContext().focusAlwaysShown());
        VisualState result{
            .hot = (interactive && isHovered() && Input::mouse().active())
                || (focused && keyboard && windowFocused),
            .pressed = interactive && isPressed(),
            .focused = focused,
            .selected = actionState.selected || popupOpen,
            .enabled = actionState.enabled,
            .current = focused && ringShown && ringsItself
        };
        const Control* p = m_parent;
        while (p)
        {
            p->adjustNestedControlVisualState(*this, result);
            p = p->m_parent;
        }
        return result;
    }

    void Control::invalidateStateUp(Control* control, const Control* upTo, InvalidateEvent event)
    {
        while (control && control != upTo)
        {
            bool pass = true;
            switch (event)
            {
            case InvalidateEvent::HoverLeave:
                control->doHoverLeave();
                break;
            case InvalidateEvent::HoverEnter:
                control->doHoverEnter();
                break;
            case InvalidateEvent::FocusEnter:
            case InvalidateEvent::FocusLeave:
                control->focusChanged();
                break;
            case InvalidateEvent::PressDown:
            case InvalidateEvent::PressUp:
                pass = control->clickTarget() == ClickTarget::Self;
                break;
            case InvalidateEvent::InputController:
                control->inputContextChanged();
                break;
            case InvalidateEvent::None:
                break;
            }
            if (pass)
                control->invalidateState();
            control = control->m_parent;
        }
    }

    void Control::invalidateStateToRoot(Control* from, const InvalidateEvent event)
    {
        while (from)
        {
            invalidateStateUp(from, nullptr, event);
            const FormBase* form = from->getForm();
            from = form ? form->popupTarget() : nullptr;
        }
    }

    const Text& Control::adjustedText(const FormContext& formContext, Text& text,
        EventPhase phase) const
    {
        if (m_parent)
        {
            AdjustChildTextEvent event{ formContext, *this, text, phase };
            m_parent->adjustChildText(event);
            return event.result();
        }

        AdjustTextEvent event{ formContext, *this, text, phase };
        adjustText(event);
        return event.result();
    }

    void Control::announceControlsDeleted(Control& container, Control* ancestors)
    {
        for (ControlPtr& control : container.controls())
        {
            announceControlsDeleted(*control, ancestors);
            for (Control* p = ancestors; p; p = p->m_parent)
                p->nestedControlDeleted(&*control);
        }
    }

    void Control::stopNestedAnimations(Control& container, AnimationController& controller)
    {
        for (ControlPtr& control : container.controls())
        {
            stopNestedAnimations(*control, controller);
            controller.stop(&*control);
        }
    }

    void Control::storeHorizontalAlign(const HorizontalAlign value)
    {
        m_flags = static_cast<ControlFlags>((m_flags & ~cfHorizontalAlignMask) | static_cast<FlagByte>(value));
    }

    void Control::storeVerticalAlign(const VerticalAlign value)
    {
        m_flags = static_cast<ControlFlags>((m_flags & ~cfVerticalAlignMask) | static_cast<FlagByte>(value));
    }

    void Control::doShownChanged()
    {
        if (m_parent)
        {
            m_parent->noteChildVisibility(*this);
            m_parent->childShownChanged(*this);
        }
        shownChanged();
        if (!shown())
            form().controlHidden(*this);
        invalidateFormAlign();
    }

    // **What the search over the children stands on** - see firstChildInViewport, which reads this
    // flag rather than the children. Hiding one states it outright; showing one has to ask the
    // rest, since another may still be hidden. That walk is the price of a show, which is a
    // gesture rather than a frame.
    void Control::noteChildVisibility(const Control& child)
    {
        if (!child.shown())
        {
            m_flags |= cfChildHidden;
            return;
        }
        for (const ControlPtr& item : controls())
        {
            if (!item->shown())
                return;
        }
        m_flags &= ~cfChildHidden;
    }

    void Control::doPressUp(PressUpEvent& event)
    {
        Control* item = this;
        while (item && !event.handled.propagationStopped)
        {
            item->nestedPressUp(event);
            item = item->m_parent;
        }
        Control::invalidateStateUp(this, nullptr, InvalidateEvent::PressUp);
    }

    void Control::doPressDown(PressDownEvent& event)
    {
        Control* item = this;
        while (item && !event.propagationStopped())
        {
            item->nestedPressDown(event);
            item = item->m_parent;
        }
        Control::invalidateStateUp(this, nullptr, InvalidateEvent::PressDown);
    }

    // **A click hook that deletes its control stops the event.** The walk reads each control's
    // parent after its hook has run, and a stopped event is what keeps it off a deleted one.
    template <typename OwnEvent, typename NestedEvent>
    bool Control::raiseClick(OwnEvent& event, void (Control::*own)(OwnEvent&),
        void (Control::*nested)(NestedEvent&))
    {
        (this->*own)(event);
        if (event.propagationStopped())
            return true;

        NestedEvent nestedEvent{ event };
        Control* control = this;
        do
        {
            nestedEvent.control = control;
            (control->*nested)(nestedEvent);
        }
        while (!nestedEvent.propagationStopped() && ((control = control->m_parent)));
        return nestedEvent.propagationStopped();
    }

    void Control::doClick(ClickEvent& event)
    {
        invalidateState();
        raiseClick(event, &Control::click, &Control::nestedClick);
    }

    bool Control::doDoubleClick(DoubleClickEvent& event)
    {
        return raiseClick(event, &Control::doubleClick, &Control::nestedDoubleClick);
    }

    bool Control::doTripleClick(TripleClickEvent& event)
    {
        return raiseClick(event, &Control::tripleClick, &Control::nestedTripleClick);
    }

    Control& Control::clickReceiver()
    {
        Control* control = this;
        while (control && control->clickTarget() != ClickTarget::Self)
            control = control->m_parent;
        return control ? *control : *this;
    }

    void Control::doHoverEnter()
    {
        hoverEnter();
        if (m_parent)
            m_parent->childHoverEnter(*this);
    }

    void Control::doHoverLeave()
    {
        hoverLeave();
        if (m_parent)
            m_parent->childHoverLeave(*this);
    }

    void Control::doContextPopup(ContextPopupEvent& event)
    {
        if (!event.propagationStopped())
            nestedContextPopup(event);
    }

    // **A root has no parent to adjust it**, and the one thing standing over it is the form: the
    // window it is measuring for and the frame that window is wearing - see
    // FormBase::adjustRootMetrics. Applied here, so every reader of a root's metrics - the
    // measuring pass, the align, the paint, the padding the traversal walks by - reads the same
    // block. A control standing on its own, not yet in a tree, has no form to ask.
    void Control::doAdjustMetrics(AdjustMetricsEvent& event) const
    {
        if (m_parent)
        {
            m_parent->adjustChildMetrics(event);
            return;
        }
        adjustMetrics(event);
        if (const FormBase* form = getForm())
            form->adjustRootMetrics(event);
    }

    void Control::doPaintInitialization()
    {
        // first time initialization
        if ((m_flags2 & cfPainted) != cfPainted)
        {
            ActionState st = state();
            m_factors.setEnabled(static_cast<float>(st.enabled));
            m_factors.setSelected(static_cast<float>(st.selected));
            m_flags2 |= cfPainted;
        }
    }

    // **The two text flags state what the last paint of this control's own text produced**, which
    // is why they are cleared where that paint happens rather than on every visit. A control
    // holding an overlay control is walked in both paint stages and paints itself in one of them -
    // a tab strip is walked again in the overlay stage its selected tab is drawn in - so a clear on
    // the visit leaves the answer the drawing stage wrote wiped by the stage that drew nothing.
    //
    // Ahead of paintOwnText rather than inside it: an override is free to draw no text at all - see
    // ButtonBase::paintOwnText in IconOnly mode - and both flags have to read false for it.
    void Control::doPaintTextInitialization()
    {
        m_flags &= ~cfTextTrimmed;
        m_flags2 &= ~cfTextDrawn;
    }

    void Control::doAdjustViewport(AdjustViewportEvent& event) const
    {
        if (m_parent)
            m_parent->adjustChildViewport(event);
        else
            adjustViewPort(event);
    }

    void Control::doAdjustPaint(AdjustPaintEvent& event)
    {
        if (m_parent)
            m_parent->adjustChildPaint(event);
        else
            adjustPaint(event);
    }

    void Control::doPaintSurface(PaintEvent& event)
    {
        if (m_parent)
            m_parent->paintChildSurface(event);
        else
            paintSurface(event);
    }

    void Control::doPaintFrame(PaintEvent& event)
    {
        if (m_parent)
            m_parent->paintChildFrame(event);
        else
            paintFrame(event);
    }

    void Control::doPainted(PaintEvent& event) const
    {
        if (m_parent)
            m_parent->childPainted(event);
        //else
        //  painted(event);
    }

    bool Control::isScrollBoxBody()
    {
        return m_parent && m_parent->isScrollBody(*this);
    }

    Control* Control::nearestScrolledChild() const
    {
        for (Control* child = const_cast<Control*>(this); child->m_parent; child = child->m_parent)
        {
            if (child->isScrollBoxBody())
                return child;
        }
        return nullptr;
    }

    std::size_t Control::navigationSlotsCount() const
    {
        const ControlSlots slots = navigationSlots();
        return slots.empty() ? controls().size() : slots.size();
    }

    Control* Control::navigationSlot(const std::size_t index)
    {
        const ControlSlots slots = navigationSlots();
        return slots.empty() ? controls()[index].get() : slots[index];
    }

    void Control::offerFocus(FocusEvent& event)
    {
        const Control* previousDelegate = Input::focusDelegate();
        nestedControlFocusing(event);
        // Only a retarget needs this. When the focus lands here the write at the end of the walk
        // has already invalidated both sides of the change.
        if (event.control != this)
            invalidateState();
        // Read after the walk, so that a container has recorded the item it now answers for. A
        // control a key lands on is what a tooltip is about while the keyboard drives, the way the
        // one under the pointer is while the mouse does.
        //
        // **The tooltip hears a landing only where the item changed.** A list going down hands the
        // focus back to the box it was dropped from, which held it all along, and a tooltip that
        // went down with the list stays down.
        if (Input::focusDelegate() != previousDelegate)
        {
            Tooltip::focusedControlChanged();

            // An outside press can pick another item after the editor returns focus to the list.
            if (!event.form.activePopup())
            {
                event.form.emitEvent<ActionTargetChangeEvent>();
            }
        }
    }

    // **It carries no gesture.** The keys held and the device that acted last are for the input
    // paths to read, so a container takes this control as a key with no modifier would land on it.
    void Control::setFocusUnchecked()
    {
        FocusEvent event{ *this, form() };
        event.modifiers = {};
        offerFocus(event);
    }

    OnAnimate Control::s_onAnimateState{
        [](const AnimateParams& params) {
            const auto control = static_cast<Control*>(params.control);
            control->setStateFactor(static_cast<VisualStateIndex>(params.tag()), params.value);
        } };

}
