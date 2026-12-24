module ClaFi.Controls.CodeView;

import ClaFi.Controls.FoldingTextBox;
import ClaFi.Controls.TextBox;

import ClaFi.Core.Syntax.Indent;
import ClaFi.Core.Syntax.Lines;
import ClaFi.Core.Syntax.Lexer;
import ClaFi.Core.Syntax.Types;

import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Layout;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.InkWell;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    DetectLanguageEvent::DetectLanguageEvent(const CodeView& box, const std::wstring_view wholeText)
        :
        EventOf<const CodeView>{ box },
        text{ wholeText }
    {
    }

    // CodeView

    void CodeView::setLanguage(const Syntax::Language& language)
    {
        m_language = language;
        m_detectLanguage = DetectLanguage::No;
        updateSyntax(text().plainText(), nullptr);
        invalidateFormAlign();
    }

    void CodeView::setDetectLanguage(const DetectLanguage value)
    {
        m_detectLanguage = value;
        updateSyntax(text().plainText(), nullptr);
        invalidateFormAlign();
    }

    void CodeView::setIndentGuides(const IndentGuides value)
    {
        m_indentGuides = value;
        invalidate();
    }

    void CodeView::layoutTextChanged(const Text& text, const TextEdit* edit) const
    {
        updateSyntax(text.plainText(), edit);
    }

    void CodeView::updateSyntax(const std::wstring_view text, const TextEdit* edit) const
    {
        m_isSourceBlockCacheStale = true;
        if (!edit)
        {
            clearCollapsedBlocks();
            if (m_detectLanguage == DetectLanguage::Yes)
            {
                DetectLanguageEvent event{ *this, text };
                emitEvent(event);
                m_lineStates.reset(event.language, text);
            }
            else
                m_lineStates.reset(m_language, text);
            return;
        }

        const std::size_t firstEditedLine = m_lineStates.lineAt(edit->replacedRange.start);
        const std::size_t lastEditedLine = m_lineStates.lineAt(edit->replacedRange.end());
        const std::size_t oldLineCount = m_lineStates.lineCount();
        m_lineStates.applyEdit(text, *edit);
        const std::ptrdiff_t lineDelta = static_cast<std::ptrdiff_t>(m_lineStates.lineCount())
            - static_cast<std::ptrdiff_t>(oldLineCount);
        adjustFoldsForEdit(firstEditedLine, lastEditedLine, lineDelta);
    }

    std::size_t CodeView::rowHome(const CaretHit caretHit) const
    {
        const std::size_t rowStart = TextBox::rowHome(caretHit);
        const std::size_t line = m_lineStates.lineAt(rowStart);
        if (rowStart != m_lineStates.lineStart(line))
        {
            return rowStart;
        }
        const std::wstring_view lineText = m_lineStates.lineText(text().plainText(), line);
        const std::size_t caret = std::clamp(caretHit.pos, rowStart, rowStart + lineText.size());
        return rowStart + Syntax::homeIndex(lineText, caret - rowStart);
    }

    std::wstring_view CodeView::foldingText() const
    {
        return text().plainText();
    }

    const FoldBlocks& CodeView::foldBlocks() const
    {
        if (m_isSourceBlockCacheStale)
        {
            const Syntax::IndentLines lines{ m_lineStates, foldingText() };
            m_sourceBlocks = Syntax::sourceBlocks(m_lineStates.language(), lines,
                &m_parentBlocksByClosingLine);
            m_isSourceBlockCacheStale = false;
        }
        return m_sourceBlocks;
    }

    std::wstring CodeView::foldClosingTag(const FoldBlock& block) const
    {
        return Syntax::foldClosingTag(block, m_parentBlocksByClosingLine);
    }

    void CodeView::paintBehindText(PaintEvent& event, TextLayout& layout, const FloatPoint origin)
    {
        if (m_indentGuides == IndentGuides::No || foldBlocks().empty())
        {
            return;
        }
        const std::wstring_view plain = text().plainText();
        const Syntax::IndentLines lines{ m_lineStates, plain };

        // The lines in view, by where the viewport's top and bottom fall in the text.
        const FloatRect view = event.viewport();
        const std::size_t firstShown = layout.paragraphIndexAtY(view.top - origin.y);
        const std::size_t lastShown = layout.paragraphIndexAtY(view.bottom - origin.y);

        // The caret's block: of the blocks whose opener and closer lie either side of its line,
        // the last to open, since the blocks stand in the order they open.
        std::size_t caretBlock = m_sourceBlocks.size();
        const EditProps* edit = editProps();
        if (edit && edit->hasCaret())
        {
            const std::size_t caretLine = m_lineStates.lineAt(caretPos());
            for (std::size_t index = 0; index != m_sourceBlocks.size(); ++index)
            {
                const Syntax::SourceBlock& block = m_sourceBlocks[index];
                if (block.openingLineIndex < caretLine && caretLine < block.closingLineIndex)
                {
                    caretBlock = index;
                }
            }
        }

        // A guide is one device pixel wide, at the middle of its pixel column, which is where a
        // stroke that wide lands whole. The caret's block stands a grade over the rest.
        const Color guideInk = event.textRgb(InkGrade::Faint);
        const Color caretGuideInk = event.textRgb(InkGrade::Subtle);
        Graphics::Canvas& canvas = event.canvas();
        for (std::size_t index = 0; index != m_sourceBlocks.size(); ++index)
        {
            const Syntax::SourceBlock& block = m_sourceBlocks[index];
            if (block.closingLineIndex <= firstShown || block.openingLineIndex >= lastShown
                || isLineHidden(block.openingLineIndex) || isLineHidden(block.openingLineIndex + 1)
                || isLineHidden(block.closingLineIndex))
            {
                continue;
            }

            // At the opener line's first character, over the lines between the opener and the
            // closer that are blank or start right of it - not a middle word standing at the
            // block's own column, a private or an except.
            const std::wstring_view openerText = lines.text(block.openingLineIndex);
            const std::size_t column = Syntax::indentColumns(openerText);
            const CaretHit openerHit = {
                m_lineStates.lineStart(block.openingLineIndex)
                    + ClaFi::countLeadingBlanks(openerText),
                false,
            };
            const float x = std::floor(origin.x + layout.getCaretRect(openerHit).left) + 0.5f;
            const Color& ink = index == caretBlock ? caretGuideInk : guideInk;
            const auto crosses = [&](const std::size_t line){
                const std::wstring_view lineText = lines.text(line);
                return ClaFi::isBlankLine(lineText)
                    || Syntax::indentColumns(lineText) > column;
            };

            std::size_t line = std::max(block.openingLineIndex + 1, firstShown);
            const std::size_t end = std::min(block.closingLineIndex, lastShown + 1);
            while (line < end)
            {
                if (!crosses(line))
                {
                    ++line;
                    continue;
                }
                const std::size_t runFirst = line;
                while (line < end && crosses(line))
                {
                    ++line;
                }
                const std::size_t runLast = line - 1;
                const CaretHit firstHit = { m_lineStates.lineStart(runFirst), false };
                const CaretHit lastHit = { m_lineStates.lineStart(runLast), false };
                const FloatPoint top = {
                    x,
                    std::round(origin.y + layout.getCaretRect(firstHit).top),
                };
                const FloatPoint bottom = {
                    x,
                    std::round(origin.y + layout.getCaretRect(lastHit).bottom),
                };
                canvas.drawLine(top, bottom, ink, 1.0f);
            }
        }
    }

    void CodeView::paragraphColors(const std::size_t paragraph,
        const std::wstring_view paragraphText, std::vector<ColorSpan>& out) const
    {
        m_lineStates.tokensOf(paragraph, paragraphText, m_lineTokens);

        // A kind with no ink of its own is drawn in the text's, and states no span for it.
        const Ink textInk{};
        for (const Syntax::Token& token : m_lineTokens)
        {
            const Ink& ink = m_inks[token.kind];
            if (ink == textInk)
                continue;

            // Two tokens in one ink standing side by side are one span.
            if (!out.empty() && out.back().range.end() == token.range.start
                && out.back().value == ColorDef{ ink })
            {
                out.back().range.length += token.range.length;
                continue;
            }
            out.push_back({ token.range, ink });
        }
    }
}
