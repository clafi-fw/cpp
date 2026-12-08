module PascalScripts_App.ScriptSearchPage;

import PascalScripts_App.Scripts;

import ClaFi.Documents.Browser;
import ClaFi.Documents.Folder;
import ClaFi.Documents.BasePage;
import ClaFi.Documents.List;

import ClaFi.Browser.Control;
import ClaFi.Controls.Button;
import ClaFi.Controls.Grids;
import ClaFi.Controls.Label;
import ClaFi.Controls.Stack;

import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Foundation;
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
        enum class HitColumn
        {
            Preview,
            File,
            Line,
            Column
        };

        [[nodiscard]] HeaderText matchHeader(const std::wstring_view name, const std::size_t matchCount)
        {
            return HeaderText{ BoldText{ std::format(L"{} ({})", name, matchCount) } };
        }

        [[nodiscard]] Text hitPreview(const std::wstring_view source, const TextRange range,
            const bool inName)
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
            if (inName)
            {
                preview << ColoredText{ InkGrade::Muted, L"File name  " };
            }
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

    void ScriptSearchPage::search(const std::wstring_view query,
        const Documents::StorageTiles& storages, std::function<void()> selectionChanged)
    {
        m_selectionChanged = std::move(selectionChanged);
        m_query = query;
        m_searcher.setText(query, SearchSplit::Phrase);
        for (const Documents::StorageTile& storage : storages)
        {
            for (const std::filesystem::path& path : storage.folder->files())
            {
                m_files.push_back({ storage.folder, path, path.filename().wstring() });
            }
        }
        m_searchTimer.onTick([this](TimerEvent&) {
            searchBatch();
        });
        m_searchTimer.start(MilliSeconds{ 0u });
    }

    void ScriptSearchPage::step(const bool forward)
    {
        if (count() == 0)
        {
            return;
        }
        showHits(forward ? (m_currentHit + 1) % count()
            : (m_currentHit == 0 ? count() - 1 : m_currentHit - 1));
    }

    void ScriptSearchPage::focusHit()
    {
        if (!m_hitRows.empty())
        {
            Grids::Row& row = *m_hitRows[m_currentHit - *m_firstShown];
            row.reveal(m_scroll);
            row.setFocus();
            row.scrollIntoViewOnAlign();
        }
    }

    std::optional<std::size_t> ScriptSearchPage::current() const
    {
        return count() ? std::optional{ m_currentHit } : std::nullopt;
    }

    void ScriptSearchPage::searchBatch()
    {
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
        m_finished = true;
        showHits(m_currentHit);
    }

    void ScriptSearchPage::searchFile(const std::size_t fileIndex)
    {
        ScriptFile& file = m_files[fileIndex];
        const std::size_t firstMatch = m_matches.size();
        collectHits(fileIndex, file.name, true);
        if (std::optional<std::wstring> script = readScriptText(file.path))
        {
            collectHits(fileIndex, *script, false);
            if (!m_ranges.empty())
            {
                file.contents = std::move(*script);
            }
        }
        file.matchCount = m_matches.size() - firstMatch;
        m_folderMatchCounts[file.folder] += file.matchCount;
    }

    void ScriptSearchPage::collectHits(const std::size_t fileIndex, const std::wstring_view source,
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

    void ScriptSearchPage::showHits(const std::size_t current)
    {
        m_currentHit = current;
        if (!m_finished)
        {
            return;
        }
        const std::size_t total = m_matches.size();
        m_currentHit = total ? std::min(current, total - 1) : 0;
        const std::size_t first = m_currentHit / k_hitsPerPage * k_hitsPerPage;
        const std::size_t end = std::min(first + k_hitsPerPage, total);
        const bool focusInResults = m_results.containsNested(Input::focusDelegate());
        if (m_firstShown != first)
        {
            m_firstShown = first;
            buildHitPage(first, end);
            Text status{ BoldText{ pageData().displayTitle() }, L"   " };
            if (total > k_hitsPerPage)
            {
                status << std::format(L"{}\u2013{} of {} hits", first + 1, end, total);
            }
            else if (total)
            {
                status << std::format(L"{} {}", total, total == 1 ? L"hit" : L"hits");
            }
            else
            {
                status << L"No hits";
            }
            m_status.text() = std::move(status);
            m_status.invalidateFormAlign();
            m_previous.setVisible(first != 0);
            m_next.setVisible(end < total);
            m_scroll.scrollToBegin();
        }
        if (total)
        {
            Grids::Row& row = *m_hitRows[m_currentHit - first];
            row.reveal(m_scroll);
            Grids::Grid& grid = row.descriptor().owner();
            if (grid.descriptor().selectedRow() != &row)
            {
                grid.selectCell(row, &grid.columnByTag(Tag{ HitColumn::Preview }));
            }
            if (focusInResults)
            {
                row.setFocus();
            }
            row.scrollIntoViewOnAlign();
        }
        m_selectionChanged();
    }

    void ScriptSearchPage::buildHitPage(const std::size_t first, const std::size_t end)
    {
        m_hitRows.clear();
        m_results.clearControls();
        if (first == end)
        {
            return;
        }

        Grids::Grid& grid = m_results.add<Grids::Grid>(UiElement::Grid, Grids::ViewMode::Tree,
            Grids::GridLines::None, HorizontalAlign::Fill);
        grid.columns().add(Tag{ HitColumn::Preview }, L"Match", Grids::ColumnWidthMode::Fill,
            Grids::MaxLines{ 1 }, EditorMode::None);
        grid.columns().add(Tag{ HitColumn::File }, L"File", Grids::MaxLines{ 1 }, EditorMode::None);
        grid.columns().add(Tag{ HitColumn::Line }, L"Line", TextAlign::Right, EditorMode::None);
        grid.columns().add(Tag{ HitColumn::Column }, L"Column", TextAlign::Right, EditorMode::None);
        grid.addHeader();

        const ScriptFile* lastFile{};
        Grids::RowExpander* folderBranch{};
        Grids::RowExpander* fileBranch{};
        for (std::size_t i = first; i < end; ++i)
        {
            const Match& match = m_matches[i];
            const ScriptFile& file = m_files[match.fileIndex];
            if (!lastFile || lastFile->folder != file.folder)
            {
                folderBranch = &grid.addExpander(matchHeader(file.folder->name(),
                    m_folderMatchCounts.at(file.folder)));
            }
            if (lastFile != &file)
            {
                fileBranch = &folderBranch->body().addExpander(matchHeader(file.name, file.matchCount));
                lastFile = &file;
            }

            Grids::Row& row = fileBranch->body().addRow();
            const std::wstring& source = match.line ? file.contents : file.name;
            row.onGetCellText([&file, &match, preview = hitPreview(source, match.range, !match.line)]
                (Grids::GetCellTextEvent& event) {
                switch (event.column().tag().get<HitColumn>())
                {
                    case HitColumn::Preview:
                        event.text() << preview;
                        break;
                    case HitColumn::File:
                        event.text() << file.name;
                        break;
                    case HitColumn::Line:
                        if (match.line)
                            event.text() << match.line;
                        break;
                    case HitColumn::Column:
                        if (match.line)
                            event.text() << match.column;
                        break;
                }
            });
            row.onClick([this, i](ClickEvent& event) {
                openMatch(i, event.modifiers);
            });
            m_hitRows.push_back(&row);
        }
        grid.onSelectedCellChange([this, first](Grids::SelectedCellChangeEvent& event) {
            const auto row = std::ranges::find(m_hitRows, event.grid().descriptor().selectedRow());
            if (row != m_hitRows.end())
            {
                const std::size_t index = first + static_cast<std::size_t>(row - m_hitRows.begin());
                if (m_currentHit != index)
                {
                    m_currentHit = index;
                    m_selectionChanged();
                }
            }
        });
    }

    void ScriptSearchPage::openMatch(const std::size_t index, const KeyModifiers modifiers)
    {
        const Match& match = m_matches[index];
        const ScriptFile& file = m_files[match.fileIndex];
        auto& browser = static_cast<Documents::DocumentsBrowserBase&>(tab().browserControl());
        const std::wstring path = browser.documentPath(*file.folder, file.name);
        std::error_code error;
        if (path.empty() || !std::filesystem::is_regular_file(file.path, error))
        {
            Text message{ L"Could not open ", appContext().fileLink(file.path), L"." };
            if (error)
            {
                message << L" " << errorDescription(error);
            }
            ContextMessage::show(*this, std::move(message));
            return;
        }
        showHits(index);
        const Url url{ path, match.line ? std::format(L"{}:{}", match.range.start, m_query)
            : std::wstring{} };
        if (modifiers.alt)
        {
            browser.addTab(url, Browser::SelectTab::No);
        }
        else
        {
            browser.goToLater(url);
        }
    }
}
