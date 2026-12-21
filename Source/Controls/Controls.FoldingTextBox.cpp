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
import ClaFi.StdActions;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    CursorShape FoldingTextBox::cursor() const
    {
        return m_pointerInGutter ? CursorShape::Arrow : TextBox::cursor();
    }

    void FoldingTextBox::clearCollapsedBlocks() const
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
            return firstEditedLine < block.hiddenLines().end()
                && lastEditedLine >= block.openingLineIndex;
        });
        for (FoldBlock& block : m_collapsedBlocks)
        {
            if (block.openingLineIndex > lastEditedLine)
            {
                block.openingLineIndex = static_cast<std::size_t>(
                    static_cast<std::ptrdiff_t>(block.openingLineIndex) + lineDelta);
                block.closingLineIndex = static_cast<std::size_t>(
                    static_cast<std::ptrdiff_t>(block.closingLineIndex) + lineDelta);
            }
        }

        if (!m_collapsedBlocks.empty())
        {
            const FoldBlocks& blocks = foldBlocks();
            std::erase_if(m_collapsedBlocks, [&](const FoldBlock& block){
                const auto first = std::ranges::lower_bound(blocks, block.openingLineIndex, {},
                    &FoldBlock::openingLineIndex);
                return first == blocks.end() || *first != block;
            });
        }
        updateHiddenLines();
    }

    bool FoldingTextBox::isLineHidden(const std::size_t line) const
    {
        const auto after = std::ranges::upper_bound(m_hiddenLineRanges, line, {},
            &TextRange::start);
        return after != m_hiddenLineRanges.begin() && line < std::prev(after)->end();
    }

    void FoldingTextBox::collapseBlocks(const std::optional<std::size_t> lineToKeepOpen)
    {
        m_collapsedBlocks.clear();
        std::size_t previousOpener = k_maxSize;
        for (const FoldBlock& block : foldBlocks())
        {
            if (block.openingLineIndex == previousOpener)
            {
                continue;
            }

            previousOpener = block.openingLineIndex;
            if (lineToKeepOpen && block.openingLineIndex <= *lineToKeepOpen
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
        expandBlocksHidingCaret();
        TextBox::caretMoved();
    }

    void FoldingTextBox::mouseMove(MouseMoveEvent& event)
    {
        m_pointerInGutter = gutterBounds().contains(event.posOnForm);
        const TextRange previous = m_hoveredFoldMarker.hiddenLines;
        m_hoveredFoldMarker = m_pointerInGutter ? FoldMarker{} : foldMarkerAt(event.posOnForm);
        TextBox::mouseMove(event);
        if (previous != m_hoveredFoldMarker.hiddenLines)
        {
            Tooltip::hoveredZoneChanged();
        }
    }

    void FoldingTextBox::hoverLeave()
    {
        m_pointerInGutter = false;
        m_hoveredFoldMarker = {};
        TextBox::hoverLeave();
    }

    void FoldingTextBox::nestedAdjustTooltip(AdjustTooltipEvent& event)
    {
        const TextRange lines = m_hoveredFoldMarker.hiddenLines;
        if (!lines.length)
        {
            TextBox::nestedAdjustTooltip(event);
            return;
        }

        const std::size_t start = m_layout.paragraphRange(lines.start).start;
        const std::size_t end = m_layout.paragraphRange(lines.last()).end();
        const Text preview = text().selectedText({ start, end - start });
        event.anchorRect = m_hoveredFoldMarker.bounds;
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
        m_pressStartedInGutter = gutterBounds().contains(event.clickPos());
        if (!m_pressStartedInGutter)
        {
            TextBox::nestedPressDown(event);
            return;
        }

        event.stopPropagation();
        if (const FoldBlock* block = blockAtGutterPoint(event.clickPos()))
        {
            toggleBlockFold(*block);
        }
    }

    void FoldingTextBox::nestedPressUp(PressUpEvent& event)
    {
        if (!std::exchange(m_pressStartedInGutter, false))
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
        if (m_pressStartedInGutter)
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
        ActionList actions = m_foldActions.items();
        std::optional<ScopedPushPop<std::optional<std::size_t>>> activeLine;
        Menu::executeContext(*this, event, actions, [&](AdjustContextPopupEvent& request) {
            TextBox::adjustContextPopup(request);
            if (!request.propagationStopped() && !actions.empty())
                activeLine.emplace(m_gutterMenuLine, line);
        }, { .propagation = ContextPropagation::StopAlways });
    }

    FloatRect FoldingTextBox::scrollHotspot() const
    {
        FloatRect hotspot = TextBox::scrollHotspot();
        const EditProps* edit = editProps();
        if (m_gutterStyle != GutterStyle::None && edit && edit->hasCaret())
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
                event.textBounds.right - maxFoldMarkerWidth(event.formContext()));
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
            const FloatRect bounds = FloatRect::FromSize({ size.x, maxDimensions.y });
            size.y = syncedLayout(event.formContext(), bounds, text).calculatedDimensions().y;
        }
        size.x += gutterWidth;
        if (!wordWrap() && !m_collapsedBlocks.empty())
        {
            size.x += maxFoldMarkerWidth(event.formContext());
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
        const auto [layout, origin] = positionedLayout(event.formContext(), textBounds, text);
        const FloatRect gutter = gutterBounds();
        paintGutter(event, layout, origin, gutter);

        FloatRect textViewport = event.viewport();
        textViewport.left = std::min(textViewport.right, std::max(textViewport.left, gutter.right));
        Graphics::Canvas& canvas = event.canvas();
        const Graphics::ScopedCanvasClip clipScope{ canvas, textViewport };
        paintBehindText(event, layout, origin);
        const DrawTextResult result = TextBox::drawText(event, textBounds, text);
        paintFoldMarkers(event, layout, origin);
        return result;
    }

    void FoldingTextBox::connectFoldActions()
    {
        m_foldActions.connect(*this, {
            .canExpand = [this] { return !m_collapsedBlocks.empty(); },
            .canCollapse = [this] {
                return std::ranges::any_of(foldBlocks(), [this](const FoldBlock& block) {
                    return !std::ranges::binary_search(m_collapsedBlocks,
                        block.openingLineIndex, {}, &FoldBlock::openingLineIndex);
                });
            },
            .expandAll = [this] {
                m_collapsedBlocks.clear();
                applyFoldChange();
            },
            .collapseAll = [this] { collapseBlocks(); },
            .collapseOthers = [this] {
                if (m_gutterMenuLine)
                    collapseBlocks(m_gutterMenuLine);
            },
            .canCollapseOthers = [this] { return m_gutterMenuLine.has_value() && !foldBlocks().empty(); }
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
        const bool firstVisualRowOnly)
    {
        const FloatRect bounds = textBounds(formContext(), boundsInForm());
        const auto [layout, origin] = positionedLayout(formContext(), bounds);
        const float y = point.y - origin.y;
        const std::size_t line = layout.paragraphIndexAtY(y);
        const FloatRect row = layout.getCaretRect(firstVisualRowOnly
            ? CaretHit{ layout.paragraphRange(line).start, false }
            : layout.caretPos({ 0.0f, y }));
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
            &FoldBlock::openingLineIndex);
        return block != blocks.end() && block->openingLineIndex == *line ? &*block : nullptr;
    }

    void FoldingTextBox::paintGutter(PaintEvent& event, TextLayout& layout, const FloatPoint origin,
        const FloatRect& gutter)
    {
        const FloatRect visible = FloatRect::intersection(gutter, event.viewport());
        if (visible.empty())
        {
            return;
        }

        Graphics::Canvas& canvas = event.canvas();
        const Graphics::ScopedCanvasClip clipScope{ canvas, visible };
        if (m_gutterStyle == GutterStyle::Divided)
        {
            const Color dividerInk = event.textRgb(InkGrade::Faint);
            const float dividerX = std::floor(gutter.right) - 0.5f;
            canvas.drawLine({ dividerX, visible.top }, { dividerX, visible.bottom }, dividerInk, 1.0f);
        }

        const Color ink = event.textRgb(InkGrade::Muted);
        const float centerX = gutter.centerX();
        const std::size_t firstLine = layout.paragraphIndexAtY(visible.top - origin.y);
        const std::size_t lastLine = layout.paragraphIndexAtY(visible.bottom - origin.y);
        const FoldBlocks& blocks = foldBlocks();
        const auto first = std::ranges::lower_bound(blocks, firstLine, {},
            &FoldBlock::openingLineIndex);
        std::size_t drawnLine = k_maxSize;
        for (auto block = first; block != blocks.end() && block->openingLineIndex <= lastLine;
            ++block)
        {
            const std::size_t line = block->openingLineIndex;
            if (line == drawnLine || isLineHidden(line))
            {
                continue;
            }

            drawnLine = line;
            const FloatRect row = layout.getCaretRect({ layout.paragraphRange(line).start, false });
            const float centerY = origin.y + row.centerY();
            const bool collapsed = std::ranges::binary_search(m_collapsedBlocks, line, {},
                &FoldBlock::openingLineIndex);
            ChevronPainter::draw(canvas, { centerX, centerY }, ink, collapsed ? -0.25f : 0.0f,
                event.scaleFactor());
        }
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

    float FoldingTextBox::maxFoldMarkerWidth(const FormContext& context) const
    {
        float widest = 0.0f;
        for (const auto& [name, tag] : m_closingTagCache)
        {
            widest = std::max(widest, closingTagWidth(context, tag));
        }
        return context.scale(k_dotGap) + 3.0f * context.scale(k_dotStep) + widest;
    }

    FoldingTextBox::FoldMarker FoldingTextBox::foldMarker(TextLayout& layout,
        const FloatPoint origin, const FoldBlock& block) const
    {
        const TextRange range = layout.paragraphRange(block.openingLineIndex);
        const std::wstring_view plain = text().plainText();
        const std::wstring_view openingText = range.viewOf(plain);
        const std::size_t length = rightTrimmedView(openingText, L" \t\r").size();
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
        const auto tag = m_closingTagsByOpeningLine.find(block.openingLineIndex);
        if (tag != m_closingTagsByOpeningLine.end())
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
        const auto [layout, origin] = positionedLayout(formContext(), bounds);
        const std::size_t line = layout.paragraphIndexAtY(point.y - origin.y);
        const auto block = std::ranges::lower_bound(m_collapsedBlocks, line, {},
            &FoldBlock::openingLineIndex);
        if (block == m_collapsedBlocks.end() || block->openingLineIndex != line
            || isLineHidden(line))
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
        const std::size_t firstLine = layout.paragraphIndexAtY(clip.top - origin.y);
        const std::size_t lastLine = layout.paragraphIndexAtY(clip.bottom - origin.y);
        const auto first = std::ranges::lower_bound(m_collapsedBlocks, firstLine, {},
            &FoldBlock::openingLineIndex);

        const Color ink = event.textRgb(InkGrade::Muted);
        ControlPaintContext context = event.controlContext();
        context.searcher = nullptr;
        context.currentMatch = {};
        const float dotStep = event.scale(k_dotStep);
        const float dotRadius = event.scaleF(1.0f);
        for (auto block = first;
            block != m_collapsedBlocks.end() && block->openingLineIndex <= lastLine; ++block)
        {
            if (isLineHidden(block->openingLineIndex))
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
                const Text& tag = *m_closingTagsByOpeningLine.at(block->openingLineIndex);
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
        if (m_hoveredFoldMarker.hiddenLines.length)
        {
            m_hoveredFoldMarker = {};
            if (Tooltip::control() == this)
            {
                Tooltip::stopAndHide();
            }
        }
        m_hiddenLineRanges.clear();
        m_closingTagsByOpeningLine.clear();
        m_closingTagCache.clear();
        for (const FoldBlock& block : m_collapsedBlocks)
        {
            const TextRange hidden = block.hiddenLines();
            if (!m_hiddenLineRanges.empty()
                && m_hiddenLineRanges.back().end() > block.openingLineIndex)
            {
                TextRange& last = m_hiddenLineRanges.back();
                last = last.covering(hidden);
            }
            else
            {
                m_hiddenLineRanges.push_back(hidden);
                const std::wstring text = foldClosingTag(block);
                if (!text.empty())
                {
                    const auto tag = m_closingTagCache.try_emplace(text, text).first;
                    m_closingTagsByOpeningLine.emplace(block.openingLineIndex, &tag->second);
                }
            }
        }
        m_layout.setHiddenParagraphs(m_hiddenLineRanges);
    }

    void FoldingTextBox::toggleBlockFold(const FoldBlock& block)
    {
        const auto at = std::ranges::lower_bound(m_collapsedBlocks, block.openingLineIndex, {},
            &FoldBlock::openingLineIndex);
        if (at != m_collapsedBlocks.end() && at->openingLineIndex == block.openingLineIndex)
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
        if (!m_collapsedBlocks.empty() && edit && edit->hasCaret())
        {
            const std::size_t line = caretLineColumn().line - 1;
            const auto block = std::ranges::find_if(m_collapsedBlocks,
                [line](const FoldBlock& candidate){
                    return candidate.hiddenLines().contains(line);
                });
            if (block != m_collapsedBlocks.end())
            {
                setCaretPos(m_layout.paragraphRange(block->openingLineIndex).end());
                scrollIntoViewOnAlign();
            }
        }
        updateHiddenLines();
        foldsChanged();
        invalidateFormAlign();
    }

    void FoldingTextBox::expandBlocksHidingCaret()
    {
        const EditProps* edit = editProps();
        if (m_collapsedBlocks.empty() || !edit || !edit->hasCaret()
            || edit->selRange.length == k_maxSize)
        {
            return;
        }

        const std::size_t line = caretLineColumn().line - 1;
        if (std::erase_if(m_collapsedBlocks, [line](const FoldBlock& block){
            return block.hiddenLines().contains(line);
        }) != 0)
        {
            updateHiddenLines();
            invalidateFormAlign();
            scrollIntoViewOnAlign();
        }
    }
}
