module;
#include "../Y-Core/System/EventBindings.h"
export module ClaFi.Controls.Grids :Grid;

// Partitions are not visible to one another - each one imports what it names.
// These came free while this file was the primary interface and did the
// `export import :X;` for the whole module; as a partition it must ask.
import :Cell;
import :Columns;
import :Descriptor;
import :GridBase;
import :RowBase;
import :GridHeader;

import ClaFi.Controls.Base.StackBase;
import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::Controls::Grids
{
    // A grid of rows sectioned by shared columns, with the cell walk and the editing a user sees.
    export class Grid : public GridBase
    {
        friend RowBase;
        friend GridHeader;
    public:
        template<typename... Args>
        Grid(const CreateParams& params, Args&&... args);
        ~Grid() override;
    public:
        EventConnection onCellContent(auto&& callback) {
            return connectEvent<CellContentEvent>(std::forward<decltype(callback)>(callback));
        }
        EventConnection onGetCellText(auto&& callback) {
            return connectEvent<GetCellTextEvent>(std::forward<decltype(callback)>(callback));
        }
        EventConnection onAcceptCellText(auto&& callback) {
            return connectEvent<AcceptCellTextEvent>(std::forward<decltype(callback)>(callback));
        }
    protected:
        // Cell Content
        virtual void hasCellContent(CellContentEvent&) const;
        virtual void getCellText(GetCellTextEvent&);
        virtual void acceptCellText(AcceptCellTextEvent&);
        virtual void getCellTooltip(GetCellTooltipEvent&);
        virtual void getCellEditorText(GetCellEditorTextEvent&);
        virtual void cellLinkClick(CellLinkClickEvent&);
        virtual void getLinkTooltip(GetCellLinkTooltipEvent&);
        virtual void cellLinkContextPopup(CellLinkContextPopupEvent&);
        virtual void getHeaderCellText(const Cell&, Text&);
        //
        void styleMetricsChanged() override;
        void calculateChildren(FormBase&) override;
        ScaledSize calculateContent(AlignEvent&) override;
        void alignContent(AlignEvent&, ScaledPosition, ScaledSize&) override;
        void paintChildren(PaintEvent&) override;
        // Expand all, Collapse all and Collapse others, where the grid holds an expander row.
        void nestedContextPopup(ContextPopupEvent&) override;
    private:
        void connectActions();
        void expandAll();
        void collapseAll();
        // Opens the expander rows the menu's control stands in, and closes every other.
        void collapseOthers();
        [[nodiscard]] bool holdsExpander();
        [[nodiscard]] bool hasExpander(bool expanded);
        // Brings the menu's control back into view, or the outermost expander folded over it.
        void showMenuControl();
    private:
        GridDescriptor m_descriptor;
        float m_calculateLimit{ k_maxFloat };
        Control* m_menuControl{ nullptr };   // what the expander menu is up on; null while none is
        Action m_expandAll{ Text{ L"Expand all" } };
        Action m_collapseAll{ Text{ L"Collapse all" } };
        Action m_collapseOthers{ Text{ L"Collapse others" } };
    };


    //-------------------------------------------------------------------------


    template <typename ... Args>
    Grid::Grid(const CreateParams& params, Args&&... args)
        :
        GridBase{
            params,
            m_descriptor,
            OptionalUiElement{ params.appContext().elements().indexOf(Elements::Grid) },
            FocusScope::Yes,
            NavigationReach::Yes,
            MouseFocus::Self,
            std::forward<Args>(args)...
        },
        m_descriptor{ *this,
            READ_PROPERTY(ViewMode, ViewMode::Sheet), // how the grid lays its rows out
            READ_PROPERTY(GridLines, GridLines::Both) } // which of the grid's inner lines are drawn
    {
        connectActions();
    }


    //-------------------------------------------------------------------------


    // Grid

    void Grid::hasCellContent(CellContentEvent& event) const
    {
        emitEvent(event);
    }

    void Grid::getCellText(GetCellTextEvent& event)
    {
        emitEvent(event);
    }

    void Grid::acceptCellText(AcceptCellTextEvent& event)
    {
        emitEvent(event);
    }

    void Grid::getCellTooltip(GetCellTooltipEvent& event)
    {
        emitEvent(event);
    }

    void Grid::getCellEditorText(GetCellEditorTextEvent& event)
    {
        emitEvent(event);
    }

    void Grid::cellLinkClick(CellLinkClickEvent& event)
    {
        emitEvent(event);
    }

    void Grid::getLinkTooltip(GetCellLinkTooltipEvent& event)
    {
        emitEvent(event);
    }

    void Grid::cellLinkContextPopup(CellLinkContextPopupEvent& event)
    {
        emitEvent(event);
    }

    void Grid::getHeaderCellText(const Cell& cell, Text& text)
    {
        GridHeader::defaultGetCellText(cell, text);
    }

    // A measurement answers the width the cells need as they stand, so the controls in them are
    // measured before the columns read them; the align pass after it reads what this pass measured.
    void Grid::calculateChildren(FormBase& form)
    {
        if (m_calculateLimit == k_maxFloat)
            calculateCellControls(form);
        m_descriptor.calculateGrid(form.context(), 0 /*scrollBarWidthAndSpacing*/, m_calculateLimit);
        GridBase::calculateChildren(form);
    }

    ScaledSize Grid::calculateContent(AlignEvent& event)
    {
        ScaledSize result = GridBase::calculateContent(event);
        float border = m_descriptor.scaledCellMetrics().border;
        result.x += border;
        result.y += border;
        // The border stands outside the cells, so a floor the rows state carries it too. A floor
        // of zero carries nothing: a grid nothing inside holds up gives way whole.
        if (event.composedMinSize.x > 0.0f)
            event.composedMinSize.x += border;
        if (event.composedMinSize.y > 0.0f)
            event.composedMinSize.y += border;
        return result;
    }

    void Grid::alignContent(AlignEvent& event, ScaledPosition position, ScaledSize& contentSize)
    {
        // TODO: only if calculated width > contentSize.x
        float tmp = event.maxContentWidth();
        //if (tmp != k_maxFloat)
        //    tmp -= m_descriptor.scaledCellMetrics().border;
        float border = m_descriptor.scaledCellMetrics().border;
        contentSize.x = std::min(contentSize.x, tmp) - border;
        m_calculateLimit = contentSize.x;
        calculate(form());
        m_calculateLimit = k_maxFloat;
        // The base reports the right edge the rows reach, so this shift carries the border into it.
        position += border;
        GridBase::alignContent(event, position, contentSize);
    }

    // The base, not StackView: a floating header is painted by GridBase and by nothing else, and
    // the ordered child range stops reaching it one header's height into the scroll.
    void Grid::paintChildren(PaintEvent& event)
    {
        m_descriptor.setPaintGridEvent(event);
        GridBase::paintChildren(event);
    }

}
