export module Themes_App.ValueRuleControl;

import Themes_App.RuleSlider;

import ClaFi.Controls.Base.DropdownControlBase;
import ClaFi.Controls.InPlaceEdit;

import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.Foundation.EditHistory;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.TextEngine.Text;

import ClaFi.StdLib;

namespace Themes_App
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;

    // What a value rule control calls after a change: where the edit stands, and what it is called.
    export using OnValueRuleChanged = std::function<void(EditPhase, const Text& stepName)>;

    // Which operations a value rule may take. A pigment is a color of its own rather than a
    // change to one, so its saturation and elevation are stated values and nothing else.
    export enum class ValueRuleOperations
    {
        Any,    // No change, an offset, a scale or a stated value
        SetOnly // a stated value, never cleared
    };

    using ValueRuleControlBase = WithInPlaceEdit<DropdownControlBase>;

    // A Saturation or Elevation cell: a rule's operation and value, typed on it or picked below it.
    export class ValueRuleControl : public ValueRuleControlBase
    {
    public:
        template<typename... Args>
        explicit ValueRuleControl(const CreateParams&, Args&&...);
    public:
        // Takes the value by address, the channel it drives, its ramp's base, what to call, the
        // operations the value may take and what to call the edit by.
        void bind(ColorRuleValue&, RuleChannel, OnGetRuleBase, OnValueRuleChanged,
            ValueRuleOperations, Text stepName);
        [[nodiscard]] const ColorRuleValue& value() const { return *m_ruleValue; }
        [[nodiscard]] RuleChannel channel() const { return m_channel; }
        [[nodiscard]] const OnGetRuleBase& ruleBaseProvider() const { return m_ruleBaseProvider; }
        [[nodiscard]] bool requiresSetOperation() const;
        [[nodiscard]] ColorRuleOp operation() const;
        [[nodiscard]] float normalizedValue() const;
        void setOperation(ColorRuleOp);
        void setNormalizedValue(float, EditPhase);
    protected:
        [[nodiscard]] EditorAccess editorAccess() const override;
        // The face is typed over on any press the grid leaves it, and the strip drops the popup.
        [[nodiscard]] bool clickOpensEditor() const override { return true; }
        void showDropdown(Control&) override;
        void adjustMainText(AdjustTextEvent&) const override;
        void nestedAdjustTooltip(AdjustTooltipEvent&) override;
        void getEditorText(Text&) const override;
        void acceptEditorText(AcceptEditEvent&) override;
        [[nodiscard]] FloatPoint editorMaxTextSize(const FloatRect& textRect) const override;
        [[nodiscard]] EditorStartKeys editorStartKeys() const override
        {
            return EditorStartKeys::ValueEntry;
        }
    private:
        void notifyRuleChange(EditPhase);
    private:
        ColorRuleValue* m_ruleValue{}; // null until bound
        RuleChannel m_channel{};
        OnGetRuleBase m_ruleBaseProvider{};
        OnValueRuleChanged m_onValueRuleChanged{};
        ValueRuleOperations m_allowedOperations{ ValueRuleOperations::Any };
        Text m_stepName{};
    };


    //----------------------------------------------------------------------------


    template<typename... Args>
    ValueRuleControl::ValueRuleControl(const CreateParams& params, Args&&... args)
        :
        ValueRuleControlBase{ params,
            HorizontalTextAnchor::Center,
            VerticalTextAnchor::Center,
            WordWrap::No,
            std::forward<Args>(args)...
        }
    {
    }
}
