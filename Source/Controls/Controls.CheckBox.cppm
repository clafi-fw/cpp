module;
#include "../Y-Core/System/EventBindings.h"
export module ClaFi.Controls.CheckBox;

import ClaFi.Controls.Base.ButtonBase;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.Foundation;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    // Align the choice to the left edge, keeping the list item's vertical padding.
    export template<typename Context>
    [[nodiscard]] Padding leftAlignedChoicePadding(const Context& context)
    {
        return Padding{ 0.0f, context.styleMetrics(context.indices().listItem).padding.y };
    }

    // A check box whose state comes from its binding or owner. See Controls-Base#checkbox
    export class CheckBox : public ButtonBase
    {
    public:
        template<typename... Args>
        explicit CheckBox(const CreateParams& params, Args&&... args);
    };

    // A check box that toggles its own state on a click. See Controls-Base#statefulcheckbox
    export class StatefulCheckBox : public CheckBox
    {
    public:
        template<typename... Args>
        StatefulCheckBox(const CreateParams& params, Args&&... args);
    public:
        // Whether the box is checked.
        DECLARE_WRITABLE_PROPERTY(Checked, checked, setChecked, Checked::No)
    public:
        void setChecked(Checked value);
    protected:
        void click(ClickEvent&) override;
        void getControlState(GetStateEvent& event) const override;
    };


    //----------------------------------------------------------------------------


    template<typename... Args>
    CheckBox::CheckBox(const CreateParams& params, Args&&... args)
        :
        ButtonBase{
            params,
            IndicatorVisibility::Always,
            IndicatorStyle::Check,
            NavigationReach::Yes,
            MouseFocus::Self,
            ClickTarget::Self,
            Elements::ListItem,
            std::forward<Args>(args)...
        }
    {
    }

    template<typename... Args>
    StatefulCheckBox::StatefulCheckBox(const CreateParams& params, Args&&... args)
        :
        CheckBox{ params, std::forward<Args>(args)... },
        INIT_PROPERTY(checked)
    {
    }
}
