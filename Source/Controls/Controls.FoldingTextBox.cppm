export module ClaFi.Controls.FoldingTextBox;

import ClaFi.Controls.TextBox;

import ClaFi.Core.Foundation;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.TextEngine.Layout;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    // A text box with a gutter for folding paragraph ranges.
    export class FoldingTextBox : public TextBox
    {
    public:
        enum class GutterStyle
        {
            None,
            Chevrons,
            Divided
        };
    public:
        [[nodiscard]] CursorShape cursor() const override;
    protected:
        template<typename... Args>
        explicit FoldingTextBox(const CreateParams&, GutterStyle, Args&&...);
        // Order blocks by opener, with the outermost block first for a shared opener.
        [[nodiscard]] virtual const FoldBlocks& foldBlocks() const = 0;
        // Called only for a collapsed block whose opening line is visible.
        [[nodiscard]] virtual std::wstring foldClosingTag(const FoldBlock&) const;
        virtual void paintBehindText(PaintEvent&, TextLayout&, FloatPoint) {}
        virtual void foldsChanged() {}
        void resetFolds() const;
        void adjustFoldsForEdit(std::size_t firstEditedLine, std::size_t lastEditedLine,
            std::ptrdiff_t lineDelta) const;
        [[nodiscard]] bool isLineHidden(std::size_t line) const;
        void collapseBlocks(std::optional<std::size_t> lineToKeepOpen = std::nullopt);
        void caretMoved() override;
        void mouseMove(MouseMoveEvent&) override;
        void hoverLeave() override;
        void nestedAdjustTooltip(AdjustTooltipEvent&) override;
        void nestedPressDown(PressDownEvent&) override;
        void nestedPressUp(PressUpEvent&) override;
        void doubleClick(DoubleClickEvent&) override;
        void tripleClick(TripleClickEvent&) override;
        void nestedDrag(DragEvent&) override;
        void nestedContextPopup(ContextPopupEvent&) override;
        [[nodiscard]] FloatRect scrollHotspot() const override;
        void adjustTextRect(AdjustTextRectEvent&) const override;
        ScaledSize measureText(AlignEvent&, ScaledSize maxDimensions, const Text&) override;
        DrawTextResult drawText(PaintEvent&, const FloatRect& textBounds, const Text&) override;
    private:
        struct FoldMarker
        {
            TextRange hiddenLines{};
            FloatRect bounds{};
            float firstDotX{ 0.0f };
            float tagWidth{ 0.0f };
        };
    private:
        void connectFoldActions();
        [[nodiscard]] FloatRect gutterBounds() const;
        [[nodiscard]] std::optional<std::size_t> lineAtGutterPoint(FloatPoint, bool firstRowOnly);
        [[nodiscard]] const FoldBlock* blockAtGutterPoint(FloatPoint);
        void paintGutter(PaintEvent&, TextLayout&, FloatPoint origin, const FloatRect& gutter);
        [[nodiscard]] float closingTagWidth(const FormContext&, const Text&) const;
        [[nodiscard]] float foldMarkerWidth(const FormContext&) const;
        [[nodiscard]] FoldMarker foldMarker(TextLayout&, FloatPoint origin, const FoldBlock&) const;
        [[nodiscard]] FoldMarker foldMarkerAt(FloatPoint) const;
        void paintFoldMarkers(PaintEvent&, TextLayout&, FloatPoint origin) const;
        void updateHiddenLines() const;
        void toggleBlock(const FoldBlock&);
        void applyFoldChange();
        void revealCaretBlock();
    private:
        static constexpr float k_gutterWidth{ 20.0f };
        static constexpr float k_dotGap{ 5.0f };
        static constexpr float k_dotStep{ 4.0f };
        const GutterStyle m_gutterStyle;
        mutable FoldBlocks m_collapsedBlocks{};
        mutable std::map<std::wstring, Text> m_closingTags{};
        mutable std::unordered_map<std::size_t, const Text*> m_tagsByOpener{};
        mutable std::vector<TextRange> m_hiddenLines{};
        mutable FoldMarker m_pointedFold{};
        bool m_pointerInGutter{ false };
        bool m_gutterPressed{ false };
        std::optional<std::size_t> m_gutterMenuLine{};
        Action m_expandAll{ Text{ L"Expand all" } };
        Action m_collapseAll{ Text{ L"Collapse all" } };
        Action m_collapseOthers{ Text{ L"Collapse others" } };
    };


    //-------------------------------------------------------------------------


    template<typename... Args>
    FoldingTextBox::FoldingTextBox(const CreateParams& params, const GutterStyle gutterStyle,
        Args&&... args)
        :
        TextBox{ params, std::forward<Args>(args)... },
        m_gutterStyle{ gutterStyle }
    {
        if (m_gutterStyle != GutterStyle::None)
        {
            connectFoldActions();
        }
    }
}
