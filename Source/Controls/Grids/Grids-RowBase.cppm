module;
#include "../Y-Core/System/EventBindings.h"
export module ClaFi.Controls.Grids :RowBase;

import :Cell;
import :Columns;
import :Descriptor;

import ClaFi.Core.Foundation;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.TextEngine.Text;

import ClaFi.Core.TextEngine.Types;
import ClaFi.StdLib;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.System.Events;

namespace ClaFi::Controls::Grids
{
    export class RowContainer;
    export class RowExpander;

    // Per-column content state for **one** row, laid out in pre-order.
    // Built once per walk with exactly one hasContent() call per column, so a walk never
    // re-queries the row. `subtreeEnd` is the index just past this column's subtree, which
    // lets the walk step to the next sibling - or skip a merged subtree entirely - without
    // having to stay in lockstep with the build order.
    struct CellFlags
    {
        bool content{};
        bool contentBelow{};
        bool blank{};
        std::size_t subtreeEnd{};
    };
    using CellFlagsList = std::vector<CellFlags>;

    // One cell of one row, as the cell walk reports it. See Grids
    export struct RowCell
    {
        Column& column;
        FloatRect rect;
        std::size_t sectionIndex{};
        bool isFirstColumn{};
        bool blank{}; // painted, and nothing lands on it
    };

    // Where a key lands on a row that holds no cell to land on. See Grids
    export struct RowStop
    {
        Control* control{};
        FloatRect rect{};
    };

    // What every row of a grid is: cells against the columns, and a surface.
    export class RowBase : public LaneBase
    {
        friend Column;
        friend GridBase;
        friend class RowGroupBase;
        friend class RowGroup;
        friend RowExpanderHeader;
    public:
        template<typename... Args>
        RowBase(const CreateParams&, GridDescriptor&, Args&&...);
        ~RowBase() override;
    public:
        // The control one cell holds, for a cell that carries more than text.
        DECLARE_EVENT(CellContentEvent, OnCellContent, onCellContent)
        // The text one cell is about to be written with.
        DECLARE_EVENT(GetCellTextEvent, OnGetCellText, onGetCellText)
        // The value an in-place editor opens on for one cell, where it is not what the cell shows.
        DECLARE_EVENT(GetCellEditorTextEvent, OnGetCellEditorText, onGetCellEditorText)
        // The text an in-place edit was left with, on its way back to the cell's source. See Grids
        DECLARE_EVENT(AcceptCellTextEvent, OnAcceptCellText, onAcceptCellText)
        // The tooltip for a cell where the pointer is outside linked text. See Grids
        DECLARE_EVENT(GetCellTooltipEvent, OnGetCellTooltip, onGetCellTooltip)
        // An activated link reaches the row and then the grid. See Grids#celllinkclickevent
        DECLARE_EVENT(CellLinkClickEvent, OnLinkClick, onLinkClick)
        // The hovered link asks the row and grid for a tooltip. See Grids#getcelllinktooltipevent
        DECLARE_EVENT(GetCellLinkTooltipEvent, OnGetLinkTooltip, onGetLinkTooltip)
        // A cell link offers its menu before the row does. See Grids#celllinkcontextpopupevent
        DECLARE_EVENT(CellLinkContextPopupEvent, OnLinkContextPopup, onLinkContextPopup)
        // Shares the onLinkClick event. See Grids#celllinkclickevent
        DECLARE_EVENT(CellLinkClickEvent, OnCellLinkClick, onCellLinkClick)
        // Shares the onLinkContextPopup event. See Grids#celllinkcontextpopupevent
        DECLARE_EVENT(CellLinkContextPopupEvent, OnCellLinkContextPopup, onCellLinkContextPopup)
    public:
        std::vector<float>& calculatedHeight() { return m_calculatedHeight; }
        // The hand while the pointer stands on a link in a cell's text.
        [[nodiscard]] CursorShape cursor() const override;
        // The selected cell while this row holds it, so a menu the keyboard raised drops under it.
        [[nodiscard]] FloatRect contextMenuAnchor() const override;
    protected:
        using CellVisitor = std::function<void(const RowCell&)>;
        using LaneVisitor = std::function<void(const RowCell&, const FloatRect& lane)>;
        virtual ScaledSize calculateCellContent(const FormContext&, const ScaledCellMetrics&, const Column&, float contentBoundsW);
        ScaledSize calculateCell(const FormContext&, const ScaledCellMetrics&, const Column&, float boundsW);
        // Space before a cell's text or hosted control. See Grids#rowbase-celllead
        [[nodiscard]] virtual ScaledSize cellLead(const Column&) const { return {}; }
        [[nodiscard]] static RowBase* containingRow(const RowBase&);
        [[nodiscard]] std::size_t treeLevel() const;
        ScaledSize calculateContent(AlignEvent&) override;
        //
        virtual bool hasContent(const Column& column) const;
        // Whether this row draws an empty cell in a leaf it has nothing in.
        [[nodiscard]] virtual bool hasBlank(const Column&) const { return false; }
        // Whether this row draws both of its lines whatever GridLines the grid carries. Only the
        // header does: its cells are what states the columns, and a header that dropped its own
        // dividers would stop reading as a set of columns at all.
        [[nodiscard]] virtual bool alwaysDrawGridLines() const { return false; }
        //
        // Every cell this row paints, in pre-order, sub-columns ahead of the parent they
        // sit under. The one walk over a row's cells: painting, hit testing and keyboard
        // navigation all read it, so none of them can hold a different idea of where a cell
        // is or whether it exists. The column is handed out non-const from a const row
        // because the columns are the grid's structure, not the row's state.
        void traverseCells(const CellVisitor& visitor) const { traverseCells({ 0.0f, 0.0f }, visitor); }
        void traverseCells(FloatPoint origin, const CellVisitor&) const;
        // The cell at this row origin, including blank cells. Empty for an absent column.
        [[nodiscard]] FloatRect cellRectAt(const Column&, FloatPoint origin) const;
        // Every cell a key or a press lands on, with its lane.
        void traverseLanes(FloatPoint origin, const LaneVisitor&) const;
        //
        virtual void getCellText(const Column&, Text&);
        // What this row's cell in that column is laid out over - the column's cell format.
        [[nodiscard]] virtual const TextFormat& cellTextFormat(const Column&) const;
        // The tooltip for one cell, asked of this row's listeners and then of the grid - the pair
        // getCellText asks. Raised by nestedAdjustTooltip for the cell under the pointer.
        virtual void getCellTooltip(GetCellTooltipEvent&);
        // What an editor opens on for one cell, asked of this row's listeners and then of the grid.
        virtual void getCellEditorText(GetCellEditorTextEvent&);
        // A link clicked in one cell, told to this row's listeners and then to the grid.
        virtual void cellLinkClick(CellLinkClickEvent&);
        virtual void getLinkTooltip(GetCellLinkTooltipEvent&);
        // The menu for a link in one cell, asked of this row's listeners and then of the grid.
        virtual void cellLinkContextPopup(CellLinkContextPopupEvent&);
        // The other end of getCellText: an in-place edit of this cell is being committed, and
        // this is the text it was left with. It goes to whatever answers getCellText, so a row
        // reading a cell out of a record writes it back to the field it read.
        //
        // Answers with the reason the value was not taken, empty when it was. The editor is
        // still open while this runs, so a reason reaches the user and the edit survives.
        virtual std::wstring acceptCellText(const Column&, const Text&);
        // The text box inside a painted cell, including its padding and tree inset.
        [[nodiscard]] FloatRect cellTextBounds(const Column&, const FloatRect& innerRect) const;
        virtual void paintCell(PaintEvent&, const FloatRect& cellRect, const Column&);
        void paintCellText(PaintEvent&, const FloatRect& textBounds, const Column&, const Text&,
            TextRangeGeometry* = nullptr);
        // **No row paints its own rect.** A row's surface reaches the screen through its cells,
        // which paintOneCell fills from it unconditionally - so a rect fill on top of that is the
        // same color drawn twice, and drawn worse: the base fills controlBounds() with the
        // **row's** corner radius and rounded corners, where a cell frame snaps to the grid's
        // edges, subtracts the border bands its lines stand in, and rounds only the corners a first
        // or last cell actually turns.
        //
        // A row with no cells - a group, an expander - therefore paints nothing at all, and its
        // surface is a color the rows inside it inherit and paint for it. See
        // RowGroupBase, and RowDivider, which is the one row that draws a fill of its own because
        // it has to stop short of the band its closing grid line stands in.
        void paintSurface(PaintEvent&) override {}
        void paintFrame(PaintEvent&) override {} // the row's focus is drawn on its selected cell
        void paintOneCell(PaintEvent&, const RowCell&, bool isFirstRow);
        // Paints the line pixels a cell shares: its own in full, the ones above and left at half.
        void paintSharedLinePixels(PaintEvent&, const FloatRect& bounds, RectSides sides,
            Color lineColor, Color surfaceColor) const;
        [[nodiscard]] float sharedLinePixel() const { return m_descriptor.sharedLinePixel(); }
        void doPaintColumns(PaintEvent&);
        void paintOwnText(PaintEvent&) override {}
        // A row's texts are its cells', each named by its place in the cell walk.
        void visitSearchTexts(const SearchTextVisitor&) override;
        // Selects the cell the match stands in and scrolls it into view.
        void showSearchMatch(std::size_t part, TextRange) override;
        void nestedAdjustTooltip(AdjustTooltipEvent&) override;
        [[nodiscard]] bool overTextAnswer(OverTextAnswer&) override;
        //
        void getControlState(GetStateEvent&) const override;
        void adjustPaint(AdjustPaintEvent&) override;
        // Covers the line pixels shared with the rows above and below, which both rows paint.
        void adjustViewPort(AdjustViewportEvent&) const override;
        //
        void mouseMove(MouseMoveEvent&) override;
        void hoverLeave() override;
        void nestedControlFocusing(FocusEvent&) override;
        void nestedPressDown(PressDownEvent&) override;
        // A pointer click on a link in a cell's text follows the link and goes no further up.
        void click(ClickEvent&) override;
        // A link under the pointer, or in the selected cell from the keyboard, takes the menu.
        void nestedContextPopup(ContextPopupEvent&) override;
        //
        Column* columnAt(PointInForm) const;
        Column* columnAt(PointInControl) const;
        void selectColumnUnderMouse();
        // What the last press was to this row's cell in that column.
        [[nodiscard]] CellPressKind pressOn(const Column&) const;
        void selectCellOnEntry();
        void selectColumn(const Column& value);
        void selectNavigationStop(); // the selection on the row's stop, with no cell
        void scrollCellIntoView(const FloatRect& cellRect);
        void setHoveredColumn(const Column* value, bool initiateTooltip = true);
        //
        virtual void preCalcColumn(const FormContext& formContext, Column& column);
        // Measures the controls in the row's cells, ahead of the columns that read their widths.
        virtual void calculateCellControls(FormBase&) {}

        // The control this row shows in `column`, or nullptr when the cell is plain
        // text. A row that holds no controls leaves this alone, which is what keeps its
        // cells framed by the grid whatever the column asked for.
        virtual Control* cellControl(const Column&) { return nullptr; }

        // Do we need them both? May be return span?
        virtual RowContainer* asRowContainer() { return nullptr; }
        virtual RowExpander* asRowExpander() { return nullptr; }
        virtual GridBase* subGrid() { return nullptr; }
        // Where a move lands on this row when it holds no cells of its own. Empty for a row
        // whose cells already answer.
        virtual RowStop navigationStop() { return {}; }
        // The row this one holds beside its own rows, whose cells span them - a group's span.
        // Its cells belong to the same field as those rows: they name what the rows have in
        // common. Every other row answers nullptr, an expander too - its header is a panel.
        virtual RowBase* spanRow() { return nullptr; }

    private:
        // A link a request is about - what it names, and the column of the cell it stands in.
        struct LinkTarget
        {
            const Column* column;
            TextLink link;
        };
        // The link under the pointer: the column of the cell it stands in, where it stands in the
        // cell's text, and what it names.
        struct HoveredLink
        {
            const Column* column{};
            TextRange range{};
            std::wstring target{};

            bool operator==(const HoveredLink&) const = default;
        };
    private:
        // The column whose lane holds the point: a press on a blank names the cell it stands for.
        [[nodiscard]] const Column* laneColumnAt(PointInForm position) const;
        // What this press is to the cell it lands on, taken before it moves the selection.
        void recordPress(KeyModifiers);
        void traverseCell(Column&, FloatPoint position, std::size_t sectionIndex, std::size_t flagsIndex,
            bool isFirstColumn, const CellFlagsList&, const CellVisitor&) const;
        // The cell the keyboard lands on when it arrives at this row.
        Column* cellAtEntry(FloatRect& cellRect) const;
        void calculateSectionHeight(const FormContext& formContext, const Column&, std::size_t sectionIndex);
        // Fills `list` in pre-order, one hasContent() call per column. Returns true when `column`
        // or any of its descendants holds a cell, and `covered` says whether a column above does.
        bool buildCellFlags(const Column&, bool covered, CellFlagsList&) const;
        void doGetCellText(const Column&, Text&);
        [[nodiscard]] bool isFirstTopLevelRow() const;
        // Whether the box cuts this cell's text, asked the way the cell is drawn - a moving
        // column's cell off a layout of its own, any other through the cache. `drawn` is the
        // block that box came to, which is what the column's vertical anchor places inside it.
        [[nodiscard]] bool isCellTextTrimmed(const FormContext&, const Column&, const Text&,
            MaxSize bounds, ScaledSize& drawn);
        // Where this row's cell in that column is, in form space; empty for a column this row
        // holds no cell in.
        [[nodiscard]] FloatRect cellRectInForm(const Column&) const;
        struct HoveredCell
        {
            const Column* column{};
            FloatRect rect{};
        };
        [[nodiscard]] HoveredCell hoveredCell() const;
        // The link under the point in this row's cell in that column; nothing where none stands.
        [[nodiscard]] std::optional<TextLink> linkAt(const Column&, PointInForm);
        // The first link in the selected cell's text while this row holds the cell, or nothing.
        [[nodiscard]] std::optional<LinkTarget> selectedCellLink();
        // Follows the selected cell's link, the key handled first; false where the cell holds none.
        bool followSelectedCellLink(const KeyDownEvent& event);
        // The link under the pointer, or the selected cell's from the keyboard; nothing off both.
        [[nodiscard]] std::optional<LinkTarget> menuLink(const ContextPopupEvent&);
        // Underlines the link, or none for an empty one, repainting only when that changes.
        bool hoverLink(const HoveredLink&);
    private:
        std::vector<float> m_calculatedHeight;
        HoveredLink m_hoveredLink{};
    };

    export template<typename T>
        concept RowType = std::is_base_of_v<RowBase, T>;


    //-------------------------------------------------------------------------


    // RowBase

    template<typename ...Args>
    RowBase::RowBase(const CreateParams& params, GridDescriptor& descriptor, Args&&... args)
        :
        LaneBase{ params, descriptor, std::forward<Args>(args)... }
    {
    }

}
