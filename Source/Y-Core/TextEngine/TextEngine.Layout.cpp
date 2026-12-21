module ClaFi.Core.TextEngine.Layout;

import ClaFi.Diagnostic.Log;
import ClaFi.Diagnostic.Options;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.BakedText;
import ClaFi.Core.TextEngine.Mono;
import ClaFi.Core.TextEngine.Searcher;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.InkWell;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi
{
    FontRequest INativeTextLayout::BuildParams::leadingFont() const
    {
        const auto leading = [this](const auto& spans, const auto& fallback) {
            if (isEmpty && !spans.empty())
                return spans.back().value;
            for (const auto& span : spans)
            {
                if (span.range.contains(0))
                    return span.value;
                if (span.range.start > 0)
                    break;
            }
            return fallback;
        };
        return {
            leading(families, baseFont.family),
            leading(sizes, baseFont.size) * scaleFactor,
            leading(weights, baseFont.weight),
            leading(styles, baseFont.style)
        };
    }

    // Release unused native layouts after measurement. See TextEngine-Types#paragraphlayouttracker
    constexpr bool k_releaseNativeLayouts = false;
    // How many native layouts a layout holds between draws, when measured ones are given back.
    constexpr std::size_t k_nativeLayoutBudget = 256;

    // Inline objects arrive in text order as well, and each one occupies a character of its own,
    // so the same walk applies with the object's position in place of a span's range: the cursor
    // names the first object that can still fall inside the paragraph being asked about.
    static void advanceInlineCursor(const std::vector<std::pair<std::size_t, BakedInlineObject>>& objects,
        std::size_t& cursor, std::size_t pStart)
    {
        while (cursor != objects.size() && objects[cursor].first < pStart)
            ++cursor;
    }

    // Where advanceInlineCursor would carry a cursor from zero, found by bisection.
    static std::size_t inlineCursorAt(
        const std::vector<std::pair<std::size_t, BakedInlineObject>>& objects, std::size_t pStart)
    {
        const auto reached = std::partition_point(objects.begin(), objects.end(),
            [pStart](const std::pair<std::size_t, BakedInlineObject>& object){
                return object.first < pStart;
            });
        return static_cast<std::size_t>(reached - objects.begin());
    }

    // How far the span the cursor names reaches into a paragraph: none of it, the whole of it,
    // or a part - which is a paragraph carrying more than one value, since the spans are
    // contiguous and a second one takes over where the first ends. The cursor names the first
    // span that can still reach the paragraph, so the span at its start is that one or none. A
    // span beginning exactly where an empty paragraph stands reaches none of it, the same answer
    // collectLocalSpans gives.
    enum class SpanReach
    {
        None,
        Whole,
        Part
    };

    template <typename TSpan>
    static SpanReach spanReach(const std::vector<TSpan>& spans, std::size_t cursor,
        std::size_t pStart, std::size_t pEnd)
    {
        if (cursor == spans.size() || spans[cursor].range.start >= pEnd)
            return SpanReach::None;
        if (spans[cursor].range.start > pStart)
            return SpanReach::Part;
        return spans[cursor].range.end() >= pEnd ? SpanReach::Whole : SpanReach::Part;
    }

    static TextRange getLocalRange(const TextRange& globalRange, std::size_t pStart, std::size_t pEnd)
    {
        if (!globalRange.hasText())
            return {};
        if (pStart == pEnd && globalRange.start < pStart && globalRange.end() > pStart)
            return { 0, 0 };

        TextRange local = globalRange.overlap({ pStart, pEnd - pStart });
        if (local.length)
            local.start -= pStart;
        return local;
    }

    // Fills the caller's buffer rather than answering with one, so a paragraph after the first
    // reuses what the paragraph before it grew.
    template <typename TSpan>
    static void collectLocalSpans(const std::vector<TSpan>& globalSpans, std::size_t pStart,
        std::size_t pEnd, std::size_t cursor, std::vector<TSpan>& localSpans)
    {
        localSpans.clear();
        for (std::size_t i = cursor; i != globalSpans.size(); ++i)
        {
            const TSpan& span = globalSpans[i];
            if (span.range.start >= pEnd)
                break;
            if (span.range.end() <= pStart)
                continue;

            TSpan localSpan = span;
            if (span.range.length)
                localSpan.range = getLocalRange(span.range, pStart, pEnd);
            else
                localSpan.range.start -= pStart;
            localSpans.push_back(localSpan);
        }
    }

    // Selected text carries its own color through the selection instead of being repainted in
    // one ink: the rule is applied to whatever each span already holds, so a gray run stays gray
    // under the band and an accent run stays accent. The part of the selection no span covers is
    // the default ink, and it is given a span of its own here - the renderer falls back to the
    // default color for an uncovered range and knows nothing about the rule.
    //
    // Spans arrive in order and do not overlap, which is what lets one sweep both split them and
    // fill the gaps between them.
    // spans and result are read and written in step, so they must be different buffers.
    static void collectSelectionInk(std::span<const ColorSpan> spans,
        const TextRange& selection, const ControlPaintContext& theme,
        std::vector<ColorSpan>& result)
    {
        auto rgbOf = [&](const ColorDef& value) {
            Hsl hsl = value.index() == 0
                ? theme.inkHsl(std::get<0>(value))
                : Hsl{ std::get<1>(value) };
            // Read in the direction the control stands in, so a box inside an element carried
            // across the theme moves its selected ink the way it still has room to move.
            return theme.selectionInkHsl(hsl).toColor();
        };

        const std::size_t selectionEnd = selection.end();
        const ColorDef defaultInk{ rgbOf(ColorDef{InkWell::textInk() }) };

        result.clear();
        result.reserve(spans.size() + 2);
        std::size_t filledTo = selection.start;

        for (const ColorSpan& span : spans)
        {
            const TextRange selected = span.range.overlap(selection);
            if (!selected.length)
            {
                result.push_back(span);
                continue;
            }
            if (filledTo < selected.start)
                result.push_back({ { filledTo, selected.start - filledTo }, defaultInk });
            if (span.range.start < selected.start)
                result.push_back({ { span.range.start, selected.start - span.range.start }, span.value });
            result.push_back({ selected, ColorDef{ rgbOf(span.value) } });
            filledTo = selected.end();
            if (filledTo < span.range.end())
                result.push_back({ { filledTo, span.range.end() - filledTo }, span.value });
        }

        if (filledTo < selectionEnd)
            result.push_back({ { filledTo, selectionEnd - filledTo }, defaultInk });
    }

    // The overlay's spans laid over the paragraph's own: where an overlay span stands its color
    // is drawn, and everywhere else the paragraph keeps what it states. Both arrive in order and
    // without overlap, so one sweep carries both, and a base span is cut wherever an overlay span
    // begins or ends inside it.
    // base and result are read and written in step, so they must be different buffers.
    static void mergeOverlayColors(std::span<const ColorSpan> base,
        std::span<const ColorSpan> overlay, std::vector<ColorSpan>& result)
    {
        result.clear();
        result.reserve(base.size() + overlay.size() * 2);

        std::size_t next = 0;
        for (const ColorSpan& span : base)
        {
            std::size_t at = span.range.start;
            const std::size_t end = span.range.end();
            while (at < end)
            {
                advanceSpanCursor(overlay, next, at);

                if (next == overlay.size() || overlay[next].range.start >= end)
                {
                    result.push_back({ { at, end - at }, span.value });
                    at = end;
                    break;
                }

                const ColorSpan& over = overlay[next];
                const TextRange covered = over.range.length
                    ? over.range.overlap({ at, end - at })
                    : over.range;
                if (covered.start > at)
                    result.push_back({ { at, covered.start - at }, span.value });
                result.push_back({ covered, over.value });
                at = covered.end();
            }
        }
    }

    // What a selected newline shows. A newline carries no width of its own, so a row the
    // selection runs through would end flush with its last glyph, and a row with no text would
    // show nothing at all. The share is of the row's own height, which holds the band in
    // proportion across font sizes and scale factors with no measurement of its own.
    constexpr float k_newlineBandHeightShare = 0.25f;
    // The space between paragraphs joined on the last visible line, in line heights.
    constexpr float k_joinGap = 0.25f;

    // How far under the baseline a link's underline stands, as a share of the room its line has
    // below the baseline. The font's own underline position is not read. See TextEngine-Types#links
    constexpr float k_underlineDescentShare = 0.3f;
    // How far the underline stands off a glyph it would cross, in its own thicknesses, on each
    // side of the ink. See TextEngine-Types#links
    constexpr float k_underlineInkGap = 1.0f;

    // How far a line may reach past its box and still fit it. The box a paint asks about is a
    // measured size read back out of a rect built from it, and a float sum can give it back a
    // ULP short - a strict test then finds a box exactly as tall as its text too small, and the
    // text collapses and fades. A tenth of a pixel is invisible either way.
    constexpr float k_fitTolerance = 0.1f;

    // How far a line may reach past the width it is aligned in and still be aligned - the rule
    // the native layouts apply, kept here for the lines this layout places itself.
    constexpr float k_alignTolerance = 0.1f;

    [[nodiscard]] static float balancedParagraphWidth(const INativeTextLayout::BuildParams& normal,
        std::span<const NativeLineMetrics> lines)
    {
        constexpr float k_shortLineRatio = 0.5f;
        constexpr int k_widthProbes = 8;
        if (lines.size() < 2)
            return normal.availableWidth;

        const auto [shortest, widest] = std::ranges::minmax_element(lines, {},
            &NativeLineMetrics::width);
        const float lastLineWidth = lines.back().width;
        if (lastLineWidth >= widest->width * k_shortLineRatio
            || widest->width > normal.availableWidth + k_fitTolerance
            || std::ranges::any_of(lines, &NativeLineMetrics::isTrimmed))
        {
            return normal.availableWidth;
        }

        std::unique_ptr<INativeTextLayout> probe = createNativeTextLayout();
        INativeTextLayout::BuildParams candidate = normal;
        std::vector<NativeLineMetrics> candidateLines;
        candidateLines.reserve(lines.size() + 1);
        float narrowWidth = 1.0f;
        float wideWidth = normal.availableWidth;
        float bestWidth = wideWidth;
        float bestSpread = widest->width - shortest->width;
        for (int attempt = 0; attempt < k_widthProbes; ++attempt)
        {
            candidate.availableWidth = (narrowWidth + wideWidth) * 0.5f;
            probe->build(candidate);
            candidateLines.clear();
            probe->appendLineMetrics(candidateLines);
            if (candidateLines.size() > lines.size())
            {
                narrowWidth = candidate.availableWidth;
                continue;
            }

            const auto [candidateShortest, candidateWidest] = std::ranges::minmax_element(
                candidateLines, {}, &NativeLineMetrics::width);
            if (candidateWidest != candidateLines.end()
                && candidateWidest->width > candidate.availableWidth + k_fitTolerance)
            {
                narrowWidth = candidate.availableWidth;
                continue;
            }

            wideWidth = candidate.availableWidth;
            if (candidateLines.size() != lines.size() || candidateLines.back().width <= lastLineWidth
                || std::ranges::any_of(candidateLines, &NativeLineMetrics::isTrimmed))
            {
                continue;
            }

            const float spread = candidateWidest->width - candidateShortest->width;
            if (spread + k_fitTolerance < bestSpread)
            {
                bestSpread = spread;
                bestWidth = candidate.availableWidth;
            }
        }
        return bestWidth;
    }

    // Shaped as nothing: an empty paragraph is built from it, and it stands in for a line end.
    constexpr wchar_t k_zeroWidthSpace = 0x200B;

    // A character the native engine ends a line at by itself - a row is cut by '\n' alone.
    static bool isNativeLineEnd(const wchar_t character)
    {
        switch (character)
        {
            case L'\r':
            case L'\v':
            case L'\f':
            case 0x0085:
            case 0x2028:
            case 0x2029:
                return true;
            default:
                return false;
        }
    }

    // The slice for the native engine, its own line ends replaced one for one, positions kept.
    [[nodiscard]] static std::wstring_view withoutNativeLineEnds(const std::wstring_view slice,
        std::wstring& buffer)
    {
        if (std::ranges::none_of(slice, isNativeLineEnd))
            return slice;

        buffer.assign(slice);
        for (wchar_t& character : buffer)
        {
            if (isNativeLineEnd(character))
                character = k_zeroWidthSpace;
        }

        return buffer;
    }

    // Whether this paragraph shows the band standing for the newline the selection runs through
    // it by, which is the question of whether that newline is selected at all.
    //
    // **Which** newline that is, is the caret's. A selection runs from where it was opened toward
    // the caret, so a caret below this paragraph carries it out through the newline that **ends**
    // the paragraph, and a caret above carries it out through the newline that **opens** it - the
    // one ending the row above, at textStart - 1. EditProps::caretOnLeft is that direction, and the
    // whole of the mirror is this pair: the end swaps with the start, and the row with none below
    // it swaps with the row with none above. A paragraph's own range stops short of both
    // newlines - TextEngine::paragraphAt is where that split is stated - so neither position is
    // one the range covers.
    static bool isNewlineBandDrawn(const EditProps& editProps,
        const ParagraphLayoutState& paragraph, bool isFirstRow, bool isLastRow)
    {
        const TextRange& selection = editProps.selRange;
        if (!selection.hasText())
            return false;

        if (editProps.caretOnLeft)
        {
            if (isFirstRow)
                return false;

            return selection.contains(paragraph.textStart - 1);
        }

        if (isLastRow)
            return false;

        return selection.contains(paragraph.textStart + paragraph.textLength);
    }


    FloatPoint anchoredOrigin(const FloatRect& bounds, const ScaledSize calculated,
        const TextAnchor anchor)
    {
        FloatPoint origin = bounds.topLeft();
        switch (anchor.vertical)
        {
            case VerticalTextAnchor::Center:
                origin.y += (bounds.height() - calculated.y) / 2.0f;
                break;
            case VerticalTextAnchor::Bottom:
                origin.y = bounds.bottom - calculated.y;
                break;
            case VerticalTextAnchor::Top:
                break;
        }
        // None makes no block: the layout placed its lines across the bounds width, and nothing
        // moves them. Any other anchor moves the block the text measures, inside which the layout
        // placed them - see UI-Types#horizontaltextanchor.
        switch (anchor.horizontal)
        {
            case HorizontalTextAnchor::Center:
                origin.x += (bounds.width() - calculated.x) / 2.0f;
                break;
            case HorizontalTextAnchor::Right:
                origin.x = bounds.right - calculated.x;
                break;
            case HorizontalTextAnchor::None:
            case HorizontalTextAnchor::Left:
                break;
        }
        return origin;
    }

    // ParagraphLayoutTracker

    void ParagraphLayoutTracker::clear()
    {
        m_retainedParagraphIndices.clear();
        m_drawnFirst = k_maxSize;
        m_drawnLast = 0;
    }

    void ParagraphLayoutTracker::trackParagraph(std::size_t paragraph)
    {
        m_retainedParagraphIndices.push_back(paragraph);
    }

    void ParagraphLayoutTracker::applyParagraphEdit(std::size_t first, std::size_t replaced,
        std::size_t inserted)
    {
        const std::size_t end = first + replaced;
        std::erase_if(m_retainedParagraphIndices, [first, end](std::size_t paragraph){
            return paragraph >= first && paragraph < end;
        });
        for (std::size_t& paragraph : m_retainedParagraphIndices)
        {
            if (paragraph >= end)
                paragraph = paragraph - replaced + inserted;
        }

        // Where an edit leaves the caret, which is where the next draw is likely to look.
        m_drawnFirst = inserted != 0 ? first + inserted - 1 : first;
        m_drawnLast = m_drawnFirst;
    }

    void ParagraphLayoutTracker::beginDraw()
    {
        m_drawing = true;
        m_previousFirstDrawn = m_drawnFirst;
        m_previousLastDrawn = m_drawnLast;
        m_drawnFirst = k_maxSize;
        m_drawnLast = 0;
    }

    void ParagraphLayoutTracker::recordDrawnParagraph(std::size_t paragraph)
    {
        m_drawnFirst = std::min(m_drawnFirst, paragraph);
        m_drawnLast = std::max(m_drawnLast, paragraph);
    }

    void ParagraphLayoutTracker::endDraw()
    {
        m_drawing = false;
        // A draw clipped out of the view entirely says nothing about where the view is.
        if (m_drawnFirst > m_drawnLast)
        {
            m_drawnFirst = m_previousFirstDrawn;
            m_drawnLast = m_previousLastDrawn;
        }
    }

    std::span<const std::size_t> ParagraphLayoutTracker::trimToBudget(std::size_t budget)
    {
        m_releasedParagraphIndices.clear();
        if (m_retainedParagraphIndices.size() <= budget)
            return m_releasedParagraphIndices;

        // The drawn range is kept whatever the budget says, so only what lies outside it competes.
        const auto covered = std::partition(
            m_retainedParagraphIndices.begin(), m_retainedParagraphIndices.end(),
            [this](std::size_t paragraph){
                return distanceFromDrawnRange(paragraph) != 0;
            });
        const std::size_t outside = static_cast<std::size_t>(
            covered - m_retainedParagraphIndices.begin());
        const std::size_t released = std::min(m_retainedParagraphIndices.size() - budget, outside);
        std::nth_element(m_retainedParagraphIndices.begin(),
            m_retainedParagraphIndices.begin() + released, covered,
            [this](std::size_t left, std::size_t right){
                return distanceFromDrawnRange(left) > distanceFromDrawnRange(right);
            });

        m_releasedParagraphIndices.assign(m_retainedParagraphIndices.begin(),
            m_retainedParagraphIndices.begin() + released);
        m_retainedParagraphIndices.erase(m_retainedParagraphIndices.begin(),
            m_retainedParagraphIndices.begin() + released);
        return m_releasedParagraphIndices;
    }

    std::size_t ParagraphLayoutTracker::distanceFromDrawnRange(std::size_t paragraph) const
    {
        // Before any draw the top of the text stands for the view.
        if (m_drawnFirst > m_drawnLast)
            return paragraph;
        if (paragraph < m_drawnFirst)
            return m_drawnFirst - paragraph;
        if (paragraph > m_drawnLast)
            return paragraph - m_drawnLast;
        return 0;
    }

    // TextLayout

    void TextLayout::setEventPhase(EventPhase eventPhase)
    {
        if (m_eventPhase != eventPhase)
        {
            m_eventPhase = eventPhase;
            invalidate();
        }
    }

    void TextLayout::setText(const Text& text)
    {
        m_text = &text;
        m_hoveredLink = {};
        invalidate();
    }

    void TextLayout::setFormat(const TextFormat* format)
    {
        if (m_format.matches(format))
            return;
        m_format = format ? *format : TextFormat{};
        invalidate();
    }

    // **One** paragraph re-shaped, and every paragraph after it moved. What makes that sound is
    // that a paragraph is an independent shaping: its own native layout, broken from its own slice
    // of the text. An edit that stays inside one of them cannot change what any other one says,
    // only where its characters start and where its lines sit.
    //
    // Everything this declines is a case where that stops being true, and the caller's setText is
    // the answer to all of them.
    bool TextLayout::applyTextEdit(const Text& text, TextEdit edit)
    {
        m_hoveredLink = {};
        // Nothing shaped is nothing to keep, and a first build is what setText is for.
        if (!m_layoutValid || m_paragraphs.empty() || edit.replacedRange.start == k_maxSize)
            return false;
        // An edit before the boundary can move an untouched paragraph across it.
        if (m_wrapMode == LineWrapMode::Balanced && edit.replacedRange.start < m_firstBalancedPosition)
            return false;

        // The paragraphs the edit reaches, looked for in the list as it still stands - which is
        // stated in the coordinates of the text **before** the edit, the same ones the edit is. A
        // position at the very end of a paragraph belongs to it: the newline that ends it is not
        // part of its range, so an insertion there goes in front of that newline, and a deletion
        // that takes it reaches into the paragraph after. So the first paragraph is the first
        // whose end is not before the edit, and the last is the first whose end is not before
        // the edit's - the ends are in order, so each is a binary search.
        const std::size_t editEnd = edit.replacedRange.end();
        auto endsBefore = [](const ParagraphLayoutState& paragraph, std::size_t position){
            return paragraph.textStart + paragraph.textLength < position;
        };
        const auto firstReached = std::lower_bound(m_paragraphs.begin(), m_paragraphs.end(),
            edit.replacedRange.start, endsBefore);
        if (firstReached == m_paragraphs.end())
            return false;
        const std::size_t firstIndex = static_cast<std::size_t>(
            firstReached - m_paragraphs.begin());

        const auto lastReached = std::lower_bound(firstReached, m_paragraphs.end(), editEnd,
            endsBefore);
        const std::size_t lastIndex = lastReached == m_paragraphs.end()
            ? m_paragraphs.size() - 1
            : static_cast<std::size_t>(lastReached - m_paragraphs.begin());

        // From here the text this was built from is gone whatever happens, so every refusal below
        // leaves the layout invalidated for the setText that follows it.
        m_text = &text;
        m_bakedText.rebuild(*m_text, m_format, m_editable);

        // What lies outside the slice did not change in number, so what the rebuild came to is
        // what says how many paragraphs the slice became: fewer where a newline went, more where
        // one arrived, the same where the edit was ordinary.
        const std::size_t leading = firstIndex;
        const std::size_t trailing = m_paragraphs.size() - lastIndex - 1;
        if (m_bakedText.paragraphs().size() <= leading + trailing)
        {
            invalidate();
            return false;
        }
        const std::size_t newSliceCount = m_bakedText.paragraphs().size() - leading - trailing;

        // Broken at the width their neighbors were broken at, not at the box the layout holds
        // now - otherwise these are the only paragraphs in the document that wrap differently.
        // The slice's lines are shaped into a pool of their own and spliced into the layout's
        // below, where the old paragraphs' lines stood.
        SpanCursors cursors;
        std::vector<ParagraphLayoutState> slice;
        slice.reserve(newSliceCount);
        Lines sliceLines;
        for (std::size_t i = 0; i != newSliceCount; ++i)
        {
            ParagraphLayoutState state = shapeParagraph(m_bakedText.paragraphs()[leading + i],
                m_builtBoundsX, cursors, sliceLines);
            // A slice longer than the budget keeps the layouts at its end, where the edit ended.
            if constexpr (k_releaseNativeLayouts)
            {
                if (newSliceCount - i > k_nativeLayoutBudget)
                    state.nativeLayout.reset();
            }
            slice.push_back(std::move(state));
        }

        // Assigned over where the count held, which is every edit that typed no newline and took
        // none out. Spliced where it moved, and moving the tail of the vector is what a newline
        // costs - a walk over pointers, against re-shaping the document.
        const std::size_t oldSliceCount = lastIndex - firstIndex + 1;
        const std::size_t oldLineStart = m_paragraphs[firstIndex].lineStart;
        const std::size_t oldLineEnd = m_paragraphs[lastIndex].lineStart
            + m_paragraphs[lastIndex].lineCount;
        for (ParagraphLayoutState& state : slice)
            state.lineStart += oldLineStart;
        if (newSliceCount == oldSliceCount)
        {
            for (std::size_t i = 0; i != newSliceCount; ++i)
                m_paragraphs[firstIndex + i] = std::move(slice[i]);
        }
        else
        {
            m_paragraphs.erase(m_paragraphs.begin() + firstIndex,
                m_paragraphs.begin() + lastIndex + 1);
            m_paragraphs.insert(m_paragraphs.begin() + firstIndex,
                std::make_move_iterator(slice.begin()), std::make_move_iterator(slice.end()));
        }

        if constexpr (k_releaseNativeLayouts)
        {
            m_layoutTracker.applyParagraphEdit(firstIndex, oldSliceCount, newSliceCount);
            for (std::size_t i = firstIndex; i != firstIndex + newSliceCount; ++i)
            {
                if (m_paragraphs[i].nativeLayout)
                    m_layoutTracker.trackParagraph(i);
            }
            releaseNativeLayouts(m_layoutTracker.trimToBudget(k_nativeLayoutBudget));
        }

        // The lines likewise: assigned over where the count held, which a re-shaped paragraph
        // that broke into the same number of rows leaves it, and spliced where it moved. Moving
        // the tail here is a copy of plain records, cheaper than the walk over pointers above.
        const std::ptrdiff_t lineDelta = static_cast<std::ptrdiff_t>(sliceLines.size())
            - static_cast<std::ptrdiff_t>(oldLineEnd - oldLineStart);
        if (lineDelta == 0)
        {
            std::copy(sliceLines.begin(), sliceLines.end(), m_lines.begin() + oldLineStart);
        }
        else
        {
            m_lines.erase(m_lines.begin() + oldLineStart, m_lines.begin() + oldLineEnd);
            m_lines.insert(m_lines.begin() + oldLineStart, sliceLines.begin(), sliceLines.end());
        }

        // Guards the walk below, which reads the two lists in step.
        if (m_paragraphs.size() != m_bakedText.paragraphs().size())
            noReach("An incremental text edit left a paragraph count the text does not have");

        const std::ptrdiff_t textDelta = edit.delta();

        // The untouched paragraphs keep their shaping. Their offsets into the text and the
        // line pool change by the characters and lines the edit added or removed.
        for (std::size_t i = firstIndex + newSliceCount; i != m_paragraphs.size(); ++i)
        {
            ParagraphLayoutState& paragraph = m_paragraphs[i];
            paragraph.textStart = static_cast<std::size_t>(
                static_cast<std::ptrdiff_t>(paragraph.textStart) + textDelta);
            paragraph.lineStart = static_cast<std::size_t>(
                static_cast<std::ptrdiff_t>(paragraph.lineStart) + lineDelta);

            // The shift is the only thing here that computes where a paragraph stands rather than
            // reading it off a shaping, so it is checked against the text the rebuild just
            // produced. Free: this is the walk the shift needs anyway.
            const ParagraphStyle& stated = m_bakedText.paragraphs()[i];
            if (paragraph.textStart != stated.range.start
                || paragraph.textLength != stated.range.length)
            {
                noReach("An incremental text edit put a paragraph where the text has none");
            }
        }

        // The same check for the pool: the last paragraph's run has to end where the pool does.
        const ParagraphLayoutState& last = m_paragraphs.back();
        if (last.lineStart + last.lineCount != m_lines.size())
            noReach("An incremental text edit left lines no paragraph names");

        placeVisibleParagraphs();

        // A justified paragraph shaped here is stretched to the width the rest stand in. Where
        // that width moved, ensurePlacement places every paragraph again.
        if (placementWidth() == m_placedWidth)
        {
            for (std::size_t i = firstIndex; i != firstIndex + newSliceCount; ++i)
                alignParagraph(m_paragraphs[i], m_placedWidth);
        }

        return true;
    }

    void TextLayout::setBoundsAndScale(MaxSize bounds, ScaleFactor scaleFactor)
    {
        // A scale is shaped from and a width usually is - but a width the lines already fit is
        // not, see acceptsWidth. A height never is: it leaves every glyph where it stands and
        // changes only what the fit to the box comes to, which is read off the lines again.
        if (m_scaleFactor != scaleFactor || !acceptsWidth(bounds.x))
            invalidate();
        else if (m_bounds != bounds)
            m_verticalValid = false;

        m_bounds = bounds;
        m_scaleFactor = scaleFactor;
    }

    void TextLayout::setEditable(bool editable)
    {
        if (m_editable != editable)
        {
            m_editable = editable;
            invalidate();
        }
    }

    void TextLayout::setWrap(bool wrap)
    {
        setWrapMode(wrap ? LineWrapMode::Normal : LineWrapMode::None);
    }

    void TextLayout::setWrapMode(LineWrapMode mode, std::size_t firstBalancedPosition)
    {
        if (mode != LineWrapMode::Balanced)
            firstBalancedPosition = 0;
        if (m_wrapMode == mode && m_firstBalancedPosition == firstBalancedPosition)
            return;

        m_wrapMode = mode;
        m_firstBalancedPosition = firstBalancedPosition;
        invalidate();
    }

    void TextLayout::setCellFallback(const CellFallback value)
    {
        if (m_cellFallback == value)
            return;

        m_cellFallback = value;
        invalidate();
    }

    void TextLayout::setHorizontalAnchor(const HorizontalTextAnchor value)
    {
        m_anchor = value;
    }

    void TextLayout::setBreakWidth(float value)
    {
        if (m_breakWidth == value)
            return;

        m_breakWidth = value;
        invalidate();
    }

    void TextLayout::setColorOverlay(const ColorOverlay* overlay)
    {
        m_colorOverlay = overlay;
    }

    void TextLayout::setHoveredLink(TextRange link)
    {
        m_hoveredLink = link;
    }

    void TextLayout::setHiddenParagraphs(std::vector<TextRange> ranges)
    {
        if (m_hiddenParagraphs == ranges)
            return;

        m_hiddenParagraphs = std::move(ranges);
        ++m_visibilityRevision;
        if (m_layoutValid)
            placeVisibleParagraphs();
    }

    DrawTextResult TextLayout::draw(
        ControlPaintContext& controlContext,
        FloatPoint position,
        const EditProps* editProps, TextRangeGeometry* geometry)
    {
        if (geometry)
        {
            geometry->rects.clear();
        }
        auto nativeCanvas = controlContext.canvas().backend();
        if (!nativeCanvas)
            return {};

        ensureLayout();
        if (geometry)
        {
            geometry->rects = rangeRects(geometry->range);
            for (FloatRect& rect : geometry->rects)
            {
                rect.offset(position);
            }
        }
        if constexpr (k_releaseNativeLayouts)
            m_layoutTracker.beginDraw();
        DrawTextResult result{ .drawn = true, .trimmed = !m_globalLineFades.empty() };


        // What is on screen, read before the layout narrows the clip to its own box. Control::paint
        // pushes the control's viewport already narrowed to the dirty rect, so this is the band a
        // glyph has to fall in to be seen by anyone. A paragraph outside it draws nothing, and
        // DirectWrite is told about lines rather than asked which ones matter - so a text taller
        // than its viewport spends the frame proving that, one glyph run at a time.
        const FloatRect& canvasClipBox = controlContext.canvas().clipBox();
        // The native layout joins wrapped lines within a paragraph. The next paragraph
        // continues at the end of those lines, on the same baseline and under the same fade.
        const float collapseBaseline = m_globalCollapseBaseline;
        std::optional<float> tail;

        TextDrawBuffers& buffers = g_textDrawBuffers;
        {
            const Graphics::ScopedCanvasClip clipScope{ controlContext.canvas(),
                FloatRect::FromDimensions(position, m_bounds) };
            std::size_t colorCursor = 0;
            std::size_t scriptCursor = 0;
            buffers.newlineBands.clear();

            // Which paragraph is being drawn, which is what an overlay is asked about.
            std::size_t paragraphIndex = k_maxSize;
            for (auto& paragraph : m_paragraphs)
            {
                ++paragraphIndex;
                if (paragraph.hidden)
                    continue;

                advanceSpanCursor(m_bakedText.colors(), colorCursor, paragraph.textStart);
                advanceSpanCursor(m_bakedText.scripts(), scriptCursor, paragraph.textStart);

                const bool joins = tail.has_value();
                const bool collapsesHere = !joins && collapseBaseline >= paragraph.bounds.top
                    && collapseBaseline <= paragraph.bounds.bottom;
                if (!joins && !collapsesHere
                    && (position.y + paragraph.bounds.bottom < canvasClipBox.top
                        || position.y + paragraph.bounds.top > canvasClipBox.bottom))
                {
                    continue;
                }

                const ParagraphPlacement placement = placeParagraph(paragraph, position, tail);
                const FloatRect& paraDrawBounds = placement.bounds;
                const float localCollapseBaseline = placement.collapseBaseline;
                buffers.lineFades.clear();
                if (joins)
                {
                    if (placement.moves.empty())
                    {
                        continue;
                    }
                    if (paraDrawBounds.left >= paraDrawBounds.right)
                    {
                        break;
                    }
                    buffers.lineFades.push_back({
                        .baseline = localCollapseBaseline,
                        .overrun = m_globalLineFades.back().overrun,
                        .joined = true,
                    });
                }
                else
                {
                    for (const LineFade& fade : m_globalLineFades)
                    {
                        if (fade.baseline >= paragraph.bounds.top
                            && fade.baseline <= paragraph.bounds.bottom)
                        {
                            buffers.lineFades.push_back({
                                fade.baseline - paragraph.bounds.top, fade.overrun
                            });
                        }
                    }
                }

                if constexpr (k_releaseNativeLayouts)
                {
                    m_layoutTracker.recordDrawnParagraph(paragraphIndex);
                }

                // A text with no selection of its own shows the current match as one, which is how a
                // text box shows a match it has selected. See Control-Foundation#searchresult
                const TextRange& selected = editProps
                    ? editProps->selRange
                    : controlContext.currentMatch;
                const TextRange localSelection = getLocalRange(selected, paragraph.textStart,
                    paragraph.textStart + paragraph.textLength);
                // The places the searcher in force finds, asked of the paragraph as it is drawn. See
                // TextEngine-Types#searcher
                if (controlContext.searcher)
                    controlContext.searcher->findMatches(paragraphText(paragraph), buffers.hits);
                else
                    buffers.hits.clear();

                collectLocalSpans(m_bakedText.colors(), paragraph.textStart,
                    paragraph.textStart + paragraph.textLength, colorCursor, buffers.colors);
                collectLocalSpans(m_bakedText.scripts(), paragraph.textStart,
                    paragraph.textStart + paragraph.textLength, scriptCursor, buffers.scripts);
                std::span<const ColorSpan> drawnColors = buffers.colors;
                // Asked about the paragraphs that are drawn and no other, so what an overlay costs is
                // what is on screen rather than what the document holds.
                if (m_colorOverlay)
                {
                    buffers.overlayColors.clear();
                    m_colorOverlay->paragraphColors(paragraphIndex, paragraphText(paragraph),
                        buffers.overlayColors);
                    if (!buffers.overlayColors.empty())
                    {
                        mergeOverlayColors(buffers.colors, buffers.overlayColors, buffers.mergedColors);
                        drawnColors = buffers.mergedColors;
                    }
                }
                if (localSelection.length and controlContext.selectionChangesInk())
                {
                    collectSelectionInk(drawnColors, localSelection, controlContext, buffers.inkedColors);
                    drawnColors = buffers.inkedColors;
                }

                // The newline the selection runs through this paragraph by is drawn from here rather
                // than by the layout: it is one position of the selection with no glyph and no width
                // behind it, so the band the layout draws stops at the last glyph and an empty row is
                // left with nothing.
                //
                // Where the band stands, in the paragraph's own coordinates: at the end of its last
                // line, or - with the caret above - at the start of its first. A paragraph with no
                // text has position zero for both of its ends. Either way the rect is the width of
                // nothing and carries the height of the line it stands on, which is what the band is
                // given its width and height from.
                //
                // The band is laid from that point into the row: at the end it covers the width past
                // the last glyph, and at the start it covers the cell of the first one. Laid outward
                // from the start instead it would hang in the room the control leaves around its
                // text, where it reads as a mark of its own rather than as one end of the band.
                if (editProps && isNewlineBandDrawn(*editProps, paragraph,
                    &paragraph == &m_paragraphs.front(), &paragraph == &m_paragraphs.back()))
                {
                    const bool atRowStart = editProps->caretOnLeft;
                    const bool atStart = atRowStart || paragraph.textLength == 0;
                    FloatRect newlineBand = atStart
                        ? charRect(paragraph, 0, false)
                        : charRect(paragraph, paragraph.textLength - 1, true);
                    newlineBand.right = newlineBand.left
                        + newlineBand.height() * k_newlineBandHeightShare;
                    newlineBand.offset(paraDrawBounds.topLeft());

                    // A band at the start of a row lies on the cell of its first glyph, so it is
                    // filled here, under the glyphs this paragraph is about to draw. One past the
                    // last glyph lies off the end of the row's text, which a row filling its box puts
                    // outside the clip pushed above, so that one is held for the pass following the
                    // clip and nothing is drawn over it there.
                    if (atRowStart)
                        controlContext.canvas().fillRectangle(newlineBand, controlContext.selectionRgb());
                    else
                        buffers.newlineBands.push_back(newlineBand);
                }

                if (paragraph.monoFont)
                {
                    MonoFont& font = *paragraph.monoFont;
                    FloatPoint origin = paraDrawBounds.topLeft();
                    origin.x += paragraphOffset(paragraph);
                    const std::optional<FloatPoint> lineShift = LineMove::offsetAt(placement.moves, 0);
                    if (!lineShift)
                        continue;
                    origin += *lineShift;

                    font.draw(controlContext, paragraphText(paragraph), origin, {
                        .bounds = paraDrawBounds,
                        .clip = canvasClipBox,
                        .colors = drawnColors,
                        .hits = buffers.hits,
                        .selection = localSelection,
                        .fade = LineFade::at(buffers.lineFades, font.baseline()),
                    });
                }
                else
                {
                    FloatRect nativeBounds = paraDrawBounds;
                    nativeBounds.left += paragraphOffset(paragraph);
                    ensureNativeLayout(paragraph).draw(controlContext, nativeBounds,
                        drawnColors,
                        buffers.scripts,
                        buffers.hits,
                        localSelection,
                        buffers.lineFades,
                        placement.moves);
                }

                // Over the glyphs rather than under them: a selection band is filled by the draw
                // above, and a line laid first would go under it.
                if (m_hoveredLink.length)
                    drawLinkUnderline(controlContext, paragraph, placement, drawnColors);
            }

            // Whether a caret was ever placed is the range's **start**: a whole-text selection holds
            // k_maxSize as its **length**, so caretPos answers what an unplaced caret answers.
            if (editProps && editProps->caretVisible && editProps->hasCaret())
            {
                FloatRect cRect = getCaretRect({ editProps->caretPos(), editProps->affinityTrailing });
                const float caretWidth = controlContext.scaledStrokeWidth(Thickness::Thin);
                // The caret stands after the last character, and a row that fills the width puts that
                // point **on** the right edge of the bounds - which the clip pushed above is exclusive
                // of, so the whole caret falls outside it. Right aligned and justified rows reach that
                // edge by definition. Held one width inside instead, where the caret marks the same
                // insertion point and can be seen.
                float caretLeft = std::clamp(cRect.left, 0.0f, std::max(m_bounds.x - caretWidth, 0.0f));
                float caretX = position.x + caretLeft;

                FloatRect caretAbsoluteRect{
                    caretX,
                    position.y + cRect.top,
                    caretX + caretWidth,
                    position.y + cRect.bottom
                };

                controlContext.canvas().fillRectangle(caretAbsoluteRect, controlContext.indicatorRgb());
            }
        }

        // The bands standing past the last glyph of a row, filled with the layout's box off the
        // clip stack: a row that fills that box would otherwise have its band cut away at the
        // right edge. Nothing else is drawn where they lie - a band stands off the end of a row's
        // text, and the row it stands on is never the one the caret is in, since the newline the
        // caret's own row is bounded by is the one the selection stops at - so coming after the
        // glyphs costs them nothing.
        for (const FloatRect& newlineBand : buffers.newlineBands)
            controlContext.canvas().fillRectangle(newlineBand, controlContext.selectionRgb());

        // Trimmed once the draw is over: during it, a row it has not reached yet could go back.
        if constexpr (k_releaseNativeLayouts)
        {
            m_layoutTracker.endDraw();
            releaseNativeLayouts(m_layoutTracker.trimToBudget(k_nativeLayoutBudget));
        }

        return result;
    }

    ScaledSize TextLayout::calculatedDimensions()
    {
        ensureLayout();
        return { m_calcWidth, m_calcHeight };
    }

    // A paragraph the shaping gave no lines is as tall as its bounds.
    float TextLayout::lastLineHeight()
    {
        if (!isTextStated())
            return 0.0f;
        ensureShaping();
        if (m_paragraphs.empty())
            return 0.0f;
        const ParagraphLayoutState& last = m_paragraphs[m_lastVisibleParagraph];
        const std::span<const NativeLineMetrics> lines = linesOf(last);
        return lines.empty() ? last.bounds.height() : lines.back().height;
    }

    // Each bottom is worked out the way ensureVerticalFit works it out, so a box this tall holds
    // the last line counted and fades it when another follows.
    float TextLayout::linesHeight(const std::size_t count)
    {
        if (!isTextStated())
            return 0.0f;
        ensureShaping();
        std::size_t counted = 0;
        float bottom = 0.0f;
        for (const ParagraphLayoutState& paragraph : m_paragraphs)
        {
            if (paragraph.hidden)
                continue;

            float lineY = 0.0f;
            for (const NativeLineMetrics& line : linesOf(paragraph))
            {
                if (counted == count)
                    return bottom;
                const float top = paragraph.bounds.top + lineY;
                bottom = std::min(top + line.height, paragraph.bounds.bottom);
                lineY += line.height;
                ++counted;
            }
        }
        return m_shapedHeight;
    }

    bool TextLayout::isTrimmed()
    {
        ensureLayout();
        return !m_globalLineFades.empty();
    }

    bool TextLayout::isRangeFullyVisible(const TextRange range)
    {
        ensureLayout();
        const std::wstring_view text = m_bakedText.plainText();
        if (!range.length || range.start >= text.size() || range.length > text.size() - range.start)
        {
            return false;
        }

        const std::wstring_view words = range.viewOf(text);
        const std::size_t count = words.size() - std::ranges::count(words, k_endLine);
        std::size_t visible = 0;
        visitPlacedRanges(std::array{ range }, [&](const PlacedRange& part) {
            const LineFade fade = LineFade::at(m_globalLineFades, part.baseline, part.joined);
            if (fade.joined)
            {
                return false;
            }
            const float edge = part.clip.right - lineFadeSpan(fade.overrun, k_lineFadeWidth * m_scaleFactor);
            for (std::size_t pos = part.local.start; pos < part.local.end(); ++pos)
            {
                FloatRect rect = glyphRect(part.paragraph, pos);
                rect.offset(part.offset);
                if (rect.left < part.clip.left - k_fitTolerance || rect.right > edge + k_fitTolerance
                    || rect.top < part.clip.top - k_fitTolerance || rect.bottom > part.clip.bottom + k_fitTolerance)
                {
                    return false;
                }
                ++visible;
            }
            return true;
        });
        return count && visible == count;
    }

    CaretHit TextLayout::caretPos(FloatPoint pt)
    {
        ensureLayout();
        if (m_paragraphs.empty())
            return {};

        const ParagraphLayoutState& p = m_paragraphs[paragraphAtY(pt.y)];
        const float shift = paragraphOffset(p);
        const FloatPoint localPt = { pt.x - p.bounds.left - shift, std::max(0.0f, pt.y - p.bounds.top) };
        bool isTrailing = false;
        std::size_t localPos = p.monoFont
            ? p.monoFont->hitTest(paragraphText(p), localPt.x, &isTrailing)
            : ensureNativeLayout(p).hitTestPoint(localPt, &isTrailing);

        // Map DWrite char index + trailing half to a Logical Insertion Point
        std::size_t offset = localPos + (isTrailing ? 1 : 0);

        // --- **Fixed**: Explicitly clamp the offset against the logical paragraph length ---
        // (Solves invalid logical index leak that caused jumping over empty lines and crashing off the end bounds)
        if (offset > p.textLength)
        {
            offset = p.textLength;
            if (p.textLength == 0)
            {
                isTrailing = false;
            }
        }

        std::size_t logicalPos = p.textStart + offset;
        return { logicalPos, isTrailing };
    }

    std::optional<LinkHit> TextLayout::linkAt(FloatPoint pt)
    {
        ensureLayout();
        const std::vector<LinkSpan>& links = m_bakedText.links();
        if (links.empty() || m_paragraphs.empty())
            return std::nullopt;

        if (m_globalCollapseBaseline > -9000.0f)
        {
            std::optional<LinkHit> result;
            // Undo the painted shift before asking the shaped paragraph which character was hit.
            const auto ranges = links | std::views::transform(&LinkSpan::range);
            visitPlacedRanges(ranges, [&](const PlacedRange& part) {
                if (!part.clip.contains(pt))
                {
                    return true;
                }
                const auto pos = glyphAt(part.paragraph, pt - part.offset);
                if (!pos || !part.local.contains(*pos))
                {
                    return true;
                }
                result = LinkHit{ links[part.rangeIndex], part.paragraph.textStart + *pos };
                return false;
            });
            return result;
        }
        // paragraphAtY answers the last paragraph for a point below all of them, which is a
        // point on no glyph.
        const ParagraphLayoutState& p = m_paragraphs[paragraphAtY(pt.y)];
        if (pt.y < p.bounds.top || pt.y >= p.bounds.bottom || p.textLength == 0)
            return std::nullopt;

        const auto localPos = glyphAt(p, pt - p.bounds.topLeft());
        if (!localPos)
        {
            return std::nullopt;
        }
        const std::size_t pos = p.textStart + *localPos;
        const auto above = std::upper_bound(links.begin(), links.end(), pos,
            [](std::size_t position, const LinkSpan& link){
                return position < link.range.start;
            });
        if (above == links.begin())
            return std::nullopt;

        const LinkSpan& link = *std::prev(above);
        if (!link.range.contains(pos))
            return std::nullopt;

        return LinkHit{ link, pos };
    }

    std::vector<FloatRect> TextLayout::rangeRects(const TextRange range)
    {
        ensureLayout();
        return rectsForRanges(std::array{ range });
    }

    std::vector<FloatRect> TextLayout::linkRects()
    {
        ensureLayout();
        return rectsForRanges(m_bakedText.links() | std::views::transform(&LinkSpan::range));
    }

    std::size_t TextLayout::rowStart(CaretHit caretHit)
    {
        return rowRange(caretHit).start;
    }

    std::size_t TextLayout::rowEnd(CaretHit caretHit)
    {
        return rowRange(caretHit).end();
    }

    TextLineColumn TextLayout::lineColumnAt(std::size_t pos)
    {
        ensureLayout();
        if (m_paragraphs.empty())
            return {};

        const std::size_t index = paragraphStartingAtOrBefore(pos);
        return {
            index + 1,
            pos - m_paragraphs[index].textStart + 1,
        };
    }

    std::size_t TextLayout::paragraphIndexAtY(const float y)
    {
        ensureLayout();
        return m_paragraphs.empty() ? 0 : paragraphAtY(y);
    }

    TextRange TextLayout::paragraphRange(const std::size_t index)
    {
        ensureLayout();
        const ParagraphLayoutState& paragraph = m_paragraphs.at(index);
        return { paragraph.textStart, paragraph.textLength };
    }

    CaretHit TextLayout::posOnNextRow(CaretHit caretHit, ScrollDirection dir, std::optional<float> targetX)
    {
        FloatRect cRect = getCaretRect(caretHit);
        FloatPoint targetPt;
        targetPt.x = targetX.value_or(cRect.left);
        // The point just past the edge: one float, not one pixel, so the step is never lost
        // to the float's spacing at a tall text's far end.
        targetPt.y = (dir == ScrollDirection::ToBegin)
            ? std::nextafter(cRect.top, -k_maxFloat)
            : std::nextafter(cRect.bottom, k_maxFloat);
        if (dir == ScrollDirection::ToBegin && !m_paragraphs.empty())
        {
            const std::size_t index = paragraphAtY(cRect.top);
            if (index > 0 && targetPt.y < m_paragraphs[index].bounds.top)
                targetPt.y = std::nextafter(m_paragraphs[index - 1].bounds.bottom, -k_maxFloat);
        }
        return caretPos(targetPt);
    }

    FloatRect TextLayout::getCaretRect(CaretHit caretHit)
    {
        ensureLayout();
        // A whole-text selection names its end as k_maxSize, which stands for the end of the text -
        // the clamp TextBox::nestedKeyDown and caretLineColumn already make before measuring.
        caretHit.pos = std::min(caretHit.pos, m_bakedText.plainText().length());
        std::size_t index = paragraphAt(caretHit.pos);
        if (index == k_maxSize)
            return { 0, 0, 0, 0 };

        if (m_paragraphs[index].hidden)
        {
            index = paragraphAtY(std::nextafter(m_paragraphs[index].bounds.top, -k_maxFloat));
            const ParagraphLayoutState& visible = m_paragraphs[index];
            caretHit = { visible.textStart + visible.textLength, true };
        }

        const ParagraphLayoutState& p = m_paragraphs[index];
        const std::size_t relPos = caretHit.pos - p.textStart;

        std::size_t dwPos;
        bool dwTrailing;

        // Safely translate the Logical String index and affinity back into
        // DirectWrite valid Character Index and bounds boundary mapping.
        if (relPos == 0)
        {
            dwPos = 0;
            dwTrailing = false;
        }
        else if (relPos >= p.textLength)
        {
            dwPos = p.textLength > 0 ? p.textLength - 1 : 0;
            dwTrailing = p.textLength > 0;
        }
        else
        {
            if (caretHit.trailing)
            {
                dwPos = relPos - 1;
                dwTrailing = true;
            }
            else
            {
                dwPos = relPos;
                dwTrailing = false;
            }
        }

        FloatRect resultRect = charRect(p, dwPos, dwTrailing);
        resultRect.offset(p.bounds.topLeft());
        return resultRect;
    }

    // Lines broken at m_builtBoundsX came out no wider than m_shapedWidth, so every width between
    // the two breaks them the same: none has to split, because each already fits, and none can
    // join, because the breaker refused the next word at the wider of the two. A text too wide for
    // the box it was given puts m_shapedWidth above m_builtBoundsX and so accepts only the width
    // it was built at, which is what a run with nowhere to break should do. A layout holding no
    // shaping accepts anything, having nothing to lose.
    //
    // The lower end carries k_fitTolerance: a box the lines reach past by less than that holds
    // them by the fit test's own rule, and a box read back out of a rect built from the measured
    // width comes to exactly that - a ULP under the lines, which compared outright is a second
    // shaping of the whole text for nothing.
    bool TextLayout::acceptsWidth(float boundsX) const
    {
        if (!m_layoutValid)
            return true;
        // Lines broken at a **stated** width are the lines this layout holds whatever box it is
        // given: a wider box shows a line the one they were broken at cut, standing where that box
        // put it.
        if (m_breakWidth > 0.0f)
            return true;
        // A text that is not broken to its box is not shaped from a width at all - unless it
        // carries flex space, which the paint fills to the box.
        if (m_wrapMode == LineWrapMode::None
            && !(m_eventPhase == EventPhase::Paint && m_text->hasFlexSpace()))
            return true;
        if (boundsX == m_builtBoundsX)
            return true;
        return boundsX < m_builtBoundsX && boundsX + k_fitTolerance >= m_shapedWidth;
    }

    void TextLayout::invalidate()
    {
        m_layoutValid = false;
        m_verticalValid = false;
    }

    void TextLayout::ensureLayout()
    {
        ensureShaping();
        ensurePlacement();
        ensureVerticalFit();
    }

    // The lines themselves: what the text says, the width it is broken at, the scale it is drawn
    // at. Nothing here reads the height.
    void TextLayout::ensureShaping()
    {
        if (m_layoutValid && m_text)
            return;

        m_bakedText.rebuild(*m_text, m_format, m_editable);
        m_paragraphs.clear();
        m_lines.clear();
        m_layoutTracker.clear();
        m_paragraphs.reserve(m_bakedText.paragraphs().size());

        const float breakAt = breakWidth();

        SpanCursors cursors;
        for (const auto& para : m_bakedText.paragraphs())
        {
            ParagraphLayoutState state = shapeParagraph(para, breakAt, cursors, m_lines);
            // The first stay built: all a short text has, and what a long one shows first.
            if constexpr (k_releaseNativeLayouts)
            {
                if (state.nativeLayout)
                {
                    if (m_layoutTracker.count() < k_nativeLayoutBudget)
                        m_layoutTracker.trackParagraph(m_paragraphs.size());
                    else
                        state.nativeLayout.reset();
                }
            }
            m_paragraphs.push_back(std::move(state));
        }

        placeVisibleParagraphs();

        m_builtBoundsX = breakAt;
        // A wrapping text broken at its box in the paint phase is one the calculate pass measured
        // and the paint could not find - unless it carries flex space, which shapes differently
        // in the two phases, or is broken at a stated width, which an over-text tooltip is.
        if constexpr (Diagnostic::Options::logTextLayout())
        {
            if (m_eventPhase == EventPhase::Paint && m_wrapMode != LineWrapMode::None
                && breakAt != k_maxFloat
                && m_breakWidth <= 0.0f && !m_text->hasFlexSpace())
            {
                diagnosticLog(std::format(
                    L"shaped at paint \"{}\"  built {:.4f}  shaped {:.4f} x {:.4f}  lines {}"
                    L"  scale {:.3f}",
                    fadeLogStem(), breakAt, m_shapedWidth, m_shapedHeight, m_lines.size(),
                    static_cast<float>(m_scaleFactor)));
            }
        }
        // Placed by ensurePlacement, which looks at every paragraph once after a shaping.
        m_placedWidth = -1.0f;
        m_layoutValid = true;
        m_verticalValid = false;
    }

    void TextLayout::placeVisibleParagraphs()
    {
        float top = 0.0f;
        m_shapedWidth = 0.0f;
        std::size_t rangeIndex = 0;
        m_lastVisibleParagraph = 0;
        for (std::size_t index = 0; index < m_paragraphs.size(); ++index)
        {
            advanceSpanCursor(m_hiddenParagraphs, rangeIndex, index);

            ParagraphLayoutState& paragraph = m_paragraphs[index];
            m_shapedWidth = std::max(m_shapedWidth, paragraph.bounds.right);
            paragraph.hidden = index != 0 && rangeIndex < m_hiddenParagraphs.size()
                && m_hiddenParagraphs[rangeIndex].start <= index;
            if (paragraph.hidden)
            {
                // Folded paragraphs share the end of the last visible line for caret lookup.
                paragraph.bounds.top = paragraph.bounds.bottom = m_paragraphs[m_lastVisibleParagraph].bounds.bottom;
                continue;
            }
            const ParagraphStyle& style = m_bakedText.paragraphs()[index];
            paragraph.bounds.top = top + style.spaceBefore * m_scaleFactor;
            paragraph.bounds.bottom = paragraph.bounds.top + paragraph.shapedHeight;
            top = paragraph.bounds.bottom + style.spaceAfter * m_scaleFactor;
            m_lastVisibleParagraph = index;
        }
        m_shapedHeight = top;
        m_verticalValid = false;
    }

    // What the shaping comes to inside the box it was given: the line the text is cut off at, the
    // lines that fade, and the size the whole of it came to. Read off the lines rather than shaped
    // from, so a box of another height costs this walk and no glyph.
    // What a log line names its text by. See Diagnostic::Options::logTextLayout
    std::wstring_view TextLayout::fadeLogStem() const
    {
        constexpr std::size_t k_stemLength = 24;
        return std::wstring_view{ m_text->plainText() }.substr(0, k_stemLength);
    }

    std::wstring_view TextLayout::phaseLogName() const
    {
        return m_eventPhase == EventPhase::Paint ? L"paint" : L"calculate";
    }

    void TextLayout::ensureVerticalFit()
    {
        if (m_verticalValid)
            return;

        m_globalLineFades.clear();
        m_globalCollapseBaseline = -9999.0f;
        m_collapseXOffset = 0.0f;

        bool hasCollapsed = false;
        float lastValidBaseline = -9999.0f;
        float lastValidWidth = 0.0f;
        float lastValidRoom = 0.0f;
        bool lastValidFades = false;
        float collapseLineWidth = 0.0f;
        float collapseRoom = 0.0f;
        float appendedLinesWidth = 0.0f;
        TextAlign collapseAlignment = TextAlign::Left;
        bool isFirstParagraph = true;
        float constraintsY = m_bounds.y;

        for (const auto& p : m_paragraphs)
        {
            if (p.hidden)
                continue;

            const std::span<const NativeLineMetrics> lines = linesOf(p);
            if (lines.empty())
                continue;

            float lineY = 0.0f;
            bool needsGap = !isFirstParagraph;
            isFirstParagraph = false;

            for (const NativeLineMetrics& line : lines)
            {
                float absoluteTop = p.bounds.top + lineY;
                // Rounding can put the sum of the line heights just beyond the paragraph's
                // measured bottom and make the last line fade in a box that fits it exactly.
                float absoluteBottom = std::min(absoluteTop + line.height, p.bounds.bottom);
                float absoluteBaseline = absoluteTop + line.baseline;

                if (!hasCollapsed)
                {
                    const float availableW = std::max(1.0f, m_bounds.x - p.bounds.left);
                    if (absoluteBottom > constraintsY + k_fitTolerance)
                    {
                        hasCollapsed = true;
                        if (lastValidBaseline > -9000.0f)
                        {
                            m_globalCollapseBaseline = lastValidBaseline;
                            collapseLineWidth = lastValidWidth;
                            collapseRoom = lastValidRoom;
                            if (needsGap)
                                appendedLinesWidth += line.height * k_joinGap;

                            appendedLinesWidth += line.fullWidth;
                        }
                        else
                        {
                            m_globalCollapseBaseline = absoluteBaseline;
                            collapseAlignment = p.alignment;
                            collapseLineWidth = line.fullWidth;
                            collapseRoom = availableW;
                        }
                        // A collapse line fading for its own width keeps that entry. The overrun
                        // is stated once everything carried on along the line is known.
                        if (!lastValidFades)
                            m_globalLineFades.push_back({ m_globalCollapseBaseline, 0.0f });
                        if constexpr (Diagnostic::Options::logTextLayout())
                        {
                            diagnosticLog(std::format(
                                L"fade height \"{}\"  bottom {:.4f} > box {:.4f}  by {:.4f}"
                                L"  line {:.4f} x {:.4f}  box {:.4f} x {:.4f}"
                                L"  shaped {:.4f} x {:.4f}  built {:.1f} in {}  scale {:.3f}",
                                fadeLogStem(), absoluteBottom, constraintsY,
                                absoluteBottom - constraintsY, line.width, line.height,
                                m_bounds.x, m_bounds.y, m_shapedWidth, m_shapedHeight,
                                m_builtBoundsX, phaseLogName(),
                                static_cast<float>(m_scaleFactor)));
                        }
                    }
                    else
                    {
                        lastValidBaseline = absoluteBaseline;
                        lastValidWidth = line.fullWidth;
                        lastValidRoom = availableW;
                        collapseAlignment = p.alignment;
                        lastValidFades = line.isTrimmed
                            || line.width > availableW + k_fitTolerance;
                        if (lastValidFades)
                        {
                            // What a trimmed line left out was never measured, so it fades wholly.
                            const float overrun = line.isTrimmed
                                ? k_maxFloat
                                : line.width - availableW;
                            m_globalLineFades.push_back({ absoluteBaseline, overrun });
                            if constexpr (Diagnostic::Options::logTextLayout())
                            {
                                diagnosticLog(std::format(
                                    L"fade width \"{}\"  trimmed {}  width {:.4f} > room {:.4f}"
                                    L"  by {:.4f}  left {:.4f}  box {:.4f} x {:.4f}"
                                    L"  shaped {:.4f} x {:.4f}  built {:.1f} in {}  scale {:.3f}",
                                    fadeLogStem(), line.isTrimmed, line.width, availableW,
                                    line.width - availableW, p.bounds.left, m_bounds.x,
                                    m_bounds.y, m_shapedWidth, m_shapedHeight, m_builtBoundsX,
                                    phaseLogName(), static_cast<float>(m_scaleFactor)));
                            }
                        }
                    }
                }
                else
                {
                    if (needsGap)
                        appendedLinesWidth += line.height * k_joinGap;

                    appendedLinesWidth += line.fullWidth;
                }

                needsGap = false;
                lineY += line.height;
            }
        }

        if (hasCollapsed)
        {
            if (collapseAlignment == TextAlign::Center)
                m_collapseXOffset = -appendedLinesWidth / 2.0f;
            else if (collapseAlignment == TextAlign::Right)
                m_collapseXOffset = -appendedLinesWidth;

            // Everything after the collapse line counts as carried on along it, drawn or not.
            // See TextEngine-Types#linefade
            LineFade& collapse = m_globalLineFades.back();
            collapse.overrun = std::max(collapse.overrun,
                collapseLineWidth + appendedLinesWidth - collapseRoom);
        }

        m_calcWidth = std::min(m_bounds.x, m_shapedWidth);
        m_calcHeight = std::min(m_bounds.y, m_shapedHeight);
        m_verticalValid = true;
    }

    // Most paragraphs are placed by paragraphOffset as they are asked about, and this tells the
    // native layouts of the rest. See TextEngine-Types#paragraph-placement
    void TextLayout::ensurePlacement()
    {
        const float width = placementWidth();
        if (m_placedWidth == width)
            return;

        for (ParagraphLayoutState& p : m_paragraphs)
            alignParagraph(p, width);
        m_placedWidth = width;
    }

    // **A paragraph its layout aligned in one width moves into another as a whole.** Its lines were
    // broken at the width they are aligned in, and the width they are placed in is never wider
    // than that nor narrower than the widest of them - see acceptsWidth and placementWidth - so
    // every line moves by the same amount. Justified lines are stretched to the width, which no
    // move reproduces, and those alone are told.
    void TextLayout::alignParagraph(ParagraphLayoutState& p, const float width)
    {
        if (p.alignment != TextAlign::Justified || p.alignedWidth == 0.0f)
            return;

        const float placed = std::max(1.0f, width - p.indent);
        if (p.alignedWidth == placed)
            return;
        // Telling a layout is not free: every setter discards the analysis the build paid for,
        // and the GetMetrics inside setMaxWidth pays for it again. One given back is told when
        // it is built again. See rebuildNativeLayout.
        if (p.nativeLayout)
            p.nativeLayout->setMaxWidth(placed);
        p.alignedWidth = placed;
    }

    float TextLayout::breakWidth() const
    {
        return m_breakWidth > 0.0f ? m_breakWidth : m_bounds.x;
    }

    // **A stated break width is where an unanchored text is placed** as well as broken: a centered
    // paragraph stands where the text it repeats stands. See UI-Types#horizontaltextanchor
    float TextLayout::placementWidth() const
    {
        if (m_anchor == HorizontalTextAnchor::None)
            return m_breakWidth > 0.0f ? m_breakWidth : m_bounds.x;
        // A wrapped line wider than the width it was broken at overflowed it, and placing the
        // others in its width would join them.
        if (m_wrapMode != LineWrapMode::None)
            return std::min(m_shapedWidth, m_builtBoundsX);
        return m_shapedWidth;
    }

    std::span<const NativeLineMetrics> TextLayout::linesOf(const ParagraphLayoutState& p) const
    {
        return std::span<const NativeLineMetrics>{ m_lines }.subspan(p.lineStart, p.lineCount);
    }

    std::wstring_view TextLayout::paragraphText(const ParagraphLayoutState& p) const
    {
        return std::wstring_view{ m_bakedText.plainText() }.substr(p.textStart, p.textLength);
    }

    TextRange TextLayout::rowRange(CaretHit caretHit)
    {
        ensureLayout();
        const std::size_t index = paragraphAt(caretHit.pos);
        if (index == k_maxSize)
            return { 0, m_bakedText.plainText().length() };

        const ParagraphLayoutState& paragraph = m_paragraphs[index];
        const std::span<const NativeLineMetrics> lines = linesOf(paragraph);
        if (lines.empty())
            return { paragraph.textStart, 0 };

        // At a wrap the trailing edge belongs to the character on the previous row.
        std::size_t position = caretHit.pos - paragraph.textStart;
        if (caretHit.trailing && position > 0)
            --position;
        if (position >= paragraph.textLength && paragraph.textLength > 0)
            position = paragraph.textLength - 1;

        for (const NativeLineMetrics& line : lines)
        {
            const TextRange row = { line.textStart, line.textLength };
            if (row.contains(position))
            {
                const TextRange clipped = row.clampedTo(paragraph.textLength);
                return { paragraph.textStart + clipped.start, clipped.length };
            }
        }
        return { paragraph.textStart, paragraph.textLength };
    }

    std::size_t TextLayout::paragraphStartingAtOrBefore(const std::size_t pos) const
    {
        // The last paragraph starting at or before the position. A paragraph's range stops short
        // of the newline that ends it, so the position one past its last character is still that
        // paragraph's own end rather than the next one's start - which is what the upper bound of
        // the starts tells apart and a search for a containing range does not. The first
        // paragraph starts at zero, so the bound is never the beginning of the range.
        const auto above = std::upper_bound(m_paragraphs.begin(), m_paragraphs.end(), pos,
            [](std::size_t position, const ParagraphLayoutState& paragraph){
                return position < paragraph.textStart;
            });
        return static_cast<std::size_t>(above - m_paragraphs.begin()) - 1;
    }

    std::size_t TextLayout::paragraphAt(const std::size_t pos) const
    {
        const std::size_t index = paragraphStartingAtOrBefore(pos);
        const ParagraphLayoutState& p = m_paragraphs[index];
        return pos <= p.textStart + p.textLength ? index : k_maxSize;
    }

    std::size_t TextLayout::paragraphAtY(float y) const
    {
        const auto below = std::upper_bound(m_paragraphs.begin(), m_paragraphs.end(), y,
            [](float position, const ParagraphLayoutState& paragraph){
                return position < paragraph.bounds.bottom;
            });
        if (below == m_paragraphs.end())
            return m_lastVisibleParagraph;
        return static_cast<std::size_t>(below - m_paragraphs.begin());
    }

    // **One line, or a row of cells, is placed here** from the leading edge its layout left it at.
    // A paragraph its layout aligned moves as a whole, from the width it was aligned in to the one
    // it is placed in. See TextEngine-Types#paragraph-placement
    float TextLayout::paragraphOffset(const ParagraphLayoutState& p) const
    {
        if (p.alignment == TextAlign::Left || p.lineCount == 0)
            return 0.0f;
        if (p.alignedWidth == 0.0f)
            return lineLead(p, linesOf(p).front().width);
        // Too wide for the width it was aligned in, and so for the one it is placed in.
        if (p.inkWidth > p.alignedWidth + k_alignTolerance)
            return 0.0f;

        const float placed = std::max(1.0f, placementWidth() - p.indent);
        switch (p.alignment)
        {
            case TextAlign::Center:
                return (placed - p.alignedWidth) / 2.0f;
            case TextAlign::Right:
                return placed - p.alignedWidth;
            case TextAlign::Left:
            case TextAlign::Justified:
                break;
        }
        return 0.0f;
    }

    // The rule the native layouts apply: a paragraph wider than its width has no room left to be
    // moved in, and moving it anyway carries its start off the leading edge where the clip takes
    // it. Measured without the trailing whitespace, which is what a line is allowed to overhang
    // with. A justified line starts at the leading edge, stretched or the last.
    float TextLayout::lineLead(const ParagraphLayoutState& p, const float lineWidth) const
    {
        const float placed = std::max(1.0f, placementWidth() - p.indent);
        if (p.inkWidth > placed + k_alignTolerance)
            return 0.0f;

        switch (p.alignment)
        {
            case TextAlign::Center:
                return (placed - lineWidth) / 2.0f;
            case TextAlign::Right:
                return placed - lineWidth;
            case TextAlign::Left:
            case TextAlign::Justified:
                break;
        }
        return 0.0f;
    }

    std::span<const NativeLineMetrics> TextLayout::linesFrom(const ParagraphLayoutState& p,
        const float baseline) const
    {
        const std::span<const NativeLineMetrics> lines = linesOf(p);
        float top = 0.0f;
        for (std::size_t index = 0; index != lines.size(); ++index)
        {
            if (std::abs(top + lines[index].baseline - baseline) < 0.5f)
            {
                return lines.subspan(index);
            }
            top += lines[index].height;
        }
        return {};
    }

    TextLayout::ParagraphPlacement TextLayout::placeParagraph(const ParagraphLayoutState& paragraph,
        const FloatPoint origin, std::optional<float>& tail) const
    {
        ParagraphPlacement placement;
        FloatRect& bounds = placement.bounds;
        bounds = paragraph.bounds;
        bounds.offset(origin);
        bounds.right = origin.x + m_bounds.x;
        const bool joins = tail.has_value();
        std::span<const NativeLineMetrics> carried;
        if (joins)
        {
            carried = linesOf(paragraph);
            if (carried.empty())
            {
                return placement;
            }
            const NativeLineMetrics& first = carried.front();
            bounds.left = *tail + first.height * k_joinGap;
            placement.collapseBaseline = first.baseline;
            bounds.top = origin.y + m_globalCollapseBaseline - first.baseline;
            bounds.bottom = bounds.top + paragraph.shapedHeight;
        }
        else if (m_globalCollapseBaseline >= paragraph.bounds.top
            && m_globalCollapseBaseline <= paragraph.bounds.bottom)
        {
            placement.collapseBaseline = m_globalCollapseBaseline - paragraph.bounds.top;
            carried = linesFrom(paragraph, placement.collapseBaseline);
        }
        if (carried.empty())
        {
            return placement;
        }

        const std::span<const NativeLineMetrics> lines = linesOf(paragraph);
        const std::size_t first = lines.size() - carried.size();
        placement.moves.reserve(lines.size());
        float top = 0.0f;
        for (std::size_t i = 0; i != lines.size(); ++i)
        {
            const NativeLineMetrics& line = lines[i];
            LineMove move{ .baseline = top + line.baseline };
            if (i >= first)
            {
                const float lead = lineLead(paragraph, line.width);
                if (i == first)
                {
                    const float left = joins ? 0.0f : std::max(0.0f, lead + m_collapseXOffset);
                    tail = bounds.left + left;
                }
                move.shown = *tail < bounds.right;
                move.offset.x = *tail - bounds.left - lead;
                move.offset.y = i == first ? 0.0f : placement.collapseBaseline - move.baseline;
                *tail += line.fullWidth;
            }
            placement.moves.push_back(move);
            top += line.height;
        }
        return placement;
    }

    template<typename Ranges, typename Visitor>
    void TextLayout::visitPlacedRanges(const Ranges& ranges, Visitor&& visit)
    {
        const FloatRect box = FloatRect::FromDimensions({}, m_bounds);
        std::size_t first = 0;
        std::optional<float> tail;
        for (const ParagraphLayoutState& paragraph : m_paragraphs)
        {
            if (paragraph.hidden)
            {
                continue;
            }
            advanceSpanCursor(ranges, first, paragraph.textStart);
            if (first == ranges.size())
            {
                break;
            }
            const bool joins = tail.has_value();
            if (joins && *tail >= box.right)
            {
                break;
            }
            const ParagraphPlacement placement = placeParagraph(paragraph, {}, tail);
            const std::size_t end = paragraph.textStart + paragraph.textLength;
            if (ranges[first].start >= end)
            {
                continue;
            }
            const FloatRect clip = FloatRect::intersection(box, placement.bounds);
            const std::span<const NativeLineMetrics> lines = linesOf(paragraph);
            float top = 0.0f;
            for (std::size_t index = 0; index != lines.size(); ++index)
            {
                const NativeLineMetrics& line = lines[index];
                const std::size_t start = paragraph.textStart + line.textStart;
                advanceSpanCursor(ranges, first, start);
                if (first == ranges.size() || ranges[first].start >= end)
                {
                    break;
                }
                const std::optional<FloatPoint> lineShift = LineMove::offsetAt(placement.moves, index);
                if (!lineShift)
                {
                    break;
                }
                const FloatPoint offset = placement.bounds.topLeft() + *lineShift;
                const float y = offset.y + top;
                const FloatRect lineClip = FloatRect::intersection(clip,
                    { clip.left, y, clip.right, y + line.height });
                top += line.height;
                for (std::size_t i = first; i < ranges.size()
                    && ranges[i].start < start + line.textLength; ++i)
                {
                    const TextRange local = getLocalRange(ranges[i], start, start + line.textLength);
                    if (!visit(PlacedRange{
                        .paragraph = paragraph,
                        .local = { line.textStart + local.start, local.length },
                        .rangeIndex = i,
                        .offset = offset,
                        .clip = lineClip,
                        .baseline = y + line.baseline,
                        .joined = joins || lineShift->y != 0.0f
                    }))
                    {
                        return;
                    }
                }
            }
        }
    }

    template<typename Ranges>
    std::vector<FloatRect> TextLayout::rectsForRanges(const Ranges& ranges)
    {
        std::vector<FloatRect> result;
        visitPlacedRanges(ranges, [&](const PlacedRange& part) {
            for (std::size_t pos = part.local.start; pos < part.local.end(); ++pos)
            {
                FloatRect rect = glyphRect(part.paragraph, pos);
                rect.offset(part.offset);
                rect = FloatRect::intersection(rect, part.clip);
                if (rect.empty())
                {
                    continue;
                }
                if (!result.empty())
                {
                    FloatRect& last = result.back();
                    if (last.top == rect.top && last.bottom == rect.bottom && last.intersects(rect))
                    {
                        last.unionWith(rect);
                        continue;
                    }
                }
                result.push_back(rect);
            }
            return true;
        });
        return result;
    }

    std::optional<std::size_t> TextLayout::glyphAt(const ParagraphLayoutState& p, const FloatPoint local)
    {
        const float x = local.x - paragraphOffset(p);
        bool trailing = false;
        const std::size_t pos = p.monoFont
            ? p.monoFont->hitTest(paragraphText(p), x, &trailing)
            : ensureNativeLayout(p).hitTestPoint({ x, local.y }, &trailing);
        // The native hit names the nearest character even past the end of the line.
        if (pos >= p.textLength || !glyphRect(p, pos).contains(local))
        {
            return std::nullopt;
        }
        return pos;
    }

    FloatRect TextLayout::glyphRect(const ParagraphLayoutState& paragraph, const std::size_t localPos)
    {
        const FloatRect leading = charRect(paragraph, localPos, false);
        const FloatRect trailing = charRect(paragraph, localPos, true);
        return FloatRect::FromPoints(leading.topLeft(), { trailing.left, leading.bottom });
    }

    FloatRect TextLayout::charRect(const ParagraphLayoutState& p, std::size_t localPos,
        bool trailing)
    {
        if (!p.monoFont)
        {
            FloatRect rect = ensureNativeLayout(p).getCharRect(localPos, trailing);
            rect.offset(FloatPoint{ paragraphOffset(p), 0.0f });
            return rect;
        }

        // The position after the last character is the trailing edge of that character, and an
        // empty paragraph has one edge, which is both of its ends.
        const std::wstring_view text = paragraphText(p);
        std::size_t edge = std::min(localPos, text.size());
        if (trailing && edge < text.size())
            ++edge;
        const float x = paragraphOffset(p) + p.monoFont->cellLeft(text, edge);
        return { x, 0.0f, x, p.monoFont->lineHeight() };
    }

    void TextLayout::drawLinkUnderline(ControlPaintContext& controlContext,
        const ParagraphLayoutState& paragraph, const ParagraphPlacement& placement,
        const std::span<const ColorSpan> colors)
    {
        const TextRange local = getLocalRange(m_hoveredLink, paragraph.textStart,
            paragraph.textStart + paragraph.textLength);
        if (!local.length)
            return;

        const std::wstring_view text = paragraphText(paragraph);
        const float thickness = controlContext.scaledStrokeWidth(Thickness::Thin);
        const float gap = thickness * k_underlineInkGap;
        const Color fallback = controlContext.textRgb(InkGrade::Strongest);
        std::vector<Graphics::InkExtent>& ink = g_textDrawBuffers.ink;
        std::size_t colorCursor = 0;
        const std::span<const NativeLineMetrics> lines = linesOf(paragraph);
        for (std::size_t i = 0; i != lines.size(); ++i)
        {
            const NativeLineMetrics& line = lines[i];
            const std::optional<FloatPoint> lineShift = LineMove::offsetAt(placement.moves, i);
            if (!lineShift)
            {
                break;
            }
            const FloatPoint origin = placement.bounds.topLeft() + *lineShift;
            // A line broken inside the link ends in the blank it broke at, which stands past the
            // last glyph the line shows - nothing is underlined there.
            std::size_t inkEnd = line.textStart + line.textLength;
            while (inkEnd > line.textStart && std::iswspace(text[inkEnd - 1]))
                --inkEnd;

            const TextRange segment = local.overlap({ line.textStart, inkEnd - line.textStart });
            if (!segment.length)
                continue;

            const FloatRect leading = charRect(paragraph, segment.start, false);
            const FloatRect trailing = charRect(paragraph, segment.last(), true);
            const float baseline = leading.top + line.baseline;
            const float top = std::round(origin.y + baseline
                + (line.height - line.baseline) * k_underlineDescentShare);

            advanceSpanCursor(colors, colorCursor, segment.start);
            Color color = fallback;
            if (colorCursor != colors.size() && colors[colorCursor].range.start <= segment.start)
            {
                color = controlContext.colorOf(colors[colorCursor].value);
            }

            // **The line is cut where a glyph's ink crosses it**, the way a browser draws an
            // underline: a descender stands clear of it by the gap on either side. A piece left
            // no longer than the line is thick would read as a dot between two descenders, and
            // is not drawn.
            const float bandTop = top - origin.y;
            ink.clear();
            appendInkAcross(paragraph, segment, bandTop, bandTop + thickness, ink);
            std::ranges::sort(ink, {}, &Graphics::InkExtent::left);

            const auto fillPiece = [&](float pieceLeft, float pieceRight){
                if (pieceRight - pieceLeft <= thickness)
                    return;
                controlContext.canvas().fillRectangle({
                    origin.x + pieceLeft,
                    top,
                    origin.x + pieceRight,
                    top + thickness,
                }, color);
            };
            const float right = std::max(leading.left, trailing.left);
            float from = std::min(leading.left, trailing.left);
            for (const Graphics::InkExtent& extent : ink)
            {
                const float cutLeft = extent.left - gap;
                const float cutRight = extent.right + gap;
                if (cutRight <= from)
                    continue;
                if (cutLeft >= right)
                    break;
                fillPiece(from, std::min(cutLeft, right));
                from = std::max(from, cutRight);
            }
            fillPiece(from, right);
        }
    }

    void TextLayout::appendInkAcross(const ParagraphLayoutState& paragraph, TextRange localRange,
        float bandTop, float bandBottom, std::vector<Graphics::InkExtent>& result)
    {
        const std::size_t first = result.size();
        if (paragraph.monoFont)
        {
            paragraph.monoFont->appendInkAcross(paragraphText(paragraph), localRange, bandTop,
                bandBottom, result);
        }
        else
        {
            ensureNativeLayout(paragraph).appendInkAcross(localRange, bandTop, bandBottom, result);
        }
        const float offset = paragraphOffset(paragraph);
        for (std::size_t i = first; i != result.size(); ++i)
        {
            result[i].left += offset;
            result[i].right += offset;
        }
    }

    MonoFont* TextLayout::monoFontFor(const ParagraphStyle& para, std::wstring_view slice,
        const SpanCursors& cursors) const
    {
        // Justified stretches its spaces to the box, which is not a cell.
        if (para.alignment == TextAlign::Justified)
            return nullptr;

        const std::size_t pStart = para.range.start;
        const std::size_t pEnd = pStart + para.range.length;

        const std::vector<std::pair<std::size_t, BakedInlineObject>>& objects
            = m_bakedText.inlineObjects();
        if (cursors.inlineObjects != objects.size() && objects[cursors.inlineObjects].first < pEnd)
            return nullptr;
        const std::vector<ScriptSpan>& scripts = m_bakedText.scripts();
        if (cursors.scripts != scripts.size() && scripts[cursors.scripts].range.start < pEnd)
            return nullptr;

        // The font a native build would read at the paragraph's first character, provided the
        // span stating each part of it reaches the paragraph's end.
        const BaseFont& base = m_bakedText.baseFont();
        std::wstring_view family = base.family;
        float size = base.size;
        FontWeight weight = base.weight;
        FontStyle style = base.style;

        const std::vector<FamilySpan>& families = m_bakedText.families();
        switch (spanReach(families, cursors.families, pStart, pEnd))
        {
            case SpanReach::Part:
                return nullptr;
            case SpanReach::Whole:
                family = families[cursors.families].value;
                break;
            case SpanReach::None:
                break;
        }
        const std::vector<SizeSpan>& sizes = m_bakedText.sizes();
        switch (spanReach(sizes, cursors.sizes, pStart, pEnd))
        {
            case SpanReach::Part:
                return nullptr;
            case SpanReach::Whole:
                size = sizes[cursors.sizes].value;
                break;
            case SpanReach::None:
                break;
        }
        const std::vector<WeightSpan>& weights = m_bakedText.weights();
        switch (spanReach(weights, cursors.weights, pStart, pEnd))
        {
            case SpanReach::Part:
                return nullptr;
            case SpanReach::Whole:
                weight = weights[cursors.weights].value;
                break;
            case SpanReach::None:
                break;
        }
        const std::vector<StyleSpan>& styles = m_bakedText.styles();
        switch (spanReach(styles, cursors.styles, pStart, pEnd))
        {
            case SpanReach::Part:
                return nullptr;
            case SpanReach::Whole:
                style = styles[cursors.styles].value;
                break;
            case SpanReach::None:
                break;
        }

        MonoFont* font = monoFont(family, size * m_scaleFactor, weight, style);
        if (!font)
            return nullptr;
        // A character the font has no cell for is drawn by another font, which only the native
        // layout can do - or as this font's missing glyph, where the caller stated that.
        if (m_cellFallback == CellFallback::Native && !font->covers(slice))
            return nullptr;
        return font;
    }

    ParagraphLayoutState TextLayout::shapeParagraph(const ParagraphStyle& para,
        float boundsWidth, SpanCursors& cursors, Lines& lines)
    {
        const float paraIndent = para.indent * m_scaleFactor;
        const float availableWidth = std::max(1.0f, boundsWidth - paraIndent);

        const std::size_t pStart = para.range.start;
        const std::size_t pEnd = pStart + para.range.length;
        const std::wstring_view text = std::wstring_view{ m_bakedText.plainText() }
            .substr(pStart, para.range.length);

        advanceSpanCursor(m_bakedText.families(), cursors.families, pStart);
        advanceSpanCursor(m_bakedText.sizes(), cursors.sizes, pStart);
        advanceSpanCursor(m_bakedText.weights(), cursors.weights, pStart);
        advanceSpanCursor(m_bakedText.styles(), cursors.styles, pStart);
        advanceSpanCursor(m_bakedText.scripts(), cursors.scripts, pStart);
        // Taken through the cursor the walk carries. A sweep of the whole document's list per
        // paragraph is what a page of formatted text cannot afford: it costs paragraphs times
        // objects, and a written page carries one on most lines.
        advanceInlineCursor(m_bakedText.inlineObjects(), cursors.inlineObjects, pStart);

        // A paragraph set in one monospace font is one row of cells, measured here and holding
        // no native layout. A wrapping layout keeps it on cells while its ink fits the width,
        // since a line that fits is never broken; one that does not is broken natively. See
        // TextEngine-Types#mono-paragraph
        if (MonoFont* font = monoFontFor(para, text, cursors))
        {
            const MonoExtent extent = font->extent(text);
            if (m_wrapMode == LineWrapMode::None || extent.inkWidth <= availableWidth)
            {
                lines.push_back({
                    .textStart = 0,
                    .textLength = para.range.length,
                    .width = extent.inkWidth,
                    .fullWidth = extent.width,
                    .height = font->lineHeight(),
                    .baseline = font->baseline(),
                    .isTrimmed = false,
                });
                return {
                    .nativeLayout = nullptr,
                    .monoFont = font,
                    .bounds = {
                        paraIndent,
                        0.0f,
                        paraIndent + extent.width,
                        font->lineHeight(),
                    },
                    .textStart = pStart,
                    .textLength = para.range.length,
                    .indent = paraIndent,
                    .alignment = para.alignment,
                    .lineStart = lines.size() - 1,
                    .lineCount = 1,
                    .inkWidth = extent.inkWidth,
                    .alignedWidth = 0.0f,
                    .shapedHeight = font->lineHeight(),
                };
            }
        }

        // Both builds below read the slice, so the copy it may stand on lives to the end.
        std::wstring standIns{};
        std::wstring_view slice;
        bool isEmpty = false;
        if (para.range.length == 0)
        {
            slice = std::wstring_view{ &k_zeroWidthSpace, 1 };
            isEmpty = true;
        }
        else
        {
            slice = withoutNativeLineEnds(text, standIns);
        }

        INativeTextLayout::BuildParams buildParams{
            .text = slice,
            .availableWidth = availableWidth,
            .scaleFactor = m_scaleFactor,
            .isEmpty = isEmpty,
            .wrap = m_wrapMode != LineWrapMode::None,
            .baseFont = m_bakedText.baseFont(),
            .inlineObjects = {}
        };

        collectLocalSpans(m_bakedText.families(), pStart, pEnd, cursors.families, buildParams.families);
        collectLocalSpans(m_bakedText.sizes(), pStart, pEnd, cursors.sizes, buildParams.sizes);
        collectLocalSpans(m_bakedText.weights(), pStart, pEnd, cursors.weights, buildParams.weights);
        collectLocalSpans(m_bakedText.styles(), pStart, pEnd, cursors.styles, buildParams.styles);

        // The objects standing in this paragraph, from the cursor on.
        for (std::size_t i = cursors.inlineObjects; i != m_bakedText.inlineObjects().size(); ++i)
        {
            const std::pair<std::size_t, BakedInlineObject>& object = m_bakedText.inlineObjects()[i];
            // Ordered, so the first object standing past this paragraph ends the answer.
            if (object.first >= pEnd)
                break;

            BakedInlineObject localIcon = object.second;
            // A tab stop lands what follows it at a stated X, so it is measured as nothing and
            // given its width by the pass below. A flex space is measured at the width it states
            // and grown from there: that width is its floor, and the floor is what a line with
            // nothing to spare leaves standing.
            if (localIcon.isTabTo)
                localIcon.width = 0.0f;

            buildParams.inlineObjects.push_back({ object.first - pStart, localIcon });
        }

        // The paragraph's lines are the pool's from here on; a rebuild drops them and appends
        // again.
        const std::size_t lineStart = lines.size();
        auto nativeLayout = createNativeTextLayout();
        nativeLayout->build(buildParams);
        nativeLayout->appendLineMetrics(lines);
        bool needsRebuild = false;

        // --- **Resolve tab-stops and flex-spaces line-by-line** ---
        const std::span<const NativeLineMetrics> built = std::span<const NativeLineMetrics>{ lines }
            .subspan(lineStart);
        // The room a flex space takes is known in the paint, which fills the box, and at a stated
        // break width in any phase - lines broken at one stand in that width wherever they are
        // measured or drawn.
        const bool fillsFlexSpace = m_eventPhase == EventPhase::Paint || m_breakWidth > 0.0f;
        for (const NativeLineMetrics& line : built)
        {
            float accumulatedShift = 0.0f;
            std::vector<std::size_t> lineFillers;

            // Pass 1: Resolve TabTo Spacers and accumulate their shifts
            for (std::size_t i = 0; i < buildParams.inlineObjects.size(); ++i)
            {
                auto& [localIdx, bakedIcon] = buildParams.inlineObjects[i];
                if (localIdx >= line.textStart && localIdx < line.textStart + line.textLength)
                {
                    if (bakedIcon.isTabTo)
                    {
                        float hx = nativeLayout->getCharX(localIdx, false);
                        float spacedX = hx + accumulatedShift;

                        // The stop the tag was written with, which the copy above kept while it
                        // zeroed the width the resolve is about to state.
                        float targetX = (bakedIcon.tabTargetX * m_scaleFactor) - paraIndent;
                        float requiredWidth = std::max(0.0f, targetX - spacedX);

                        bakedIcon.width = requiredWidth / m_scaleFactor;
                        accumulatedShift += requiredWidth;
                        needsRebuild = true;
                    }
                    else if (bakedIcon.isFlexSpace)
                    {
                        lineFillers.push_back(i);
                    }
                }
            }

            // Pass 2: Distribute remaining space amongst FlexSpace Fillers
            if (!lineFillers.empty() && fillsFlexSpace)
            {
                float totalUsedWidth = line.width + accumulatedShift;
                // **Short of the box by the fit tolerance.** Filled to the box exactly, the line
                // can come back from the rebuild a hair wider than the box and be broken again at
                // the filler - and a one-line box then collapses what was a line that fit.
                float remainingSpace = availableWidth - totalUsedWidth - k_fitTolerance;
                float spacePerFiller = remainingSpace / lineFillers.size() / m_scaleFactor;
                if (spacePerFiller > 0.01f)
                {
                    // **On top of the floor** each filler was measured at, which is why the share
                    // is added rather than stated: line.width above counted those floors, so what
                    // is shared out here is the room left beyond them.
                    for (std::size_t idx : lineFillers)
                    {
                        buildParams.inlineObjects[idx].second.width += spacePerFiller;
                    }
                    needsRebuild = true;
                }
            }
        }

        if (needsRebuild)
        {
            nativeLayout->build(buildParams);
            lines.resize(lineStart);
            nativeLayout->appendLineMetrics(lines);
        }

        if (m_wrapMode == LineWrapMode::Balanced && pStart >= m_firstBalancedPosition
            && para.alignment != TextAlign::Justified && slice.find(L'\t') == std::wstring_view::npos
            && std::ranges::none_of(buildParams.inlineObjects,
                [](const std::pair<std::size_t, BakedInlineObject>& object) {
                    return object.second.isTabTo || object.second.isFlexSpace;
                }))
        {
            const float balancedWidth = balancedParagraphWidth(buildParams,
                std::span<const NativeLineMetrics>{ lines }.subspan(lineStart));
            if (balancedWidth < availableWidth)
            {
                buildParams.availableWidth = balancedWidth;
                nativeLayout->build(buildParams);
                lines.resize(lineStart);
                nativeLayout->appendLineMetrics(lines);
            }
        }

        // The size the paragraph came to, read **before** anything places its lines. Alignment says
        // where a line sits inside the box, not how much room the text needs, so the two must not
        // be read off one another - and reading them the other way round is not merely untidy. A
        // centered layout reports its width relative to a centered origin, and a measuring pass asks
        // at an effectively infinite width: at 2^31 a float's ULP is 256, so those widths come back
        // rounded to multiples of 64 and the paragraph measures **narrower** than its text.
        // Measured before alignment the origin is zero and there is no such loss.
        const NativeParagraphMetrics metrics = nativeLayout->getMetrics();

        // After the last build, which would have dropped it, and in **every** phase: the cache
        // hands the layout a calculate pass built to the paint that follows, so a placement left to
        // the paint phase never reaches a text the align pass saw first.
        //
        // **Only a paragraph of several lines is told**, because only its layout can move each of
        // its lines. One line is placed by paragraphOffset and costs no setter.
        const std::size_t lineCount = lines.size() - lineStart;
        float alignedWidth = 0.0f;
        if (para.alignment != TextAlign::Left && lineCount > 1)
        {
            nativeLayout->setAlignment(para.alignment);
            alignedWidth = buildParams.availableWidth;
        }
        float inkWidth = 0.0f;
        for (std::size_t line = lineStart; line != lines.size(); ++line)
            inkWidth = std::max(inkWidth, lines[line].width);
        return {
            .nativeLayout = std::move(nativeLayout),
            .monoFont = nullptr,
            .bounds = { paraIndent, 0.0f, paraIndent + metrics.width, metrics.height },
            .textStart = pStart,
            .textLength = para.range.length,
            .indent = paraIndent,
            .alignment = para.alignment,
            .lineStart = lineStart,
            .lineCount = lineCount,
            .inkWidth = inkWidth,
            .alignedWidth = alignedWidth,
            .shapedHeight = metrics.height,
        };
    }

    INativeTextLayout& TextLayout::ensureNativeLayout(const ParagraphLayoutState& paragraph)
    {
        const std::size_t index = static_cast<std::size_t>(&paragraph - m_paragraphs.data());
        ParagraphLayoutState& held = m_paragraphs[index];
        if constexpr (k_releaseNativeLayouts)
        {
            if (!held.nativeLayout)
            {
                // Room is made before it comes in, so the paragraph answered for is not the one
                // given back. A draw makes none until it is over.
                if (!m_layoutTracker.drawing())
                    releaseNativeLayouts(m_layoutTracker.trimToBudget(k_nativeLayoutBudget - 1));
                held.nativeLayout = rebuildNativeLayout(index);
                m_layoutTracker.trackParagraph(index);
            }
        }
        return *held.nativeLayout;
    }

    std::unique_ptr<INativeTextLayout> TextLayout::rebuildNativeLayout(std::size_t paragraph)
    {
        const ParagraphStyle& style = m_bakedText.paragraphs()[paragraph];
        SpanCursors cursors = cursorsAt(style.range.start);
        m_rebuiltLines.clear();
        ParagraphLayoutState state = shapeParagraph(style, m_builtBoundsX, cursors,
            m_rebuiltLines);
        if (!state.nativeLayout)
            noReach("A paragraph shaped natively came out on cells when it was built again");

        // The width alignParagraph told the held layout since the text was shaped.
        const float alignedWidth = m_paragraphs[paragraph].alignedWidth;
        if (alignedWidth != state.alignedWidth)
            state.nativeLayout->setMaxWidth(alignedWidth);
        return std::move(state.nativeLayout);
    }

    TextLayout::SpanCursors TextLayout::cursorsAt(std::size_t pos) const
    {
        return {
            .families = spanCursorAt(m_bakedText.families(), pos),
            .sizes = spanCursorAt(m_bakedText.sizes(), pos),
            .weights = spanCursorAt(m_bakedText.weights(), pos),
            .styles = spanCursorAt(m_bakedText.styles(), pos),
            .scripts = spanCursorAt(m_bakedText.scripts(), pos),
            .inlineObjects = inlineCursorAt(m_bakedText.inlineObjects(), pos),
        };
    }

    void TextLayout::releaseNativeLayouts(std::span<const std::size_t> paragraphs)
    {
        for (const std::size_t paragraph : paragraphs)
            m_paragraphs[paragraph].nativeLayout.reset();
    }

}
