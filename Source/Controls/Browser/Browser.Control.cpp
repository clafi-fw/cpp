module ClaFi.Browser.Control;

import ClaFi.Browser.Actions;
import ClaFi.Browser.BreadCrumbBar;
import ClaFi.Browser.Consts;
import ClaFi.Browser.PageData;
import ClaFi.Browser.Settings;

import ClaFi.Controls.Base.ButtonBase;
import ClaFi.Controls.Base.StackBase;
import ClaFi.Controls.Button;
import ClaFi.Controls.InPlaceEdit;
import ClaFi.Controls.Menu;
import ClaFi.Controls.PageControl;
import ClaFi.Controls.Panel;
import ClaFi.Controls.Stack;
import ClaFi.Controls.TabStrip;

import ClaFi.Core.DomEngine;
import ClaFi.Core.Dom_StdSerializers;

import ClaFi.Core.Foundation;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Context.DrawIconEvent;

import ClaFi.Core.System.InkWell;
import ClaFi.Core.System.Timer;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.Core.System.Url;

import ClaFi.StdLib;
import ClaFi.Core.TextEngine.Text;

namespace ClaFi::Browser
{
    using namespace Controls;

    namespace
    {
        // The title's own room beside the tabs, which the tabs give way to so the window can
        // always be dragged.
        constexpr float k_titleDragWidth{ 48.0f };

        // Holds the page a fetch is running for, and lets it go however that fetch ends. Cleared
        // by a statement after the call instead, a fetch that threw would leave the browser
        // believing one was still running, and the next page named under it would be ordered
        // against a count belonging to nothing.
        class ScopedFetch
        {
        public:
            ScopedFetch(PageData*& fetchingPage, PageData& pageData)
                :
                m_fetchingPage{ fetchingPage }
            {
                m_fetchingPage = &pageData;
            }
            // A guard whose whole business is holding a scope must not be copied out of it.
            ScopedFetch(const ScopedFetch&) = delete;
            ScopedFetch& operator=(const ScopedFetch&) = delete;
            ~ScopedFetch()
            {
                m_fetchingPage = nullptr;
            }
        private:
            PageData*& m_fetchingPage;
        };

        VisitView readView(const Dom::Section& entry)
        {
            VisitView view{};
            view.currentControl = (entry / ConfigNames::CurrentControl).get<std::wstring>();
            for (const Dom::Section& box : (entry / ConfigNames::Viewports).as<VisitEntries>())
            {
                ViewportPosition viewport{
                    .control = (box / ConfigNames::Path).get<std::wstring>(),
                    .offset = { (box / L"X").get<float>(), (box / L"Y").get<float>() }
                };
                if ((box / L"Relative").get<bool>())
                    viewport.itemOrigin = FloatPoint{ (box / L"ItemX").get<float>(), (box / L"ItemY").get<float>() };
                if (std::isfinite(viewport.offset.x) && std::isfinite(viewport.offset.y)
                    && (!viewport.itemOrigin || (std::isfinite(viewport.itemOrigin->x) && std::isfinite(viewport.itemOrigin->y))))
                    view.viewports.push_back(std::move(viewport));
            }
            return view;
        }

        void storeView(Dom::Section& entry, const VisitView& view)
        {
            (entry / ConfigNames::CurrentControl).set(view.currentControl);
            VisitEntries& boxes = (entry / ConfigNames::Viewports).as<VisitEntries>();
            boxes.clear();
            for (const ViewportPosition& viewport : view.viewports)
            {
                Dom::Section& box = boxes.add();
                (box / ConfigNames::Path).set(viewport.control);
                (box / L"X").set(viewport.offset.x);
                (box / L"Y").set(viewport.offset.y);
                if (viewport.itemOrigin)
                {
                    (box / L"Relative").set(true);
                    (box / L"ItemX").set(viewport.itemOrigin->x);
                    (box / L"ItemY").set(viewport.itemOrigin->y);
                }
            }
        }

        [[nodiscard]] BrowserTab::Visits visitsIn(const Dom::Section& tabConfig,
            const std::wstring_view key)
        {
            BrowserTab::Visits result{};
            for (const Dom::Section& entry : (tabConfig / key).as<VisitEntries>())
            {
                std::optional<Url> url = Url::Parse((entry / ConfigNames::Url).get<std::wstring>());
                if (!url)
                    continue;
                result.push_back({
                    .url = std::move(*url),
                    .position = (entry / ConfigNames::Position).get<float>(),
                    .view = readView(entry)
                });
            }
            return result;
        }

        void storeVisits(Dom::Section& tabConfig, const std::wstring_view key,
            const BrowserTab::Visits& visits)
        {
            VisitEntries& entries = (tabConfig / key).as<VisitEntries>();
            entries.clear();
            for (const Visit& visit : visits)
            {
                Dom::Section& entry = entries.add();
                (entry / ConfigNames::Url).set(visit.url.str());
                (entry / ConfigNames::Position).set(visit.position);
                storeView(entry, visit.view);
            }
        }

        // Points each visit at or under oldPath to newPath, and answers whether one moved.
        [[nodiscard]] bool renameUnder(BrowserTab::Visits& visits,
            const std::wstring_view oldPath, const std::wstring_view newPath)
        {
            bool renamed = false;
            for (Visit& visit : visits)
            {
                Url& url = visit.url;
                const std::wstring& path = url.path();
                const bool under = path.starts_with(oldPath)
                    && (path.size() == oldPath.size()
                        || path[oldPath.size()] == ConfigNames::PathSeparator);
                if (!under)
                    continue;

                std::wstring movedPath{ newPath };
                movedPath.append(path, oldPath.size());
                url = Url{ movedPath, url.fragment() };
                renamed = true;
            }
            return renamed;
        }

        // The step an action takes through a tab's history, and none for any other action.
        [[nodiscard]] std::ptrdiff_t historyStep(const Action& action)
        {
            if (&action == &Actions::back)
                return -1;
            if (&action == &Actions::forward)
                return 1;
            return 0;
        }

        void invalidateHistoryState()
        {
            Actions::back.invalidateState();
            Actions::forward.invalidateState();
        }
    }


    // BrowserTab

    BrowserTab::BrowserTab(const CreateParams& params)
        :
        Tab{
            params,
            WordWrap::No,
            VerticalTextAnchor::Center,
            Spacing{ 4.0f },
            Padding{ 8.0f, 4.0f },
            MinSize{ 0.0f, 32.0f }
        }
    {
        // Connected here rather than given to the button as a construction property: MSVC rejects
        // a this-capturing lambda in a default member initializer.
        m_closeButton.onAdjustTooltip([this](AdjustTooltipEvent& event) {
            Text title;
            m_pageData->writeText(title);
            event.text << L"Close " << ColoredText{ InkGrade::Muted, title };
            event.placement = FormPlacement::Mouse;
        });
    }

    Url BrowserTab::url() const
    {
        return Url{ m_pageData->path(), m_anchor };
    }

    const Visit* BrowserTab::historyVisit(const std::ptrdiff_t offset) const
    {
        if (offset < 0)
        {
            const std::size_t steps = static_cast<std::size_t>(-offset);
            return steps <= m_backVisits.size()
                ? &m_backVisits[m_backVisits.size() - steps]
                : nullptr;
        }
        const std::size_t steps = static_cast<std::size_t>(offset);
        return steps != 0 && steps <= m_forwardVisits.size()
            ? &m_forwardVisits[steps - 1]
            : nullptr;
    }

    void BrowserTab::setPageData(PageData* value)
    {
        m_pageData = value;
        updateIconMode();
    }

    void BrowserTab::updateIconMode()
    {
        if (!m_browserControl)
            return;

        IconSize size = m_browserControl->tabIconSize(*this);
        bool hasIcon = size.x > 0.0f && size.y > 0.0f;
        setViewMode(hasIcon ? ButtonViewMode::LeftIcon : ButtonViewMode::TextLabel);
        if (hasIcon)
        {
            setIconSize(size);
        }
        // What this tab shows has just been asked again, which is only ever done because the
        // answer may have moved. A size that comes back the same still leaves a different picture
        // to draw, and neither setter invalidates for one that has not changed.
        invalidate();
    }

    void BrowserTab::setId(BrowserControl& browser, const std::wstring_view id)
    {
        m_browserControl = &browser;
        m_id = id;
    }

    RichControl* BrowserTab::visualPage(RichControl*)
    {
        return &m_browserControl->m_breadCrumbArea;
    }

    void BrowserTab::nestedAdjustTooltip(AdjustTooltipEvent& event)
    {
        Tab::nestedAdjustTooltip(event);
        event.placement = FormPlacement::BottomLeft;
    }

    void BrowserTab::adjustText(AdjustTextEvent& event) const
    {
        m_pageData->writeText(event.text);
    }

    void BrowserTab::drawIcon(DrawIconEvent& event)
    {
        Tab::drawIcon(event);
        if (m_browserControl)
        {
            m_browserControl->drawTabIcon(*this, event);
        }
    }

    void BrowserTab::secondaryClicked(NestedClickEvent&)
    {
        m_browserControl->closeTab(*this);
    }

    void BrowserTab::recordLeft(const Visit& left, const HistoryEntry entry)
    {
        if (entry == HistoryEntry::Push)
        {
            m_backVisits.push_back(left);
            m_forwardVisits.clear();
            trimHistory();
            return;
        }

        // A replace may land on the url beside it.
        dropStepsToHere();
    }

    // The visits passed over change sides along with the visit left, keeping the order they were
    // visited in.
    void BrowserTab::recordTravel(const Visit& left, const std::ptrdiff_t offset)
    {
        if (offset < 0)
        {
            const Visits::iterator target = m_backVisits.end() + offset;
            m_forwardVisits.insert(m_forwardVisits.begin(), left);
            m_forwardVisits.insert(m_forwardVisits.begin(), target + 1, m_backVisits.end());
            m_backVisits.erase(target, m_backVisits.end());
            return;
        }

        const Visits::iterator target = m_forwardVisits.begin() + (offset - 1);
        m_backVisits.push_back(left);
        m_backVisits.insert(m_backVisits.end(), m_forwardVisits.begin(), target);
        m_forwardVisits.erase(m_forwardVisits.begin(), target + 1);
        trimHistory();
    }

    bool BrowserTab::dropStepsToHere()
    {
        const Url here = url();
        bool dropped = false;
        if (!m_backVisits.empty() && m_backVisits.back().url == here)
        {
            m_backVisits.pop_back();
            dropped = true;
        }
        if (!m_forwardVisits.empty() && m_forwardVisits.front().url == here)
        {
            m_forwardVisits.erase(m_forwardVisits.begin());
            dropped = true;
        }
        return dropped;
    }

    void BrowserTab::trimHistory()
    {
        if (m_backVisits.size() <= k_historyDepth)
            return;

        const auto excess = static_cast<Visits::difference_type>(
            m_backVisits.size() - k_historyDepth);
        m_backVisits.erase(m_backVisits.begin(), m_backVisits.begin() + excess);
    }

    bool BrowserTab::renameInHistory(const std::wstring_view oldPath,
        const std::wstring_view newPath)
    {
        const bool backRenamed = renameUnder(m_backVisits, oldPath, newPath);
        const bool forwardRenamed = renameUnder(m_forwardVisits, oldPath, newPath);
        return backRenamed || forwardRenamed;
    }

    // ShowAnchorEvent

    ShowAnchorEvent::ShowAnchorEvent(const Url& url, const std::optional<float> position)
        :
        url{ url },
        position{ position }
    {
    }

    // BrowserPage

    BrowserSettings& BrowserPage::settings() const
    {
        return m_browserControl.settings();
    }

    Dom::Section& BrowserPage::tabConfig() const
    {
        return settings().tabConfig(tabId());
    }

    void BrowserPage::setPath(std::wstring_view newPath) const
    {
        PageData* newData = m_browserControl.homePageData().findOrAdd(newPath, m_browserControl.m_addPageDataCallback);
        m_tab.setPageData(newData);
        {
            // That's actually is right only if the page is selected
            m_browserControl.m_selectedPageData = newData;
            m_browserControl.pagePathChanged();
        }
    }

    void BrowserPage::setAnchor(const std::wstring_view anchor) const
    {
        m_browserControl.setTabAnchor(m_tab, *this, anchor);
    }

    void BrowserPage::identifyHistoryControl(Control& control, std::wstring id)
    {
        m_historyIds.insert_or_assign(&control, std::move(id));
    }

    void BrowserPage::nestedControlFocusing(FocusEvent& event)
    {
        Panel::nestedControlFocusing(event);
        if (Control* control = Input::focusDelegate(); containsNested(control, CheckSelf::No))
            setCurrentItem(*control);
    }

    void BrowserPage::nestedControlDeleted(Control* control)
    {
        m_historyIds.erase(control);
        Panel::nestedControlDeleted(control);
    }

    void BrowserPage::walkView(const Control& parent, const std::wstring& path, const VisitControl& visit) const
    {
        std::size_t index{};
        for (const ControlPtr& child : childrenOf(parent))
        {
            const auto named = m_historyIds.find(child.get());
            const std::wstring key = named == m_historyIds.end()
                ? path + L"/" + std::to_wstring(index)
                : std::format(L"@{}:{}", named->second.size(), named->second);
            visit(*child, key);
            walkView(*child, key, visit);
            ++index;
        }
    }

    std::optional<FloatPoint> BrowserPage::itemOrigin(const Control* item, const Control& viewport) const
    {
        if (const Control* anchor = scrollAnchor(viewport))
            item = anchor;
        if (!item || item == &viewport)
            return {};
        FloatPoint origin{};
        const Control* body = item;
        while (body->parent() != &viewport)
        {
            // A held grid header moves on screen as its box scrolls. Its layout position stays put.
            origin += body->boundsInParent().topLeft();
            body = body->parent();
            if (!body || body->scrollPosition())
                return {};
        }
        if (!body->isScrolledByParent(ScrollAxis::Vertical) && !body->isScrolledByParent(ScrollAxis::Horizontal))
            return {};
        return FloatPoint{ viewport.scaler().unScale(origin.x), viewport.scaler().unScale(origin.y) };
    }

    VisitView BrowserPage::captureView() const
    {
        if (m_pendingView)
            return *m_pendingView;
        VisitView view{};
        const Control* current = currentItem();
        walkView(*this, {}, [&](Control& control, const std::wstring& key) {
            if (&control == current)
                view.currentControl = key;
            if (const auto offset = control.scrollPosition())
                view.viewports.push_back({ key, { scaler().unScale(offset->x), scaler().unScale(offset->y) },
                    itemOrigin(current, control) });
        });
        return view;
    }

    void BrowserPage::restoreView()
    {
        if (!contentReady())
            return;
        const VisitView& view = *m_pendingView;
        Control* current{};
        std::map<std::wstring, Control*> viewports{};
        walkView(*this, {}, [&](Control& control, const std::wstring& key) {
            if (key == view.currentControl)
                current = &control;
            if (control.scrollPosition())
                viewports.emplace(key, &control);
        });
        if (!m_currentRestored && current && current->enabled(true) && current->visible())
        {
            current->reveal(*this);
            const bool focusInside = isFocused();
            current->makeCurrentItem();
            setCurrentItem(*current);
            if (focusInside)
                current->trySetFocus();
        }
        // Selection can queue another layout and scroll-into-view. Apply the saved offsets again
        // after that layout, when the scroll bars have their final ranges.
        for (const ViewportPosition& saved : view.viewports)
        {
            const auto found = viewports.find(saved.control);
            if (found == viewports.end())
                continue;
            Control& box = *found->second;
            FloatPoint offset = saved.offset;
            if (saved.itemOrigin)
            {
                if (const auto origin = itemOrigin(current, box))
                    offset += *origin - *saved.itemOrigin;
            }
            box.setScrollPosition({ scaler().scale(offset.x), scaler().scale(offset.y) });
        }
        if (m_currentRestored)
            m_pendingView.reset();
        else
        {
            m_currentRestored = true;
            form().invalidateAlign();
        }
    }

    void BrowserPage::restoreLegacyVerticalPosition(Control& viewport, const float position)
    {
        VisitView view{};
        walkView(*this, {}, [&](Control& control, const std::wstring& key) {
            if (&control == &viewport)
            {
                const Control* anchor = scrollAnchor(viewport);
                view.viewports.push_back({ key, { 0.0f, anchor ? -position : position },
                    anchor ? std::optional{ FloatPoint{} } : std::nullopt });
            }
        });
        m_pendingView = std::move(view);
    }

    // BrowserControl

    void BrowserControl::initialize(BrowserSettings& settings)
    {
        m_settings = &settings;
        m_viewAligned = form().onAligned([this](FormAlignedEvent&) {
            if (BrowserPage* page = currentPage(); page && page->m_pendingView)
                page->restoreView();
        });

        // The form is there by now, which is what puts this here rather than in the constructor.
        form().onClosing([this](FormClosingEvent& event) {
            if (!canCloseWindow())
                event.refuse();
        });

        // Written on close, while every page still stands - a derived browser takes its pages down
        // in its own destructor, which runs before BrowserControl's. The entries are what the next
        // run restores the tabs from, and a move in view since the last move between pages is read
        // off the page here.
        form().onClose([this](FormCloseEvent&) {
            for (const BrowserTab& tab : tabs())
            {
                if (tab.page())
                    storeTabSettings(tab);
            }
        });

        initPageData(m_homePageData);

        m_tabsRestoring = true;
        const std::wstring selectedTabId = settings.selectedTab().get();
        // The stored one, and the first tab where no restored tab carries that id.
        BrowserTab* tabToSelect{};
        for (const Dom::Section& tabEntry : settings.openTabs())
        {
            const std::wstring tabId = (tabEntry / ConfigNames::Id).get<std::wstring>();
            std::optional<Url> url = Url::Parse((tabEntry / ConfigNames::Path).get<std::wstring>());
            if (!url)
                continue;
            const Visit visit{
                .url = std::move(*url),
                .position = (tabEntry / ConfigNames::Position).get<float>(),
                .view = readView(tabEntry)
            };
            BrowserTab* newTab = restoreTab(tabId, visit);
            if (!newTab)
                continue;
            if (!tabToSelect || tabId == selectedTabId)
                tabToSelect = newTab;
        }
        if (tabToSelect)
            tabToSelect->select();
        m_tabsRestoring = false;

        // A browser always has a tab, so a run that restores none starts on the home page.
        if (m_tabs.controls().empty())
            addTab();
    }

    // Drawn as Back and Forward are, and kept off the focus as they are: a press leaves the focus
    // on the page the command acts on.
    ToolButton& BrowserControl::addNavigationButton(Action& action)
    {
        return m_navigationBar.add<ToolButton>(
            IconSize{ k_navigationIconSize },
            ButtonViewMode::IconOnly,
            action,
            NavigationReach::No,
            MouseFocus::Keep
        );
    }

    void BrowserControl::addTab()
    {
        addTab(m_homePageData);
    }

    void BrowserControl::addTab(PageData& pageData, const std::wstring_view anchor,
        const SelectTab select)
    {
        // Generate new tab Id
        int n = 0;
        std::wstring newTabId;
        do
        {
            newTabId = L"Tab" + std::to_wstring(++n);
        }
        while (idExists(newTabId));

        // A held width would squeeze the new tab in among the tabs it holds.
        releaseTabsWidth();
        BrowserTab& tab = m_tabs.add<BrowserTab>();
        settings().addTabEntry(newTabId);

        tab.setId(*this, newTabId);
        tab.setPageData(&pageData);
        tab.m_anchor = anchor;
        // **A tab left behind is stored here**: selecting is what stores a tab otherwise, and a run
        // ending before this one is selected restores it from its entry.
        if (select == SelectTab::Yes)
            tab.select();
        else
            storeTabSettings(tab);

        // in case if there the same page is on both tabs.
        // But may be it worth it to move that into the item's constructor
        // (== notify the form every time if an item has been created)
        form().invalidateAlign();
    }

    void BrowserControl::addTab(const Url& url, const SelectTab select)
    {
        // The same assumption goTo(const Url&) makes: a path handed to the browser names a page
        // the tree can reach, and findOrAdd builds the ones it has not been asked for yet.
        addTab(*findPageData(url.path()), url.fragment(), select);
    }

    BrowserTab* BrowserControl::restoreTab(const std::wstring_view id, const Visit& visit)
    {
        PageData* pageData = findPageData(visit.url.path());
        if (!pageData)
            return nullptr;
        BrowserTab& tab = m_tabs.add<BrowserTab>();
        tab.setId(*this, id);
        tab.setPageData(pageData);
        tab.m_anchor = visit.url.fragment();
        tab.m_position = visit.position;
        tab.m_view = visit.view;
        // The view state under this tab was written for this very page by the run that stored it,
        // so the first page shown here reads it rather than being handed the page's own source.
        tab.m_onRestoredPage = true;
        return &tab;
    }

    void BrowserControl::goUp()
    {
        goTo(*(m_selectedPageData->parent), m_upButton);
    }

    void BrowserControl::goTo(std::wstring_view path, std::wstring_view subPath)
    {
        std::wstring combinedPath{ path };
        combinedPath.append(subPath);
        goTo(Url{ combinedPath });
    }

    void BrowserControl::goTo(const Url& url, const HistoryEntry entry)
    {
        // The tab stands in for a caller that cannot name what was pressed - it is what the
        // question would be about in any case.
        goTo(*findPageData(url.path()), url.fragment(), *m_tabs.currentItem(), entry);
    }

    void BrowserControl::goTo(PageData& pageData)
    {
        goTo(pageData, *m_tabs.currentItem());
    }

    void BrowserControl::goTo(PageData& pageData, Control& initiator)
    {
        goTo(pageData, {}, initiator);
    }

    void BrowserControl::goTo(PageData& pageData, const std::wstring_view anchor,
        Control& initiator, const HistoryEntry entry)
    {
        BrowserTab& tab = *currentTab();
        readHistory(tab);
        const Visit left = visitOf(tab);
        // A move to the url the tab stands at keeps the position the tab knows - a restored
        // tab's first show, a page built again. Any other move, and a tab opened on a url, is a
        // first arrival.
        const bool sameUrl = tab.pageData() == &pageData && tab.anchor() == anchor;
        const std::optional<float> position = sameUrl ? tab.m_position : std::nullopt;
        const TabMove move = moveTab(tab, pageData, anchor, initiator, position, sameUrl ? left.view : VisitView{});
        if (move == TabMove::Refused)
            return;

        if (move == TabMove::Moved)
        {
            tab.recordLeft(left, entry);
            storeHistory(tab);
        }
        storeTabSettings(tab);
        invalidateHistoryState();
    }

    void BrowserControl::goToLater(const Url& url)
    {
        m_goToUrl = url;
        m_goToTimer.start(MilliSeconds{ 0u });
    }

    PageData* BrowserControl::findPageData(std::wstring_view path)
    {
        if (const std::optional<std::wstring> canonical = canonicalPagePath(path))
        {
            return m_homePageData.findOrAdd(*canonical, m_addPageDataCallback);
        }
        return m_homePageData.findOrAdd(path, m_addPageDataCallback);
    }

    // Everything in the page control was put there by BrowserTab::createPage, which takes an
    // IsBrowserPage, so there is nothing else a current item can be.
    BrowserPage* BrowserControl::currentPage()
    {
        if (m_showingPage)
        {
            if (const BrowserTab* tab = currentTab())
                return static_cast<BrowserPage*>(tab->page());
        }
        return static_cast<BrowserPage*>(m_pageControl.currentItem());
    }

    PageData& BrowserControl::addSubItem(PageData& parent, const std::wstring_view name)
    {
        PageData* subItem = parent.findSubItem(name);
        if (!subItem)
            subItem = &parent.addSubItem(name, m_addPageDataCallback);

        // Ordered only while a fetch of this very page is running. A fetch names what is under the
        // page it was given, so a call about any other page is one this count says nothing about.
        if (&parent == m_fetchingPage)
        {
            // A page this fetch has already named stands where it put it, which is below the
            // count. Naming it twice must not spend a second place: a browser that lists one name
            // twice - a built-in whose file has been saved into the directory it lists - gets the
            // same page back both times, and the pages after it keep the places they were given.
            if (parent.subItemIndex(*subItem) >= m_fetchedCount)
            {
                parent.moveSubItemTo(*subItem, m_fetchedCount);
                ++m_fetchedCount;
            }
        }

        return *subItem;
    }

    void BrowserControl::storeSelectedTab(const BrowserTab* tab) const
    {
        Dom::DomNodeBase& valueNode = m_settings->selectedTab();
        valueNode.set(tab ? tab->id() : L"");
    }

    void BrowserControl::storeTabSettings(const BrowserTab& tab) const
    {
        Dom::Section& tabEntry = m_settings->tabEntry(tab.id());
        (tabEntry / ConfigNames::Title).set(tab.pageData()->title);
        (tabEntry / ConfigNames::Path).set(tab.url().str());
        const Visit visit = visitOf(tab);
        (tabEntry / ConfigNames::Position).set(visit.position);
        storeView(tabEntry, visit.view);
    }

    // The view state is saved while the entry it writes to is still listed. The tab is taken off
    // its page before the page goes, so nothing the page says as it goes down reaches the tab.
    void BrowserControl::deleteTabSettings(BrowserTab& tab)
    {
        if (RichControl* page = tab.page())
        {
            saveViewState(tab);
            tab.setPage(nullptr);
            page->deleteSelf();
        }
        m_settings->deleteTabEntry(tab.id());
    }

    void BrowserControl::alignContent(AlignEvent& event, ScaledPosition position, ScaledSize& newDimensions)
    {
        Panel::alignContent(event, position, newDimensions);

        float delta = event.scale(k_titleDragWidth) - m_title.bodyRect().width();
        if (m_heldTabsWidth)
            delta = std::max(delta, tabsWidth() - *m_heldTabsWidth);
        if (delta > 0.0f)
        {
            m_tabs.fitTabs(delta);
            for (const ControlPtr& ptr : m_tabs.controls())
            {
                BrowserTab& tab = static_cast<BrowserTab&>(*ptr);
                if (!tab.selected())
                {
                    if (tab.scaledWidth() > event.scale(48.f))
                        break;
                    setControlScaledWidth(tab.closeButton(), 0);
                }
            }
            setControlScaledWidth(m_titleBox, m_titleBox.scaledWidth() - delta);
            // The title bar alone. A page aligned twice reads the sizes its first align handed out.
            alignControl(&m_title, event, m_title.topLeft(), m_title.scaledSize());
        }
    }

    // Whatever the pointer stands on inside the browser, a side button is its Back or Forward.
    void BrowserControl::nestedSideClick(SideClickEvent& event)
    {
        Panel::nestedSideClick(event);
        if (event.propagationStopped())
            return;

        event.stopPropagation();
        const std::ptrdiff_t offset = event.button == SideButton::Back ? -1 : 1;
        travel(offset, historyButton(offset));
    }

    // Windows gives the hover up on the way onto the drag room, so only where it lands counts.
    void BrowserControl::nestedControlHovered(Control* hoveredControl)
    {
        Panel::nestedControlHovered(hoveredControl);
        if (!m_title.containsNested(hoveredControl))
            releaseTabsWidth();
    }

    bool BrowserControl::idExists(std::wstring value)
    {
        for (const BrowserTab& tab : m_tabs.controlsAs<BrowserTab>())
            if (tab.id() == value)
                return true;

        return false;
    }

    void BrowserControl::connectParts()
    {
        m_addPageDataCallback = [this](PageData& newPageData) {
            initPageData(newPageData);
        };

        m_addressBar.setCurrentItem(m_breadCrumbBar);
        m_tabs.setOverlayHost(m_title);

        m_tabs.onCurrentItemChange([this](CurrentItemChangeEvent&) {
            handleTabSelect();
        });

        m_breadCrumbBar.onSelectBrowserData([this](SelectBrowserDataEvent& event) {
            goTo(event.pageData, event.initiator);
        });

        m_breadCrumbBar.onFetchSubItems([this](FetchSubItemsEvent& event) {
            ensureSubItems(event.pageData);
        });

        // Connected here rather than given to the timer as a construction property: MSVC rejects
        // a this-capturing lambda in a default member initializer.
        m_goToTimer.onTick([this](TimerEvent&) {
            goTo(m_goToUrl);
        });

        m_breadCrumbBar.onGetPageIconSize([this](GetPageIconSizeEvent& event) {
            event.size = pageIconSize(event.pageData);
            event.viewMode = rootCrumbViewMode();
        });

        m_breadCrumbBar.onDrawPageIcon([this](DrawPageIconEvent& event) {
            drawPageIcon(event.pageData, event);
        });

        m_breadCrumbBar.onCanRenamePage([this](CanRenamePageEvent& event) {
            event.canRename = canRenamePage(event.pageData);
        });

        m_breadCrumbBar.onRenamePage([this](RenamePageEvent& event) {
            acceptPageName(event.pageData, event.accept);
        });

        m_upButton.onClick([this](ClickEvent&) {
            goUp();
        });

        m_upButton.onGetState([this](GetStateEvent& event) {
            event.state.enabled = m_selectedPageData && m_selectedPageData->parent;
        });
    }

    void BrowserControl::connectPageActions()
    {
        Actions::registerAll();

        // **Claimed by the browser, named by the page.** Opening belongs to the browser - it owns
        // the tabs and the route between pages - and what to open belongs to the page, because only
        // the page knows what the user has picked in it. So the browser claims both wherever the
        // walk reaches it, and a page naming nothing is a state the commands are disabled in
        // rather than a reason to say nothing: the commands are still about this browser.
        onGetActionState([this](GetActionStateEvent& event){
            if (&event.action != &Actions::Open && &event.action != &Actions::OpenInNewTab)
                return;
            BrowserPage* page = currentPage();
            event.claim({ .enabled = page && !page->pathToOpen().empty() });
        });

        onActionClick([this](ActionClickEvent& event){
            BrowserPage* page = currentPage();
            if (!page)
                return;
            const std::wstring path = page->pathToOpen();
            if (path.empty())
                return;

            // **A command that navigates takes the page it was run from down with it**, and the
            // frames above it - a menu item, the press under that - go on reading controls that
            // went with the page. goToLater is the wait that answers it.
            if (&event.action == &Actions::Open)
                goToLater(Url{ path });
            // **A new tab opens behind the one shown**, so the page it was asked from stays on
            // screen - several can be opened from it in turn, and there is nothing to wait for.
            else if (&event.action == &Actions::OpenInNewTab)
                addTab(Url{ path }, SelectTab::No);
        });
    }

    void BrowserControl::connectHistory()
    {
        onGetActionState([this](GetActionStateEvent& event){
            const std::ptrdiff_t offset = historyStep(event.action);
            if (offset == 0)
                return;
            const BrowserTab* tab = currentTab();
            event.claim({ .enabled = tab && tab->historyVisit(offset) });
        });

        // Deferred for the reason Open is: a presenter standing on the page goes down with it.
        onActionClick([this](ActionClickEvent& event){
            const std::ptrdiff_t offset = historyStep(event.action);
            if (offset != 0)
                travelLater(offset);
        });

        // Connected here rather than given to the timer as a construction property: MSVC rejects
        // a this-capturing lambda in a default member initializer.
        m_travelTimer.onTick([this](TimerEvent&) {
            travel(m_travelOffset, historyButton(m_travelOffset));
        });

        m_backButton.onContextPopup([this](ContextPopupEvent& event) {
            event.stopPropagation();
            showHistoryMenu(-1);
        });

        m_forwardButton.onContextPopup([this](ContextPopupEvent& event) {
            event.stopPropagation();
            showHistoryMenu(1);
        });
    }

    void BrowserControl::connectTabActions()
    {
        onGetActionState([this](GetActionStateEvent& event){
            if (&event.action == &Actions::newTab)
                event.claim({ .enabled = true });
            else if (&event.action == &Actions::closeTab)
                event.claim({ .enabled = currentTab() != nullptr });
        });

        onActionClick([this](ActionClickEvent& event){
            if (&event.action == &Actions::newTab)
            {
                addTab();
                event.form.mouseTick();
            }
            else if (&event.action == &Actions::closeTab)
            {
                if (BrowserTab* tab = currentTab())
                    closeTab(*tab);
            }
        });
    }

    // Everything in the strip was put there by addTab or restoreTab, which make BrowserTabs.
    // **A window closing with the settings unkept is every tab leaving its page.** A page's work
    // waits in the tab's view state for the next run, and the view state reaches the disk only
    // where the user allowed storing - so where it will not, each page is asked about now, under
    // its own tab, and the first no keeps the window up.
    bool BrowserControl::canCloseWindow()
    {
        if (appContext().configFolderExists())
            return true;
        for (BrowserTab& tab : tabs())
            if (tab.page() && !canLeavePage(tab, tab))
                return false;
        return true;
    }

    BrowserTab* BrowserControl::currentTab()
    {
        return static_cast<BrowserTab*>(m_tabs.currentItem());
    }

    BrowserControl::TabMove BrowserControl::moveTab(BrowserTab& tab, PageData& pageData,
        const std::wstring_view anchor, Control& initiator, const std::optional<float> position,
        const VisitView& view)
    {
        const bool samePage = tab.pageData() == &pageData;
        // Going to the page already open is not leaving it, and must not raise the question.
        if (!samePage && !canLeavePage(tab, initiator))
            return TabMove::Refused;

        const bool urlChanged = !samePage || tab.anchor() != anchor;
        tab.setPageData(&pageData);
        if (urlChanged)
            tab.m_anchor = anchor;
        tab.m_position = position;
        tab.m_view = view;
        selectPage(&tab, urlChanged, position);
        return urlChanged ? TabMove::Moved : TabMove::Stayed;
    }

    Visit BrowserControl::visitOf(const BrowserTab& tab) const
    {
        const auto* page = static_cast<const BrowserPage*>(tab.page());
        return { .url = tab.url(), .position = pagePosition(tab), .view = page ? page->captureView() : tab.m_view };
    }

    // Everything a tab shows was put there by BrowserTab::createPage, which takes an IsBrowserPage.
    float BrowserControl::pagePosition(const BrowserTab& tab) const
    {
        const auto* page = static_cast<const BrowserPage*>(tab.page());
        return page ? page->viewPosition() : tab.m_position.value_or(0.0f);
    }

    // A step to the url the selection just made is a step that goes nowhere, and goes as a
    // replace drops it.
    //
    // **What a page reports while it is being shown is dropped.** A focus carried over lands on
    // the page's entry, a place the user did not pick, and the anchor the tab arrived at is shown
    // after the show - see selectPage.
    void BrowserControl::setTabAnchor(BrowserTab& tab, const BrowserPage& page,
        const std::wstring_view anchor)
    {
        if (m_showingPage || page.m_pendingView || tab.page() != &page || tab.anchor() == anchor)
            return;

        readHistory(tab);
        tab.m_anchor = anchor;
        if (tab.dropStepsToHere())
        {
            storeHistory(tab);
            invalidateHistoryState();
        }
        storeTabSettings(tab);
    }

    void BrowserControl::travel(const std::ptrdiff_t offset, Control& initiator)
    {
        BrowserTab* tab = currentTab();
        const Visit* target = tab ? tab->historyVisit(offset) : nullptr;
        if (!target)
            return;

        // Copied out of the stacks, which the page's handlers may rewrite during the move.
        const Visit destination = *target;
        const Visit left = visitOf(*tab);
        PageData& pageData = *findPageData(destination.url.path());
        const TabMove move = moveTab(*tab, pageData, destination.url.fragment(), initiator,
            destination.position, destination.view);
        if (move == TabMove::Refused)
            return;

        tab->recordTravel(left, offset);
        storeHistory(*tab);
        storeTabSettings(*tab);
        invalidateHistoryState();
    }

    void BrowserControl::travelLater(const std::ptrdiff_t offset)
    {
        m_travelOffset = offset;
        m_travelTimer.start(MilliSeconds{ 0u });
    }

    // A line per url, nearest first. The travel runs from inside the menu, whose lines stand
    // apart from the page it takes down.
    void BrowserControl::showHistoryMenu(const std::ptrdiff_t direction)
    {
        const BrowserTab* tab = currentTab();
        if (!tab)
            return;

        Button& button = historyButton(direction);
        Menu menu{ button };
        std::ptrdiff_t offset = direction;
        while (const Visit* visit = tab->historyVisit(offset))
        {
            PageData& pageData = *findPageData(visit->url.path());
            Text line{ pageData.displayTitle() };
            if (!visit->url.fragment().empty())
            {
                line << ColoredText{ InkGrade::Muted, L" - ", visit->url.fragment() };
            }
            menu.add(
                line,
                Events{
                    [this, &pageData](DrawIconEvent& event) {
                        drawPageIcon(pageData, event);
                    },
                    [this, offset](const ClickEvent& event) {
                        travel(offset, *event.control);
                    }
                }
            );
            offset += direction;
        }
        menu.executeUnder(button);
    }

    Button& BrowserControl::historyButton(const std::ptrdiff_t offset) const
    {
        return offset < 0 ? m_backButton : m_forwardButton;
    }

    void BrowserControl::readHistory(BrowserTab& tab)
    {
        if (tab.m_historyRead)
            return;

        tab.m_historyRead = true;
        const Dom::Section& tabConfig = m_settings->tabConfig(tab.id());
        tab.m_backVisits = visitsIn(tabConfig, ConfigNames::BackVisits);
        tab.m_forwardVisits = visitsIn(tabConfig, ConfigNames::ForwardVisits);
        for (BrowserTab::Visits* visits : { &tab.m_backVisits, &tab.m_forwardVisits })
        {
            for (Visit& visit : *visits)
            {
                if (const std::optional<std::wstring> path = canonicalPagePath(visit.url.path()))
                {
                    visit.url = Url{ *path, visit.url.fragment() };
                }
            }
        }
    }

    void BrowserControl::storeHistory(const BrowserTab& tab) const
    {
        Dom::Section& tabConfig = m_settings->tabConfig(tab.id());
        storeVisits(tabConfig, ConfigNames::BackVisits, tab.backVisits());
        storeVisits(tabConfig, ConfigNames::ForwardVisits, tab.forwardVisits());
    }

    void BrowserControl::acceptPageName(PageData& pageData, AcceptEditEvent& event)
    {
        const std::wstring newName = renamePage(pageData, event);
        // A refusal, or a name the page already had. Either way nothing under the page has moved,
        // and the editor is left to whatever the refusal said.
        if (newName.empty())
            return;
        renamePageData(pageData, newName);
    }

    void BrowserControl::renamePageData(PageData& pageData, const std::wstring_view newName,
        PageData* newParent)
    {
        const std::wstring oldPath = pageData.path();
        if (newParent && newParent != pageData.parent)
        {
            if (!pageData.parent || isPageUnder(*newParent, pageData) || newParent->findSubItem(newName))
            {
                noReach("Invalid page destination");
            }
            PageDataList& siblings = pageData.parent->items;
            const auto item = std::ranges::find(siblings, &pageData, &PageDataPtr::get);
            newParent->items.push_back(std::move(*item));
            siblings.erase(item);
            pageData.parent = newParent;
        }
        pageData.rename(newName);
        // The title went with the name, and this is where a title is worked out - the same hook
        // that gave the page its first one.
        initPageData(pageData);
        const std::wstring newPath = pageData.path();

        // **Every page under this one is at a new path**: a path is walked from the name each page
        // on it carries, and one of those names has just changed. So every tab standing on such a
        // page, and every history entry naming one, is stored under a path that names nothing
        // until it is written out again.
        for (BrowserTab& tab : tabs())
        {
            // A tab not shown in this run has its file read here: its history names paths too.
            readHistory(tab);
            if (tab.renameInHistory(oldPath, newPath))
                storeHistory(tab);
            if (!tab.pageData() || !isPageUnder(*tab.pageData(), pageData))
                continue;

            storeTabSettings(tab);
            // A tab's caption is its page's title, and the title has just been worked out again.
            tab.invalidate();
        }

        // **The page itself is still the one the browser is showing**, so this rebuilds the same
        // crumbs over the same pages and the crumb the editor stands on is one of them. It runs
        // while that editor is up - the sink is called from inside it - and dropping the crumb
        // from under it would take the edit down as well.
        pagePathChanged();
    }

    bool BrowserControl::isPageUnder(const PageData& pageData, const PageData& ancestor)
    {
        for (const PageData* walk = &pageData; walk; walk = walk->parent)
            if (walk == &ancestor)
                return true;

        return false;
    }

    void BrowserControl::selectPage(BrowserTab* tab, const bool urlChanged,
        const std::optional<float> position)
    {
        m_selectedPageData = tab ? tab->pageData() : nullptr;
        bool anchorToShow = false;
        if (tab)
        {
            RichControl* pageBefore = tab->page();
            m_showingPage = true;
            showPage(*tab);
            if (RichControl* page = tab->page())
                page->show();
            else
                m_pageControl.setCurrentItem(nullptr);
            tab->updateIconMode();
            // The outgoing page still owns its focus when PageControl shows its successor.
            if (pageBefore && pageBefore != tab->page()
                && std::ranges::any_of(childrenOf(m_pageControl), [pageBefore](const ControlPtr& item) {
                    return item.get() == pageBefore;
                }))
                pageBefore->deleteSelf();
            m_showingPage = false;
            // **Spent after the page has been shown**, which is what reads it. From here on the
            // view state under this tab is whatever the page just put there, so the next page shown
            // on it is an ordinary navigation.
            tab->m_onRestoredPage = false;
            // A page this show has just built has not been told its anchor, whatever the url did.
            anchorToShow = urlChanged || tab->page() != pageBefore;
        }
        else
            m_pageControl.setCurrentItem(nullptr);
        pagePathChanged();
        if (anchorToShow)
            showAnchor(*tab, position);
    }

    // Everything a tab shows was put there by BrowserTab::createPage, which takes an IsBrowserPage.
    void BrowserControl::showAnchor(BrowserTab& tab, const std::optional<float> position)
    {
        auto* page = static_cast<BrowserPage*>(tab.page());
        if (!page)
            return;

        const Url url = tab.url();
        page->m_pendingView = tab.m_view.empty() ? std::nullopt : std::optional{ tab.m_view };
        page->m_currentRestored = false;
        ShowAnchorEvent event{ url, position };
        page->emitEvent(event);
        if (position && !page->m_pendingView)
        {
            if (Control* viewport = page->legacyScrollViewport())
                page->restoreLegacyVerticalPosition(*viewport, *position);
        }
        if (page->m_pendingView)
            form().invalidateAlign();
    }

    void BrowserControl::handleTabSelect()
    {
        const auto tab = static_cast<BrowserTab*>(m_tabs.currentItem());
        // The tab's own anchor, so selecting a tab moves it nowhere.
        if (tab)
            goTo(*tab->pageData(), tab->anchor(), *tab);
        else
            selectPage(nullptr, false, std::nullopt);

        // Even if the page has not been changed, we still have to realign items,
        // because the close button on non-selected tabs can be hidden while aligning
        form().invalidateAlign();
        storeSelectedTab(tab);
    }

    void BrowserControl::closeTab(BrowserTab& tab)
    {
        // Closing a tab loses whatever its page holds exactly as navigating away from it does, so
        // it asks the same question - and asks it before the tab beside it is selected, which is
        // the first thing below that cannot be taken back.
        //
        // Under the tab, whatever asked for the closing. The close button or the key is the press,
        // but the tab is what the question is about, and it is the shape the user has been
        // reading - a question hung off a corner of it would read as being about the corner.
        if (!canLeavePage(tab, tab))
            return;

        ControlSpanC tabControls = m_tabs.controls();
        if (tabControls.size() == 1ull) // is last remaining tab
        {
            // so the tab remains selected and will be reselected on the next initialization
            form().close();
            return;
        }

        // A close by mouse holds the tabs, so the next close button comes under the pointer.
        if (Input::mouse().active())
            holdTabsWidth(tab);
        else
            releaseTabsWidth();

        if (tab.selected())
        {
            // **The neighbor is selected before this one goes**, so a focus in the closing page is
            // still in the page control when the switch carries it to the page that shows.
            auto prevIterator = std::ranges::find_if(
                tabControls,
                [&](const ControlPtr& aTab){
                    return &tab == &*aTab;
                }
            );
            if (prevIterator < std::prev(tabControls.end()))
            {
                ++prevIterator;
                static_cast<Tab&>(**prevIterator).select();
            }
            else if (prevIterator != tabControls.begin())
            {
                --prevIterator;
                static_cast<Tab&>(**prevIterator).select();
            }
        }

        tabClosing(tab);
        tab.deleteSelf();
        tabClosed();

        // To highlight a tab, or its close button that moved under the mouse
        form().mouseTick();
    }

    void BrowserControl::tabClosing(BrowserTab& tab)
    {
        deleteTabSettings(tab);
    }

    void BrowserControl::tabClosed()
    {
    }

    void BrowserControl::holdTabsWidth(const BrowserTab& closingTab)
    {
        const ControlSpanC tabControls = m_tabs.controls();
        const ControlSpanC::iterator closing = std::ranges::find_if(
            tabControls,
            [&closingTab](const ControlPtr& control){
                return &*control == &closingTab;
            }
        );
        const ControlSpanC::iterator next = std::next(closing);
        float width = tabsWidth(&closingTab);
        if (next == tabControls.end())
        {
            // The tabs before a last one widen into its place, the gap before it included.
            width += closingTab.right() - (*std::prev(closing))->right();
        }
        else if (closingTab.selected())
        {
            // The tab opened in its place widens to an open tab's minimum.
            width += std::max(closingTab.fitData().minWidth - (*next)->scaledWidth(), 0.0f);
        }
        m_heldTabsWidth = width;
    }

    void BrowserControl::releaseTabsWidth()
    {
        if (!m_heldTabsWidth)
            return;
        m_heldTabsWidth.reset();
        invalidateFormAlign();
    }

    float BrowserControl::tabsWidth(const BrowserTab* skippedTab) const
    {
        float result = 0.0f;
        for (const BrowserTab& tab : tabs())
            if (&tab != skippedTab)
                result += tab.scaledWidth();
        return result;
    }

    // **Nothing a tab stood on is there afterwards**, and that is what lets the pages go: a tab
    // holds its page data by pointer, so the tabs go first and the sub-items of home after them.
    // The selection is let go of ahead of the tabs, so no tab is selected as its neighbor goes
    // down.
    void BrowserControl::resetToHome()
    {
        m_tabs.setCurrentItem(nullptr);
        std::vector<BrowserTab*> standing;
        for (BrowserTab& tab : tabs())
            standing.push_back(&tab);
        for (BrowserTab* tab : standing)
        {
            deleteTabSettings(*tab);
            tab->deleteSelf();
        }

        // Home is built again as initialize built it, so a browser whose home has a list to give
        // is asked for it afresh.
        m_homePageData.items.clear();
        m_homePageData.fetchState = FetchState::Unfetched;
        m_homePageData.title.clear();
        initPageData(m_homePageData);
        addTab();
    }

    // The position is read ahead of the page going, and the tab is taken off the page first, as
    // deleteTabSettings takes it. The page built again arrives at that position through goTo's
    // rule for a move to the url the tab stands at.
    void BrowserControl::rebuildPage(BrowserTab& tab)
    {
        RichControl* page = tab.page();
        if (page)
        {
            const Visit visit = visitOf(tab);
            tab.m_position = visit.position;
            tab.m_view = visit.view;
            tab.setPage(nullptr);
        }
        if (tab.selected() && tab.pageData())
            goTo(*tab.pageData(), tab.anchor(), tab);
        if (page)
            page->deleteSelf();
    }

    void BrowserControl::setPageTitle(PageData& pageData, std::wstring title)
    {
        if (pageData.title == title)
        {
            return;
        }
        pageData.title = std::move(title);
        for (BrowserTab& tab : tabs())
        {
            if (tab.pageData() == &pageData)
            {
                storeTabSettings(tab);
                tab.invalidate();
            }
        }
        if (m_selectedPageData && isPageUnder(*m_selectedPageData, pageData))
        {
            pagePathChanged();
        }
    }

    void BrowserControl::pagePathChanged()
    {
        m_breadCrumbBar.createItems(m_selectedPageData);
        pathChanged(m_selectedPageData);
        m_upButton.invalidateState();
        invalidateFormAlign();
    }

    void BrowserControl::ensureSubItems(PageData& pageData)
    {
        if (pageData.fetchState == FetchState::Fetched)
            return;

        m_fetchedCount = 0;
        {
            const ScopedFetch fetching{ m_fetchingPage, pageData };
            fetchSubItems(pageData);
        }
        dropGoneSubItems(pageData);
        // **A fetch that names nothing leaves a HasChildren mark standing.** The mark says the page
        // is a list, and a list read from a folder is empty whenever the folder is - the crumb
        // keeps its strip, and drops the list's placeholder - see BreadCrumbBarItem::showDropdown.
    }

    void BrowserControl::dropGoneSubItems(PageData& pageData)
    {
        // Every name the fetch gave was moved to the front as it was given, so the sub-items from
        // m_fetchedCount on are the ones it did not name - the pages that have gone from wherever
        // the browser reads. Read here, while the count still belongs to the fetch that just ran.
        pageData.dropSubItemsFrom(m_fetchedCount, [this](const PageData& subItem){
            return isPageInUse(subItem);
        });
    }

    bool BrowserControl::isPageInUse(const PageData& pageData) const
    {
        // **A tab holds the page data it stands on by pointer**, and reaches it through every page
        // of the path down to it, so a page on the way to an open tab is as much in use as the one
        // that tab is on. Freeing either would leave the tab, its crumbs and its page pointing at
        // nothing.
        for (const BrowserTab& tab : tabs())
            if (tab.pageData() && isPageUnder(*tab.pageData(), pageData))
                return true;

        return false;
    }

}
