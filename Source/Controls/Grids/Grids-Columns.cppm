module;
#include "../Y-Core/System/EventBindings.h"
export module ClaFi.Controls.Grids :Columns;

import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Foundation.Fit;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.Scaler;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;


namespace ClaFi::Controls::Grids
{
    export class GridBase;
    export class RowBase;
    export class GridDescriptor;
    export class ColumnCollection;

    // How a column resolves its width during layout.
    export enum class ColumnWidthMode
    {
        FitContent, // ColumnWidth is ignored, the width comes from the rows' content
        Fixed,      // ColumnWidth is the width, in design units
        Fill        // content sets the minimum, then ColumnWidth divides the parent's
                    // slack as a ratio against the sibling Fill columns. A single Fill
                    // column takes the whole remainder, so its ratio is ignored.
    };

    // A column's width in design units, or its share of the slack under Fill.
    export struct ColumnWidth
    {
        float value;
    };

    // How many lines a cell shows at most, and every line at zero. See Grids#maxlines
    export struct MaxLines
    {
        std::size_t value;
    };

    // Whether the column's name is written in the grid's header.
    export enum class ShowInHeader
    {
        Yes,
        No
    };

    // Dictates how a column's cells render hover and selection states.
    export enum class CellHighlightMode
    {
        None,    // Visuals never change, regardless of cursor or selection state.
        Grid,    // The grid renders the state directly (e.g., drawing a border frame).
        Control  // The hosted control renders the state using factors provided by the grid.
                 // Falls back to 'Grid' if the cell contains no control.
    };

    // How the grid manages text layouts for this column. See Grids
    export enum class CellTextLayoutMode
    {
        Cached,  // reuse layouts from the text engine's cache
        Uncached // build a temporary layout for each operation
    };

    // A control laid out against a grid's columns.
    export class LaneBase : public Control
    {
    public:
        GridDescriptor& descriptor() { return m_descriptor; }
        const GridDescriptor& descriptor() const { return m_descriptor; }
    protected:
        // used by rows
        template<typename... Args>
        LaneBase(const CreateParams&, GridDescriptor&, Args&&...);
        // used by columns
        template<typename... Args>
        explicit LaneBase(GridDescriptor&, Args&&...);
    protected:
        GridDescriptor& m_descriptor;
    };

    // That may be an outdated comment, as now we have DSL and everything in Dt:
    // TODO: ColumnProps routing is yet to be implemented (example in the ScrollBoxWith template)
    namespace {
        template<typename... Args>
            struct ColumnProps : public Props::PropsRouter<Args...>
        {
            using Props::PropsRouter<Args...>::PropsRouter;
        };
        template<typename... Args>
            ColumnProps(Args&&...) -> ColumnProps<Args...>;
    }

    export class Column : public IFittableList, public IFittable
    {
        friend ColumnCollection;
        friend GridDescriptor;
        friend RowBase;
    public:
        //std::wstring_view diagnosticText() const override { return L"Column"; }
        template <typename... Args>
        Column(GridDescriptor&, ColumnCollection*, Args&&... args);
        ~Column() override;
        Column& operator=(const Column&) = delete;
    public:
        // How the column's width is worked out.
        DECLARE_PROPERTY(ColumnWidthMode, calcMode, ColumnWidthMode::FitContent)
        // Whether the column's name is written in the grid's header.
        DECLARE_WRITABLE_PROPERTY(ShowInHeader, showInHeader, setShowInHeader, ShowInHeader::Yes)
        // What a hover or a selection highlights in this column.
        DECLARE_WRITABLE_PROPERTY(CellHighlightMode, cellHighlightMode, setCellHighlightMode, CellHighlightMode::Grid)
        // Access to the in-place editor for this column's text cells. See UI-Types#editoraccess
        DECLARE_WRITABLE_PROPERTY(EditorAccess, editorAccess, setEditorAccess, EditorAccess::ReadOnly)
        // How the text of this column's cells is aligned.
        DECLARE_PROPERTY(TextAlign, textAlign, TextAlign::Left)
        // Where that text sits down its cell.
        DECLARE_PROPERTY(VerticalTextAnchor, verticalTextAnchor, VerticalTextAnchor::Top)
        // Use Uncached for values that change every frame.
        DECLARE_PROPERTY(CellTextLayoutMode, cellTextLayoutMode, CellTextLayoutMode::Cached)
        // How many lines each of the column's cells shows at most.
        DECLARE_PROPERTY(MaxLines, maxLines, 0)
        DECLARE_PROPERTY(Tag, tag, Tag{}) // whatever the caller hangs on the column
    public:
        Column* parent() const { return m_parent; }
        template<typename Predicate>
        [[nodiscard]] bool anyInPath(Predicate&& matches) const;
    public:
        [[nodiscard]] std::size_t index() const { return m_index; }
        [[nodiscard]] const Text& text() const { return m_text; }
        // What the column's cells are laid out over, its alignment included.
        [[nodiscard]] const TextFormat& cellTextFormat() const { return m_cellTextFormat; }
        [[nodiscard]] TextAnchor cellTextAnchor() const;
        // What the header names the column over: the alignment alone.
        [[nodiscard]] const TextFormat& headerTextFormat() const { return m_headerTextFormat; }
        //
        [[nodiscard]] float neededWidth() const { return m_neededWidth; }
        ColumnCollection* subColumns() const { return m_subColumns; }
        ColumnCollection* ownerCollection() const { return m_ownerCollection; }
        ColumnCollection& createSubColumns();
        [[nodiscard]] std::size_t level() const;
        [[nodiscard]] bool hasSubColumns() const;
        [[nodiscard]] std::size_t subColumnsCount() const;

        void setShowInHeader(ShowInHeader value) { m_showInHeader = value; }
        void setCellHighlightMode(CellHighlightMode value) { m_cellHighlightMode = value; }
        void setEditorAccess(EditorAccess value) { m_editorAccess = value; }
    public:
        float calculatedWidth() const { return m_calculatedWidth; }
        float finalWidth() const { return m_finalWidth; }
        [[nodiscard]] float left() const { return m_left; }
        // IFittable
        WidthMetrics widthMetrics() const override { return { m_calculatedWidth }; }
        void reduceWidthBy(float value) override;
        // IFittableList
        void traverseFittables(const FittableFunc) override;
    private:
        // Keep the largest width measured for a cell or the combined subcolumns.
        void includeMeasuredWidth(const float w);
        // Sum the measured widths of the immediate subcolumns.
        float sumRequiredSubColumnWidths() const;
        // Fill columns divide their parent's slack in these proportions. A column that
        // names no ratio counts as one. Meaningless for the other width modes.
        [[nodiscard]] float fillRatio() const { return m_designWidth > 0.0f ? m_designWidth : 1.0f; }
        //
        void resetColumnLayout();
        void measureRequiredWidths(const FormContext& formContext, GridBase&);
        void collectSubColumnWidths();
        void distributeFillWidth(const float boundsW);
        void assignLeftOffsets(float left);
        // Give any extra width required by this column to its last Fill subcolumn.
        void passExcessWidthToLastFillColumn();
        void widenBy(float value);   // passed on down the same way
        // A parent spans the columns under it once a fit has narrowed them.
        void updateWidthFromSubColumns();
        [[nodiscard]] Column* lastFillSubColumn() const;
    private:
        // initialize
        GridDescriptor& m_descriptor;
        Column* m_parent;
        ColumnCollection* m_ownerCollection;
        std::size_t m_index;
        //
        ColumnCollection* m_subColumns{ nullptr };
        //
        Text m_text;
        TextFormat m_cellTextFormat{};
        TextFormat m_headerTextFormat{};
        //
        float m_designWidth;
        // Values computed during layout.
        float m_neededWidth{};
        float m_calculatedWidth{};
        float m_finalWidth{};
        std::size_t m_remainingFillCount{};
        float m_measuredFillWidth{};
        float m_measuredSubColumnsWidth{};
        float m_left{};
    };

    using ColumnCollectionBase = std::vector<Column*>;
    export class ColumnCollection : private ColumnCollectionBase
    {
        friend GridDescriptor;
        friend Column;
    public:
        using ColumnCollectionBase::begin;
        using ColumnCollectionBase::end;
        using ColumnCollectionBase::rbegin;
        using ColumnCollectionBase::rend;
        using ColumnCollectionBase::empty;
        using ColumnCollectionBase::iterator;
        using ColumnCollectionBase::reverse_iterator;
    public:
        ColumnCollection(GridDescriptor& descriptor, Column* parent);
        ~ColumnCollection();
        ColumnCollection& operator = (const ColumnCollection&) = delete;
    public:
        std::size_t level() const { return m_level; }
        template<typename... Args>
        Column& add(Args&&... args);
        [[nodiscard]] Column* findByTag(Tag) const;   // columns().findByTag(tag)
        // The tag is a precondition: a miss is unreachable(), not a return value.
        [[nodiscard]] Column& byTag(Tag) const;
    private:
        // Defined in Columns.cpp: GridDescriptor is incomplete in this partition.
        void invalidateLayout() const;
    private:
        GridDescriptor& m_descriptor;
        Column* m_parent;
        std::size_t m_level;
    };


    //-------------------------------------------------------------------------


    // LaneBase

    template<typename ...Args>
    LaneBase::LaneBase(const CreateParams& params, GridDescriptor& descriptor, Args&&... args)
        :
        Control{ params, std::forward<Args>(args)... },
        m_descriptor{ descriptor }
    {
    }

    template<typename ...Args>
    LaneBase::LaneBase(GridDescriptor& descriptor, Args&&... args)
        :
        Control{ nullptr, std::forward<Args>(args)... },
        m_descriptor{ descriptor }
    {
    }

    // Column

    template<typename ...Args>
    Column::Column(GridDescriptor& descriptor, ColumnCollection* ownerCollection, Args&&... args)
        :
        m_descriptor{ descriptor },
        m_parent{ ownerCollection ? ownerCollection->m_parent : nullptr },
        m_ownerCollection{ ownerCollection },
        m_index{ m_parent ? m_parent->subColumnsCount() : 0 },
        INIT_PROPERTY(calcMode),
        INIT_PROPERTY(showInHeader),
        INIT_PROPERTY(cellHighlightMode),
        INIT_PROPERTY(editorAccess),
        INIT_PROPERTY(textAlign),
        INIT_PROPERTY(verticalTextAnchor),
        INIT_PROPERTY(cellTextLayoutMode),
        INIT_PROPERTY(maxLines),
        // How wide the column is, or its share of the slack under Fill.
        m_designWidth{ READ_PROPERTY(ColumnWidth, 0.0f).value },
        INIT_PROPERTY(tag)
    {
        // Copied from Control: a text holding nothing takes a Text whole, its sheet with it.
        Props::ifThereIs<Text>([&](const auto& p) {
            if (m_text.empty())
                m_text = p;
            else
                m_text << p;
            }, std::forward<Args>(args)...);
        Props::ifThereIs<std::wstring_view>([&](const auto& p) {
            m_text << p;
            }, std::forward<Args>(args)...);
        Props::ifThereIs<const wchar_t*>([&](const auto& p) {
            m_text << p;
            }, std::forward<Args>(args)...);

        // The alignment first, so one a TextFormat states stands over it. Left is what a text
        // runs on where nothing is said, so it is not said.
        if (textAlign() != TextAlign::Left)
            m_cellTextFormat << textAlign();
        Props::ifThereIs<TextFormat>([&](const TextFormat& format) {
            m_cellTextFormat << format;
            }, args...);
        if (const std::optional<TextAlign> align = m_cellTextFormat.paragraph().align)
            m_headerTextFormat << *align;
    }

    template<typename Predicate>
    bool Column::anyInPath(Predicate&& matches) const
    {
        for (const Column* column = this; column; column = column->parent())
        {
            if (matches(*column))
                return true;
        }
        return false;
    }

    // ColumnCollection

    template<typename ...Args>
    Column& ColumnCollection::add(Args&&... args)
    {
        Column* result = new Column{ m_descriptor, this, std::forward<Args>(args)... };
        push_back(result);
        if (m_parent)
            m_parent->resetColumnLayout();
        // The column set changed, so the cached layout is stale.
        invalidateLayout();
        return *result;
    }

}
