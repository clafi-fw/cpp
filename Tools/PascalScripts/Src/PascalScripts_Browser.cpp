module PascalScripts_App.ScriptsBrowser;

import PascalScripts_App.ScriptPage;
import PascalScripts_App.ScriptSearchPage;
import ClaFi.Browser.Control;
import ClaFi.Browser.PageData;
import ClaFi.Controls.DropList;
import ClaFi.Controls.SearchBox;
import ClaFi.Controls.CodeEditor;
import ClaFi.Controls.TextBox;
import ClaFi.Documents.BasePage;
import ClaFi.Documents.Browser;
import ClaFi.Documents.Folder;
import ClaFi.Documents.HomePage;
import ClaFi.Documents.List;
import ClaFi.Documents.Utils;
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
        constexpr std::wstring_view k_searchPrefix = L".search=";
        constexpr std::size_t k_maxFileSuggestions = 10;

        [[nodiscard]] Url searchUrl(const Documents::StorageTile* storage,
            const std::wstring_view query)
        {
            std::wstring path = storage ? Documents::pagePathOfDocument(storage->id) : std::wstring{};
            path.append(L"/").append(k_searchPrefix);
            path.append(Url::encodeSegment(query, SegmentEncoding::Utf8EscapeDots));
            return Url{ path };
        }

        [[nodiscard]] std::wstring searchQueryFromPage(const Browser::PageData& pageData)
        {
            if (pageData.childPageState == Browser::ChildPageState::Expandable
                || !pageData.name.starts_with(k_searchPrefix)
                || pageData.name.find(L'.', 1) != pageData.name.npos)
            {
                return {};
            }
            const std::wstring_view name{ pageData.name };
            return Url::decodeSegment(name.substr(k_searchPrefix.size()),
                SegmentEncoding::Utf8EscapeDots).value_or(std::wstring{});
        }

        [[nodiscard]] std::wstring searchPageTitle(const std::wstring_view query,
            const std::wstring_view scope)
        {
            return std::format(L"Search \"{}\" in {}", query, scope);
        }
    }

    void ScriptsBrowser::alignContent(AlignEvent& event, const ScaledPosition position, ScaledSize& size)
    {
        const float width = std::clamp(size.x - event.scale(600.0f), event.scale(180.0f), event.scale(300.0f));
        setControlScaledWidth(m_searchBox, width);
        Base::alignContent(event, position, size);
    }

    void ScriptsBrowser::initializePageData(Browser::PageData& pageData)
    {
        const std::wstring query = searchQueryFromPage(pageData);
        std::error_code error;
        if (!query.empty() && pageData.parent && (isHomePage(*pageData.parent)
            || storageFolder(*pageData.parent).subdirectory(pageData.name, error).empty()))
        {
            pageData.title = searchPageTitle(query, isHomePage(*pageData.parent) ? L"all storages"
                : storageFolder(*pageData.parent).name());
            return;
        }
        Base::initializePageData(pageData);
    }

    void ScriptsBrowser::showPage(Browser::BrowserTab& tab)
    {
        m_caretMoveConnection = {};
        m_showAnchorConnection = {};
        m_searchBox.hideList();
        m_suggestionUrls.clear();
        const auto& pageData = *tab.pageData();
        const std::wstring query = searchQueryFromPage(pageData);
        if (!query.empty() && pageData.parent)
        {
            const auto* loadedPage = Documents::DocumentsBasePage::pageAs<ScriptSearchPage>(
                tab.browserPage());
            if (!loadedPage || &loadedPage->pageData() != &pageData)
            {
                auto& page = tab.createPage<ScriptSearchPage>(&folder());
                const auto& storages = *storageTilesFor(homePageData());
                const auto selectionChanged = [this]() {
                    updateMatchStatus();
                };
                if (isHomePage(*pageData.parent))
                {
                    page.search(query, storages, selectionChanged);
                }
                else
                {
                    page.search(query,
                        { { &storageFolder(*pageData.parent), pageData.parent->path().substr(1) } },
                        selectionChanged);
                }
            }
            m_searchBox.setSearchText(query);
        }
        else
        {
            Base::showPage(tab);
            if (ScriptPage* script = currentDocumentPage())
            {
                script->setQuery(m_searchBox.searchText());
                m_caretMoveConnection = script->editor().onCaretMove(this,
                    &ScriptsBrowser::updateMatchStatus);
                m_showAnchorConnection = script->onShowAnchor(
                    [this, script](Browser::ShowAnchorEvent& event) {
                        selectMatchFromUrl(*script, event.url);
                    });
            }
            else if (auto* page = currentHomePage())
            {
                // Earlier folder searches stored their query as the folder's anchor.
                m_showAnchorConnection = page->onShowAnchor([this](Browser::ShowAnchorEvent& event) {
                    if (!event.url.fragment().empty())
                    {
                        m_searchBox.setSearchText(event.url.fragment());
                    }
                });
            }
        }
        updateMatchStatus();
    }

    ScriptSearchPage* ScriptsBrowser::currentSearchResultsPage()
    {
        return Documents::DocumentsBasePage::pageAs<ScriptSearchPage>(currentPage());
    }

    const Documents::StorageTile* ScriptsBrowser::currentStorageTile()
    {
        const auto* page = currentPage();
        if (!page)
        {
            return nullptr;
        }
        const Browser::PageData& storagePage = page->pageData().topLevelPage();
        const auto& storages = *storageTilesFor(homePageData());
        const auto storage = std::ranges::find(
            storages, storagePage.name, &Documents::StorageTile::id);
        return storage == storages.end() ? nullptr : &*storage;
    }

    void ScriptsBrowser::connectSearch()
    {
        m_searchBox.setMatchCountSuffix(L"on page");
        m_searchBox.onSearch([this](SearchEvent& event) {
            switch (event.request)
            {
                case SearchRequest::RunQuery:
                    applySearchQuery();
                    break;
                case SearchRequest::NextMatch:
                case SearchRequest::PreviousMatch:
                {
                    const ScriptSearchPage* page = currentSearchResultsPage();
                    if (currentDocumentPage()
                        || (page && page->query() == m_searchBox.searchText()))
                    {
                        moveToMatch(event.request == SearchRequest::NextMatch);
                    }
                    else if (!m_suggestionUrls.empty())
                    {
                        openSearchSuggestion(0, event.modifiers);
                    }
                    break;
                }
                case SearchRequest::PickListItem:
                    openSearchSuggestion(event.itemIndex, event.modifiers);
                    break;
                case SearchRequest::RestoreFocus:
                    if (ScriptPage* script = currentDocumentPage())
                    {
                        script->editor().setFocus();
                    }
                    else if (auto* results = currentSearchResultsPage())
                    {
                        results->focusCurrentMatch();
                    }
                    else if (auto* page = currentHomePage())
                    {
                        page->list().setFocus();
                    }
                    break;
            }
        });
        m_searchBox.bindFindActions(*this,
            [this]() {
                ScriptPage* page = currentDocumentPage();
                m_searchBox.startSearchFromSelection(page ? &page->editor() : nullptr);
                showSearchSuggestions();
            },
            [this]() {
                ScriptPage* script = currentDocumentPage();
                const ScriptSearchPage* page = currentSearchResultsPage();
                return script ? script->scriptMatches().matchCount() != 0
                    : page && page->query() == m_searchBox.searchText()
                        && page->completedMatchCount() != 0;
            },
            [this](FindTarget target) { moveToMatch(target == FindTarget::Next); });
    }

    void ScriptsBrowser::applySearchQuery()
    {
        if (auto* page = currentDocumentPage())
        {
            page->setQuery(m_searchBox.searchText());
        }
        if (m_searchBox.isFocused())
        {
            showSearchSuggestions();
        }
        updateMatchStatus();
    }

    void ScriptsBrowser::updateMatchStatus()
    {
        if (auto* script = currentDocumentPage())
        {
            m_searchBox.setMatchStatus(&script->scriptMatches());
        }
        else if (auto* page = currentSearchResultsPage();
            page && page->query() == m_searchBox.searchText())
        {
            m_searchBox.setMatchStatus(page->currentMatchIndex(), page->completedMatchCount());
        }
        else
        {
            m_searchBox.setMatchStatus(nullptr);
        }
    }

    void ScriptsBrowser::moveToMatch(const bool forward)
    {
        if (auto* script = currentDocumentPage())
        {
            script->scriptMatches().moveToMatch(forward ? FindTarget::Next : FindTarget::Previous);
        }
        else if (auto* page = currentSearchResultsPage();
            page && page->query() == m_searchBox.searchText())
        {
            page->moveToMatch(forward);
        }
        updateMatchStatus();
    }

    void ScriptsBrowser::showSearchSuggestions()
    {
        m_suggestionUrls.clear();
        DropListItems listItems{};
        const std::wstring_view query = m_searchBox.searchText();
        if (!query.empty())
        {
            const auto& storages = *storageTilesFor(homePageData());
            const Documents::StorageTile* activeStorage = storages.size() == 1
                ? &storages.front() : currentStorageTile();
            auto addScope = [&](const Documents::StorageTile* storage) {
                listItems.push_back({ Text{ searchPageTitle(query,
                    storage ? storage->folder->name() : L"all storages") } });
                m_suggestionUrls.push_back(searchUrl(storage, query));
            };
            Documents::StorageTile currentFolder{};
            if (Browser::BrowserPage* page = currentPage())
            {
                const Browser::PageData* scope = &page->pageData();
                if (!isFolderPage(*scope))
                {
                    scope = scope->parent;
                }
                if (scope && scope->parent && scope->parent->parent && isFolderPage(*scope))
                {
                    currentFolder = { &storageFolder(*scope), scope->path().substr(1) };
                    addScope(&currentFolder);
                }
            }
            if (activeStorage)
            {
                addScope(activeStorage);
            }
            if (!activeStorage || storages.size() > 1)
            {
                addScope(nullptr);
            }

            struct FileNameMatch
            {
                const Documents::StorageTile* storage;
                std::wstring name;
                TextRange range;
                NameMatchRank rank;
            };
            Searcher searcher{};
            searcher.setQuery(query, SearchMode::Phrase);
            std::vector<FileNameMatch> hits{};
            std::vector<TextRange> ranges{};
            const auto collectFileMatches = [&](const Documents::StorageTile& storage) {
                for (const auto& file : storage.folder->files())
                {
                    std::wstring name = file.filename().wstring();
                    if (const auto match = searcher.matchName(name, ranges))
                    {
                        hits.push_back({ &storage, std::move(name), match->range, match->rank });
                    }
                }
            };
            if (currentFolder.folder)
            {
                collectFileMatches(currentFolder);
            }
            else if (activeStorage)
            {
                collectFileMatches(*activeStorage);
            }
            else
            {
                for (const auto& storage : storages)
                {
                    collectFileMatches(storage);
                }
            }
            std::ranges::stable_sort(hits, {}, &FileNameMatch::rank);
            if (!hits.empty())
            {
                listItems.back().dividerBelow = true;
            }
            for (const auto& hit : std::views::take(hits, k_maxFileSuggestions))
            {
                const std::wstring_view name = hit.name;
                Text caption{};
                caption.appendMarked(name, hit.range);
                if (!activeStorage && storages.size() > 1)
                {
                    caption << FlexSpace{ 12.0f } << ColoredText{ InkGrade::Muted, hit.storage->folder->name() };
                }
                listItems.push_back({ caption });
                m_suggestionUrls.emplace_back(documentPath(*hit.storage->folder, name));
            }
        }
        m_searchBox.showList(std::move(listItems), std::nullopt);
    }

    void ScriptsBrowser::openSearchSuggestion(const std::size_t itemIndex, const KeyModifiers modifiers)
    {
        if (itemIndex >= m_suggestionUrls.size())
        {
            return;
        }
        openUrl(m_suggestionUrls[itemIndex], modifiers.alt
            ? Browser::OpenTarget::Background : Browser::OpenTarget::CurrentTabDeferred);
    }

    void ScriptsBrowser::selectMatchFromUrl(ScriptPage& page, const Url& url)
    {
        const std::wstring_view anchor = url.fragment();
        const auto separator = anchor.find(L':');
        if (separator == anchor.npos || separator + 1 == anchor.size())
        {
            return;
        }
        const auto position = parseNumber<std::size_t>(anchor.substr(0, separator));
        if (!position)
            return;
        m_searchBox.setSearchText(anchor.substr(separator + 1));
        page.selectMatchAtOrAfterOffset(*position);
        updateMatchStatus();
    }
}
