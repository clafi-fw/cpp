export module Themes_App.ElementPage;

import Themes_App.ApplyToControl;
import Themes_App.MetricsGrid;
import Themes_App.PageKinds;
import Themes_App.RuleSlider;
import Themes_App.Utils;

import ClaFiApps.BasesTree;

import ClaFi.Icons.HueIcon;
import ClaFi.Icons.LightnessIcon;
import ClaFi.Icons.PlusMark;
import ClaFi.Icons.ResetIcon;
import ClaFi.Icons.SaturationIcon;
import ClaFi.Icons.XMark;

import ClaFi.Controls.Button;
import ClaFi.Controls.ComboBox;
import ClaFi.Controls.Expander;
import ClaFi.Controls.Grids;
import ClaFi.Controls.Grids_Dt;
import ClaFi.Controls.Label;
import ClaFi.Controls.Panel;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.Stack;
import ClaFi.Controls.StackView;
import ClaFi.Controls.TextItems;
import ClaFi.Controls.ToolBar;
import ClaFi.Controls.ToolBarBox;
import ClaFi.Controls.Tree;

import ClaFi.StdActions;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.AppTheme_Styles;
import ClaFi.Core.Foundation;
import ClaFi.Core.Foundation.EditHistory;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.Timer;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace Themes_App
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;

    // A style's token in the theme and the name shown on the page.
    export struct StyleName
    {
        std::wstring token{};
        std::wstring displayName{};
    };

    export using StyleNames = std::vector<StyleName>;

    // What an element page holds, by the rules' places since its rows are rebuilt: the selected
    // cell where there is one, and the style's own rules whose rows are held beside it.
    export struct RuleSelection
    {
        struct Cell
        {
            std::size_t level{};  // 0 in the style's own rules, then each base up the chain
            std::size_t rule{};   // the place of the rule the cell stands in, in that style's list
            std::optional<Tag> column{}; // the cell's column, none for a row selected with no cell
        };
        std::optional<Cell> cell{};
        std::vector<std::size_t> selectedLocalRuleIndices{};
    };

    // Whether a selection put on from code takes the keyboard with it.
    export enum class TakeFocus
    {
        No, // the focus stays where it is - the page is off screen
        Yes
    };

    // What an element page calls after it has changed its style: where the edit stands, its
    // name, and what the grid held as it was made.
    export using OnRulesChanged =
        std::function<void(EditPhase, const Text& stepName, const RuleSelection& at)>;
    // The color a rule of the list is applied to, which its value ramps are drawn from.
    export using OnGetListRuleBase = std::function<RuleBase(const ColorRule&, RuleChannel)>;
    // The theme's styles in tree order.
    export using OnGetStyleNames = std::function<StyleNames()>;
    export using OnElementCommand = std::function<void()>;
    export using OnFollowElementLink = std::function<void(LinkClickEvent&)>;

    // What a page shows and what it calls, handed over whole.
    export struct PageBinding
    {
        ThemeStyles* styles{};          // the theme's styles
        std::wstring style{};           // the name of the style the page shows
        const ControlStyle* defaults{}; // what a reset puts back, null where there are none
        PaintChannels allowedOutputChannels{};        // the channels the style's rules may write
        const ThemeColors* colors{};    // what the hue editors read the palette from
        OnGetListRuleBase ruleBaseProvider{};
        OnGetStyleNames styleNamesProvider{};
        OnRulesChanged onRulesChanged{};
        OnElementCommand onAddChild{};
        OnElementCommand onDeleteStyle{};
        OnFollowElementLink onFollowElementLink{};
    };

    // The grid's columns, as their tags name them.
    enum class RuleColumn : TagValue
    {
        ApplyTo,
        Hue,
        Saturation,
        Elevation
    };

    export class ElementPage : public Panel
    {
    public:
        template<typename... Args>
        explicit ElementPage(const CreateParams&, std::wstring_view title, Args&&...);
    public:
        void bind(PageBinding);
        // Refreshes the surface pickers and lists the local and inherited rules.
        void rebuild();
        // What the grid holds selected, as an edit made on it is recorded.
        [[nodiscard]] RuleSelection selection() const;
        // Puts a selection back on the rows as they stand; a cell past them lands on the last.
        void select(const RuleSelection&, TakeFocus);
        // Whether Delete has a rule to act on: own rules held, or the cell on a rule of a base
        // that still reaches the style.
        [[nodiscard]] bool canDelete() const;
    private:
        using RuleRows = std::vector<Grids::RowContainer*>;
        struct InheritedGroup
        {
            Grids::RowExpander* expander{};
            std::size_t firstRowIndex{};
        };
        using InheritedGroups = std::vector<InheritedGroup>;
        // The row of a rule a base gives the style: the base's level in the chain, the rule's
        // place in its list, and whether a style below has dropped it.
        struct InheritedRow
        {
            std::size_t level{};
            std::size_t rule{};
            Grids::RowBase* row{};
            bool excluded{};
        };
        using InheritedRows = std::vector<InheritedRow>;
    private:
        [[nodiscard]] std::optional<std::size_t> findLocalRuleIndex(const Control& row) const;
        [[nodiscard]] const InheritedRow* findInheritedRow(const Control* row) const;
        [[nodiscard]] Grids::RowBase* findRuleRow(const RuleSelection::Cell& cell);
        // Returns null if the bound style is absent from the theme.
        [[nodiscard]] ControlStyle* findBoundStyle() const;
        // The style's own rules, and nullptr while the theme states no style of that name.
        [[nodiscard]] ColorRules* localRules() const;
        [[nodiscard]] ControlStyle& requireBoundStyle();
        void addRule();
        void deleteSelectedRulesLater();
        void deletePendingRules();
        void resetRules();
        void applyRuleRowOrder(const ItemReorderEvent& event);
        void addLocalRuleRow(std::size_t index);
        // Puts the page on its first rule while nothing is current, so a show enters it there.
        void selectFirstRule();
        void bindRuleEditors(Grids::RowContainer&);
        [[nodiscard]] bool isLocalRuleRow(const Control&) const;
        // One expander per base of the chain, the nearest first, holding the base's rules.
        void addInheritedGroups();
        void addInheritedRow(Grids::GridBase& body, const StyleChain&, std::size_t level,
            std::size_t rule);
        void excludeInheritedRule(std::size_t level, std::size_t rule);
        void restoreInheritedRule(std::size_t level, std::size_t rule);
        void buildHierarchy();
        [[nodiscard]] StyleChain derivedStyles(std::wstring_view base,
            std::wstring_view exclude = {}) const;
        template<typename Holder>
        void addDerivedRows(Holder&, std::wstring_view base);
        [[nodiscard]] static Text derivedRowText(const ControlStyle&);
        void openDerivedStyle(ClickEvent&, std::wstring_view name);
        void refreshSurfacePickers();
        void backgroundStyleChanged();
        void seedPigmentChanged();
        [[nodiscard]] Grids::Column& column(RuleColumn);
        [[nodiscard]] OnGetRuleBase makeRuleBaseProvider(std::size_t index, RuleChannel) const;
        // The words a style reads by, as the tree names it, and its token where the tree does not.
        [[nodiscard]] std::wstring_view styleDisplayName(std::wstring_view token) const;
        void writeElementLink(Text&, std::wstring_view token) const;
        // What a change to one thing of the style is called.
        [[nodiscard]] Text changeStepName(std::wstring_view propertyName) const;
        // What a change to one column of one rule is called - the rule named by its place.
        [[nodiscard]] Text ruleStepName(std::size_t index, std::wstring_view column) const;
        // A rule of a base named by its place and the base, as a drop or a restore is recorded.
        [[nodiscard]] Text inheritedRuleName(const StyleChain&, std::size_t level,
            std::size_t rule) const;
        void notifyRulesChanged(EditPhase, const Text& stepName, const RuleSelection& at);
    private:
        static constexpr float k_pagePadding = 12.0f;    // at the sides of the page's parts
        static constexpr float k_headPadding = 12.0f;    // above and below the parts
        static constexpr float k_sectionSpacing = 18.0f; // between the parts down the page
        static constexpr float k_headerSpacing = 6.0f;   // between a section's header and its body
        static constexpr float k_toolsSpacing = 4.0f;    // between a tool bar and the grid under it
        const std::wstring m_name; // what the style is called, which every step of it starts with
        PageBinding m_binding{}; // styles null until bound
        OnRuleChanged m_onRuleCellEdit; // what the cells' editors call, held by address
        UiTimer m_ruleDeletionTimer{}; // deletes on the next tick, outside the event that asked
        RuleSelection m_pendingRuleDeletion{}; // selection when Delete was pressed
        // Puts the rows in order on the next tick, outside the move that left them out of it.
        UiTimer m_rebuildTimer{};
        RuleSelection m_pendingSelection{}; // what the rows held before they were rebuilt
        RuleRows m_localRuleRows{}; // one per own rule, the header aside
        InheritedGroups m_inheritedRuleGroups{}; // level 1 first, including bases with no rules
        std::set<std::wstring> m_collapsedBaseStyles{}; // Survives a grid rebuild.
        InheritedRows m_inheritedRows{}; // Includes excluded rules.
        StyleNames m_styleNames{};
        TextItems m_backgroundItems{};
        TextItems m_pigmentItems{};
        std::vector<std::wstring> m_backgroundStyleNames{}; // Indexed by picker item.
        bool m_updatingPickers{ false }; // Ignore changes made during a refresh.

        StackPanel& m_topBar{ createTopBar<StackPanel>(
            Orientation::HorizontalWrap, Padding{ k_pagePadding, 8.0f }, Spacing{ 8.0f }
        ) };

        Label& m_title{ m_topBar.add<Label>(
            HorizontalAlign::Fill, VerticalTextAnchor::Center
        ) };

        ToolBar& m_styleTools{ m_topBar.add<ToolBar>(HorizontalAlign::Right) };

        ToolButton& m_resetButton{ m_styleTools.add<ToolButton>(
            IconSize{ 18.0f },
            ButtonLayout::IconOnly,
            OnDrawIcon{ Icons::ResetIcon::draw },
            L"Reset rules and sizes",
            NavigationReach::No
        ) };

        ToolButton& m_addChildButton{ m_styleTools.add<ToolButton>(
            IconSize{ 18.0f },
            ButtonLayout::IconOnly,
            OnDrawIcon{ Icons::PlusMark::draw },
            L"Add child element",
            NavigationReach::No
        ) };

        ToolButton& m_deleteStyleButton{ m_styleTools.add<ToolButton>(
            IconSize{ 18.0f },
            ButtonLayout::IconOnly,
            OnDrawIcon{ Icons::XMark::draw },
            L"Delete element"
        ) };

        // Both grids and the surface pickers share a scroll box.
        ScrollBoxWith<StackView>& m_pageBox{ createBody<ScrollBoxWith<StackView>>(
            HostProps{
                ScrollBars::Vertical
            },
            BodyProps{
                Orientation::Vertical,
                SelectionMode::Multi,
                // The rules grid handles drags that start on a row.
                ItemDragMode::None,
                Padding{ k_pagePadding, k_headPadding },
                Spacing{ k_sectionSpacing }
            }
        ) };

        ClaFiApps::BasesTree& m_bases{ m_pageBox.body().add<ClaFiApps::BasesTree>(
            k_titleIconSize
        ) };

        StackPanel& m_surfacePickers{ m_pageBox.body().add<StackPanel>(
            Orientation::HorizontalWrap,
            Spacing{ 12.0f }
        ) };

        StackPanel& m_backgroundRow{ m_surfacePickers.add<StackPanel>(
            Orientation::Horizontal,
            HorizontalAlign::Left,
            Elements::Field,
            Spacing{ 6.0f }
        ) };

        Label& m_backgroundLabel{ m_backgroundRow.add<Label>(
            Text{ ColoredText{ InkGrade::Muted, L"Preview surface" } },
            VerticalTextAnchor::Center
        ) };

        ComboBox& m_backgroundPicker{ m_backgroundRow.add<ComboBox>(
            m_backgroundItems,
            TooltipText{ L"Choose the surface to use as the preview background" }
        ) };

        StackPanel& m_pigmentRow{ m_surfacePickers.add<StackPanel>(
            Orientation::Horizontal,
            HorizontalAlign::Left,
            Elements::Field,
            Spacing{ 6.0f }
        ) };

        Label& m_pigmentLabel{ m_pigmentRow.add<Label>(
            Text{ ColoredText{ InkGrade::Muted, L"Seed" } },
            VerticalTextAnchor::Center
        ) };

        ComboBox& m_pigmentPicker{ m_pigmentRow.add<ComboBox>(
            m_pigmentItems
        ) };

        Expander& m_derivedSection{ m_pageBox.body().add<Expander>(
            VerticalAlign::Top,
            ExpanderViewMode::Ellipsis,
            Padding{ 0.0f },
            Spacing{ k_headerSpacing },
            HeaderText{ StyledText{ TextStyles::Heading, L"Derived types" } }
        ) };

        TreeView& m_derivedTree{ m_derivedSection.createBody<TreeView>(
            Padding{ 4.0f },
            HorizontalAlign::Left,
            FocusPolicy::Parent
        ) };

        Expander& m_rulesSection{ m_pageBox.body().add<Expander>(
            VerticalAlign::Top,
            ExpanderViewMode::Ellipsis,
            Padding{ 0.0f },
            Spacing{ k_headerSpacing },
            HeaderText{ StyledText{ TextStyles::Heading, L"Rules" } }
        ) };

        // The rules under their tool bar, the two as wide as the table.
        ToolBarBox& m_rulesBox{ m_rulesSection.createBody<ToolBarBox>(
            gridTools(),
            HorizontalAlign::Left,
            Spacing{ 0.0f, k_toolsSpacing }
        ) };

        ToolButton& m_addButton{ m_rulesBox.tools().add<ToolButton>(
            IconSize{ 18.0f },
            ButtonLayout::IconOnly,
            OnDrawIcon{ Icons::PlusMark::draw },
            L"Add rule"
        ) };

        ToolButton& m_deleteButton{ addGridDeleteButton(m_rulesBox) };

        // A row names its rule by the rule's place in the list, carried as the row's tag.
        Grids::Dt::Grid& m_grid{ m_rulesBox.createBody<Grids::Dt::Grid>(
            HorizontalAlign::Left,
            Grids::GridLines::Horizontal,
            FocusPolicy::Parent,
            ItemDragMode::ReorderSiblings,
            Grids::Dt::Columns{
                Grids::Dt::Column{ Tag{ RuleColumn::ApplyTo },
                    Text{ L"Apply to" },
                    Grids::ColumnWidthMode::FitContent
                },
                Grids::Dt::Column{ Tag{ RuleColumn::Hue },
                    Text{ InTextIcon{ 16.0f, 16.0f, Icons::HueIcon::draw }, L" Hue" }
                },
                Grids::Dt::Column{ Tag{ RuleColumn::Saturation },
                    Text{ InTextIcon{ 16.0f, 16.0f, Icons::SaturationIcon::draw },
                        L" Saturation" },
                    TextAlign::Right
                },
                Grids::Dt::Column{ Tag{ RuleColumn::Elevation },
                    Text{ InTextIcon{ 16.0f, 16.0f, Icons::LightnessIcon::draw }, L" Elevation" },
                    TextAlign::Right
                }
            },
            Grids::Dt::Header{}
        ) };

        Expander& m_sizesSection{ m_pageBox.body().add<Expander>(
            VerticalAlign::Top,
            ExpanderViewMode::Ellipsis,
            Padding{ 0.0f },
            Spacing{ k_headerSpacing },
            HeaderText{ StyledText{ TextStyles::Heading, L"Sizes" } }
        ) };

        // The style's sizes under their tool bar: a row per size, with where each one comes from.
        MetricsGrid& m_metricsGrid{ m_sizesSection.createBody<MetricsGrid>(
            HorizontalAlign::Left,
            Spacing{ 0.0f, k_toolsSpacing }
        ) };
    };


    //----------------------------------------------------------------------------


    template<typename... Args>
    ElementPage::ElementPage(const CreateParams& params, const std::wstring_view title,
        Args&&... args)
        :
        Panel{ params, std::forward<Args>(args)... },
        m_name{ title },
        m_onRuleCellEdit{ [this](const EditPhase phase, const Text& stepName) {
            notifyRulesChanged(phase, stepName, selection());
        } }
    {
        writePageTitle(m_title.text(), PageKind::Style, title);
        m_addButton.onClick(&m_grid, &Grids::GridBase::requestNewItem);
        m_grid.onNewItem(this, &ElementPage::addRule);
        m_grid.connectEvent(this, &ElementPage::applyRuleRowOrder);
        // Only local rules can move. Inherited groups stay below them.
        m_grid.onCanDragItem([this](CanDragItemEvent& event) {
            if (!isLocalRuleRow(event.item))
                event.canDrag = false;
        });
        m_pageBox.body().onCanSelectItem([this](CanSelectItemEvent& event) {
            event.canSelect = isLocalRuleRow(event.item);
        });
        m_ruleDeletionTimer.onTick(this, &ElementPage::deletePendingRules);
        m_rebuildTimer.onTick([this](TimerEvent&) {
            rebuild();
            select(m_pendingSelection, TakeFocus::Yes);
        });
        // Delete reads the held rules and the selected cell, so a move of either asks again. The
        // cell is asked on, not the page's current item: the state is read as it is told, and the
        // item moves before the cell follows it.
        m_pageBox.body().onSelectionChange(&StdActions::del, &Action::invalidateState);
        m_grid.onSelectedCellChange(&StdActions::del, &Action::invalidateState);
        // Delete is answered on the rules box, so its tool bar's button and the key in the grid
        // reach one handler, and the sizes' Delete never lands on a rule - see MetricsGrid.
        bindAction(m_rulesBox, StdActions::del, [this] {
            return canDelete();
        }, [this] {
            deleteSelectedRulesLater();
        });
        m_bases.onBaseLink([this](LinkClickEvent& event) {
            if (m_binding.onFollowElementLink)
            {
                m_binding.onFollowElementLink(event);
            }
        });

        m_resetButton.onClick(this, &ElementPage::resetRules);
        // Offered only where a reset would change something.
        m_resetButton.bindEnabled([this]() {
            const ControlStyle* stated = findBoundStyle();
            const ControlStyle* defaults = m_binding.defaults;
            return stated && (defaults
                ? stated->rules != defaults->rules
                    || stated->ruleExclusions != defaults->ruleExclusions
                    || stated->metrics != defaults->metrics
                : !stated->rules.empty() || !stated->ruleExclusions.empty()
                    || !stated->metrics.empty());
        }, StatePropagation::Stop);
        m_addChildButton.onClick([this](ClickEvent&) {
            if (m_binding.onAddChild)
                m_binding.onAddChild();
        });
        m_deleteStyleButton.bindEnabled([this]() {
            return static_cast<bool>(m_binding.onDeleteStyle);
        }, StatePropagation::Stop);
        m_deleteStyleButton.onClick([this](ClickEvent&) {
            if (m_binding.onDeleteStyle)
            {
                m_binding.onDeleteStyle();
            }
        });
        m_backgroundPicker.onSelectionChange(this, &ElementPage::backgroundStyleChanged);
        m_pigmentPicker.onSelectionChange(this, &ElementPage::seedPigmentChanged);
        // A show enters the page in its body, past the title and its tools; the body stands on
        // its first rule, past the surface pickers - see selectFirstRule.
        setCurrentItem(m_pageBox);
    }

    template<typename Holder>
    void ElementPage::addDerivedRows(Holder& holder, const std::wstring_view base)
    {
        // Each style has one base, so a cycle can only return to the page's own style.
        for (const ControlStyle* style : derivedStyles(base, m_binding.style))
        {
            const auto open = [this, name = style->name](ClickEvent& event) {
                openDerivedStyle(event, name);
            };
            if (derivedStyles(style->name, m_binding.style).empty())
            {
                holder.addItem(derivedRowText(*style)).onClick(open);
                continue;
            }

            HeaderText header{};
            header << derivedRowText(*style);
            TreeNode& node = holder.addNode(std::move(header));
            node.header().onClick(open);
            node.header().setExpanded(false);
            node.onFetchRows([this, name = style->name](FetchRowsEvent& event) {
                addDerivedRows(event.node, name);
            });
        }
    }
}
