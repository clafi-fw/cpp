export module ClaFi.Controls.RadioButton;

import ClaFi.Controls.Base.ButtonBase;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.Foundation;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    // Whether choosing the selected button runs the pick callback again.
    export enum class RepeatChoice { Skip, Pick };
    // Whether a parent can adjust the state supplied by a choice binding.
    export enum class ChoiceState { Propagate, Stop };

    // A button drawn with a radio mark, one of a set.
    export class RadioButton : public ButtonBase
    {
    public:
        template<typename... Args>
        RadioButton(const CreateParams&, Args&&...);
    public:
        template<typename Selected>
        void bindChoiceState(Selected selected, std::function<bool()> enabled = {},
            ChoiceState propagation = ChoiceState::Propagate);
        template<typename Selected, typename Pick>
        void bindChoice(Selected selected, Pick pick, RepeatChoice repeat = RepeatChoice::Skip,
            std::function<bool()> enabled = {}, ChoiceState propagation = ChoiceState::Propagate);
    };


    //-------------------------------------------------------------------------


    template<typename ...Args>
    RadioButton::RadioButton(const CreateParams& params, Args&&... args)
        :
        ButtonBase{
            params,
            NavigationReach::Yes,
            MouseFocus::Self,
            ClickTarget::Self,
            IndicatorVisibility::Always,
            IndicatorStyle::Radio,
            Elements::ListItem,
            std::forward<Args>(args)...
        }
    {
    }

    template<typename Selected>
    void RadioButton::bindChoiceState(Selected selected, std::function<bool()> enabled, const ChoiceState propagation)
    {
        onGetState([selected, enabled, propagation](GetStateEvent& event) {
            event.state.selected = selected();
            if (enabled)
                event.state.enabled = enabled();
            if (propagation == ChoiceState::Stop)
                event.stopPropagation();
        });
    }

    template<typename Selected, typename Pick>
    void RadioButton::bindChoice(Selected selected, Pick pick, const RepeatChoice repeat,
        std::function<bool()> enabled, const ChoiceState propagation)
    {
        bindChoiceState(selected, enabled, propagation);
        onClick([this, selected, pick, repeat, enabled](ClickEvent&) {
            if ((!enabled || enabled()) && (repeat == RepeatChoice::Pick || !selected()))
                pick();
            invalidateSiblingStates();
        });
    }
}
