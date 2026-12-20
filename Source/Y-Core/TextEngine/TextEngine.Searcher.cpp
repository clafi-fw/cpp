module ClaFi.Core.TextEngine.Searcher;

import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi
{
    // Searcher

    bool Searcher::setQuery(const std::wstring_view query, const SearchMode mode)
    {
        m_query = query;
        std::vector<std::wstring> terms;
        if (mode == SearchMode::Phrase && !query.empty())
            terms.emplace_back(query);
        std::wstring_view rest = query;
        while (mode == SearchMode::AnyWord && !rest.empty())
        {
            skipWhitespace(rest);
            std::size_t end = 0;
            while (end < rest.size() && !std::iswspace(rest[end]))
                ++end;
            if (end != 0)
                terms.emplace_back(rest.substr(0, end));
            rest.remove_prefix(end);
        }
        for (std::wstring& term : terms)
            foldCase(term);
        std::ranges::sort(terms);
        terms.erase(std::ranges::unique(terms).begin(), terms.end());
        if (terms == m_foldedTerms)
            return false;
        m_foldedTerms = std::move(terms);
        ++m_revision;
        return true;
    }

    std::optional<NameMatch> Searcher::matchName(const std::wstring_view name, std::vector<TextRange>& hits,
        bool (*isWordStart)(std::wstring_view, std::size_t)) const
    {
        findMatches(name, hits);
        if (hits.empty())
        {
            return std::nullopt;
        }
        const TextRange first = hits.front();
        if (first.start == 0)
        {
            return NameMatch{
                first.length == name.size() ? NameMatchRank::Exact : NameMatchRank::Prefix, first };
        }
        if (isWordStart)
        {
            for (const TextRange hit : hits)
            {
                if (isWordStart(name, hit.start))
                {
                    return NameMatch{ NameMatchRank::WordPrefix, hit };
                }
            }
        }
        return NameMatch{ NameMatchRank::Substring, first };
    }

    // Each term matches consecutive, non-overlapping occurrences. Different terms can
    // overlap, so merge their ranges before highlighting or stepping through the matches.
    void Searcher::findMatches(const std::wstring_view text, std::vector<TextRange>& hits) const
    {
        hits.clear();
        if (m_foldedTerms.empty())
            return;
        m_foldedText.assign(text);
        foldCase(m_foldedText);
        for (const std::wstring& term : m_foldedTerms)
        {
            for (std::size_t at = m_foldedText.find(term); at != std::wstring::npos;
                at = m_foldedText.find(term, at + term.size()))
            {
                hits.push_back({ at, term.size() });
            }
        }
        std::ranges::sort(hits, {}, &TextRange::start);
        std::size_t mergedCount = 0;
        for (std::size_t i = 0; i != hits.size(); ++i)
        {
            if (mergedCount != 0 && hits[mergedCount - 1].contains(hits[i].start))
            {
                TextRange& last = hits[mergedCount - 1];
                last = last.covering(hits[i]);
                continue;
            }
            hits[mergedCount] = hits[i];
            ++mergedCount;
        }
        hits.resize(mergedCount);
    }
}
