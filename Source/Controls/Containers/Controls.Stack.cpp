module ClaFi.Controls.Stack;

import ClaFi.Controls.Base.StackBase;
import ClaFi.Core.AppTheme_AnimationSlots;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.System.Animation;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Timer;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    // CanDragItemEvent

    CanDragItemEvent::CanDragItemEvent(StackPanelBase& stack, const Control& item,
        const bool canDrag)
        :
        stack{ stack },
        item{ item },
        canDrag{ canDrag }
    {
    }

    // ItemReorderEvent

    ItemReorderEvent::ItemReorderEvent(StackPanelBase& stack,
        const std::span<Control* const> items, const std::size_t destinationIndex)
        :
        stack{ stack },
        items{ items },
        destinationIndex{ destinationIndex }
    {
    }

    void StackPanelBase::moveItemsToIndex(const std::span<Control* const> items,
        const std::size_t destinationIndex)
    {
        ControlSpan children = controls();
        if (items.empty() || destinationIndex + items.size() > children.size())
            return;
        for (const Control* item : items)
            if (!item || item->parent() != this)
                return;
        std::vector<Control*> order{};
        order.reserve(children.size());
        for (ControlPtr& child : children)
            if (std::ranges::find(items, &*child) == items.end())
                order.push_back(&*child);
        order.insert(order.begin() + static_cast<std::ptrdiff_t>(destinationIndex),
            items.begin(), items.end());
        applyChildOrder(order, 0ull);
        ItemReorderEvent event{ *this, items, destinationIndex };
        itemsReordered(event);
        emitEvent(event);
    }

    bool StackPanelBase::canDragItem(Control& item)
    {
        CanDragItemEvent event{ *this, item, defaultCanDragItem(item) };
        emitEvent(event);
        return event.canDrag;
    }

    bool StackPanelBase::defaultCanDragItem(Control& item)
    {
        return item.visible() && (m_itemDragMode == ItemDragMode::ReorderSiblings
            || m_itemDragMode == ItemDragMode::ZoneDrop);
    }

    std::vector<Control*> StackPanelBase::itemsToDrag(Control& item)
    {
        return { &item };
    }

    // Only the direct child can move. A nested item or a control handling its own drag
    // keeps the parent stack from starting a second drag.
    void StackPanelBase::nestedDrag(DragEvent& event)
    {
        StackBase::nestedDrag(event);
        if (m_reorderDrag)
        {
            if (!m_reorderDrag->canceled)
                updateReorderDrag(event);
            return;
        }
        if (m_itemDragMode != ItemDragMode::ReorderSiblings || event.hoveredControlLocked()
            || !event.pastThreshold())
            return;
        Control* child = directChildContaining(&event.control());
        if (!child || (focusScope() == FocusScope::Yes && itemAt(&event.control()) != child))
            return;
        if (canDragItem(*child))
            beginReorderDrag(*child, event);
    }

    void StackPanelBase::nestedPressUp(PressUpEvent& event)
    {
        StackBase::nestedPressUp(event);
        if (!m_reorderDrag)
            return;
        // Releasing a dragged item must not activate it.
        event.handled.preventClick = true;
        finishReorderDrag();
    }

    void StackPanelBase::nestedKeyDown(KeyDownEvent& event)
    {
        if (m_reorderDrag && !m_reorderDrag->canceled && event.key == Keys::Escape)
        {
            // Restore the original order and ignore further motion until release.
            ReorderDrag& drag = *m_reorderDrag;
            applyChildOrder(drag.originalOrder, drag.firstMovableIndex);
            for (Control* overlayItem : drag.overlayItems)
                removeOverlayControl(*overlayItem);
            drag.overlayItems.clear();
            drag.canceled = true;
            event.handled = true;
            invalidate();
            return;
        }
        StackBase::nestedKeyDown(event);
    }

    void StackPanelBase::nestedControlDeleted(Control* control)
    {
        StackBase::nestedControlDeleted(control);
        if (m_reorderDrag && std::ranges::find(m_reorderDrag->originalOrder, control)
            != m_reorderDrag->originalOrder.end())
            clearReorderDrag();
    }

    FloatPoint StackPanelBase::overlayChildOffset(const Control& child) const
    {
        if (!m_reorderDrag || m_reorderDrag->canceled || !isDraggedItem(child))
            return StackBase::overlayChildOffset(child);
        return lanePoint(draggedItemsOffset(), 0.0f);
    }

    // Reordering by dragging requires a single row or column.
    void StackPanelBase::beginReorderDrag(Control& item, DragEvent& event)
    {
        if (m_orientation != Orientation::Horizontal && m_orientation != Orientation::Vertical)
            return;
        std::vector<Control*> items = itemsToDrag(item);
        if (items.empty())
            return;
        ControlSpan children = controls();
        // A fixed sibling on either side limits the range where the items can move.
        const std::size_t pressedIndex = childIndexOf(item);
        std::size_t firstMovableIndex = pressedIndex;
        while (firstMovableIndex > 0ull && canDragItem(*children[firstMovableIndex - 1ull]))
            --firstMovableIndex;
        std::size_t lastMovableIndex = pressedIndex;
        while (lastMovableIndex + 1ull < children.size()
            && canDragItem(*children[lastMovableIndex + 1ull]))
            ++lastMovableIndex;
        std::erase_if(items, [&](const Control* draggedItem) {
            const std::size_t index = childIndexOf(*draggedItem);
            return !inRange(index, firstMovableIndex, lastMovableIndex);
        });
        if (std::ranges::find(items, &item) == items.end())
            return;
        ReorderDrag drag{
            .items = std::move(items),
            .pressedItem = &item,
            .firstMovableIndex = firstMovableIndex,
            .lastMovableIndex = lastMovableIndex,
            .grabOffset = mainOf(event.currentPos() - item.layoutOriginInForm()),
            .pointerInForm = event.currentPos()
        };
        for (std::size_t i = firstMovableIndex; i <= lastMovableIndex; ++i)
            drag.originalOrder.push_back(&*children[i]);
        if (firstMovableIndex < lastMovableIndex)
        {
            const Control& leader = *children[firstMovableIndex];
            const float leaderTrailing = itemLeadingEdge(leader) + itemExtent(leader);
            drag.spacing = itemLeadingEdge(*children[firstMovableIndex + 1ull]) - leaderTrailing;
        }
        // Keep any overlays already owned by an ancestor.
        for (Control* draggedItem : drag.items)
        {
            bool alreadyOverlaid = false;
            for (const Control* host = parent(); host && !alreadyOverlaid; host = host->parent())
                alreadyOverlaid = host->hasInOverlayControls(*draggedItem);
            if (!alreadyOverlaid && addOverlayControl(*draggedItem, ClippingMode::Standard))
                drag.overlayItems.push_back(draggedItem);
        }
        m_reorderDrag = std::move(drag);
        // Group the dragged items without moving the pressed item.
        std::size_t itemsBeforePress = 0ull;
        for (const Control* draggedItem : m_reorderDrag->items)
            if (childIndexOf(*draggedItem) < pressedIndex)
                ++itemsBeforePress;
        moveDraggedItems(pressedIndex - itemsBeforePress);
        event.lockHoveredControl();
        invalidate();
    }

    void StackPanelBase::updateReorderDrag(DragEvent& event)
    {
        ReorderDrag& drag = *m_reorderDrag;
        drag.pointerInForm = event.currentPos();
        event.lockHoveredControl();
        const float draggedLeadingEdge = itemLeadingEdge(*drag.items.front())
            + draggedItemsOffset();
        const std::size_t destinationIndex = dropIndexForPosition(draggedLeadingEdge);
        if (destinationIndex != childIndexOf(*drag.items.front()))
            moveDraggedItems(destinationIndex);
        invalidate();
    }

    void StackPanelBase::finishReorderDrag()
    {
        ReorderDrag drag = std::move(*m_reorderDrag);
        m_reorderDrag.reset();
        for (Control* overlayItem : drag.overlayItems)
            removeOverlayControl(*overlayItem);
        invalidate();
        if (drag.canceled)
            return;
        ControlSpan children = controls();
        bool orderChanged = false;
        for (std::size_t i = 0ull; i != drag.originalOrder.size() && !orderChanged; ++i)
            orderChanged = &*children[drag.firstMovableIndex + i] != drag.originalOrder[i];
        if (!orderChanged)
            return;
        ItemReorderEvent event{ *this, drag.items, childIndexOf(*drag.items.front()) };
        itemsReordered(event);
        emitEvent(event);
    }

    void StackPanelBase::clearReorderDrag()
    {
        for (Control* overlayItem : m_reorderDrag->overlayItems)
            removeOverlayControl(*overlayItem);
        m_reorderDrag.reset();
    }

    void StackPanelBase::moveDraggedItems(const std::size_t destinationIndex)
    {
        const ReorderDrag& drag = *m_reorderDrag;
        ControlSpan children = controls();
        std::vector<Control*> order{};
        order.reserve(drag.lastMovableIndex - drag.firstMovableIndex + 1ull);
        for (std::size_t i = drag.firstMovableIndex; i <= drag.lastMovableIndex; ++i)
            if (!isDraggedItem(*children[i]))
                order.push_back(&*children[i]);
        const auto offset = static_cast<std::ptrdiff_t>(destinationIndex - drag.firstMovableIndex);
        order.insert(order.begin() + offset,
            drag.items.begin(), drag.items.end());
        applyChildOrder(order, drag.firstMovableIndex);
    }

    void StackPanelBase::applyChildOrder(const std::span<Control* const> order,
        const std::size_t startIndex)
    {
        ControlSpan children = controls();
        for (std::size_t i = 0ull; i != order.size(); ++i)
            if (&*children[startIndex + i] != order[i])
                moveControl(*order[i], startIndex + i);
    }

    // Compare the dragged edge with the slot midpoints after removing the dragged items.
    std::size_t StackPanelBase::dropIndexForPosition(const float draggedLeadingEdge) const
    {
        const ReorderDrag& drag = *m_reorderDrag;
        ControlSpanC children = controls();
        float removedExtent = 0.0f;
        std::size_t precedingCount = 0ull;
        for (std::size_t i = drag.firstMovableIndex; i <= drag.lastMovableIndex; ++i)
        {
            const Control& child = *children[i];
            if (isDraggedItem(child))
            {
                removedExtent += i < drag.lastMovableIndex
                    ? itemLeadingEdge(*children[i + 1ull]) - itemLeadingEdge(child)
                    : itemExtent(child) + drag.spacing;
                continue;
            }
            const float slot = itemExtent(child) + drag.spacing;
            const float middle = itemLeadingEdge(child) - removedExtent + slot / 2.0f;
            if (middle >= draggedLeadingEdge)
                break;
            ++precedingCount;
        }
        return drag.firstMovableIndex + precedingCount;
    }

    // Keep the grab point under the pointer until the items reach a fixed sibling or an end.
    float StackPanelBase::draggedItemsOffset() const
    {
        const ReorderDrag& drag = *m_reorderDrag;
        ControlSpanC children = controls();
        const Control& firstItem = *drag.items.front();
        const Control& lastItem = *drag.items.back();
        const Control& lastMovableItem = *children[drag.lastMovableIndex];
        const FloatPoint pointerOffset = drag.pointerInForm
            - drag.pressedItem->layoutOriginInForm();
        const float offset = mainOf(pointerOffset) - drag.grabOffset;
        const float firstOffset = itemLeadingEdge(*children[drag.firstMovableIndex])
            - itemLeadingEdge(firstItem);
        const float lastOffset = itemLeadingEdge(lastMovableItem) + itemExtent(lastMovableItem)
            - (itemLeadingEdge(lastItem) + itemExtent(lastItem));
        return std::clamp(offset, firstOffset, std::max(firstOffset, lastOffset));
    }

    bool StackPanelBase::isDraggedItem(const Control& child) const
    {
        return m_reorderDrag && std::ranges::find(m_reorderDrag->items, &child)
            != m_reorderDrag->items.end();
    }

    std::size_t StackPanelBase::childIndexOf(const Control& child) const
    {
        ControlSpanC children = controls();
        for (std::size_t i = 0ull; i != children.size(); ++i)
            if (&*children[i] == &child)
                return i;
        return children.size();
    }

    // StackViewBase::ItemPreviewEvent

    StackViewBase::ItemPreviewEvent::ItemPreviewEvent(StackViewBase& itemsView, Control& item)
        :
        itemsView{ itemsView },
        item{ item }
    {
    }

    void StackViewBase::itemPreviewReady(ItemPreviewEvent& event)
    {
        emitEvent(event);
    }

    void StackViewBase::nestedControlHovered(Control* hovered)
    {
        StackPanelBase::nestedControlHovered(hovered);

        if (m_itemPreviewMode != ItemPreviewMode::CurrentOrHoveredItem)
            return;

        // Walk up from the hovered control to its item. Gaps leave the preview in place.
        if (Control* item = itemAt(hovered))
            scheduleItemPreview(*item);
    }

    void StackViewBase::hoverLeave()
    {
        StackPanelBase::hoverLeave();

        if (m_itemPreviewMode != ItemPreviewMode::CurrentOrHoveredItem)
            return;

        // Leaving the stack restores the current item if there is one.
        if (Control* item = currentItem())
            scheduleItemPreview(*item);
    }

    void StackViewBase::currentItemChanged(CurrentItemChangeEvent& event)
    {
        StackPanelBase::currentItemChanged(event);

        // Changes from code, clicks and keys schedule a preview in both modes.
        if (Control* item = currentItem())
            scheduleItemPreview(*item);
    }

    void StackViewBase::nestedControlDeleted(Control* control)
    {
        StackPanelBase::nestedControlDeleted(control);

        if (m_zoneDrag)
        {
            const auto& items = m_zoneDrag->items;
            if (control == m_zoneDrag->pressedControl ||
                std::ranges::find(items, control) != items.end())
            {
                clearDropTarget();
                hideDropTooltip();
                m_zoneDrag->items.clear();
                m_zoneDrag->pressedControl = nullptr;
            }
            else if (control == m_zoneDrag->target)
            {
                clearDropTarget();
                if (Tooltip::control() == this)
                {
                    form().tooltip().showRightNow(*this);
                }
            }
        }
        if (control != m_previewTarget)
            return;

        m_previewTarget = nullptr;
        m_itemPreviewTimer.stop();
    }

    void StackViewBase::adjustNestedControlVisualState(const Control& control,
        VisualState& visualState) const
    {
        StackPanelBase::adjustNestedControlVisualState(control, visualState);

        if (currentItem() == &control)
            visualState.current = true;
    }

    void StackViewBase::onItemPreviewTimer()
    {
        // Scrolling can move several items past a stationary pointer. The animation
        // controller tracks scrolling across the form, so any active scroll delays the event.
        AnimationController* controller = animator();
        if (controller && controller->isActive(AnimationSlots::Scroll))
        {
            m_itemPreviewTimer.start(k_itemPreviewDelay);
            return;
        }

        ItemPreviewEvent event{ *this, *m_previewTarget };
        itemPreviewReady(event);
    }

    void StackViewBase::scheduleItemPreview(Control& item)
    {
        if (m_previewTarget == &item)
            return;

        m_previewTarget = &item;
        m_itemPreviewTimer.start(k_itemPreviewDelay);
    }

    void SingleSelectionStackView::syncCurrentItemToSelection(const ScrollIntoView scroll)
    {
        Control* selectedItem = nullptr;
        for (const ControlPtr& item : controls())
        {
            if (item->selected())
            {
                selectedItem = item.get();
                break;
            }
        }
        setCurrentItem(selectedItem, scroll);
        invalidateChildrenStates();
    }

    void SingleSelectionStackView::focusChanged()
    {
        StackViewBase::focusChanged();
        if (currentItemSync() == CurrentItemSync::OnFocusLoss && !isFocused())
        {
            syncCurrentItemToSelection();
        }
    }
}
