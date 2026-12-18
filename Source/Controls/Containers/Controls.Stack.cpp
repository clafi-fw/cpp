module ClaFi.Controls.Stack;

import ClaFi.Controls.Base.StackBase;
import ClaFi.Core.Foundation;

namespace ClaFi::Controls
{
    void SingleSelectionStackView::syncCurrentItem(const bool reveal)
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
        if (reveal)
        {
            setCurrentItem(selectedItem);
        }
        else
        {
            recordCurrentItem(selectedItem);
        }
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
