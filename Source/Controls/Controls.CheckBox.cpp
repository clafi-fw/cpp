module ClaFi.Controls.CheckBox;

import ClaFi.Core.Foundation;
import ClaFi.Core.System.UiTypes;

namespace ClaFi::Controls
{
    void StatefulCheckBox::setChecked(const Checked value)
    {
        if (value == m_checked)
            return;
        m_checked = value;
        invalidateState();
    }

    void StatefulCheckBox::click(ClickEvent&)
    {
        setChecked(m_checked == Checked::No ? Checked::Yes : Checked::No);
    }

    void StatefulCheckBox::getControlState(GetStateEvent& event) const
    {
        event.state.selected = m_checked == Checked::Yes;
        event.stopPropagation();
    }
}
