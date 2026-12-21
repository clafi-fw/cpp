export module ClaFi.Controls.StepsMenu;

import ClaFi.Controls.Menu;
import ClaFi.Controls.Divider;
import ClaFi.Controls.Panel;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.Stack;

import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi::Controls
{
    using StepsMenuForm = Form<Panel>;

    // A popup for choosing how many steps to undo or redo. See Controls
    export class StepsMenu : public StepsMenuForm
    {
    public:
        // The footer combines the verb with the highlighted step count.
        StepsMenu(Control& owner, Text verb);
    public:
        void addStep(const Text& step); // Appends a step to the bottom of the list.
        [[nodiscard]] bool empty() const { return m_items.empty(); }
        // Returns the selected step count, or zero if the user dismisses the menu.
        [[nodiscard]] std::size_t executeUnder(const Control&);
    protected:
        void adjustNestedControlVisualState(const Control&, VisualState&) const override;
        void nestedControlHovered(Control* hovered) override;
        void nestedControlFocusing(FocusEvent&) override;
    private:
        using Items = std::vector<Control*>;
    private:
        // Counts steps through this item, or returns zero for controls outside the list.
        [[nodiscard]] std::size_t stepCountForItem(const Control*) const;
        void setHighlightedStepCount(std::size_t);
        void setSelectedStepCount(std::size_t steps);
        [[nodiscard]] Text footerText() const;
    private:
        // How tall the list may stand before it scrolls, in design units.
        static constexpr float k_maxListHeight = 400.0f;
    private:
        Text m_verb;
        Items m_items{};
        std::size_t m_highlightedStepCount{ 0 };
        std::size_t m_selectedStepCount{ 0 };

        // A maximum is what puts the bar up: Auto answers against the ceiling the pass has.
        ScrollBox& m_box{ createBody<ScrollBox>(
            ScrollBars::Auto,
            MaxSize{ k_maxFloat, k_maxListHeight },
            Padding{ 4.0f }
        ) };

        StackPanel& m_list{ m_box.createBody<StackPanel>(
            Orientation::Vertical
        ) };

        StackPanel& m_footerBar{ createBottomBar<StackPanel>(
            Orientation::Vertical,
            Padding{ 4.0f }
        ) };

        Divider& m_footerDivider{ m_footerBar.add<Divider>(
            Padding{ 0.0f, 4.0f }
        ) };

        // Arrow keys move between steps and skip the footer.
        MenuItem& m_footerItem{ m_footerBar.add<MenuItem>(
            NavigationReach::No,
            MouseFocus::Keep
        ) };
    };
}
