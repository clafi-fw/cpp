export module Themes_App.ApplyToControl;


import ClaFi.Controls.Base.DropdownControlBase;

import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.Foundation;
import ClaFi.Core.Foundation.EditHistory;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace Themes_App
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;

    // What an Apply to control calls after it has changed its rule - a pick, so always settled.
    export using OnRuleChanged = std::function<void(EditPhase, const Text& stepName)>;

    // Which of a rule's two input sets a column edits - inputs or andInputs.
    export using RuleClause = RuleInputs ColorRule::*;

    // The channels a list's rules may write, any if empty.
    export using PaintChannels = std::span<const PaintChannel>;

    // A rule's Apply to cell: the channel it writes and the inputs it reads, set from one dropdown.
    export class ApplyToControl : public DropdownControlBase
    {
    public:
        template<typename... Args>
        explicit ApplyToControl(const CreateParams&, Args&&...);
    public:
        // Takes the rule by its place, the channels it may write, what to call and the edit's name.
        void bind(ColorRules&, std::size_t ruleIndex, PaintChannels allowedOutputChannels,
            OnRuleChanged, Text stepName);
        [[nodiscard]] PaintChannel outputChannel() const;
        [[nodiscard]] bool allowsOutputChannel(PaintChannel) const;
        [[nodiscard]] bool hasInput(RuleClause, RuleInput) const;
        [[nodiscard]] bool hasAnyInput(RuleClause) const;
        void setOutputChannel(PaintChannel);
        void toggleInput(RuleClause, RuleInput);
    protected:
        [[nodiscard]] bool openDropdownOnPrimaryClick() const override { return true; }
        void showDropdown(Control&) override;
        void adjustMainText(AdjustTextEvent&) const override;
    private:
        [[nodiscard]] const ColorRule& rule() const;
        [[nodiscard]] ColorRule& rule();
        void notifyRuleChange();
    private:
        ColorRules* m_colorRules{}; // null until bound
        std::size_t m_ruleIndex{};
        PaintChannels m_allowedOutputChannels{};   // empty allows every channel
        OnRuleChanged m_onRuleChanged{};
        Text m_stepName{};
    };


    //----------------------------------------------------------------------------


    template<typename... Args>
    ApplyToControl::ApplyToControl(const CreateParams& params, Args&&... args)
        :
        DropdownControlBase{ params,
            HorizontalTextAnchor::Left,
            VerticalTextAnchor::Center,
            // Broken only at its own line end - the grid measures a row before it lays it out.
            WordWrap::No,
            std::forward<Args>(args)...
        }
    {
    }
}
