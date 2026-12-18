module ClaFi.Controls.Stack;

import ClaFi.Controls.Base.StackBase;
import ClaFi.Core.Foundation;

namespace ClaFi::Controls
{
    void SingleSelectionStackView::syncCurrentItem(const ScrollIntoView scroll)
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
        if (followSelection() == FollowSelection::OnFocusLoss && !isFocused())
        {
            syncCurrentItem();
        }
    }
}
