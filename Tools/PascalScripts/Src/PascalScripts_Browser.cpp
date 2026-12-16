module PascalScripts_App.ScriptsBrowser;

import PascalScripts_App.ScriptPage;
import PascalScripts_App.ScriptSearchPage;
import ClaFi.Browser.Control;
import ClaFi.Browser.PageData;
import ClaFi.Controls.DropList;
import ClaFi.Controls.SearchBox;
import ClaFi.Controls.CodeBox;
import ClaFi.Controls.TextBox;
import ClaFi.Documents.Browser;
import ClaFi.Documents.Folder;
import ClaFi.Documents.HomePage;
import ClaFi.Documents.List;
import ClaFi.StdActions;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.TextEngine.Searcher;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.InkWell;
import ClaFi.Core.System.Url;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace PascalScripts_App
{
    namespace
    {
        constexpr TagValue k_resultsTag = 3;
        constexpr std::wstring_view k_searchPrefix = L".search=";
        constexpr std::size_t k_quickNames = 10;

        [[nodiscard]] Url searchUrl(const Documents::StorageTile* storage, const std::wstring_view words)
        {
            std::wstring path = storage ? L"/" + storage->id : std::wstring{};
            path.append(L"/").append(k_searchPrefix);
            const Url encoded{ L"", words };
            // A dot in the query must not give this page a script file extension.
            for (const wchar_t ch : std::wstring_view{ encoded.str() }.substr(1))
            {
                if (ch == L'.')
                {
                    path.append(L"%2E");
                }
                else
                {
                    path.push_back(ch);
                }
            }
            return Url{ path };
        }

        [[nodiscard]] std::wstring queryOf(const Browser::PageData& data)
        {
            if (data.fetchState == Browser::FetchState::HasChildren
                || !data.name.starts_with(k_searchPrefix) || data.name.find(L'.', 1) != data.name.npos)
            {
                return {};
            }
            const auto url = Url::Parse(L"#" + data.name.substr(k_searchPrefix.size()));
            return url ? url->fragment() : std::wstring{};
        }

        [[nodiscard]] std::wstring titleOf(const std::wstring_view words, const std::wstring_view scope)
        {
            return std::format(L"Search \"{}\" in {}", words, scope);
        }
    }

    void ScriptsBrowser::alignContent(AlignEvent& event, const ScaledPosition position, ScaledSize& size)
    {
        const float width = std::clamp(size.x - event.scale(600.0f), event.scale(180.0f), event.scale(300.0f));
        setControlScaledWidth(m_search, width);
        Base::alignContent(event, position, size);
    }

    void ScriptsBrowser::initPageData(Browser::PageData& data)
    {
        const std::wstring query = queryOf(data);
        std::error_code error;
        if (!query.empty() && data.parent && (isHomePage(*data.parent)
            || storageFolder(*data.parent).subdirectory(data.name, error).empty()))
        {
            data.title = titleOf(query, isHomePage(*data.parent) ? L"all storages"
                : storageFolder(*data.parent).name());
            return;
        }
        Base::initPageData(data);
    }

    void ScriptsBrowser::showPage(Browser::BrowserTab& tab)
    {
        m_caretMoved = {};
        m_arrived = {};
        m_search.hideList();
        m_choices.clear();
        const auto& data = *tab.pageData();
        const std::wstring query = queryOf(data);
        if (!query.empty() && data.parent)
        {
            if (!tab.page() || &static_cast<Browser::BrowserPage*>(tab.page())->pageData() != &data)
            {
                auto& page = tab.createPage<ScriptSearchPage>(Tag{ k_resultsTag }, &folder());
                const auto& storages = *storageTilesFor(homePageData());
                const auto selectionChanged = [this]() {
                    writeCount();
                };
                if (isHomePage(*data.parent))
                {
                    page.search(query, storages, selectionChanged);
                }
                else
                {
                    page.search(query, { { &storageFolder(*data.parent), data.parent->path().substr(1) } },
                        selectionChanged);
                }
            }
            m_search.setSearchText(query);
        }
        else
        {
            Base::showPage(tab);
            if (ScriptPage* script = scriptPage())
            {
                script->setQuery(m_search.searchText());
                m_caretMoved = script->editor().onCaretMove([this](CaretMoveEvent&) {
                    writeCount();
                });
                m_arrived = script->onShowAnchor([this, script](Browser::ShowAnchorEvent& event) {
                    selectAnchor(*script, event.url);
                });
            }
            else if (auto* page = currentPage(); page && page->tag().value == Documents::k_homePageTag)
            {
                // Earlier folder searches stored their query as the folder's anchor.
                m_arrived = page->onShowAnchor([this](Browser::ShowAnchorEvent& event) {
                    if (!event.url.fragment().empty())
                    {
                        m_search.setSearchText(event.url.fragment());
                    }
                });
            }
        }
        writeCount();
    }

    ScriptPage* ScriptsBrowser::scriptPage()
    {
        auto* page = currentPage();
        return page && page->tag().value == Documents::k_documentPageTag
            ? static_cast<ScriptPage*>(page) : nullptr;
    }

    ScriptSearchPage* ScriptsBrowser::resultsPage()
    {
        auto* page = currentPage();
        return page && page->tag().value == k_resultsTag ? static_cast<ScriptSearchPage*>(page) : nullptr;
    }

    const Documents::StorageTile* ScriptsBrowser::currentStorage()
    {
        const auto* page = currentPage();
        if (!page)
        {
            return nullptr;
        }
        const Browser::PageData* scope = &page->pageData();
        while (scope->parent && scope->parent->parent)
        {
            scope = scope->parent;
        }
        const auto& storages = *storageTilesFor(homePageData());
        const auto it = std::ranges::find(storages, scope->name, &Documents::StorageTile::id);
        return it == storages.end() ? nullptr : &*it;
    }

    void ScriptsBrowser::connectSearch()
    {
        m_search.setCountPlace(L"on page");
        m_search.onSearch([this](SearchEvent& event) {
            switch (event.request)
            {
                case SearchRequest::Search:
                    takeWords();
                    break;
                case SearchRequest::Next:
                case SearchRequest::Previous:
                {
                    const ScriptSearchPage* page = resultsPage();
                    if (scriptPage() || (page && page->query() == m_search.searchText()))
                    {
                        step(event.request == SearchRequest::Next);
                    }
                    else if (!m_choices.empty())
                    {
                        openChoice(0, event.modifiers);
                    }
                    break;
                }
                case SearchRequest::Pick:
                    openChoice(event.line, event.modifiers);
                    break;
                case SearchRequest::End:
                    if (ScriptPage* script = scriptPage())
                    {
                        script->editor().setFocus();
                    }
                    else if (auto* results = resultsPage())
                    {
                        results->focusHit();
                    }
                    else if (auto* page = currentPage(); page && page->tag().value == Documents::k_homePageTag)
                    {
                        static_cast<Documents::DocumentsHomePage<>&>(*page).list().setFocus();
                    }
                    break;
            }
        });
        onGetActionState([this](GetActionStateEvent& event) {
            if (&event.action == &StdActions::find)
            {
                event.claim({});
            }
            else if (&event.action == &StdActions::findNext || &event.action == &StdActions::findPrevious)
            {
                ScriptPage* script = scriptPage();
                const ScriptSearchPage* page = resultsPage();
                const bool canStep = script ? script->found().count() != 0
                    : page && page->query() == m_search.searchText() && page->count() != 0;
                event.claim({ .enabled = canStep });
            }
        });
        onActionClick([this](ActionClickEvent& event) {
            if (&event.action == &StdActions::find)
            {
                const ScriptPage* page = scriptPage();
                m_search.startSearch(page ? page->selectedWords() : std::wstring_view{});
                listChoices();
            }
            else if (&event.action == &StdActions::findNext || &event.action == &StdActions::findPrevious)
            {
                step(&event.action == &StdActions::findNext);
            }
        });
    }

    void ScriptsBrowser::takeWords()
    {
        if (auto* page = scriptPage())
        {
            page->setQuery(m_search.searchText());
        }
        if (m_search.isFocused())
        {
            listChoices();
        }
        writeCount();
    }

    void ScriptsBrowser::writeCount()
    {
        if (auto* script = scriptPage())
        {
            m_search.setResult(script->found().currentIndex(), script->found().count());
        }
        else if (auto* page = resultsPage(); page && page->query() == m_search.searchText())
        {
            m_search.setResult(page->current(), page->count());
        }
        else
        {
            m_search.setResult(std::nullopt, 0);
        }
        StdActions::findNext.invalidateState();
        StdActions::findPrevious.invalidateState();
    }

    void ScriptsBrowser::step(const bool forward)
    {
        if (auto* script = scriptPage())
        {
            script->found().step(forward ? FindTarget::Next : FindTarget::Previous);
        }
        else if (auto* page = resultsPage(); page && page->query() == m_search.searchText())
        {
            page->step(forward);
        }
        writeCount();
    }

    void ScriptsBrowser::listChoices()
    {
        m_choices.clear();
        DropListLines lines{};
        const std::wstring_view words = m_search.searchText();
        if (!words.empty())
        {
            const auto& storages = *storageTilesFor(homePageData());
            const Documents::StorageTile* local = storages.size() == 1 ? &storages.front() : currentStorage();
            auto addScope = [&](const Documents::StorageTile* storage) {
                lines.push_back({ Text{ titleOf(words, storage ? storage->folder->name() : L"all storages") } });
                m_choices.push_back(searchUrl(storage, words));
            };
            Documents::StorageTile current{};
            if (Browser::BrowserPage* page = currentPage())
            {
                const Browser::PageData* scope = &page->pageData();
                if (!isFolderPage(*scope))
                {
                    scope = scope->parent;
                }
                if (scope && scope->parent && scope->parent->parent && isFolderPage(*scope))
                {
                    current = { &storageFolder(*scope), scope->path().substr(1) };
                    addScope(&current);
                }
            }
            if (local)
            {
                addScope(local);
            }
            if (!local || storages.size() > 1)
            {
                addScope(nullptr);
            }

            struct NameHit
            {
                const Documents::StorageTile* storage;
                std::wstring name;
                TextRange range;
                int rank;
            };
            Searcher searcher{};
            searcher.setText(words, SearchSplit::Phrase);
            std::vector<NameHit> hits{};
            std::vector<TextRange> ranges{};
            const auto collectNames = [&](const Documents::StorageTile& storage) {
                for (const auto& file : storage.folder->files())
                {
                    std::wstring name = file.filename().wstring();
                    searcher.findIn(name, ranges);
                    if (ranges.empty())
                    {
                        continue;
                    }
                    const TextRange range = ranges.front();
                    const int rank = range.length == name.size() ? 0 : range.start == 0 ? 1 : 2;
                    hits.push_back({ &storage, std::move(name), range, rank });
                }
            };
            if (current.folder)
            {
                collectNames(current);
            }
            else if (local)
            {
                collectNames(*local);
            }
            else
            {
                for (const auto& storage : storages)
                {
                    collectNames(storage);
                }
            }
            std::ranges::stable_sort(hits, {}, &NameHit::rank);
            if (!hits.empty())
            {
                lines.back().dividerBelow = true;
            }
            for (const auto& hit : std::views::take(hits, k_quickNames))
            {
                const std::wstring_view name = hit.name;
                Text caption{};
                caption << name.substr(0, hit.range.start)
                    << ColoredText{ InkWell::spotInk(), name.substr(hit.range.start, hit.range.length) }
                    << name.substr(hit.range.end());
                if (!local && storages.size() > 1)
                {
                    caption << FlexSpace{ 12.0f } << ColoredText{ InkGrade::Muted, hit.storage->folder->name() };
                }
                lines.push_back({ caption });
                m_choices.emplace_back(documentPath(*hit.storage->folder, name));
            }
        }
        m_search.showList(std::move(lines), std::nullopt);
    }

    void ScriptsBrowser::openChoice(const std::size_t line, const KeyModifiers modifiers)
    {
        if (line >= m_choices.size())
        {
            return;
        }
        if (modifiers.alt)
        {
            addTab(m_choices[line], Browser::SelectTab::No);
        }
        else
        {
            goToLater(m_choices[line]);
        }
    }

    void ScriptsBrowser::selectAnchor(ScriptPage& page, const Url& url)
    {
        const std::wstring_view anchor = url.fragment();
        const auto separator = anchor.find(L':');
        if (separator == anchor.npos || separator + 1 == anchor.size())
        {
            return;
        }
        const std::string offset = toUtf8(anchor.substr(0, separator));
        std::size_t position{};
        const char* end = offset.data() + offset.size();
        const auto parsed = std::from_chars(offset.data(), end, position);
        if (parsed.ec != std::errc{} || parsed.ptr != end)
        {
            return;
        }
        m_search.setSearchText(anchor.substr(separator + 1));
        page.selectHit(position);
        writeCount();
    }
}
