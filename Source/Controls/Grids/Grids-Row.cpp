module ClaFi.Controls.Grids;

import :Row;
import :Columns;
import :Descriptor;

import ClaFi.Controls.Base.ExpanderBase;
import ClaFi.Core.Foundation;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::Controls::Grids
{
    ScaledSize Row::cellLead(const Column& column) const
    {
        if (descriptor().viewMode() != ViewMode::Tree || !column.parent())
            return {};
        // A cell spanning the first column and a cell in its leftmost subcolumn share an edge.
        const bool pastFirstColumn = column.anyInPath([](const Column& part) {
            return part.index() != 0;
        });
        if (pastFirstColumn)
            return {};
        return { TreeRows::scaledTextOffset(scaler(), treeLevel()), 0.0f };
    }

    void Row::paintSurface(PaintEvent& event)
    {
        // The base paints no rect and says why. The cells are what this row adds, and they are
        // what carries its surface - and a group's span covers its group in the columns it
        // fills, so a row's own rect would run under it in any case.
        RowBase::paintSurface(event);
        doPaintColumns(event);
    }

}
