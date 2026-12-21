module Themes_App.MetricsGrid;

import Themes_App.Elements;

import ClaFi.Application.ThemesManager_Elements;
import ClaFi.Application.ThemesManager_Serializers;

import ClaFi.Controls.ComboBox;
import ClaFi.Controls.Grids;
import ClaFi.Controls.TextItems;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.AppTheme_Styles;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.Foundation.EditHistory;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.InkWell;
import ClaFi.Core.System.Timer;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.Core.System.Events;
import ClaFi.StdLib;

namespace Themes_App
{
    namespace
    {
        constexpr std::array k_thicknessNames = enumNames(Thickness{});
    }

    // MetricsGrid

    void MetricsGrid::bind(ThemeStyles& styles, const std::wstring_view style,
        OnGetStyleName styleName, OnMetricsChanged onMetricsChanged)
    {
        m_styles = &styles;
        m_styleToken = style;
        m_metricsRule = editorMetricsRule(appContext().elements(), style);
        m_squareMinimum = m_metricsRule == ElementMetricsRule::FixedSquare
            || m_metricsRule == ElementMetricsRule::SquareMinimum;
        m_getStyleDisplayName = std::move(styleName);
        m_onMetricsChanged = std::move(onMetricsChanged);
        refresh();
    }

    // The rows are built again rather than refreshed: which rows there are follows the chain,
    // and a base picked on the page may bring a window's shadow with it or take it away.
    void MetricsGrid::refresh()
    {
        for (Grids::RowBase* row : m_rows)
            row->deleteSelf();
        m_rows.clear();
        m_sizeRows.clear();
        m_borderThicknessPicker = nullptr;
        if (!m_styles)
        {
            return;
        }
        resolveSizes();
        addRows();
        form().invalidateAlign();
    }

    bool MetricsGrid::canClearSelectedOverride() const
    {
        const std::optional<SizeRow> row = selectedSizeRow();
        if (!row || !m_styles)
            return false;
        const MetricOrigin& source = metricOriginFor(*row);
        return source.hasStyleValue && source.inheritanceDepth == 0;
    }

    void MetricsGrid::clearSelectedOverride()
    {
        const std::optional<SizeRow> row = selectedSizeRow();
        if (!row || !canClearSelectedOverride())
            return;
        clearMetricOverride(statedMetrics(), *row);
        Text stepName{};
        stepName << L"Clear " << ColoredText{ InkWell::accentInk(), sizeRowLabel(*row) };
        stepName << L" in "
            << ColoredText{ InkWell::accentInk(), m_getStyleDisplayName(m_styleToken) };
        finishMetricEdit(stepName);
    }

    // **A size that follows from another has no row**: an indicator and a scroll button are
    // square, each sized by one number. A shadow is a window's, so its rows stand where the chain
    // reaches Any Window.
    void MetricsGrid::addRows()
    {
        addBorderRow();
        addRow(m_grid, SizeRow::Band);
        addRow(m_grid, SizeRow::Radius);
        addRow(m_grid, SizeRow::Padding);
        addRow(m_grid, SizeRow::Spacing);
        addRow(m_grid, SizeRow::MinSize);
        if (!m_squareMinimum)
            addRow(m_grid, SizeRow::PreferredSize);
        addRow(m_grid, SizeRow::RestInset);
        addRow(m_grid, SizeRow::PressInset);
        addRow(m_grid, SizeRow::GrowIn);
        if (castsShadow())
        {
            addGroup(L"Shadow", {
                SizeRow::ShadowBlur,
                SizeRow::ShadowOffset,
                SizeRow::ShadowSpread,
                SizeRow::ShadowOpacity
            });
        }
    }

    void MetricsGrid::addBorderRow()
    {
        Grids::RowContainer& row = m_grid.addControlRow(Tag{ SizeRow::Border });
        m_rows.push_back(&row);
        m_sizeRows.push_back({ .row = &row, .size = SizeRow::Border });
        connectRow(row, SizeRow::Border);
        TextItems weights{};
        for (const wchar_t* name : k_thicknessNames)
            weights.push_back(TextItem{ Text{ name } });
        m_borderThicknessPicker = &row.addControl<ComboBox>(
            m_grid.columnByTag(Tag{ SizeColumn::Value }),
            std::move(weights),
            VerticalAlign::Fill,
            makeOnEvent<ComboBox::SelectionChangeEvent>(this, &MetricsGrid::borderThicknessChanged)
        );
        const Thickness border = m_resolvedMetrics.border;
        const ScopedPushPop<bool> updatingPicker{ m_updatingBorderPicker, true };
        m_borderThicknessPicker->setSelectedItemIndex(static_cast<std::size_t>(border));
    }

    void MetricsGrid::addRow(Grids::GridBase& target, const SizeRow size)
    {
        Grids::Row& row = target.addRow(Tag{ size });
        m_rows.push_back(&row);
        m_sizeRows.push_back({ .row = &row, .size = size });
        connectRow(row, size);
    }

    void MetricsGrid::addGroup(const std::wstring_view name, const SizeRows sizes)
    {
        Grids::RowExpander& group = m_grid.addExpander();
        m_rows.push_back(&group);
        group.header().setHeaderText(Text{ name });
        for (const SizeRow size : sizes)
        {
            Grids::Row& row = group.body().addRow(Tag{ size });
            m_sizeRows.push_back({ .row = &row, .size = size });
            connectRow(row, size);
        }
    }

    void MetricsGrid::connectRow(Grids::Row& row, const SizeRow size)
    {
        row.onCellContent([this, size](Grids::CellContentEvent& event) {
            event.hasContent = hasCell(size, event.column());
            event.stopPropagation();
        });
        row.onGetCellText([this, size](Grids::GetCellTextEvent& event) {
            writeCell(event, size);
        });
        row.onGetCellEditorText([this, size](Grids::GetCellEditorTextEvent& event) {
            writeEditorText(event, size);
        });
        row.onAcceptCellText([this, size](Grids::AcceptCellTextEvent& event) {
            acceptMetricEdit(event, size);
        });
    }

    // A value the style states is written plain; one a base gives it, or nobody states, is muted,
    // and the From cell says which.
    void MetricsGrid::writeCell(Grids::GetCellTextEvent& event, const SizeRow size)
    {
        event.stopPropagation();
        Text& text = event.text();
        if (event.column().tag() == SizeColumn::Name)
        {
            text << sizeRowLabel(size);
            return;
        }
        const MetricOrigin& source = metricOriginFor(size);
        if (event.column().tag() == SizeColumn::From)
        {
            if (!source.hasStyleValue)
                text << ColoredText{ InkGrade::Muted, L"default" };
            else if (source.inheritanceDepth != 0ull)
                text << ColoredText{ InkGrade::Muted,
                    source.inheritedStyleName };
            return;
        }
        const std::optional<float> number = resolvedCellValue(size, event.column());
        if (!number)
            return;
        const bool definedHere = source.hasStyleValue && source.inheritanceDepth == 0ull;
        if (definedHere)
            text << floatToStr(*number);
        else
            text << ColoredText{ InkGrade::Muted, floatToStr(*number) };
        if (isLength(size))
            text << ColoredText{ InkGrade::Muted, L" pt" };
    }

    void MetricsGrid::writeEditorText(Grids::GetCellEditorTextEvent& event, const SizeRow size)
    {
        event.stopPropagation();
        if (const std::optional<float> number = resolvedCellValue(size, event.column()))
            event.text = Text{ floatToStr(*number) };
    }

    void MetricsGrid::acceptMetricEdit(Grids::AcceptCellTextEvent& event, const SizeRow size)
    {
        event.stopPropagation();
        const std::optional<float> number = resolvedCellValue(size, event.column());
        if (!number)
            return;
        std::wstring_view typed = event.text().plainText();
        trim(typed);
        float value = 0.0f;
        const std::wstring refusal = parseMetricValue(size, typed, value);
        if (!refusal.empty())
        {
            event.refuse(refusal);
            return;
        }
        // A typed value is this style's own even where it equals what the chain gave.
        const MetricOrigin& source = metricOriginFor(size);
        if (value == *number && source.hasStyleValue && source.inheritanceDepth == 0ull)
            return;
        setMetricValue(size, event.column(), value);
    }

    void MetricsGrid::borderThicknessChanged()
    {
        if (!m_styles || m_updatingBorderPicker)
            return;
        const Thickness thickness =
            static_cast<Thickness>(*m_borderThicknessPicker->selectedItemIndex());
        const MetricOrigin& source = metricOriginFor(SizeRow::Border);
        const bool definedHere = source.hasStyleValue && source.inheritanceDepth == 0ull;
        if (definedHere && thickness == m_resolvedMetrics.border)
            return;
        statedMetrics().border = thickness;
        sizeEdited(SizeRow::Border);
    }

    // A shadow's offset and spread may run either way; every other size counts from 0.
    std::wstring MetricsGrid::parseMetricValue(const SizeRow size, const std::wstring_view typed,
        float& value)
    {
        const auto parsed = parseNumber<float>(typed, NumberFormat::CLocale);
        if (!parsed || !std::isfinite(*parsed))
            return L"A number is expected";
        value = *parsed;
        const bool signedSize = size == SizeRow::ShadowOffset || size == SizeRow::ShadowSpread;
        if (!signedSize && value < 0.0f)
            return L"This size is a number from 0 up";
        const bool fraction = size == SizeRow::GrowIn || size == SizeRow::ShadowOpacity;
        if (fraction && value > 1.0f)
            return L"This size is a fraction, from 0 to 1";
        return {};
    }

    // A pair is stated whole: the other axis takes the value the chain gave it.
    void MetricsGrid::setMetricValue(const SizeRow size, const Grids::Column& column,
        const float value)
    {
        StatedMetrics& stated = statedMetrics();
        if (isPair(size))
        {
            FloatPoint pair = pairOf(size, m_resolvedMetrics);
            if (column.tag() == SizeColumn::Across)
                pair.x = value;
            else
                pair.y = value;
            switch (size)
            {
                case SizeRow::Padding:
                    stated.padding = Padding{ pair };
                    break;
                case SizeRow::Spacing:
                    stated.spacing = Spacing{ pair };
                    break;
                case SizeRow::MinSize:
                    stated.minSize = MinSize{ pair };
                    break;
                case SizeRow::PreferredSize:
                    stated.preferredSize = PreferredSize{ pair };
                    break;
                case SizeRow::RestInset:
                    stated.restInset = pair;
                    break;
                case SizeRow::PressInset:
                    stated.pressInset = pair;
                    break;
                case SizeRow::ShadowOffset:
                    stated.shadowOffset = pair;
                    break;
                default:
                    break;
            }
            sizeEdited(size);
            return;
        }
        switch (size)
        {
            case SizeRow::Band:
                stated.band = value;
                break;
            case SizeRow::Radius:
                stated.radius = value;
                break;
            case SizeRow::MinSize:
                stated.minSize = MinSize{ value, value }; // a square's, the height following
                break;
            case SizeRow::GrowIn:
                stated.growIn = value;
                break;
            case SizeRow::ShadowBlur:
                stated.shadowBlur = value;
                break;
            case SizeRow::ShadowSpread:
                stated.shadowSpread = value;
                break;
            case SizeRow::ShadowOpacity:
                stated.shadowOpacity = value;
                break;
            default:
                break;
        }
        sizeEdited(size);
    }

    void MetricsGrid::sizeEdited(const SizeRow size)
    {
        Text stepName{};
        stepName << ColoredText{ InkWell::accentInk(), sizeRowLabel(size) } << L" change in ";
        stepName << ColoredText{ InkWell::accentInk(), m_getStyleDisplayName(m_styleToken) };
        finishMetricEdit(stepName);
    }

    // **The rows go on the next tick.** The border's pick and a cell's editor are rows of the
    // grid, and the change arrives through them: a rebuild here would take down the control
    // that is still raising it. The style already holds the change, so the step is recorded now.
    void MetricsGrid::finishMetricEdit(const Text& stepName)
    {
        resolveSizes();
        if (m_onMetricsChanged)
            m_onMetricsChanged(EditPhase::Settled, stepName);
        m_rowToReselect = selectedSizeRow();
        m_refreshTimer.post();
    }

    void MetricsGrid::selectRow(const std::optional<SizeRow> size)
    {
        if (!size)
            return;
        for (const SizeRowEntry& entry : m_sizeRows)
        {
            if (entry.size == *size)
            {
                m_grid.selectCell(*entry.row, m_grid.descriptor().selectedColumn(),
                    ScrollIntoView::No);
                return;
            }
        }
    }

    StatedMetrics& MetricsGrid::statedMetrics()
    {
        if (ControlStyle* stated = m_styles->find(m_styleToken))
            return stated->metrics;
        return m_styles->add(ControlStyle{ .name = m_styleToken }).metrics;
    }

    std::optional<float> MetricsGrid::resolvedCellValue(const SizeRow size,
        const Grids::Column& column) const
    {
        if (!m_styles)
            return std::nullopt;
        const ControlMetrics& resolved = m_resolvedMetrics;
        if (isPair(size))
        {
            const FloatPoint pair = pairOf(size, resolved);
            if (column.tag() == SizeColumn::Across)
                return pair.x;
            if (column.tag() == SizeColumn::Down)
                return pair.y;
            return std::nullopt;
        }
        if (column.tag() != SizeColumn::Value)
            return std::nullopt;
        switch (size)
        {
            case SizeRow::Band:
                return resolved.band;
            case SizeRow::Radius:
                return resolved.radius;
            case SizeRow::MinSize:
                return resolved.minSize.x;
            case SizeRow::GrowIn:
                return resolved.surfaceGrowInScale;
            case SizeRow::ShadowBlur:
                return resolved.shadow.blur;
            case SizeRow::ShadowSpread:
                return resolved.shadow.spread;
            case SizeRow::ShadowOpacity:
                return resolved.shadow.opacity;
            case SizeRow::Border:
            case SizeRow::Padding:
            case SizeRow::Spacing:
            case SizeRow::PreferredSize:
            case SizeRow::RestInset:
            case SizeRow::PressInset:
            case SizeRow::ShadowOffset:
                break;
        }
        return std::nullopt;
    }

    FloatPoint MetricsGrid::pairOf(const SizeRow size, const ControlMetrics& resolved) const
    {
        switch (size)
        {
            case SizeRow::Padding:
                return resolved.padding;
            case SizeRow::Spacing:
                return resolved.spacing;
            case SizeRow::MinSize:
                return resolved.minSize;
            case SizeRow::PreferredSize:
                return resolved.preferredSize;
            case SizeRow::RestInset:
                return resolved.restInset;
            case SizeRow::PressInset:
                return resolved.pressInset;
            case SizeRow::ShadowOffset:
                return resolved.shadow.offset;
            case SizeRow::Border:
            case SizeRow::Band:
            case SizeRow::Radius:
            case SizeRow::GrowIn:
            case SizeRow::ShadowBlur:
            case SizeRow::ShadowSpread:
            case SizeRow::ShadowOpacity:
                break;
        }
        noReach("MetricsGrid: a size of one number has no pair");
    }

    void MetricsGrid::resolveSizes()
    {
        constexpr std::array fields{
            MetricsField::Border, MetricsField::Band, MetricsField::Radius, MetricsField::Padding,
            MetricsField::Spacing, MetricsField::MinSize, MetricsField::PreferredSize,
            MetricsField::RestInset, MetricsField::PressInset, MetricsField::GrowIn,
            MetricsField::ShadowBlur, MetricsField::ShadowOffset, MetricsField::ShadowSpread,
            MetricsField::ShadowOpacity
        };
        static_assert(fields.size() == static_cast<std::size_t>(SizeRow::ShadowOpacity) + 1);
        MetricSources sources;
        m_resolvedMetrics = resolveControlMetrics(*m_styles, m_styleToken, m_metricsRule, &sources);
        for (std::size_t index = 0; index < fields.size(); ++index)
        {
            const MetricSource& origin = sources[fields[index]];
            MetricOrigin& source = m_metricOrigins[index];
            source = { .hasStyleValue = origin.style != nullptr, .inheritanceDepth = origin.level };
            if (origin.style && origin.level != 0)
                source.inheritedStyleName = m_getStyleDisplayName(origin.style->name);
        }
    }

    const MetricsGrid::MetricOrigin& MetricsGrid::metricOriginFor(const SizeRow size) const
    {
        return m_metricOrigins[static_cast<std::size_t>(size)];
    }

    void MetricsGrid::clearMetricOverride(StatedMetrics& metrics, const SizeRow size)
    {
        switch (size)
        {
            case SizeRow::Border:
                metrics.border.reset();
                break;
            case SizeRow::Band:
                metrics.band.reset();
                break;
            case SizeRow::Radius:
                metrics.radius.reset();
                break;
            case SizeRow::Padding:
                metrics.padding.reset();
                break;
            case SizeRow::Spacing:
                metrics.spacing.reset();
                break;
            case SizeRow::MinSize:
                metrics.minSize.reset();
                break;
            case SizeRow::PreferredSize:
                metrics.preferredSize.reset();
                break;
            case SizeRow::RestInset:
                metrics.restInset.reset();
                break;
            case SizeRow::PressInset:
                metrics.pressInset.reset();
                break;
            case SizeRow::GrowIn:
                metrics.growIn.reset();
                break;
            case SizeRow::ShadowBlur:
                metrics.shadowBlur.reset();
                break;
            case SizeRow::ShadowOffset:
                metrics.shadowOffset.reset();
                break;
            case SizeRow::ShadowSpread:
                metrics.shadowSpread.reset();
                break;
            case SizeRow::ShadowOpacity:
                metrics.shadowOpacity.reset();
                break;
        }
    }

    std::wstring_view MetricsGrid::sizeRowLabel(const SizeRow size) const
    {
        switch (size)
        {
            case SizeRow::Border:
                return L"Border";
            case SizeRow::Band:
                return L"Band";
            case SizeRow::Radius:
                return L"Radius";
            case SizeRow::Padding:
                return L"Padding";
            case SizeRow::Spacing:
                return L"Spacing";
            case SizeRow::MinSize:
                return m_squareMinimum ? L"Size" : L"Minimum size";
            case SizeRow::PreferredSize:
                return L"Preferred size";
            case SizeRow::RestInset:
                return L"Rest inset";
            case SizeRow::PressInset:
                return L"Press inset";
            case SizeRow::GrowIn:
                return L"Grow-in";
            case SizeRow::ShadowBlur:
                return L"Blur";
            case SizeRow::ShadowOffset:
                return L"Offset";
            case SizeRow::ShadowSpread:
                return L"Spread";
            case SizeRow::ShadowOpacity:
                return L"Opacity";
        }
        return {};
    }

    // A group's header is a row of no size.
    std::optional<MetricsGrid::SizeRow> MetricsGrid::selectedSizeRow() const
    {
        const Control* row = m_grid.descriptor().selectedRow();
        for (const SizeRowEntry& entry : m_sizeRows)
            if (entry.row == row)
                return entry.size;
        return std::nullopt;
    }

    bool MetricsGrid::castsShadow() const
    {
        for (const ControlStyle* link : m_styles->inheritanceChain(m_styleToken))
            if (link->name == BaseElements::AnyWindow)
                return true;
        return false;
    }

    bool MetricsGrid::isPair(const SizeRow size) const
    {
        if (size == SizeRow::MinSize)
            return !m_squareMinimum;
        return size == SizeRow::Padding
            || size == SizeRow::Spacing
            || size == SizeRow::PreferredSize
            || size == SizeRow::RestInset
            || size == SizeRow::PressInset
            || size == SizeRow::ShadowOffset;
    }

    // A pair's numbers stand under Across and Down, and a single number spans the two.
    bool MetricsGrid::hasCell(const SizeRow size, const Grids::Column& column) const
    {
        if (column.tag() == SizeColumn::Name || column.tag() == SizeColumn::From)
            return true;
        if (column.tag() == SizeColumn::Value)
            return !isPair(size);
        return isPair(size);
    }

    bool MetricsGrid::isLength(const SizeRow size)
    {
        return size != SizeRow::GrowIn && size != SizeRow::ShadowOpacity;
    }
}
