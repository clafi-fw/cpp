module ClaFi.Controls.Base.StackBase;

import ClaFi.Controls.Base.Container;
import ClaFi.Core.Foundation;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    // CanFocusItemEvent

    CanFocusItemEvent::CanFocusItemEvent(StackBase& itemsView,
        const Control& item, bool canFocus)
        :
        itemsView{ itemsView },
        item{ item },
        canFocus{ canFocus }
    {
    }

    // CurrentItemChangeEvent

    CurrentItemChangeEvent::CurrentItemChangeEvent(StackBase& itemsView, Control* previousItem)
        :
        itemsView{ itemsView },
        previousItem{ previousItem }
    {
    }

    // StackBase

    void StackBase::doSetCurrentItem(Control* item, const ScrollIntoView scroll)
    {
        Control* previousItem = currentItem();
        recordCurrentItem(item);
        // No modifiers, because there was no gesture to carry - nothing else separates a pick
        // made here from one the user made.
        currentItemPicked(item, previousItem, {}, true);
        // The reveal is requested, not measured here. A caller picking an item programmatically is
        // usually still building the view around it, and whatever it shows or hides next only
        // invalidates the alignment - so where the item sits is the pass's to give.
        if (item && scroll == ScrollIntoView::Yes)
            item->scrollIntoViewOnAlign();
    }

    void StackBase::recordCurrentItem(Control* value)
    {
        if (m_currentItem == value)
            return;

        if (isNotNullAndCannotBeCurrent(value))
            return;

        Control* previousValue = m_currentItem;
        m_currentItem = value;

        if (previousValue)
            previousValue->invalidateState();

        if (m_currentItem)
            m_currentItem->invalidateState();

        // The focus a focus scope holds moves with its item; then what the item left is told,
        // and a grid standing in this container drops its selected cell on it.
        if (focusScope() == FocusScope::Yes)
            Input::focusDelegateChanged(*this, previousValue, m_currentItem);
        raiseCurrentItemChange(previousValue, m_currentItem);
        doCurrentItemChanged(previousValue);
    }

    bool StackBase::canFocusItem(Control* value)
    {
        if (!value)
            return true;

        CanFocusItemEvent event{
            *this,
            *value,
            defaultCanFocusItem(*value)
        };
        emitEvent(event);
        return event.canFocus;
    }

    Control* StackBase::itemAt(Control* control)
    {
        while (control && control != this)
        {
            if (canFocusItem(control))
                return control;

            control = control->parent();
        }
        return nullptr;
    }

    bool StackBase::isNotNullAndCannotBeCurrent(Control* value)
    {
        return value && !canFocusItem(value);
    }

    void StackBase::currentItemChanged(CurrentItemChangeEvent&)
    {
    }

    // Inside a focus scope an item is a control the user can land on, rather than a caption or a
    // panel sitting between them. A container of any other kind has no current item to offer.
    bool StackBase::defaultCanFocusItem(Control& value)
    {
        return focusScope() == FocusScope::Yes && isPickable(value);
    }

    // A scope of its own is left out: it hands the focus on to its own item.
    bool StackBase::isPickable(const Control& value)
    {
        return value.navigationReach() == NavigationReach::Yes
            && value.mouseFocus() == MouseFocus::Self && value.focusScope() == FocusScope::No;
    }

    bool StackBase::isItemSelected(const Control& item) const
    {
        return m_currentItem == &item;
    }

    // Read ahead of the base call, which drops the current item.
    void StackBase::nestedControlDeleted(Control* item)
    {
        const bool wasCurrent = item == m_currentItem;
        Container::nestedControlDeleted(item);
        if (wasCurrent)
            doCurrentItemChanged(item);
    }

    void StackBase::getControlState(GetStateEvent& event) const
    {
        Container::getControlState(event);
        if (event.propagationStopped())
            return;

        // A focus scope answers for which of its items is selected. A container of any other kind
        // leaves the state to whoever does.
        if (focusScope() != FocusScope::Yes)
            return;

        event.state.selected = isItemSelected(event.control);
        event.stopPropagation();
    }

    // A container keeping a current item without being a focus scope - a page control's page -
    // holds no focus for it.
    Control* StackBase::focusDelegate()
    {
        return focusScope() == FocusScope::Yes && m_currentItem ? m_currentItem : this;
    }

    // A focus scope is the one asked, and it answers yes for an item it cannot make current too:
    // nothing above it is the container that item is in.
    bool StackBase::takeCurrentItem(Control& item, const ScrollIntoView scroll)
    {
        if (focusScope() != FocusScope::Yes)
            return Container::takeCurrentItem(item, scroll);
        if (canFocusItem(&item))
            setCurrentItem(&item, scroll);
        return true;
    }

    // A click inside an item picks that item - on a grid, the row a cell's control stands in.
    void StackBase::nestedClick(NestedClickEvent& event)
    {
        //if (!Input::mouse().active())
        {
            // SetFocus handles this on mouse clicks
            bool handled{};
            Control* item = itemAt(&event.clickedControl);
            autoSelectItem(item ? *item : event.clickedControl, event.modifiers, handled);
        }
        Container::nestedClick(event);
    }

    // A mouse press on the current item is still a pick while the selection does not hold it - a
    // view keeping a set can have its current item outside the set. Focus arriving any other way
    // moves nothing there. Only a focus scope takes the focus over for its item; inside any other
    // container the focus stays on the control it was aimed at.
    void StackBase::nestedControlFocusing(FocusEvent& event)
    {
        if (focusScope() == FocusScope::Yes)
        {
            const bool alreadyPicked = event.control == currentItem()
                && (!event.byMouse || isItemSelected(*event.control));
            bool handled = (event.control == this || alreadyPicked);
            if (!handled)
            {
                const KeyModifiers modifiers = event.modifiers;
                const bool applyGesture = appliesGesture(*event.control, modifiers, event.byMouse);
                autoSelectItem(*event.control, modifiers, handled, applyGesture);
            }
            if (handled)
            {
                event.control = this;
            }
        }
        Container::nestedControlFocusing(event);
    }

    void StackBase::autoSelectItem(Control& item, KeyModifiers modifiers, bool& handled, bool applyGesture)
    {
        if (focusScope() != FocusScope::Yes)
            return;

        // Nothing is recorded when the user reaches something that cannot be current, so the
        // current item is still whatever it was - which is also what a handler would call the
        // previous one, there being no move between them.
        if (!canFocusItem(&item))
        {
            currentItemPicked(nullptr, currentItem(), modifiers, applyGesture);
            return;
        }

        handled = true;
        Control* previousItem = currentItem();
        recordCurrentItem(&item);
        currentItemPicked(&item, previousItem, modifiers, applyGesture);
    }

    void StackBase::doCurrentItemChanged(Control* previous)
    {
        CurrentItemChangeEvent event{ *this, previous };
        currentItemChanged(event);
        emitEvent(event);
    }

    // Whether the focus pass is the one that reads a gesture whole. Both devices name a place
    // with one action and give the command with another wherever the two are separable, and
    // this answers which of the two the container is looking at.
    //
    // Ctrl on the keyboard separates them: a navigation key under Ctrl moves the current item
    // and issues no selection command, and Space or Return is the command it sets up - so
    // Ctrl+arrow walks the items and Ctrl+Space toggles the one walked to. Shift is not
    // separable that way: a range is named by the item it ends on, so the navigation key that
    // ends it **is** the command, and Ctrl+Shift+arrow extends the range without giving up what
    // stands.
    //
    // A mouse press waits for the click pass wherever what it means depends on what the
    // pointer does next:
    //
    // - a press carrying a modifier may become a rubber band, which adds a rectangle rather
    //   than naming a range or toggling the one item
    // - a press **inside** the selection may become a drag of the whole selection, and a press
    //   that acted would collapse the selection to the one item under the pointer first
    //
    // A plain press outside the selection means the same thing whatever follows it, so it is
    // read here and the item is selected under the pointer before any drag of it begins.
    //
    // For a container keeping a selection of one this is the current item, and a press on that
    // never reaches here - nestedControlFocusing answers it before asking.
    bool StackBase::appliesGesture(const Control& item, KeyModifiers modifiers,
        const bool byMouse) const
    {
        if (!byMouse)
            return modifiers.shift || !modifiers.ctrl;

        if (modifiers.ctrl || modifiers.shift)
            return false;

        return !isItemSelected(item);
    }

}
