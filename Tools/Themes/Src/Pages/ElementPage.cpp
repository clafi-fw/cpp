module Themes_App.ElementPage;

import Themes_App.ApplyToControl;
import Themes_App.Consts;
import Themes_App.HueRuleControl;
import Themes_App.MetricsGrid;
import Themes_App.PageKinds;
import Themes_App.RuleSlider;
import Themes_App.RuleText;
import Themes_App.Utils;
import Themes_App.ValueRuleControl;

import ClaFiApps.BasesTree;

import ClaFi.Application.ThemesManager_Serializers;

import ClaFi.Controls.Base.ExpanderBase;
import ClaFi.Controls.ComboBox;
import ClaFi.Controls.Expander;
import ClaFi.Controls.Grids;
import ClaFi.Controls.Label;
import ClaFi.Controls.Stack;
import ClaFi.Controls.StackView;
import ClaFi.Controls.TextItems;
import ClaFi.Controls.Tree;
import ClaFi.Icons.RowIcons;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.AppTheme_Styles;
import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.Foundation.EditHistory;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.InkWell;
import ClaFi.Core.System.Timer;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Url;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace Themes_App
{
    namespace
    {
        // What the Restore link on a dropped rule's row is written with.
        constexpr std::wstring_view k_restoreLink{ L"restore" };

        enum class RuleInclusion
        {
            Included,
            ExcludedHere,   // The user can restore the rule in this style.
            ExcludedByBase  // The row identifies the style responsible.
        };

        // A rule the style takes from a base: its words in the muted ink, struck through once a
        // style below the base has dropped it. The cells are read for measuring and painting
        // alike.
        class InheritedRuleRow : public Grids::Row
        {
        public:
            template<typename... Args>
            InheritedRuleRow(const CreateParams&, Grids::GridDescriptor&, Args&&...);
        public:
            // Takes the rule, the palette its hue is read from, and who has dropped it.
            void bind(const ColorRule&, const ThemeColors&, RuleInclusion,
                std::wstring_view excludingStyle);
        protected:
            void getCellText(const Grids::Column&, Text&) override;
            // The strike runs over the rule's words and leaves the Restore link alone.
            void paintCell(PaintEvent&, const FloatRect& cellRect, const Grids::Column&) override;
        private:
            using Lines = std::vector<Text>;
            TextRange writeCellText(const Grids::Column&, Text&) const;
            [[nodiscard]] Lines ruleLines(const Grids::Column&) const;
            [[nodiscard]] bool namesHue() const; // whether the rule's hue cell shows a blob
            // The blob and its mark, as an editor's face draws them - centered in the room a face
            // leaves beside its dropdown strip, so the blobs of a column stand in one line.
            void paintHue(PaintEvent&, const FloatRect& textBounds);
            // A line through the middle of a struck run, on whole pixels.
            static void strike(PaintEvent&, float left, float right, float y);
        private:
            const ColorRule* m_rule{};
            const ThemeColors* m_colors{};
            RuleInclusion m_inclusion{ RuleInclusion::Included };
            std::wstring m_excludingStyle{};
        };

        // InheritedRuleRow

        template<typename... Args>
        InheritedRuleRow::InheritedRuleRow(const CreateParams& params,
            Grids::GridDescriptor& descriptor, Args&&... args)
            :
            Grids::Row{ params, descriptor, std::forward<Args>(args)... }
        {
        }

        void InheritedRuleRow::bind(const ColorRule& rule, const ThemeColors& colors,
            const RuleInclusion inclusion, const std::wstring_view excludingStyle)
        {
            m_rule = &rule;
            m_colors = &colors;
            m_inclusion = inclusion;
            m_excludingStyle = excludingStyle;
            invalidate();
        }

        void InheritedRuleRow::getCellText(const Grids::Column& column, Text& text)
        {
            writeCellText(column, text);
        }

        void InheritedRuleRow::paintCell(PaintEvent& event, const FloatRect& cellRect,
            const Grids::Column& column)
        {
            const FloatRect bounds = cellTextBounds(column, cellRect);
            if (!m_rule || bounds.empty())
            {
                return;
            }
            const bool swatch = column.tag() == RuleColumn::Hue && namesHue();
            const bool strikeText = !swatch && m_inclusion != RuleInclusion::Included;
            Text text;
            TextRangeGeometry rule;
            rule.range = writeCellText(column, text);
            paintCellText(event, bounds, column, text, strikeText ? &rule : nullptr);
            if (swatch)
            {
                paintHue(event, bounds);
            }
            for (const FloatRect& rect : rule.rects)
            {
                strike(event, rect.left, rect.right, rect.centerY());
            }
        }

        TextRange InheritedRuleRow::writeCellText(const Grids::Column& column, Text& text) const
        {
            if (!m_rule)
            {
                return {};
            }
            const Lines lines = ruleLines(column);
            for (std::size_t i = 0; i != lines.size(); ++i)
            {
                if (i != 0)
                {
                    text << L'\n';
                }
                text << lines[i];
            }

            const TextRange rule = { 0, text.plainText().size() };
            if (column.tag() == RuleColumn::ApplyTo)
            {
                if (lines.size() == 1)
                {
                    text << L'\n';
                }
                if (m_inclusion == RuleInclusion::ExcludedHere)
                {
                    text << L"   " << LinkText{ std::wstring{ k_restoreLink }, L"Restore" };
                }
                else if (m_inclusion == RuleInclusion::ExcludedByBase)
                {
                    text << L"   " << ColoredText{ InkGrade::Muted,
                        StyledText{ TextStyles::SubBody, L"dropped by ", m_excludingStyle } };
                }
            }
            return rule;
        }

        InheritedRuleRow::Lines InheritedRuleRow::ruleLines(const Grids::Column& column) const
        {
            Lines result{};
            switch (column.tag().get<RuleColumn>())
            {
                case RuleColumn::ApplyTo:
                    writeApplyToChannel(result.emplace_back(), *m_rule, RuleTextStyle::Inherited);
                    if (!m_rule->atRest())
                        writeApplyToCondition(result.emplace_back(), *m_rule,
                            RuleTextStyle::Inherited);
                    break;
                case RuleColumn::Hue:
                    if (namesHue())
                        result.emplace_back() << InTextIcon{ k_blobSize, k_blobSize,
                            DrawIconFunc{} };
                    else
                        writeNoChange(result.emplace_back(), enumName(k_hueOpNames, ColorRuleHueOp::NoChange));
                    break;
                case RuleColumn::Saturation:
                    writeValueRule(result.emplace_back(), m_rule->effect.saturation,
                        RuleTextStyle::Inherited);
                    break;
                case RuleColumn::Elevation:
                    writeValueRule(result.emplace_back(), m_rule->effect.elevation,
                        RuleTextStyle::Inherited);
                    break;
            }
            return result;
        }

        bool InheritedRuleRow::namesHue() const
        {
            return hasHue(m_rule->effect.hue.operation());
        }

        void InheritedRuleRow::paintHue(PaintEvent& event, const FloatRect& textBounds)
        {
            FloatRect room = textBounds;
            room.right -= event.scaleF(DropdownWidth{}.value);
            const FloatRect blob = room.centerRect(event.scaleF(k_blobSize));
            paintHueSwatch(event, blob, hueSwatchColor(m_rule->effect.hue, *m_colors));
            drawBlobGlyph(event.controlContext(), blob, hueMark(m_rule->effect.hue.operation()));
        }

        void InheritedRuleRow::strike(PaintEvent& event, const float left, const float right,
            const float y)
        {
            const float middle = std::round(y) + 0.5f;
            event.canvas().drawLine({ left, middle }, { right, middle },
                event.textRgb(InkGrade::Muted), event.scaleF(1.0f));
        }

        // How many of a base's rules the style takes, as the base's group is headed.
        void writeRuleTally(Text& text, const std::size_t includedRuleCount, const std::size_t count)
        {
            Text tally{};
            if (includedRuleCount != count)
                tally << includedRuleCount << L" of ";
            tally << count << (count == 1ull ? L" rule" : L" rules");
            text << L"  ";
            text << StyledText{ TextStyles::SubBody, ColoredText{ InkGrade::Muted, tally } };
        }
    }

    // ElementPage

    void ElementPage::bind(PageBinding binding)
    {
        m_binding = std::move(binding);
        m_deleteStyleButton.invalidateState();
        if (m_binding.styles)
        {
            m_styleNames = m_binding.styleNamesProvider
                ? m_binding.styleNamesProvider() : StyleNames{};
            buildHierarchy();
            m_metricsGrid.bind(*m_binding.styles, m_binding.style,
                [this](const std::wstring_view token) {
                    return styleDisplayName(token);
                },
                [this](const EditPhase phase, const Text& stepName) {
                    notifyRulesChanged(phase, stepName, selection());
                });
        }
        rebuild();
    }

    // Structural edits replace the pages. Rule edits preserve the open branches.
    void ElementPage::rebuild()
    {
        for (Grids::RowContainer* row : m_localRuleRows)
            row->deleteSelf();
        m_localRuleRows.clear();
        for (const InheritedGroup& group : m_inheritedRuleGroups)
            group.expander->deleteSelf();
        m_inheritedRuleGroups.clear();
        m_inheritedRows.clear();
        if (!m_binding.styles)
            return;
        refreshSurfacePickers();
        if (const ColorRules* list = localRules())
        {
            for (std::size_t i = 0ull; i != list->size(); ++i)
                addLocalRuleRow(i);
        }
        addInheritedGroups();
        m_metricsGrid.refresh();
        selectFirstRule();
        m_resetButton.invalidateState();
        form().invalidateAlign();
    }

    std::optional<std::size_t> ElementPage::findLocalRuleIndex(const Control& row) const
    {
        const std::size_t index = row.tag<std::size_t>();
        if (index < m_localRuleRows.size() && m_localRuleRows[index] == &row)
            return index;
        return std::nullopt;
    }

    const ElementPage::InheritedRow* ElementPage::findInheritedRow(const Control* row) const
    {
        if (!row)
            return nullptr;
        const std::size_t index = row->tag<std::size_t>();
        if (index >= m_inheritedRows.size() || m_inheritedRows[index].row != row)
            return nullptr;
        return &m_inheritedRows[index];
    }

    Grids::RowBase* ElementPage::findRuleRow(const RuleSelection::Cell& cell)
    {
        if (cell.level == 0ull)
            return cell.rule < m_localRuleRows.size() ? m_localRuleRows[cell.rule] : nullptr;
        if (cell.level > m_inheritedRuleGroups.size())
            return nullptr;
        const std::size_t first = m_inheritedRuleGroups[cell.level - 1].firstRowIndex;
        const std::size_t end = cell.level < m_inheritedRuleGroups.size()
            ? m_inheritedRuleGroups[cell.level].firstRowIndex
            : m_inheritedRows.size();
        if (cell.rule >= end - first)
            return nullptr;
        return m_inheritedRows[first + cell.rule].row;
    }

    RuleSelection ElementPage::selection() const
    {
        RuleSelection result{};
        const Grids::GridDescriptor& descriptor = m_grid.descriptor();
        if (const Control* row = descriptor.selectedRow())
        {
            if (const std::optional<std::size_t> index = findLocalRuleIndex(*row))
            {
                result.cell = RuleSelection::Cell{ .rule = *index };
            }
            else if (const InheritedRow* inherited = findInheritedRow(row))
            {
                result.cell = RuleSelection::Cell{
                    .level = inherited->level,
                    .rule = inherited->rule
                };
            }
            if (result.cell)
            {
                if (const Grids::Column* column = descriptor.selectedColumn())
                    result.cell->column = column->tag();
            }
        }
        for (const Control* row : m_pageBox.body().selection())
            result.selectedLocalRuleIndices.push_back(row->tag<std::size_t>());
        return result;
    }

    // The cell first and the held set last: a focus arriving on a row the set does not hold reads
    // as a pick, and a pick replaces the set. A cell past the rows - its rule undone or deleted -
    // lands on the last of them, so the keyboard stays in the grid.
    void ElementPage::select(const RuleSelection& at, const TakeFocus takeFocus)
    {
        if (at.cell)
        {
            Grids::RowBase* row = findRuleRow(*at.cell);
            if (!row && !m_localRuleRows.empty())
                row = m_localRuleRows.back();
            if (row)
            {
                const Grids::Column* column = at.cell->column
                    ? m_grid.findColumnByTag(*at.cell->column)
                    : nullptr;
                m_grid.selectCell(*row, column,
                    takeFocus == TakeFocus::Yes ? ScrollIntoView::Yes : ScrollIntoView::No);
                if (takeFocus == TakeFocus::Yes)
                    row->setFocus();
            }
        }
        std::vector<Control*> held{};
        for (const std::size_t index : at.selectedLocalRuleIndices)
            if (index < m_localRuleRows.size())
                held.push_back(m_localRuleRows[index]);
        m_pageBox.body().setSelection(held);
    }

    bool ElementPage::canDelete() const
    {
        if (!m_pageBox.body().selection().empty())
            return true;
        const InheritedRow* inherited = findInheritedRow(m_grid.descriptor().selectedRow());
        return inherited && !inherited->excluded;
    }

    ControlStyle* ElementPage::findBoundStyle() const
    {
        return m_binding.styles ? m_binding.styles->find(m_binding.style) : nullptr;
    }

    ColorRules* ElementPage::localRules() const
    {
        ControlStyle* stated = findBoundStyle();
        return stated ? &stated->rules : nullptr;
    }

    ControlStyle& ElementPage::requireBoundStyle()
    {
        if (ControlStyle* stated = findBoundStyle())
            return *stated;
        noReach("the element page must be bound to a style in the theme");
    }

    void ElementPage::addRule()
    {
        const PaintChannel output = m_binding.allowedOutputChannels.empty()
            ? PaintChannel::Surface
            : m_binding.allowedOutputChannels.front();
        ColorRules& list = requireBoundStyle().rules;
        list.push_back(ColorRule{ .output = output });
        // Appending may move the list, and the hue and value editors hold their rules by address.
        for (Grids::RowContainer* row : m_localRuleRows)
            bindRuleEditors(*row);
        const std::size_t index = list.size() - 1ull;
        addLocalRuleRow(index);
        Text stepName{};
        stepName << L"Add " << ColoredText{ InkWell::accentInk(), L"rule ", list.size() };
        stepName << L" to " << ColoredText{ InkWell::accentInk(), m_name };
        // Made on the new rule, whose leading cell the grid is about to select.
        notifyRulesChanged(EditPhase::Settled, stepName, RuleSelection{
            .cell = RuleSelection::Cell{ .rule = index, .column = Tag{ RuleColumn::ApplyTo } },
            .selectedLocalRuleIndices = { index }
        });
    }

    // The Delete key arrives through the grid, whose rows the deletion takes down, so the rules
    // go on the next tick. A second request before it is not taken: the places the first one
    // names have not moved yet.
    void ElementPage::queueRuleDeletion()
    {
        if (m_pendingRuleDeletion.cell || !m_pendingRuleDeletion.selectedLocalRuleIndices.empty())
            return;
        if (!canDelete())
            return;
        m_pendingRuleDeletion = selection();
        m_ruleDeletionTimer.post();
    }

    // Own rules held go, from the last place to the first, so each erase leaves the places still
    // to go where they were. With none held, the cell on a base's rule drops that rule. The step
    // is made on what Delete was asked on, which undo puts back held. The cell keeps its place,
    // on the row that took it - the places it held are other rules' now, so none is held again.
    void ElementPage::deletePendingRules()
    {
        RuleSelection at{};
        std::swap(at, m_pendingRuleDeletion);
        if (at.selectedLocalRuleIndices.empty())
        {
            if (at.cell && at.cell->level != 0ull)
                excludeInheritedRule(at.cell->level, at.cell->rule);
            return;
        }
        std::ranges::sort(at.selectedLocalRuleIndices, std::ranges::greater{});
        ColorRules& list = *localRules();
        for (const std::size_t index : at.selectedLocalRuleIndices)
            list.erase(list.begin() + static_cast<std::ptrdiff_t>(index));
        Text rules{};
        if (at.selectedLocalRuleIndices.size() == 1ull)
            rules << L"rule " << (at.selectedLocalRuleIndices.front() + 1);
        else
            rules << at.selectedLocalRuleIndices.size() << L" rules";
        Text stepName{};
        stepName << L"Delete " << ColoredText{ InkWell::accentInk(), rules };
        stepName << L" from " << ColoredText{ InkWell::accentInk(), m_name };
        rebuild();
        select(RuleSelection{ .cell = at.cell }, TakeFocus::Yes);
        notifyRulesChanged(EditPhase::Settled, stepName, at);
    }

    void ElementPage::resetRules()
    {
        const RuleSelection at = selection();
        ControlStyle& stated = requireBoundStyle();
        if (m_binding.defaults)
        {
            stated.rules = m_binding.defaults->rules;
            stated.ruleExclusions = m_binding.defaults->ruleExclusions;
            stated.metrics = m_binding.defaults->metrics;
        }
        else
        {
            stated.rules.clear();
            stated.ruleExclusions.clear();
            stated.metrics = {};
        }
        rebuild();
        select(RuleSelection{ .cell = at.cell }, TakeFocus::Yes);
        Text stepName{};
        stepName << L"Reset " << ColoredText{ InkWell::accentInk(), m_name } << L" to defaults";
        notifyRulesChanged(EditPhase::Settled, stepName, at);
    }

    // **The rows stand in their new order and the rules follow them.** Each row's tag still names
    // the rule it was built for, so the list is read off the rows and the tags restated as the
    // places the rules stand at now. The step is made on the rows as they stand. A row can land
    // among a base's groups, so the rows are built again in order on the next tick.
    void ElementPage::applyRuleRowOrder(const ItemReorderEvent& event)
    {
        ColorRules& list = *localRules();
        ColorRules moved{};
        moved.reserve(list.size());
        RuleRows rows{};
        rows.reserve(m_localRuleRows.size());
        for (ControlPtr& control : m_grid.controls())
        {
            if (const std::optional<std::size_t> index = findLocalRuleIndex(*control))
            {
                moved.push_back(list[*index]);
                rows.push_back(m_localRuleRows[*index]);
            }
        }
        list = std::move(moved);
        m_localRuleRows = std::move(rows);
        for (std::size_t i = 0ull; i != m_localRuleRows.size(); ++i)
        {
            m_localRuleRows[i]->setTag(Tag{ i });
            bindRuleEditors(*m_localRuleRows[i]);
        }
        Text movedRules{};
        if (event.items.size() == 1ull)
        {
            // The place is read off the rows: the grid counts its header among its children.
            const std::size_t place = findLocalRuleIndex(*event.items.front())
                .value_or(m_localRuleRows.size());
            movedRules << L"rule " << (place + 1);
        }
        else
            movedRules << event.items.size() << L" rules";
        Text stepName{};
        stepName << L"Move " << ColoredText{ InkWell::accentInk(), movedRules };
        stepName << L" in " << ColoredText{ InkWell::accentInk(), m_name };
        m_pendingSelection = selection();
        notifyRulesChanged(EditPhase::Settled, stepName, m_pendingSelection);
        m_rebuildTimer.post();
    }

    // Every cell of a rule's row holds its editor. The row goes after the own rows before it and
    // ahead of the groups of the bases; the header stands first among the grid's children.
    void ElementPage::addLocalRuleRow(const std::size_t index)
    {
        Grids::RowContainer& row = m_grid.addControlRow(Tag{ index });
        const ControlSpan rows = m_grid.controls();
        if (moveToPosition(rows.end() - 1, rows.begin() + m_localRuleRows.size() + 1))
            m_grid.invalidateFormAlign();
        const ControlMetrics& item = styleMetrics(indices().listItem);
        const Padding padding = item.padding;
        const Spacing spacing = item.spacing;
        row.addControl<ApplyToControl>(
            column(RuleColumn::ApplyTo),
            padding,
            spacing,
            VerticalAlign::Fill
        );
        row.addControl<HueRuleControl>(
            column(RuleColumn::Hue),
            padding,
            spacing,
            VerticalAlign::Fill
        );
        row.addControl<ValueRuleControl>(
            column(RuleColumn::Saturation),
            padding,
            spacing,
            VerticalAlign::Fill,
            HorizontalTextAnchor::Right
        );
        row.addControl<ValueRuleControl>(
            column(RuleColumn::Elevation),
            padding,
            spacing,
            VerticalAlign::Fill,
            HorizontalTextAnchor::Right
        );
        bindRuleEditors(row);
        m_localRuleRows.push_back(&row);
    }

    // The first of the style's own rules, else the first its chain gives it, at its leading cell.
    // The focus stays where it is; a rebuild under a selection puts that selection back after this.
    void ElementPage::selectFirstRule()
    {
        if (m_pageBox.body().currentItem())
            return;
        Grids::RowBase* row = nullptr;
        if (!m_localRuleRows.empty())
            row = m_localRuleRows.front();
        else if (!m_inheritedRows.empty())
            row = m_inheritedRows.front().row;
        if (row)
            m_grid.selectCell(*row, &column(RuleColumn::ApplyTo));
    }

    // A rule here is a change to a color, so No change and every operation are offered on every
    // row.
    void ElementPage::bindRuleEditors(Grids::RowContainer& row)
    {
        const std::size_t index = row.tag<std::size_t>();
        ColorRules& list = *localRules();
        ColorEffect& effect = list[index].effect;
        row.controlAtColumnAs<ApplyToControl>(column(RuleColumn::ApplyTo))
            .bind(list, index, m_binding.allowedOutputChannels, m_onRuleCellEdit,
                ruleStepName(index, L"Apply to"));
        row.controlAtColumnAs<HueRuleControl>(column(RuleColumn::Hue))
            .bind(effect.hue, *m_binding.colors, m_onRuleCellEdit, true,
                ruleStepName(index, L"Hue"));
        row.controlAtColumnAs<ValueRuleControl>(column(RuleColumn::Saturation)).bind(
            effect.saturation,
            RuleChannel::Saturation,
            makeRuleBaseProvider(index, RuleChannel::Saturation),
            m_onRuleCellEdit,
            ValueRuleOperations::Any,
            ruleStepName(index, L"Saturation")
        );
        row.controlAtColumnAs<ValueRuleControl>(column(RuleColumn::Elevation)).bind(
            effect.elevation,
            RuleChannel::Elevation,
            makeRuleBaseProvider(index, RuleChannel::Elevation),
            m_onRuleCellEdit,
            ValueRuleOperations::Any,
            ruleStepName(index, L"Elevation")
        );
    }

    bool ElementPage::isLocalRuleRow(const Control& row) const
    {
        return findLocalRuleIndex(row).has_value();
    }

    // The chain is walked from the style's own base up, so the nearest base's group stands
    // first, headed by the base's name and how many of its rules reach the style.
    void ElementPage::addInheritedGroups()
    {
        const StyleChain chain = m_binding.styles->inheritanceChain(m_binding.style);
        for (std::size_t level = 1ull; level < chain.size(); ++level)
        {
            const ControlStyle& base = *chain[level];
            std::size_t includedRuleCount = 0ull;
            for (const ColorRule& rule : base.rules)
                if (!ThemeStyles::ruleExclusionLevel(chain, level, rule))
                    ++includedRuleCount;
            Text header{ ColoredText{ InkGrade::Muted, L"from " } };
            writeElementLink(header, base.name);
            writeRuleTally(header, includedRuleCount, base.rules.size());
            Grids::RowExpander& group = m_grid.addExpander();
            group.header().setHeaderText(header);
            if (m_binding.onFollowElementLink)
            {
                group.header().onLinkClick(m_binding.onFollowElementLink);
            }
            m_inheritedRuleGroups.push_back({
                .expander = &group,
                .firstRowIndex = m_inheritedRows.size()
            });
            for (std::size_t rule = 0ull; rule != base.rules.size(); ++rule)
                addInheritedRow(group.body(), chain, level, rule);
            // Shut again where the user shut it, before the toggles are listened to.
            if (m_collapsedBaseStyles.contains(base.name))
                group.header().setExpanded(false);
            group.header().onToggleExpanded(
                [this, name = base.name](ToggleExpandedEvent& event) {
                    if (event.expanded())
                        m_collapsedBaseStyles.erase(name);
                    else
                        m_collapsedBaseStyles.insert(name);
                });
        }
    }

    void ElementPage::addInheritedRow(Grids::GridBase& body, const StyleChain& chain,
        const std::size_t level, const std::size_t rule)
    {
        const ColorRule& inherited = chain[level]->rules[rule];
        const auto exclusionLevel = ThemeStyles::ruleExclusionLevel(chain, level, inherited);
        RuleInclusion state = RuleInclusion::Included;
        std::wstring_view excludingStyle{};
        if (exclusionLevel)
        {
            state = *exclusionLevel == 0ull
                ? RuleInclusion::ExcludedHere : RuleInclusion::ExcludedByBase;
            excludingStyle = styleDisplayName(chain[*exclusionLevel]->name);
        }
        InheritedRuleRow& row = body.add<InheritedRuleRow>(Tag{ m_inheritedRows.size() });
        row.bind(inherited, *m_binding.colors, state, excludingStyle);
        row.onLinkClick([this, level, rule](Grids::CellLinkClickEvent& event) {
            if (event.target == k_restoreLink)
            {
                event.stopPropagation();
                restoreInheritedRule(level, rule);
            }
        });
        m_inheritedRows.push_back(InheritedRow{
            .level = level,
            .rule = rule,
            .row = &row,
            .excluded = exclusionLevel.has_value()
        });
    }

    // Store the selector so every matching inherited rule is excluded.
    void ElementPage::excludeInheritedRule(const std::size_t level, const std::size_t rule)
    {
        const StyleChain chain = m_binding.styles->inheritanceChain(m_binding.style);
        if (level >= chain.size() || rule >= chain[level]->rules.size())
            return;
        const ColorRule& excludedRule = chain[level]->rules[rule];
        const RuleSelector selector{
            .inputs = excludedRule.inputs,
            .andInputs = excludedRule.andInputs,
            .output = excludedRule.output
        };
        RuleSelectors& list = requireBoundStyle().ruleExclusions;
        if (std::ranges::find(list, selector) != list.end())
            return;
        list.push_back(selector);
        Text stepName{};
        stepName << L"Drop " << inheritedRuleName(chain, level, rule);
        stepName << L" from " << ColoredText{ InkWell::accentInk(), m_name };
        // The dropped rule's row stays, struck through, and the cell stays on it.
        const RuleSelection at = selection();
        rebuild();
        select(at, TakeFocus::Yes);
        notifyRulesChanged(EditPhase::Settled, stepName, at);
    }

    // Asked by the Restore link on the row, so the row is where the step is made - and the rows
    // are built again on the next tick, outside the click the row is answering.
    void ElementPage::restoreInheritedRule(const std::size_t level, const std::size_t rule)
    {
        const StyleChain chain = m_binding.styles->inheritanceChain(m_binding.style);
        if (level >= chain.size() || rule >= chain[level]->rules.size())
            return;
        const ColorRule& restored = chain[level]->rules[rule];
        RuleSelectors& list = requireBoundStyle().ruleExclusions;
        const std::size_t before = list.size();
        std::erase_if(list, [&restored](const RuleSelector& selector) {
            return selector.matches(restored);
        });
        if (list.size() == before)
            return;
        Text stepName{};
        stepName << L"Restore " << inheritedRuleName(chain, level, rule);
        stepName << L" to " << ColoredText{ InkWell::accentInk(), m_name };
        m_pendingSelection = RuleSelection{
            .cell = RuleSelection::Cell{ .level = level, .rule = rule }
        };
        notifyRulesChanged(EditPhase::Settled, stepName, m_pendingSelection);
        m_rebuildTimer.post();
    }

    void ElementPage::buildHierarchy()
    {
        ClaFiApps::BaseNodes bases{};
        ClaFiApps::BaseNodes* next = &bases;
        const StyleChain chain = m_binding.styles->inheritanceChain(m_binding.style);
        for (const ControlStyle* child : chain)
        {
            if (child->baseStyle.empty())
                break;
            // Keep a missing base visible. A repeated base ends a cycle in a loaded theme.
            if (child == chain.back() && m_binding.styles->find(child->baseStyle))
                break;
            ClaFiApps::BaseNode& base = next->emplace_back();
            writeElementLink(base.text, child->baseStyle);
            for (const ControlStyle* style : derivedStyles(child->baseStyle))
            {
                base.derived.push_back({
                    .name = style->name,
                    .target = Url{ {}, style->name }.str(),
                    .drawIcon = [](DrawIconEvent& event) {
                        drawPageIcon(event, PageKind::Style);
                    },
                    .current = style == child
                });
            }
            next = &base.bases;
        }
        m_bases.setVisible(!bases.empty());
        m_bases.setBases(std::move(bases));

        m_derivedTree.clearControls();
        addDerivedRows(m_derivedTree, m_binding.style);
        m_derivedSection.setVisible(m_derivedTree.hasControls());
    }

    StyleChain ElementPage::derivedStyles(const std::wstring_view base,
        const std::wstring_view exclude) const
    {
        StyleChain result{};
        for (const ControlStyle& style : m_binding.styles->list)
        {
            if (style.baseStyle != base || style.name.empty() || style.name == exclude)
                continue;
            // For duplicate names, use the same style as inheritanceChain.
            if (m_binding.styles->find(style.name) == &style)
                result.push_back(&style);
        }
        return result;
    }

    Text ElementPage::derivedRowText(const ControlStyle& style)
    {
        return Text{
            pageIcon(PageKind::Style, Icons::RowIcons::Size),
            Space{ Icons::RowIcons::Gap },
            style.name
        };
    }

    void ElementPage::openDerivedStyle(ClickEvent& event, const std::wstring_view name)
    {
        if (m_binding.onFollowElementLink)
        {
            LinkClickEvent link{ *event.control, Url{ {}, name }.str(), event.stamp };
            m_binding.onFollowElementLink(link);
        }
    }

    void ElementPage::refreshSurfacePickers()
    {
        const ControlStyle* stated = findBoundStyle();
        {
            const ScopedPushPop<bool> updatingPickers{ m_updatingPickers, true };
            m_backgroundItems.clear();
            m_backgroundStyleNames.clear();
            m_backgroundItems.push_back(TextItem{ PlaceholderText{ L"none" } });
            m_backgroundStyleNames.emplace_back();
            for (const StyleName& name : m_styleNames)
            {
                if (name.token == m_binding.style)
                    continue;
                const StyleChain chain = m_binding.styles->backgroundChain(name.token);
                if (std::ranges::find(chain, m_binding.style, &ControlStyle::name) == chain.end())
                {
                    m_backgroundItems.push_back(TextItem{ Text{ name.displayName } });
                    m_backgroundStyleNames.push_back(name.token);
                }
            }
            if (m_pigmentItems.empty())
            {
                m_pigmentItems.push_back(TextItem{ PlaceholderText{ L"none" } });
                for (const std::wstring_view pigment : k_pigmentKeys)
                    m_pigmentItems.push_back(TextItem{ Text{ pigment } });
            }
            const std::wstring backgroundStyle = stated ? stated->backgroundStyle : std::wstring{};
            const auto backgroundItem = std::ranges::find(m_backgroundStyleNames, backgroundStyle);
            m_backgroundPicker.setSelectedItemIndex(backgroundItem == m_backgroundStyleNames.end()
                ? 0ull
                : static_cast<std::size_t>(backgroundItem - m_backgroundStyleNames.begin()));
            m_pigmentPicker.setSelectedItemIndex(stated && stated->seedPigment
                ? static_cast<std::size_t>(*stated->seedPigment) + 1ull
                : 0ull);
        }
        // A list is measured as its widest face, and the lists have changed under the faces.
        for (ComboBox* pick : { &m_backgroundPicker, &m_pigmentPicker })
            pick->invalidateFormAlign();
    }

    void ElementPage::backgroundStyleChanged()
    {
        if (m_updatingPickers || !m_backgroundPicker.selectedItemIndex())
            return;
        const std::wstring& selectedStyle =
            m_backgroundStyleNames[*m_backgroundPicker.selectedItemIndex()];
        ControlStyle& stated = requireBoundStyle();
        if (stated.backgroundStyle == selectedStyle)
            return;
        stated.backgroundStyle = selectedStyle;
        notifyRulesChanged(EditPhase::Settled, changeStepName(L"Preview surface"), selection());
    }

    void ElementPage::seedPigmentChanged()
    {
        if (m_updatingPickers || !m_pigmentPicker.selectedItemIndex())
            return;
        const std::size_t itemIndex = *m_pigmentPicker.selectedItemIndex();
        const OptionalPigment selectedPigment = itemIndex == 0ull
            ? OptionalPigment{}
            : OptionalPigment{ static_cast<Pigment>(itemIndex - 1ull) };
        ControlStyle& stated = requireBoundStyle();
        if (stated.seedPigment == selectedPigment)
            return;
        stated.seedPigment = selectedPigment;
        notifyRulesChanged(EditPhase::Settled, changeStepName(L"Seed"), selection());
    }

    Grids::Column& ElementPage::column(const RuleColumn tag)
    {
        return m_grid.columnByTag(Tag{ tag });
    }

    OnGetRuleBase ElementPage::makeRuleBaseProvider(const std::size_t index,
        const RuleChannel channel) const
    {
        if (!m_binding.ruleBaseProvider)
            return {};
        return [this, index, channel]() {
            return m_binding.ruleBaseProvider((*localRules())[index], channel);
        };
    }

    std::wstring_view ElementPage::styleDisplayName(const std::wstring_view token) const
    {
        for (const StyleName& name : m_styleNames)
            if (name.token == token)
                return name.displayName;
        return token;
    }

    void ElementPage::writeElementLink(Text& text, const std::wstring_view token) const
    {
        const auto found = std::ranges::find(m_styleNames, token, &StyleName::token);
        if (found == m_styleNames.end())
        {
            text << token;
            return;
        }
        const Url target{ {}, token };
        text << LinkText{ target.str(), found->displayName };
    }

    Text ElementPage::changeStepName(const std::wstring_view propertyName) const
    {
        Text result{};
        result << ColoredText{ InkWell::accentInk(), propertyName } << L" change in ";
        result << ColoredText{ InkWell::accentInk(), m_name };
        return result;
    }

    // Places count from one, as a person reads the rows.
    Text ElementPage::ruleStepName(const std::size_t index, const std::wstring_view column) const
    {
        Text result{};
        result << ColoredText{ InkWell::accentInk(), column } << L" change in ";
        result << ColoredText{ InkWell::accentInk(), m_name, L", rule ", index + 1 };
        return result;
    }

    Text ElementPage::inheritedRuleName(const StyleChain& chain, const std::size_t level,
        const std::size_t rule) const
    {
        Text result{};
        result << ColoredText{ InkWell::accentInk(), L"rule ", rule + 1 };
        result << L" of "
            << ColoredText{ InkWell::accentInk(), styleDisplayName(chain[level]->name) };
        return result;
    }

    // An edit can change how wide a cell's text is, and the columns are fitted to their cells.
    void ElementPage::notifyRulesChanged(const EditPhase phase, const Text& stepName,
        const RuleSelection& at)
    {
        m_resetButton.invalidateState();
        form().invalidateAlign();
        if (m_binding.onRulesChanged)
            m_binding.onRulesChanged(phase, stepName, at);
    }
}
