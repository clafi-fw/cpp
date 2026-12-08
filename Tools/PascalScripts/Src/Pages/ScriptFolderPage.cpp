module PascalScripts_App.ScriptFolderPage;

import PascalScripts_App.Scripts;

import ClaFi.Documents.Browser;
import ClaFi.Documents.Folder;
import ClaFi.Documents.HomePage;
import ClaFi.Documents.List;

import ClaFi.Browser.Control;
import ClaFi.Controls.DropList;
import ClaFi.Controls.SearchBox;

import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine;
import ClaFi.Core.TextEngine.Searcher;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.InkWell;
import ClaFi.Core.System.Timer;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Url;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace PascalScripts_App
{
    namespace
    {
        [[nodiscard]] Text hitPreview(const std::wstring_view source, const TextRange range,
            const std::size_t line, const std::size_t column)
        {
            constexpr std::size_t k_contextLength = 36;
            const std::size_t start = range.start - std::min(range.start, k_contextLength);
            std::wstring_view before = source.substr(start, range.start - start);
            std::wstring_view after = source.substr(range.end(), k_contextLength);
            const std::size_t newline = before.find_last_of(L"\r\n");
            const bool clippedStart = start > 0 && newline == before.npos
                && source[start - 1] != L'\n';
            const std::size_t firstSpace = before.find_first_of(L" \t");
            if (newline != before.npos)
            {
                before.remove_prefix(newline + 1);
            }
            else if (clippedStart && !std::iswspace(source[start - 1]) && firstSpace != before.npos)
            {
                before.remove_prefix(firstSpace);
            }
            const bool clippedEnd = range.end() + after.size() < source.size()
                && after.find_first_of(L"\r\n") == after.npos
                && source[range.end() + after.size()] != L'\n';
            after = after.substr(0, after.find_first_of(L"\r\n"));
            const std::size_t lastSpace = after.find_last_of(L" \t");
            if (clippedEnd && !std::iswspace(source[range.end() + after.size()])
                && lastSpace != after.npos)
            {
                after = after.substr(0, lastSpace);
            }
            Text preview{};
            preview << ColoredText{ InkGrade::Muted,
                line ? std::format(L"{}:{}  ", line, column) : std::wstring{ L"File name  " } };
            if (clippedStart)
            {
                preview << L"\u2026";
            }
            preview << before << BoldText{ ColoredText{ InkWell::spotInk(),
                source.substr(range.start, range.length) } } << after;
            if (clippedEnd)
            {
                preview << L"\u2026";
            }
            return preview;
        }
    }

    void ScriptFolderPage::startSearch()
    {
        m_search.startSearch();
        restartSearch();
    }

    void ScriptFolderPage::connectSearch()
    {
        m_searchTimer.onTick([this](TimerEvent&) {
            searchBatch();
        });
        m_search.onSearch([this](SearchEvent& event) {
            switch (event.request)
            {
                case SearchRequest::Search:
                    setAnchor(m_search.searchText());
                    restartSearch();
                    break;
                case SearchRequest::Pick:
                    pickRow(event.line);
                    break;
                case SearchRequest::Next:
                    stepHit(ScrollDirection::ToEnd);
                    break;
                case SearchRequest::Previous:
                    stepHit(ScrollDirection::ToBegin);
                    break;
                case SearchRequest::End:
                    list().setFocus();
                    break;
            }
        });
        onShowAnchor([this](Browser::ShowAnchorEvent& event) {
            m_search.setSearchText(event.url.fragment());
            if (!event.url.fragment().empty())
            {
                m_search.startSearch();
            }
        });
    }

    void ScriptFolderPage::documentsRebuilt()
    {
        DocumentsHomePageBase::documentsRebuilt();
        if (!m_search.searchText().empty())
        {
            restartSearch();
        }
    }

    void ScriptFolderPage::restartSearch()
    {
        m_searchTimer.stop();
        m_files.clear();
        m_matches.clear();
        m_nextFile = 0;
        m_currentHit = 0;
        m_listWasShown = m_search.listShown();
        m_searcher.setText(m_search.searchText(), SearchSplit::Phrase);
        if (m_searcher.empty())
        {
            m_search.showList({}, std::nullopt);
            m_search.setResult(std::nullopt, 0);
            return;
        }
        m_searchTimer.start(MilliSeconds{ 150u });
    }

    void ScriptFolderPage::addFolder(Documents::DocumentsFolder& storage)
    {
        for (const std::filesystem::path& path : storage.files())
        {
            m_files.push_back({ &storage, path, path.filename().wstring() });
        }
    }

    void ScriptFolderPage::searchBatch()
    {
        if (m_nextFile == 0)
        {
            if (const Documents::StorageTiles* storages = storageTiles())
            {
                for (const Documents::StorageTile& storage : *storages)
                {
                    addFolder(*storage.folder);
                }
            }
            else
            {
                addFolder(storageFolder());
            }
        }
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds{ 8 };
        while (m_nextFile < m_files.size())
        {
            searchFile(m_nextFile);
            ++m_nextFile;
            if (m_nextFile < m_files.size() && std::chrono::steady_clock::now() >= deadline)
            {
                m_searchTimer.start(MilliSeconds{ 1u });
                return;
            }
        }
        m_search.setCountPlace(m_matches.size() == 1 ? L"hit" : L"hits");
        m_search.setResult(std::nullopt, m_matches.size());
        if (m_matches.empty())
        {
            m_search.showList({}, std::nullopt);
        }
        else if (m_search.isFocused() && (!m_listWasShown || m_search.listShown()))
        {
            showMatches(0);
        }
    }

    void ScriptFolderPage::searchFile(const std::size_t fileIndex)
    {
        ScriptFile& file = m_files[fileIndex];
        collectHits(fileIndex, file.name, true);
        if (std::optional<std::wstring> script = readScriptText(file.path))
        {
            collectHits(fileIndex, *script, false);
            if (!m_ranges.empty())
            {
                file.contents = std::move(*script);
            }
        }
    }

    void ScriptFolderPage::collectHits(const std::size_t fileIndex, const std::wstring_view source,
        const bool inName)
    {
        m_searcher.findIn(source, m_ranges);
        std::size_t line = 1;
        std::size_t lineStart = 0;
        std::size_t newline = source.find(L'\n');
        for (const TextRange range : m_ranges)
        {
            while (newline < range.start)
            {
                ++line;
                lineStart = newline + 1;
                newline = source.find(L'\n', lineStart);
            }
            m_matches.push_back({ fileIndex, range, inName ? 0 : line, range.start - lineStart + 1 });
        }
    }

    void ScriptFolderPage::showMatches(const std::size_t current)
    {
        if (m_searchTimer.isActive() || current >= m_matches.size())
        {
            return;
        }
        m_currentHit = current;
        const std::size_t first = current - current % k_hitsPerPage;
        const std::size_t end = std::min(first + k_hitsPerPage, m_matches.size());
        DropListLines lines{};
        if (first != 0)
        {
            lines.push_back({ Text{ L"Previous hits" }, {}, true });
        }
        const std::size_t firstRow = lines.size();
        float previewLeft = 0.0f;
        std::optional<std::size_t> lastFile{};
        Text caption{};
        Text hint{};
        for (std::size_t index = first; index < end; ++index)
        {
            const Match& match = m_matches[index];
            const ScriptFile& file = m_files[match.fileIndex];
            if (lastFile != match.fileIndex)
            {
                lastFile = match.fileIndex;
                caption.clear();
                if (storageTiles())
                {
                    caption << file.folder->name() << L" / ";
                }
                caption << file.name;
                const ScaledSize size = textEngine().measureText(formContext(), caption,
                    { k_maxFloat, k_maxFloat }, false, false);
                previewLeft = std::max(previewLeft, size.x / scaler().factor() + 16.0f);
                hint = appContext().fileLink(file.path);
            }
            lines.push_back({ caption, hint });
        }
        for (std::size_t index = first; index < end; ++index)
        {
            const Match& match = m_matches[index];
            const ScriptFile& file = m_files[match.fileIndex];
            lines[firstRow + index - first].text << TabTo{ previewLeft }
                << hitPreview(match.line ? file.contents : file.name, match.range,
                    match.line, match.column);
        }
        if (end < m_matches.size())
        {
            lines.back().dividerBelow = true;
            lines.push_back({ Text{ L"Next hits" }, {} });
        }
        m_search.showList(std::move(lines), firstRow + current - first);
    }

    void ScriptFolderPage::pickRow(const std::size_t row)
    {
        if (m_searchTimer.isActive())
        {
            return;
        }
        const std::size_t first = m_currentHit - m_currentHit % k_hitsPerPage;
        if (first != 0 && row == 0)
        {
            showMatches(first - 1);
            return;
        }
        const std::size_t offset = row - (first == 0 ? 0 : 1);
        if (offset == k_hitsPerPage)
        {
            showMatches(first + offset);
        }
        else
        {
            openMatch(first + offset);
        }
    }

    void ScriptFolderPage::stepHit(const ScrollDirection direction)
    {
        if (m_searchTimer.isActive() || m_matches.empty())
        {
            return;
        }
        const bool forward = direction == ScrollDirection::ToEnd;
        const std::size_t first = m_currentHit - m_currentHit % k_hitsPerPage;
        const std::size_t count = std::min(k_hitsPerPage, m_matches.size() - first);
        const std::size_t firstRow = first == 0 ? 0 : 1;
        const std::size_t row = m_search.currentListLine().value_or(firstRow + m_currentHit - first);
        // A paging row stands at the boundary between two pages of hits.
        const std::size_t boundary = first + std::clamp(row + (forward ? 1u : 0u),
            firstRow, firstRow + count) - firstRow;
        const std::size_t next = forward ? boundary % m_matches.size()
            : (boundary == 0 ? m_matches.size() - 1 : boundary - 1);
        if (m_search.listShown() && next >= first && next < first + count)
        {
            m_currentHit = next;
            m_search.selectListLine(firstRow + next - first);
            return;
        }
        showMatches(next);
    }

    void ScriptFolderPage::openMatch(const std::size_t index)
    {
        if (index >= m_matches.size())
        {
            return;
        }
        const Match& match = m_matches[index];
        const ScriptFile& file = m_files[match.fileIndex];
        auto& browser = static_cast<Documents::DocumentsBrowserBase&>(tab().browserControl());
        const std::wstring path = browser.documentPath(*file.folder, file.name);
        std::error_code error;
        if (path.empty() || !std::filesystem::is_regular_file(file.path, error))
        {
            restartSearch();
            return;
        }
        const std::wstring anchor = match.line
            ? std::format(L"{}:{}", match.range.start, m_search.searchText()) : std::wstring{};
        m_search.hideList();
        browser.goToLater(Url{ path, anchor });
    }
}
