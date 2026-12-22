module Themes_App.ApplyToControl;

import Themes_App.RuleText;

import ClaFi.Controls.Base.ButtonBase;
import ClaFi.Controls.CheckBox;
import ClaFi.Controls.Label;
import ClaFi.Controls.RadioButton;
import ClaFi.Controls.Spacer;
import ClaFi.Controls.Stack;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.Foundation.EditHistory;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;

import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace Themes_App
{
    // The outputs as radio buttons, then each of the two input sets as a column of check boxes.
    class ApplyToPopup : public StackPanel
    {
    public:
        ApplyToPopup(const CreateParams&, ApplyToControl&);
    public:
        [[nodiscard]] const ApplyToControl& owner() const { return m_owner; }
        void setOutputChannel(PaintChannel);
        void toggleInput(RuleClause, RuleInput);
    private:
        StackPanel& addColumn(std::wstring_view header);
        void addInputColumn(std::wstring_view header, RuleClause);
        void refreshChoiceStates();
    private:
        ApplyToControl& m_owner;
        std::vector<Control*> m_choiceControls{};
    };

    // An output in the popup, marked while the rule writes to it.
    class OutputChannelRadioButton : public RadioButton
    {
    public:
        OutputChannelRadioButton(const CreateParams&, ApplyToPopup&, PaintChannel);
    private:
        ApplyToPopup& m_popup;
        PaintChannel m_outputChannel;
    };

    // An input in the popup, checked while the rule's set reads it.
    class RuleInputCheckBox : public CheckBox
    {
    public:
        RuleInputCheckBox(const CreateParams&, ApplyToPopup&, RuleClause, RuleInput);
    private:
        ApplyToPopup& m_popup;
        RuleClause m_clause;
        RuleInput m_input;
    };

    // ApplyToControl

    void ApplyToControl::bind(ColorRules& rules, const std::size_t ruleIndex,
        const PaintChannels allowedOutputChannels, OnRuleChanged onChanged, Text stepName)
    {
        m_colorRules = &rules;
        m_ruleIndex = ruleIndex;
        m_allowedOutputChannels = allowedOutputChannels;
        m_onRuleChanged = std::move(onChanged);
        m_stepName = std::move(stepName);
        invalidate();
    }

    PaintChannel ApplyToControl::outputChannel() const
    {
        return rule().output;
    }

    bool ApplyToControl::allowsOutputChannel(const PaintChannel channel) const
    {
        return m_allowedOutputChannels.empty()
            or std::ranges::find(m_allowedOutputChannels, channel) != m_allowedOutputChannels.end();
    }

    bool ApplyToControl::hasInput(const RuleClause clause, const RuleInput input) const
    {
        return (rule().*clause).has(input);
    }

    bool ApplyToControl::hasAnyInput(const RuleClause clause) const
    {
        return !(rule().*clause).empty();
    }

    void ApplyToControl::setOutputChannel(const PaintChannel value)
    {
        if (rule().output == value)
            return;
        rule().output = value;
        notifyRuleChange();
    }

    void ApplyToControl::toggleInput(const RuleClause clause, const RuleInput input)
    {
        RuleInputs& inputs = rule().*clause;
        if (inputs.has(input))
            inputs.remove(input);
        else
            inputs.add(input);
        notifyRuleChange();
    }

    void ApplyToControl::showDropdown(Control&)
    {
        if (!m_colorRules)
            return;
        dropPopup<ApplyToPopup>(form(), *this);
    }

    // Measured as two lines whatever the rule reads, so every row of the grid stands at one height.
    void ApplyToControl::adjustMainText(AdjustTextEvent& event) const
    {
        if (!m_colorRules)
            return;
        writeApplyTo(event.text, rule(), RuleTextStyle::Editor,
            event.phase() == EventPhase::Calculate);
    }

    const ColorRule& ApplyToControl::rule() const
    {
        return (*m_colorRules)[m_ruleIndex];
    }

    ColorRule& ApplyToControl::rule()
    {
        return (*m_colorRules)[m_ruleIndex];
    }

    // The face's text changes length, so the row is laid out again.
    void ApplyToControl::notifyRuleChange()
    {
        invalidateFormAlign();
        if (m_onRuleChanged)
            m_onRuleChanged(EditPhase::Settled, m_stepName);
    }

    // ApplyToPopup

    ApplyToPopup::ApplyToPopup(const CreateParams& params, ApplyToControl& owner)
        :
        StackPanel{ params,
            Orientation::Horizontal,
            FocusPolicy::Own,
            Elements::Menu,
            Padding{ 4.0f },
            Spacing{ 12.0f }
        },
        m_owner{ owner }
    {
        StackPanel& outputs = addColumn(L"Apply to");
        for (std::size_t i = 0ull; i != static_cast<std::size_t>(PaintChannel::Count); ++i)
            m_choiceControls.push_back(&outputs.add<OutputChannelRadioButton>(
                *this, static_cast<PaintChannel>(i)));
        addInputColumn(L"When", &ColorRule::inputs);
        addInputColumn(L"And", &ColorRule::andInputs);
    }

    void ApplyToPopup::setOutputChannel(const PaintChannel value)
    {
        m_owner.setOutputChannel(value);
        refreshChoiceStates();
    }

    void ApplyToPopup::toggleInput(const RuleClause clause, const RuleInput input)
    {
        m_owner.toggleInput(clause, input);
        refreshChoiceStates();
    }

    StackPanel& ApplyToPopup::addColumn(const std::wstring_view header)
    {
        StackPanel& result = add<StackPanel>(
            Orientation::Vertical,
            FocusPolicy::Own,
            VerticalAlign::Top
        );
        result.add<Label>(
            Text{ ColoredText{ InkGrade::Muted, header } },
            WordWrap::No
        );
        result.add<Spacer>(8.0f);
        return result;
    }

    void ApplyToPopup::addInputColumn(const std::wstring_view header, const RuleClause clause)
    {
        StackPanel& column = addColumn(header);
        for (std::size_t i = 0ull; i != static_cast<std::size_t>(RuleInput::Count); ++i)
            m_choiceControls.push_back(&column.add<RuleInputCheckBox>(
                *this, clause, static_cast<RuleInput>(i)));
    }

    // The popup stays up through a pick, so an item that lost its mark is still in view.
    void ApplyToPopup::refreshChoiceStates()
    {
        Control::invalidateStates(m_choiceControls);
    }

    // OutputChannelRadioButton

    OutputChannelRadioButton::OutputChannelRadioButton(const CreateParams& params,
        ApplyToPopup& popup, const PaintChannel channel)
        :
        RadioButton{ params,
            Text{ ClaFi::capitalized(channelLabel(channel)) }
        },
        m_popup{ popup },
        m_outputChannel{ channel }
    {
        ButtonBase::bindChoice([this]() {
            return m_popup.owner().outputChannel() == m_outputChannel;
        }, [this]() {
            m_popup.setOutputChannel(m_outputChannel);
        }, {
            .propagation = StatePropagation::Stop,
            .enabled = [this]() {
                return m_popup.owner().allowsOutputChannel(m_outputChannel);
            }
        });
    }

    // RuleInputCheckBox

    RuleInputCheckBox::RuleInputCheckBox(const CreateParams& params, ApplyToPopup& popup,
        const RuleClause clause, const RuleInput input)
        :
        CheckBox{ params,
            Text{ ClaFi::capitalized(inputLabel(input)) }
        },
        m_popup{ popup },
        m_clause{ clause },
        m_input{ input }
    {
        bindChoice([this]() {
            return m_popup.owner().hasInput(m_clause, m_input);
        }, [this]() {
            m_popup.toggleInput(m_clause, m_input);
        }, {
            .propagation = StatePropagation::Stop,
            .enabled = [this]() {
                return m_clause != &ColorRule::andInputs
                    or m_popup.owner().hasAnyInput(&ColorRule::inputs);
            }
        });
    }
}
