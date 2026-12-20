export module ClaFi.Core.TextEngine.Searcher;

import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi
{
    // Name matches in order of preference, from the whole name to part of a word.
    export enum class NameMatchRank
    {
        Exact,
        Prefix,
        WordPrefix,
        Substring
    };

    export struct NameMatch
    {
        NameMatchRank rank{ NameMatchRank::Substring };
        TextRange range{};
    };

    // How to interpret the query.
    export enum class SearchMode
    {
        AnyWord,    // Match any whitespace-separated term, even inside a longer word.
        Phrase     // Match the entire query, including whitespace.
    };

    // Finds case-insensitive matches for a query. See TextEngine-Types#searcher
    export class Searcher
    {
    public:
        // Returns true if the set of case-folded search terms changes.
        bool setQuery(std::wstring_view query, SearchMode mode);
        // The query as entered, including its original spelling and spacing.
        [[nodiscard]] const std::wstring& query() const { return m_query; }
        [[nodiscard]] bool empty() const { return m_foldedTerms.empty(); }
        // Increases each time setQuery returns true.
        [[nodiscard]] std::size_t revision() const { return m_revision; }
        // Replaces hits with matches in text order, merging overlapping ranges.
        void findMatches(std::wstring_view text, std::vector<TextRange>& hits) const;
        // After a name prefix, prefer a word prefix if the caller supplies a word boundary rule.
        [[nodiscard]] std::optional<NameMatch> matchName(std::wstring_view name, std::vector<TextRange>& hits,
            bool (*isWordStart)(std::wstring_view, std::size_t) = nullptr) const;
    private:
        std::wstring m_query{};
        std::vector<std::wstring> m_foldedTerms{};
        std::size_t m_revision{ 0 };
        // Reuse the buffer across searches.
        mutable std::wstring m_foldedText{};
    };
}
