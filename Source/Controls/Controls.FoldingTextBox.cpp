module ClaFi.Controls.FoldingTextBox;

import ClaFi.Controls.Menu;
import ClaFi.Controls.TextBox;
import ClaFi.Icons.Chevron;

import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine;
import ClaFi.Core.TextEngine.Layout;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.Context.ControlContext;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Scaler;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    CursorShape FoldingTextBox::cursor() const
    {
        return m_pointerInGutter ? CursorShape::Arrow : TextBox::cursor();
    }

    void FoldingTextBox::resetFolds() const
    {
        if (!m_collapsedBlocks.empty())
        {
            m_collapsedBlocks.clear();
            updateHiddenLines();
        }
    }

    void FoldingTextBox::adjustFoldsForEdit(const std::size_t firstEditedLine,
        const std::size_t lastEditedLine, const std::ptrdiff_t lineDelta) const
    {
        if (m_collapsedBlocks.empty())
        {
            return;
        }

        // An edit that touches a collapsed block opens it. Later blocks move with their lines.
        std::erase_if(m_collapsedBlocks, [&](const FoldBlock& block){
            return firstEditedLine < block.hiddenLines().end() && lastEditedLine >= block.opener;
        });
        for (FoldBlock& block : m_collapsedBlocks)
        {
            if (block.opener > lastEditedLine)
            {
                block.opener = static_cast<std::size_t>(
                    static_cast<std::ptrdiff_t>(block.opener) + lineDelta);
                block.closer = static_cast<std::size_t>(
                    static_cast<std::ptrdiff_t>(block.closer) + lineDelta);
            }
        }

        if (!m_collapsedBlocks.empty())
        {
            const FoldBlocks& blocks = foldBlocks();
            std::erase_if(m_collapsedBlocks, [&](const FoldBlock& block){
                const auto first = std::ranges::lower_bound(blocks, block.opener, {},
                    &FoldBlock::opener);
                return first == blocks.end() || *first != block;
            });
        }
        updateHiddenLines();
    }

    bool FoldingTextBox::isLineHidden(const std::size_t line) const
    {
        const auto after = std::ranges::upper_bound(m_hiddenLines, line, {}, &TextRange::start);
        return after != m_hiddenLines.begin() && line < std::prev(after)->end();
    }

    void FoldingTextBox::collapseBlocks(const std::optional<std::size_t> lineToKeepOpen)
    {
        m_collapsedBlocks.clear();
        std::size_t previousOpener = k_maxSize;
        for (const FoldBlock& block : foldBlocks())
        {
            if (block.opener == previousOpener)
            {
                continue;
            }

            previousOpener = block.opener;
            if (lineToKeepOpen && block.opener <= *lineToKeepOpen
                && *lineToKeepOpen < block.hiddenLines().end())
            {
                continue;
            }

            m_collapsedBlocks.push_back(block);
        }
        applyFoldChange();
    }

    void FoldingTextBox::caretMoved()
    {
        revealCaretBlock();
        TextBox::caretMoved();
    }

    void FoldingTextBox::mouseMove(MouseMoveEvent& event)
    {
        m_pointerInGutter = gutterBounds().contains(event.posOnForm);
        const TextRange previous = m_pointedFold.hiddenLines;
        m_pointedFold = m_pointerInGutter ? FoldMarker{} : foldMarkerAt(event.posOnForm);
        TextBox::mouseMove(event);
        if (previous != m_pointedFold.hiddenLines)
        {
            Tooltip::hoveredZoneChanged();
        }
    }

    void FoldingTextBox::hoverLeave()
    {
        m_pointerInGutter = false;
        m_pointedFold = {};
        TextBox::hoverLeave();
    }

    void FoldingTextBox::nestedAdjustTooltip(AdjustTooltipEvent& event)
    {
        const TextRange lines = m_pointedFold.hiddenLines;
        if (!lines.length)
        {
            TextBox::nestedAdjustTooltip(event);
            return;
        }

        const std::size_t start = m_layout.paragraphRange(lines.start).start;
        const std::size_t end = m_layout.paragraphRange(lines.last()).end();
        const Text preview = text().selectedText({ start, end - start });
        event.anchorRect = m_pointedFold.bounds;
        event.placement = FormPlacement::BottomLeft;
        const TextFormat* format = textFormat();
        if (format && !format->style().empty())
        {
            event.writePreview(Text{ StyledText{ format->style(), preview } });
        }
        else
        {
            event.writePreview(preview);
        }
    }

    void FoldingTextBox::nestedPressDown(PressDownEvent& event)
    {
        m_gutterPressed = gutterBounds().contains(event.clickPos());
        if (!m_gutterPressed)
        {
            TextBox::nestedPressDown(event);
            return;
        }

        event.stopPropagation();
        if (const FoldBlock* block = blockAtGutterPoint(event.clickPos()))
        {
            toggleBlock(*block);
        }
    }

    void FoldingTextBox::nestedPressUp(PressUpEvent& event)
    {
        if (!std::exchange(m_gutterPressed, false))
        {
            TextBox::nestedPressUp(event);
            return;
        }

        event.handled.preventClick = true;
        event.scrollIntoView = false;
    }

    void FoldingTextBox::doubleClick(DoubleClickEvent& event)
    {
        if (!m_pointerInGutter)
        {
            TextBox::doubleClick(event);
        }
    }

    void FoldingTextBox::tripleClick(TripleClickEvent& event)
    {
        if (!m_pointerInGutter)
        {
            TextBox::tripleClick(event);
        }
    }

    void FoldingTextBox::nestedDrag(DragEvent& event)
    {
        if (m_gutterPressed)
        {
            event.stopPropagation();
        }
        else
        {
            TextBox::nestedDrag(event);
        }
    }

    void FoldingTextBox::nestedContextPopup(ContextPopupEvent& event)
    {
        if (!event.mousePos || !gutterBounds().contains(*event.mousePos))
        {
            TextBox::nestedContextPopup(event);
            return;
        }

        Control::nestedContextPopup(event);
        if (event.propagationStopped())
        {
            return;
        }

        const std::optional<std::size_t> line = lineAtGutterPoint(*event.mousePos, false);
        ActionList actions{ &m_expandAll, &m_collapseAll, &m_collapseOthers };
        AdjustContextPopupEvent adjustEvent{ *this, event.form, actions, event.mousePos };
        TextBox::adjustContextPopup(adjustEvent);
        event.stopPropagation();
        if (adjustEvent.propagationStopped() || actions.empty())
        {
            return;
        }

        m_gutterMenuLine = line;
        Menu menu{ *this };
        menu.addActions(actions);
        menu.execute();
        m_gutterMenuLine.reset();
    }

    FloatRect FoldingTextBox::scrollHotspot() const
    {
        FloatRect hotspot = TextBox::scrollHotspot();
        if (m_gutterStyle != GutterStyle::None && editProps()
            && editProps()->selRange.start != k_maxSize)
        {
            hotspot.left -= scaler().scale(k_gutterWidth);
        }
        return hotspot;
    }

    void FoldingTextBox::adjustTextRect(AdjustTextRectEvent& event) const
    {
        if (m_gutterStyle == GutterStyle::None)
        {
            return;
        }
        event.textBounds.left = std::min(event.textBounds.right,
            event.textBounds.left + event.scale(k_gutterWidth));
        if (!wordWrap() && !m_collapsedBlocks.empty())
        {
            event.textBounds.right = std::max(event.textBounds.left,
                event.textBounds.right - foldMarkerWidth(event.formContext()));
        }
    }

    ScaledSize FoldingTextBox::measureText(AlignEvent& event, ScaledSize maxDimensions,
        const Text& text)
    {
        if (m_gutterStyle == GutterStyle::None)
        {
            return TextBox::measureText(event, maxDimensions, text);
        }
        const float gutterWidth = event.scale(k_gutterWidth);
        maxDimensions.x = std::max(0.0f, maxDimensions.x - gutterWidth);
        ScaledSize size = TextBox::measureText(event, maxDimensions, text);
        if (!m_collapsedBlocks.empty() && text.hasFlexSpace())
        {
            // TextBox measures flex spaces at their minimum width on a layout without folds.
            const FloatRect bounds = FloatRect::FromDimensions({}, { size.x, maxDimensions.y });
            size.y = syncedLayout(event.formContext(), bounds, text).calculatedDimensions().y;
        }
        size.x += gutterWidth;
        if (!wordWrap() && !m_collapsedBlocks.empty())
        {
            size.x += foldMarkerWidth(event.formContext());
        }
        return size;
    }

    DrawTextResult FoldingTextBox::drawText(PaintEvent& event, const FloatRect& textBounds,
        const Text& text)
    {
        if (m_gutterStyle == GutterStyle::None)
        {
            return TextBox::drawText(event, textBounds, text);
        }
        TextLayout& layout = syncedLayout(event.formContext(), textBounds, text);
        const FloatPoint origin = anchoredOrigin(textBounds, layout.calculatedDimensions(),
            textAnchor());
        const FloatRect gutter = gutterBounds();
        paintGutter(event, layout, origin, gutter);

        FloatRect textViewport = event.viewport();
        textViewport.left = std::min(textViewport.right, std::max(textViewport.left, gutter.right));
        Graphics::Canvas& canvas = event.canvas();
        canvas.pushClip(textViewport);
        paintBehindText(event, layout, origin);
        const DrawTextResult result = TextBox::drawText(event, textBounds, text);
        paintFoldMarkers(event, layout, origin);
        canvas.popClip();
        return result;
    }

    void FoldingTextBox::connectFoldActions()
    {
        onGetActionState([this](GetActionStateEvent& event){
            if (&event.action == &m_expandAll)
            {
                event.claim({ .enabled = !m_collapsedBlocks.empty() });
            }
            if (&event.action == &m_collapseAll)
            {
                const bool hasExpandedBlock = std::ranges::any_of(foldBlocks(),
                    [this](const FoldBlock& block){
                        return !std::ranges::binary_search(m_collapsedBlocks, block.opener, {},
                            &FoldBlock::opener);
                    });
                event.claim({ .enabled = hasExpandedBlock });
            }
            if (&event.action == &m_collapseOthers)
            {
                event.claim({ .enabled = m_gutterMenuLine.has_value() && !foldBlocks().empty() });
            }
        });
        onActionClick([this](ActionClickEvent& event){
            if (&event.action == &m_expandAll)
            {
                m_collapsedBlocks.clear();
                applyFoldChange();
            }
            if (&event.action == &m_collapseAll)
            {
                collapseBlocks();
            }
            if (&event.action == &m_collapseOthers && m_gutterMenuLine.has_value())
            {
                collapseBlocks(m_gutterMenuLine);
            }
        });
    }

    FloatRect FoldingTextBox::gutterBounds() const
    {
        if (m_gutterStyle == GutterStyle::None)
        {
            return {};
        }
        FloatRect gutter = visibleRectInForm();
        gutter.right = std::min(gutter.right, gutter.left + scaler().scale(k_gutterWidth));
        return gutter;
    }

    std::optional<std::size_t> FoldingTextBox::lineAtGutterPoint(const FloatPoint point,
        const bool firstRowOnly)
    {
        const FloatRect bounds = textBounds(formContext(), boundsInForm());
        TextLayout& layout = syncedLayout(formContext(), bounds);
        const FloatPoint origin = anchoredOrigin(bounds, layout.calculatedDimensions(),
            textAnchor());
        const CaretHit hit = layout.caretPos({ 0.0f, point.y - origin.y });
        const std::size_t line = layout.lineColumnAt(hit.pos).line - 1;
        const FloatRect row = layout.getCaretRect(
            firstRowOnly ? CaretHit{ layout.paragraphRange(line).start, false } : hit);
        if (point.y >= origin.y + row.top && point.y < origin.y + row.bottom)
        {
            return line;
        }
        return std::nullopt;
    }

    const FoldBlock* FoldingTextBox::blockAtGutterPoint(const FloatPoint point)
    {
        const std::optional<std::size_t> line = lineAtGutterPoint(point, true);
        if (!line.has_value())
        {
            return nullptr;
        }

        const FoldBlocks& blocks = foldBlocks();
        const auto block = std::ranges::lower_bound(blocks, *line, {},
            &FoldBlock::opener);
        return block != blocks.end() && block->opener == *line ? &*block : nullptr;
    }

    void FoldingTextBox::paintGutter(PaintEvent& event, TextLayout& layout, const FloatPoint origin,
        const FloatRect& gutter)
    {
        const FloatRect visible = FloatRect::intersection(gutter, event.viewport());
        if (visible.width() <= 0.0f || visible.height() <= 0.0f)
        {
            return;
        }

        Graphics::Canvas& canvas = event.canvas();
        canvas.pushClip(visible);
        if (m_gutterStyle == GutterStyle::Divided)
        {
            const Color dividerInk = event.textRgb(InkGrade::Faint);
            const float dividerX = std::floor(gutter.right) - 0.5f;
            canvas.drawLine({ dividerX, visible.top }, { dividerX, visible.bottom }, dividerInk, 1.0f);
        }

        const Color ink = event.textRgb(InkGrade::Muted);
        const float centerX = gutter.center().x;
        const std::size_t firstLine = layout.lineColumnAt(
            layout.caretPos({ 0.0f, visible.top - origin.y }).pos).line - 1;
        const std::size_t lastLine = layout.lineColumnAt(
            layout.caretPos({ 0.0f, visible.bottom - origin.y }).pos).line - 1;
        const FoldBlocks& blocks = foldBlocks();
        const auto first = std::ranges::lower_bound(blocks, firstLine, {},
            &FoldBlock::opener);
        std::size_t drawnLine = k_maxSize;
        for (auto block = first; block != blocks.end() && block->opener <= lastLine; ++block)
        {
            const std::size_t line = block->opener;
            if (line == drawnLine || isLineHidden(line))
            {
                continue;
            }

            drawnLine = line;
            const FloatRect row = layout.getCaretRect({ layout.paragraphRange(line).start, false });
            const float centerY = origin.y + row.center().y;
            const bool collapsed = std::ranges::binary_search(m_collapsedBlocks, line, {},
                &FoldBlock::opener);
            ChevronPainter::draw(canvas, { centerX, centerY }, ink, collapsed ? -0.25f : 0.0f,
                event.scaleFactor());
        }
        canvas.popClip();
    }

    std::wstring FoldingTextBox::foldClosingTag(const FoldBlock& block) const
    {
        return block.closingTag;
    }

    float FoldingTextBox::closingTagWidth(const FormContext& context, const Text& tag) const
    {
        return std::ceil(textEngine().measureText(context, tag, { k_maxFloat, k_maxFloat },
            false, false, textFormat()).x);
    }

    float FoldingTextBox::foldMarkerWidth(const FormContext& context) const
    {
        float widest = 0.0f;
        for (const auto& [name, tag] : m_closingTags)
        {
            widest = std::max(widest, closingTagWidth(context, tag));
        }
        return context.scale(k_dotGap) + 3.0f * context.scale(k_dotStep) + widest;
    }

    FoldingTextBox::FoldMarker FoldingTextBox::foldMarker(TextLayout& layout,
        const FloatPoint origin, const FoldBlock& block) const
    {
        const TextRange range = layout.paragraphRange(block.opener);
        const std::wstring_view plain = text().plainText();
        const std::wstring_view openingText = plain.substr(range.start, range.length);
        const std::size_t last = openingText.find_last_not_of(L" \t\r");
        const std::size_t length = last == std::wstring_view::npos ? 0 : last + 1;
        const FloatRect caret = layout.getCaretRect({ range.start + length, true });
        const FormContext& context = formContext();
        const float firstDotX = origin.x + caret.left + context.scale(k_dotGap);
        const float dotStep = context.scale(k_dotStep);
        float right = firstDotX + 2.0f * dotStep + context.scaleF(1.0f);
        if (wordWrap() && right > boundsInForm().right)
        {
            return {};
        }

        float tagWidth = 0.0f;
        const auto tag = m_tagsByOpener.find(block.opener);
        if (tag != m_tagsByOpener.end())
        {
            const float width = closingTagWidth(context, *tag->second);
            const float tagRight = firstDotX + 3.0f * dotStep + width;
            if (!wordWrap() || tagRight <= boundsInForm().right)
            {
                tagWidth = width;
                right = tagRight;
            }
        }

        float left = caret.left;
        if (block.openingTag.length && block.openingTag.end() == length)
        {
            const FloatRect start = layout.getCaretRect({
                range.start + block.openingTag.start, false
            });
            if (start.top == caret.top)
            {
                left = start.left;
            }
        }
        return {
            .hiddenLines = block.hiddenLines(),
            .bounds = { origin.x + left, origin.y + caret.top, right, origin.y + caret.bottom },
            .firstDotX = firstDotX,
            .tagWidth = tagWidth,
        };
    }

    FoldingTextBox::FoldMarker FoldingTextBox::foldMarkerAt(const FloatPoint point) const
    {
        if (m_collapsedBlocks.empty() || !visibleRectInForm().contains(point))
        {
            return {};
        }
        const FloatRect bounds = textBounds(formContext(), boundsInForm());
        TextLayout& layout = syncedLayout(formContext(), bounds);
        const FloatPoint origin = anchoredOrigin(bounds, layout.calculatedDimensions(),
            textAnchor());
        const CaretHit hit = layout.caretPos({ 0.0f, point.y - origin.y });
        const std::size_t line = layout.lineColumnAt(hit.pos).line - 1;
        const auto block = std::ranges::lower_bound(m_collapsedBlocks, line, {},
            &FoldBlock::opener);
        if (block == m_collapsedBlocks.end() || block->opener != line || isLineHidden(line))
        {
            return {};
        }
        const FoldMarker marker = foldMarker(layout, origin, *block);
        return marker.bounds.contains(point) ? marker : FoldMarker{};
    }

    void FoldingTextBox::paintFoldMarkers(PaintEvent& event, TextLayout& layout,
        const FloatPoint origin) const
    {
        if (m_collapsedBlocks.empty())
        {
            return;
        }

        Graphics::Canvas& canvas = event.canvas();
        const FloatRect clip = canvas.clipBox();
        const std::size_t firstLine = layout.lineColumnAt(
            layout.caretPos({ 0.0f, clip.top - origin.y }).pos).line - 1;
        const std::size_t lastLine = layout.lineColumnAt(
            layout.caretPos({ 0.0f, clip.bottom - origin.y }).pos).line - 1;
        const auto first = std::ranges::lower_bound(m_collapsedBlocks, firstLine, {},
            &FoldBlock::opener);

        const Color ink = event.textRgb(InkGrade::Muted);
        ControlPaintContext context = event.controlContext();
        context.searcher = nullptr;
        context.currentMatch = {};
        const float dotStep = event.scale(k_dotStep);
        const float dotRadius = event.scaleF(1.0f);
        for (auto block = first; block != m_collapsedBlocks.end() && block->opener <= lastLine;
            ++block)
        {
            if (isLineHidden(block->opener))
            {
                continue;
            }

            const FoldMarker marker = foldMarker(layout, origin, *block);
            if (!marker.hiddenLines.length)
            {
                continue;
            }
            FloatPoint dot = {
                marker.firstDotX,
                marker.bounds.bottom - marker.bounds.height() * 0.25f,
            };
            for (int index = 0; index != 3; ++index)
            {
                canvas.fillCircle(dot, dotRadius, ink);
                dot.x += dotStep;
            }
            if (marker.tagWidth > 0.0f)
            {
                const Text& tag = *m_tagsByOpener.at(block->opener);
                const FloatRect bounds = FloatRect::FromDimensions({ dot.x, marker.bounds.top },
                    { marker.tagWidth, marker.bounds.height() });
                textEngine().drawText(context, bounds, tag,
                    { VerticalTextAnchor::Center, HorizontalTextAnchor::Left }, nullptr, false,
                    textFormat());
            }
        }
    }

    void FoldingTextBox::updateHiddenLines() const
    {
        if (m_pointedFold.hiddenLines.length)
        {
            m_pointedFold = {};
            if (Tooltip::control() == this)
            {
                Tooltip::stopAndHide();
            }
        }
        m_hiddenLines.clear();
        m_tagsByOpener.clear();
        m_closingTags.clear();
        for (const FoldBlock& block : m_collapsedBlocks)
        {
            const TextRange hidden = block.hiddenLines();
            if (!m_hiddenLines.empty() && m_hiddenLines.back().end() > block.opener)
            {
                TextRange& last = m_hiddenLines.back();
                last.length = std::max(last.end(), hidden.end()) - last.start;
            }
            else
            {
                m_hiddenLines.push_back(hidden);
                const std::wstring text = foldClosingTag(block);
                if (!text.empty())
                {
                    const auto tag = m_closingTags.try_emplace(text, text).first;
                    m_tagsByOpener.emplace(block.opener, &tag->second);
                }
            }
        }
        m_layout.setHiddenParagraphs(m_hiddenLines);
    }

    void FoldingTextBox::toggleBlock(const FoldBlock& block)
    {
        const auto at = std::ranges::lower_bound(m_collapsedBlocks, block.opener, {},
            &FoldBlock::opener);
        if (at != m_collapsedBlocks.end() && at->opener == block.opener)
        {
            m_collapsedBlocks.erase(at);
        }
        else
        {
            m_collapsedBlocks.insert(at, block);
        }
        applyFoldChange();
    }

    void FoldingTextBox::applyFoldChange()
    {
        const EditProps* edit = editProps();
        if (!m_collapsedBlocks.empty() && edit && edit->selRange.start != k_maxSize)
        {
            const std::size_t line = caretLineColumn().line - 1;
            const auto block = std::ranges::find_if(m_collapsedBlocks,
                [line](const FoldBlock& candidate){
                    return candidate.opener < line && line < candidate.hiddenLines().end();
                });
            if (block != m_collapsedBlocks.end())
            {
                setCaretPos(m_layout.paragraphRange(block->opener).end());
                scrollIntoViewOnAlign();
            }
        }
        updateHiddenLines();
        foldsChanged();
        invalidateFormAlign();
    }

    void FoldingTextBox::revealCaretBlock()
    {
        const EditProps* edit = editProps();
        if (m_collapsedBlocks.empty() || !edit || edit->selRange.start == k_maxSize
            || edit->selRange.length == k_maxSize)
        {
            return;
        }

        const std::size_t line = caretLineColumn().line - 1;
        if (std::erase_if(m_collapsedBlocks, [line](const FoldBlock& block){
            return block.opener < line && line < block.hiddenLines().end();
        }) != 0)
        {
            updateHiddenLines();
            invalidateFormAlign();
            scrollIntoViewOnAlign();
        }
    }
}
