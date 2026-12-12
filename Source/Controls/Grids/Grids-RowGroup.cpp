module ClaFi.Controls.Grids;

import :RowGroupBase;
import :Columns;

import ClaFi.Controls.Base.ExpanderBase;
import ClaFi.Icons.ExpanderMark;
import ClaFi.Core.AppTheme_AnimationSlots;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.TextEngine.Layout;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.System.Animation;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.Foundation;
import ClaFi.StdLib;

namespace ClaFi::Controls::Grids
{
    // RowGroupSpan

    void RowGroupSpan::setExpanded(bool value)
    {
        if (!m_mark || m_expanded == value)
            return;
        m_expanded = value;
        const float newValue = value ? 1.0f : 0.0f;
        animate(AnimationSlots::Expander, m_expandedFactor, newValue,
            [this](AnimateParams& params) {
                m_expandedFactor = params.value;
                m_mark->invalidate();
            }
        );
        ToggleExpandedEvent event{ m_expanded };
        emitEvent(event);
    }

    void RowGroupSpan::hitTest(HitTestEvent& event) const
    {
        bool own = false;
        traverseCells([&](const RowCell& cell){
            if (cell.rect.contains(event.point))
                own = true;
        });
        if (!own)
            event.zone = HitTest::Transparent;
    }

    bool RowGroupSpan::hasBlank(const Column& column) const
    {
        if (!m_mark || m_expanded)
            return false;
        // A column no row fills has no width to show a blank in, and a column a span above fills
        // has that span's cell stretched over this group.
        if (column.calculatedWidth() == 0.0f)
            return false;
        return !parentAs<RowGroup>().outerSpanFills(column);
    }

    ScaledSize RowGroupSpan::cellLead(const Column& column) const
    {
        if (!m_mark || &column != markColumn())
            return {};
        // The cell's padding stands between the mark and what the cell holds, as it stands
        // between the cell's edge and the mark.
        const ScaledSize markDimensions = m_mark->scaledSize();
        return {
            markDimensions.x + descriptor().scaledCellMetrics().padding.x,
            markDimensions.y,
        };
    }

    void RowGroupSpan::adjustChildMetrics(AdjustMetricsEvent& event) const
    {
        if (&event.control != m_mark)
        {
            RowContainer::adjustChildMetrics(event);
            return;
        }
        // The mark stands in a line of text the way a check box's mark does, and at its size.
        event.metrics = event.styleMetrics(event.indices().selectionIndicator);
    }

    void RowGroupSpan::alignContent(AlignEvent& event, ScaledPosition position,
        ScaledSize& dimensions)
    {
        RowContainer::alignContent(event, position, dimensions);
        if (!m_mark)
            return;
        const Column* column = markColumn();
        // A span that fills no cell has nowhere to put the mark, so the mark is given no room.
        if (!column)
        {
            alignControl(m_mark, event, position, {});
            return;
        }
        // Where the column puts a line of text: the cell as the walk reports it, less its lines
        // and its padding.
        FloatRect contentRect{};
        traverseCells(position, [&](const RowCell& cell){
            if (&cell.column == column)
                contentRect = cell.rect;
        });
        const ScaledCellMetrics& cellMetrics = descriptor().scaledCellMetrics();
        contentRect = descriptor().cellInnerRect(contentRect);
        contentRect.inflate(-cellMetrics.padding);
        const ScaledSize markDimensions = m_mark->scaledSize();
        const TextAnchor anchor = { column->verticalTextAnchor(), HorizontalTextAnchor::Left };
        const ScaledPosition markPosition = anchoredOrigin(contentRect, markDimensions, anchor);
        alignControl(m_mark, event, markPosition, markDimensions);
    }

    void RowGroupSpan::nestedKeyDown(KeyDownEvent& event)
    {
        const bool opens = event.key == Keys::Right && !m_expanded;
        const bool closes = event.key == Keys::Left && m_expanded;
        // Every other press, Alt held included, goes where the grid sends it: Right from an open
        // group's mark steps into its rows, which is where a tree node's Right goes too.
        if (m_mark && (opens || closes) && !event.modifiers.alt
            && descriptor().selectedRow() == this
            && descriptor().selectedColumn() == markColumn())
        {
            if (opens)
                expandIntoView();
            else
                setExpanded(false);
            event.handled = true;
            return;
        }
        RowContainer::nestedKeyDown(event);
    }

    void RowGroupSpan::nestedDoubleClick(NestedDoubleClickEvent& event)
    {
        const bool onMark = &event.clickedControl == m_mark;
        // The span takes a press only on its cells and its blanks, so no cell there is a blank.
        const bool onBlank = &event.clickedControl == this && !columnAt(event.clickPos());
        if (!onMark && !onBlank)
        {
            RowContainer::nestedDoubleClick(event);
            return;
        }
        // On the mark the first press has turned the group already. Passed on, a double click
        // would reach the grid and open an editor over the selected cell.
        toggleIntoView();
        event.stopPropagation();
    }

    // **The span and its rows come into view together**, as an expander's section does - see
    // ExpanderHeader::expandIntoView.
    void RowGroupSpan::expandIntoView()
    {
        setExpanded(true);
        parent()->scrollIntoViewOnAlign();
    }

    void RowGroupSpan::toggleIntoView()
    {
        if (m_expanded)
            setExpanded(false);
        else
            expandIntoView();
    }

    void RowGroupSpan::createMark()
    {
        m_mark = &addOwnControl<ExpanderButton>(MouseFocus::Parent); // a press on it is the row's
        m_mark->connectEvent<DrawIconEvent>([this](DrawIconEvent& event) {
            Icons::ExpanderMark::draw(event, m_expandedFactor);
        });
        m_mark->onClick([this](ClickEvent&) {
            toggleIntoView();
        });
    }

    const Column* RowGroupSpan::markColumn() const
    {
        return firstFilledColumn(descriptor().columns());
    }

    const Column* RowGroupSpan::firstFilledColumn(const ColumnCollection& columns) const
    {
        for (const Column* column : columns)
        {
            if (hasContent(*column))
                return column;
            if (const ColumnCollection* subColumns = column->subColumns())
                if (const Column* found = firstFilledColumn(*subColumns))
                    return found;
        }
        return nullptr;
    }

    // RowGroup

    void RowGroup::preCalcColumn(const FormContext& formContext, Column& column)
    {
        RowGroupBase::preCalcColumn(formContext, column);
        span().preCalcColumn(formContext, column);
    }

    // The span is asked as a row: as a RowContainer, its override is that class's own to call.
    void RowGroup::calculateCellControls(FormBase& form)
    {
        RowGroupBase::calculateCellControls(form);
        spanRow()->calculateCellControls(form);
    }

    ScaledSize RowGroup::calculateContent(AlignEvent& event)
    {
        // Closed, the group is its span alone, which is what the base makes of a hidden body.
        if (!span().expanded())
            return RowGroupBase::calculateContent(event);
        // The body alone states the group's size. The span is drawn across its rows rather
        // than above them, and alignContent stretches it to their height, so a cell of the
        // span is as tall as the body whatever that cell holds.
        ScaledSize bodyDimensions = Control::calculateColumns(event, body().controls(), false);
        // The span may not have been sectioned yet (no column with content).
        auto& spanHeights = span().calculatedHeight();
        if (spanHeights.empty())
            spanHeights.push_back(bodyDimensions.y);
        else
            spanHeights[0] = bodyDimensions.y;
        return bodyDimensions;
    }

    void RowGroup::alignContent(AlignEvent& event, ScaledPosition position, ScaledSize& dimensions)
    {
        // A group overlaps its body rather than sitting above it: the two fill disjoint
        // sets of columns, so the group's own cells merge vertically across the body.
        // The base has just stacked them, so undo the stacking here.
        RowGroupBase::alignContent(event, position, dimensions);
        // A closed group is its span alone, which the stack already is.
        if (!span().expanded())
            return;
        // Read before setControlHeight() below overwrites it.
        const float stackedSpanHeight = span().scaledHeight();
        setControlScaledTop(body(), span().top());
        setControlScaledHeight(span(), body().scaledHeight());
        dimensions.y -= stackedSpanHeight;
    }

    ChildSearch RowGroup::childSearch(const Control& child) const
    {
        if (&child == m_controls[k_body].get())
            return ChildSearch::Revealed;
        return RowGroupBase::childSearch(child);
    }

    void RowGroup::revealChild(Control&)
    {
        span().setExpanded(true);
    }

    void RowGroup::connectFolding()
    {
        span().connectEvent<ToggleExpandedEvent>([this](ToggleExpandedEvent& event) {
            m_controls[k_body]->setVisible(event.expanded());
        });
        m_controls[k_body]->setVisible(span().expanded());
    }

    bool RowGroup::outerSpanFills(const Column& column) const
    {
        // Every grid between this group and the root is the body of the row holding it, and of
        // those rows only a group answers spanRow(). The walk reads them and changes nothing.
        Control* grid = parent();
        while (grid != &descriptor().owner())
        {
            RowBase& holder = static_cast<RowBase&>(*grid->parent());
            if (RowBase* outerSpan = holder.spanRow())
            {
                // Its cell may stand in a column above this one, spanning that column's leaves.
                for (const Column* reached = &column; reached; reached = reached->parent())
                {
                    if (outerSpan->hasContent(*reached))
                        return true;
                }
            }
            grid = holder.parent();
        }
        return false;
    }

}
