export module ClaFi.Core.Foundation :SearchResult;

import :Control;

import ClaFi.Core.TextEngine.Searcher;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi
{
    // Where to look for a match relative to the selection.
    export enum class FindTarget
    {
        AtOrAfterSelection,    // First match starting at or after the selection start.
        Next,           // First match starting after the selection start.
        Previous        // Last match before the selection, skipping a match that contains it.
    };

    // Tracks matches in a container and its children. See Control-Foundation#searchresult
    export class SearchResult
    {
    public:
        // Registers the result with the container for highlighting.
        SearchResult(const Searcher&, Control& container);
        ~SearchResult();
        SearchResult(const SearchResult&) = delete;
        SearchResult(SearchResult&&) = delete;
        SearchResult& operator=(const SearchResult&) = delete;
        SearchResult& operator=(SearchResult&&) = delete;
    public:
        void setSearcher(const Searcher&);
        [[nodiscard]] const Searcher& searcher() const { return *m_searcher; }
        [[nodiscard]] std::size_t count() const;
        // Zero-based index in reading order, or empty when no match is current.
        [[nodiscard]] std::optional<std::size_t> currentIndex() const;
        // Returns an empty range unless the current match is in this part of the control.
        [[nodiscard]] TextRange currentRangeIn(const Control& holder, std::size_t part) const;
        // Returns null when no match is current.
        [[nodiscard]] Control* currentMatchControl() const;
        // Shows the requested match, wrapping at either end. Returns false if there are no matches.
        bool step(FindTarget);
        // Starts at the selection or start of the first searchable text in the control.
        bool stepFromControl(const Control& from);
        void invalidate();   // Refresh the matches on the next access.
        void controlDeleted(const Control&);
    private:
        // Reading order includes texts without matches.
        struct MatchingText
        {
            Control* holder{ nullptr };
            std::size_t part{ 0 };
            std::size_t matchCount{ 0 };
            std::size_t textOrder{ 0 };
        };
        // The selection or range from which the next search starts.
        struct SearchPosition
        {
            const Control* holder{ nullptr };
            std::size_t part{ 0 };
            TextRange range{};
        };
        // Index in the list of matching texts and index within that text.
        struct CurrentMatch
        {
            std::size_t textIndex{ 0 };
            std::size_t matchIndex{ 0 };
            TextRange range{};
        };
        // The last match shown, retained across refreshes so it can be cleared.
        struct DisplayedMatch
        {
            Control* holder{ nullptr };
            std::size_t part{ 0 };
            TextRange range{};
        };
        struct MatchCache
        {
            std::vector<MatchingText> texts{};
            std::size_t matchCount{ 0 };
            std::optional<SearchPosition> position{};
            std::size_t positionOrder{ 0 };
            std::optional<CurrentMatch> current{};
            std::size_t revision{ 0 };
            bool stale{ true };
        };
        using TextVisitor = std::function<void(Control& holder, std::size_t part,
            std::wstring_view, const TextRange* selection)>;
    private:
        void refresh() const;
        void visitSearchableTexts(Control&, const TextVisitor&) const;
        void collectMatchRanges(const MatchingText& text) const;
        [[nodiscard]] CurrentMatch targetMatch(FindTarget) const;
        bool showMatch(CurrentMatch next);
    private:
        const Searcher* m_searcher;
        Control* m_container;   // Null after the container is destroyed.
        mutable MatchCache m_matchCache{};
        std::optional<DisplayedMatch> m_displayedMatch{};
        mutable std::vector<TextRange> m_matchRanges{};   // Reused for each text.
        ScopedEventConnection m_containerGone;
    };

    export void applyPhraseSearch(Searcher&, std::wstring_view query, Control& repaintScope,
        SearchResult* active);
}
