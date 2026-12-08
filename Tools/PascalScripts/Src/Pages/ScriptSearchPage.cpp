module PascalScripts_App.ScriptSearchPage;

import PascalScripts_App.Scripts;

import ClaFi.Documents.Browser;
import ClaFi.Documents.Folder;
import ClaFi.Documents.BasePage;
import ClaFi.Documents.List;

import ClaFi.Browser.Control;
import ClaFi.Controls.Button;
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
        if (m_firstShown && !m_buttons.empty())
        {
            m_buttons[m_currentHit - *m_firstShown]->setFocus();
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
        const std::size_t previous = m_currentHit;
        m_currentHit = current;
        if (!m_finished)
        {
            return;
        }
        const std::size_t total = m_matches.size();
        m_currentHit = total ? std::min(current, total - 1) : 0;
        const std::size_t first = m_currentHit / k_hitsPerPage * k_hitsPerPage;
        const std::size_t end = std::min(first + k_hitsPerPage, total);
        if (m_firstShown != first)
        {
            m_firstShown = first;
            m_buttons.clear();
            m_rows.clearControls();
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
            std::optional<std::size_t> lastFile{};
            for (std::size_t i = first; i < end; ++i)
            {
                const Match& match = m_matches[i];
                const ScriptFile& file = m_files[match.fileIndex];
                if (lastFile != match.fileIndex)
                {
                    Text caption{};
                    if (pageData().parent && !pageData().parent->parent)
                    {
                        caption << file.folder->name() << L" / ";
                    }
                    caption << file.name;
                    m_rows.add<Label>(Text{ BoldText{ caption } }, Padding{ 4.0f, 6.0f });
                    lastFile = match.fileIndex;
                }
                Button& row = m_rows.add<Button>(UiElement::ToolButton,
                    ShowSelectionOnSurface::Yes, HorizontalAlign::Fill,
                    hitPreview(match.line ? file.contents : file.name, match.range,
                        match.line, match.column), HorizontalTextAnchor::Left);
                row.onClick([this, i](ClickEvent& event) {
                    openMatch(i, event.modifiers);
                });
                row.onGetState([this, i](GetStateEvent& event) {
                    event.state.selected = m_currentHit == i;
                });
                m_buttons.push_back(&row);
            }
            m_scroll.scrollToBegin();
        }
        else if (previous >= first && previous < end)
        {
            m_buttons[previous - first]->invalidateState();
        }
        if (total)
        {
            Button& row = *m_buttons[m_currentHit - first];
            row.invalidateState();
            row.scrollIntoViewOnAlign();
        }
        m_selectionChanged();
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
