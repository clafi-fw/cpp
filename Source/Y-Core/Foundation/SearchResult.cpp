module ClaFi.Core.Foundation;

import :SearchResult;
import :Control;
import :Form;

import ClaFi.Core.TextEngine.Searcher;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi
{
    namespace
    {
        // A caret at either end of a match counts as inside it. At a shared boundary,
        // upper_bound picks the match that starts there.
        [[nodiscard]] std::optional<std::size_t> containingMatchIndex(const std::vector<TextRange>& ranges,
            const TextRange& range)
        {
            const std::size_t after = static_cast<std::size_t>(
                std::ranges::upper_bound(ranges, range.start, {}, &TextRange::start)
                - ranges.begin());
            if (after == 0 || range.end() > ranges[after - 1].end())
                return std::nullopt;
            return after - 1;
        }
    }

    // SearchResult

    SearchResult::SearchResult(const Searcher& searcher, Control& container)
        :
        m_searcher{ &searcher },
        m_container{ &container },
        m_containerDestroyConnection{ container.onDestroy([this](DestroyEvent&) {
            m_container = nullptr;
        }) }
    {
        container.setSearchResult(this);
        container.invalidate();
    }

    // **Either may go first.** A container gone takes its pointer back here through the
    // connection above, and a result going first takes itself back from the container.
    SearchResult::~SearchResult()
    {
        if (m_container)
            m_container->setSearchResult(nullptr);
    }

    void SearchResult::setSearcher(const Searcher& value)
    {
        m_searcher = &value;
        m_matchCache.stale = true;
        if (m_container)
            m_container->invalidate();
    }

    std::size_t SearchResult::matchCount() const
    {
        refreshMatchCache();
        return m_matchCache.matchCount;
    }

    std::optional<std::size_t> SearchResult::currentMatchIndex() const
    {
        refreshMatchCache();
        if (!m_matchCache.current)
            return std::nullopt;
        std::size_t result = m_matchCache.current->matchIndex;
        for (std::size_t i = 0; i != m_matchCache.current->textIndex; ++i)
            result += m_matchCache.texts[i].matchCount;
        return result;
    }

    // Painting asks about every text. Skip the refresh for texts outside the search position.
    TextRange SearchResult::currentMatchRangeIn(const Control& holder, const std::size_t part) const
    {
        const std::optional<SearchPosition>& position = m_matchCache.position;
        if (!position || position->holder != &holder || position->part != part)
            return {};
        refreshMatchCache();
        return m_matchCache.current ? m_matchCache.current->range : TextRange{};
    }

    Control* SearchResult::currentMatchControl() const
    {
        refreshMatchCache();
        return m_matchCache.current
            ? m_matchCache.texts[m_matchCache.current->textIndex].holder
            : nullptr;
    }

    bool SearchResult::moveToMatch(const FindTarget target)
    {
        refreshMatchCache();
        if (m_matchCache.matchCount == 0)
            return false;
        return showMatch(findTargetMatch(target));
    }

    bool SearchResult::moveToMatchFrom(const Control& from)
    {
        refreshMatchCache();
        if (m_matchCache.matchCount == 0)
            return false;
        std::optional<SearchPosition> startPosition;
        std::size_t positionOrder = 0;
        std::size_t textOrder = 0;
        const auto locateStart = [&](Control& holder, const std::size_t part, const std::wstring_view,
            const TextRange* selection) {
            if (!startPosition && from.containsNested(holder))
            {
                startPosition = SearchPosition{ &holder, part, selection ? *selection : TextRange{} };
                positionOrder = textOrder;
            }
            ++textOrder;
        };
        visitSearchableTexts(*m_container, locateStart);
        // Repaint the old highlight before changing the search position.
        if (m_matchCache.current)
            m_matchCache.position->holder->invalidate();
        m_matchCache.position = startPosition;
        m_matchCache.positionOrder = positionOrder;
        m_matchCache.current.reset();
        return showMatch(findTargetMatch(FindTarget::AtOrAfterSelection));
    }

    void SearchResult::invalidateMatches()
    {
        m_matchCache.stale = true;
    }

    // A new control can reuse this address. Clear both references before that happens.
    void SearchResult::controlDeleted(const Control& control)
    {
        m_matchCache.stale = true;
        if (m_matchCache.position && m_matchCache.position->holder == &control)
            m_matchCache.position.reset();
        if (m_displayedMatch && m_displayedMatch->holder == &control)
            m_displayedMatch.reset();
    }

    // Follow the selection in the same text. If that text disappears, use the first
    // selection in reading order.
    void SearchResult::refreshMatchCache() const
    {
        MatchCache& cache = m_matchCache;
        if (!cache.stale && cache.revision == m_searcher->revision())
            return;
        cache.stale = false;
        cache.revision = m_searcher->revision();
        cache.texts.clear();
        cache.matchCount = 0;
        cache.current.reset();
        const std::optional<SearchPosition> previous = std::exchange(cache.position, std::nullopt);
        // Keep the search position while the query is empty.
        if (!m_container || m_searcher->empty())
        {
            cache.position = previous;
            return;
        }

        std::optional<SearchPosition> firstSelection;
        std::size_t firstSelectionOrder = 0;
        std::size_t textOrder = 0;
        const auto countMatches = [&](Control& holder, const std::size_t part,
            const std::wstring_view text, const TextRange* selection) {
            const bool atPosition = previous && previous->holder == &holder
                && previous->part == part;
            if (atPosition)
            {
                const TextRange range = selection ? *selection : previous->range;
                cache.position = SearchPosition{ &holder, part, range };
                cache.positionOrder = textOrder;
            }
            else if (selection && !firstSelection)
            {
                firstSelection = SearchPosition{ &holder, part, *selection };
                firstSelectionOrder = textOrder;
            }
            m_searcher->findMatches(text, m_matchRanges);
            if (m_matchRanges.empty())
            {
                ++textOrder;
                return;
            }
            const std::optional<std::size_t> matchIndex = atPosition
                ? containingMatchIndex(m_matchRanges, cache.position->range)
                : std::nullopt;
            if (matchIndex)
                cache.current = CurrentMatch{ cache.texts.size(), *matchIndex, m_matchRanges[*matchIndex] };
            cache.texts.push_back({ &holder, part, m_matchRanges.size(), textOrder });
            cache.matchCount += m_matchRanges.size();
            ++textOrder;
        };
        visitSearchableTexts(*m_container, countMatches);
        if (!cache.position && firstSelection)
        {
            cache.position = firstSelection;
            cache.positionOrder = firstSelectionOrder;
        }
    }

    // Visit each control before its children. A nested search handles its own subtree.
    void SearchResult::visitSearchableTexts(Control& control, const TextVisitor& visit) const
    {
        control.visitSearchTexts([&](const std::size_t part, const std::wstring_view text,
            const TextRange* selection) {
            visit(control, part, text, selection);
        });
        for (ControlPtr& child : control.controls())
        {
            const ChildSearchPolicy search = control.childSearchPolicy(*child);
            if (search == ChildSearchPolicy::Skip)
                continue;
            if (search == ChildSearchPolicy::VisibleOnly && !child->visible())
                continue;
            const SearchResult* own = child->searchResult();
            if (own && own != this)
                continue;
            visitSearchableTexts(*child, visit);
        }
    }

    void SearchResult::collectMatchRanges(const MatchingText& text) const
    {
        m_matchRanges.clear();
        text.holder->visitSearchTexts([&](const std::size_t part, const std::wstring_view shown,
            const TextRange*) {
            if (part == text.part)
                m_searcher->findMatches(shown, m_matchRanges);
        });
    }

    // Locate the starting text in reading order, then choose a match within it. A text
    // without matches falls between two entries, with wrapping at either end of the list.
    SearchResult::CurrentMatch SearchResult::findTargetMatch(const FindTarget target) const
    {
        const MatchCache& cache = m_matchCache;
        const std::size_t lastTextIndex = cache.texts.size() - 1;
        const auto lastMatchIn = [&cache](const std::size_t textIndex) {
            return CurrentMatch{ textIndex, cache.texts[textIndex].matchCount - 1 };
        };
        if (!cache.position)
            return target == FindTarget::Previous ? lastMatchIn(lastTextIndex) : CurrentMatch{};

        const std::size_t textIndex = static_cast<std::size_t>(
            std::ranges::partition_point(cache.texts, [&cache](const MatchingText& text) {
                return text.textOrder < cache.positionOrder;
            }) - cache.texts.begin());
        const bool textHasMatches = textIndex != cache.texts.size()
            && cache.texts[textIndex].textOrder == cache.positionOrder;
        if (!textHasMatches)
        {
            if (target == FindTarget::Previous)
                return lastMatchIn(textIndex == 0 ? lastTextIndex : textIndex - 1);
            return CurrentMatch{ textIndex == cache.texts.size() ? 0 : textIndex };
        }

        collectMatchRanges(cache.texts[textIndex]);
        const TextRange& startRange = cache.position->range;
        const std::size_t firstAtOrAfter = static_cast<std::size_t>(
            std::ranges::lower_bound(m_matchRanges, startRange.start, {}, &TextRange::start)
            - m_matchRanges.begin());
        std::size_t matchIndex = firstAtOrAfter;
        switch (target)
        {
            case FindTarget::AtOrAfterSelection:
                break;
            case FindTarget::Next:
                matchIndex = static_cast<std::size_t>(
                    std::ranges::upper_bound(m_matchRanges, startRange.start, {}, &TextRange::start)
                    - m_matchRanges.begin());
                break;
            case FindTarget::Previous:
            {
                // Skip a match that contains the selection.
                const std::size_t referenceIndex = containingMatchIndex(m_matchRanges, startRange)
                    .value_or(firstAtOrAfter);
                if (referenceIndex == 0)
                    return lastMatchIn(textIndex == 0 ? lastTextIndex : textIndex - 1);
                return CurrentMatch{ textIndex, referenceIndex - 1 };
            }
        }
        if (matchIndex == m_matchRanges.size())
            return CurrentMatch{ textIndex == lastTextIndex ? 0 : textIndex + 1 };
        return CurrentMatch{ textIndex, matchIndex };
    }

    bool SearchResult::showMatch(CurrentMatch next)
    {
        const Control* previousControl = m_matchCache.current ? m_matchCache.position->holder : nullptr;
        const MatchingText& text = m_matchCache.texts[next.textIndex];
        collectMatchRanges(text);
        next.range = m_matchRanges[next.matchIndex];
        Control& holder = *text.holder;
        const std::size_t part = text.part;
        m_matchCache.position = SearchPosition{ &holder, part, next.range };
        m_matchCache.positionOrder = text.textOrder;
        m_matchCache.current = next;

        // Update the cache first. Showing a match can move the selection and trigger a refresh.
        const bool revealed = holder.reveal(*m_container);
        holder.showSearchMatch(part, next.range);
        // What was hidden, or built since the last layout, is scrolled to once it is laid out.
        if (revealed || !holder.form().contentAligned())
            holder.scrollIntoViewOnAlign();
        const std::optional<DisplayedMatch> previousMatch = std::exchange(m_displayedMatch,
            DisplayedMatch{ &holder, part, next.range });
        if (previousMatch && (previousMatch->holder != &holder || previousMatch->part != part))
        {
            previousMatch->holder->hideSearchMatch(previousMatch->part, previousMatch->range);
            previousMatch->holder->invalidate();
        }
        if (previousControl && previousControl != &holder)
            previousControl->invalidate();
        holder.invalidate();
        return true;
    }

    void applyPhraseSearch(Searcher& searcher, const std::wstring_view query, Control& repaintScope,
        SearchResult* active)
    {
        if (searcher.setQuery(query, SearchMode::Phrase))
            repaintScope.invalidate();
        if (active)
            active->moveToMatch(FindTarget::AtOrAfterSelection);
    }
}
