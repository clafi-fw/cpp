module SeeDocs_App.Ui.Browser;

import SeeDocs_App.Articles;
import SeeDocs_App.Ui.Editing;
import SeeDocs_App.Ui.ExternalEditors;
import SeeDocs_App.Ui.Icons;
import SeeDocs_App.Ui.PageView;
import SeeDocs_App.Ui.SidebarTree;
import SeeDocs_App.Edits;
import SeeDocs_App.Notes;
import SeeDocs_App.Ui.PageText;
import SeeDocs_App.Pages;
import SeeDocs_App.Project;
import SeeDocs_App.Search;
import SeeDocs_App.SidebarEdits;
import SeeDocs_App.Surface;

import ClaFi.App.Notices;
import ClaFi.App.Settings;

import ClaFi.Browser.Actions;
import ClaFi.Browser.Consts;
import ClaFi.Browser.Control;
import ClaFi.Browser.PageData;

import ClaFi.Controls.DropList;
import ClaFi.Controls.Menu;
import ClaFi.Controls.PageControl;
import ClaFi.Controls.Panel;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.SearchBox;
import ClaFi.Controls.Tree;

import ClaFi.Icons.RefreshIcon;
import ClaFi.Icons.RowIcons;

import ClaFi.StdActions;

import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.DomEngine;
import ClaFi.Core.DomEngine_Dt;
// The std::wstring serializer, which is what makes the tab's nodes readable as strings.
import ClaFi.Core.Dom_StdSerializers;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Searcher;
import ClaFi.Core.TextEngine.StyleSheet;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.InkWell;
import ClaFi.Core.System.Timer;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Url;

import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace SeeDocs_App::Ui
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;
    using namespace ::ClaFi::Browser;

    namespace
    {
        constexpr float k_wordsIndent = 12.0f;   // of a path quoted in SeeDocs' words
        constexpr std::wstring_view k_noteExtension = L".md";
        constexpr std::wstring_view k_sourceJoin = L" › ";
        constexpr std::wstring_view k_separator = L" · ";
        // The segments of a project's own pages, under its project's. The scanner reads no folder
        // whose name starts with a dot, and no module or header is named so, so no page of a
        // surface can take them.
        constexpr std::wstring_view k_optionsSegment = L".project";
        constexpr std::wstring_view k_sidebarSegment = L".sidebar";
        // What a search page's segment opens with, the query after it - a dot for the same reason.
        constexpr std::wstring_view k_searchPrefix = L".search=";
        constexpr std::wstring_view k_scope = L"::";
        constexpr float k_iconGap = 5.0f;   // between a list line's icon and its text
        constexpr float k_kindGap = 12.0f;  // the least room before a list line's kind word
        constexpr std::wstring_view k_unnamedSegment = L"Project";   // for a name that gives none
        constexpr std::wstring_view k_optionsTitle = L"Project options";   // the page's title
        constexpr std::wstring_view k_sidebarTitle = L"Sidebar";   // the page's title
        constexpr std::wstring_view k_optionsCaption = L"Project options";   // on a home
        constexpr std::wstring_view k_sidebarCaption = L"Edit sidebar";   // on a home
        constexpr std::wstring_view k_closeProjectCaption = L"Close project";   // on a home
        constexpr std::wstring_view k_closeCaption = L"Close";   // on a row of the root
        constexpr std::wstring_view k_closeTooltip = L"Close the project and every tab on it";
        constexpr std::wstring_view k_createCaption = L"Create";   // on the root
        constexpr std::wstring_view k_createTooltip =
            L"Make a new project - a folder of its own, reading the sources it is given";
        constexpr std::wstring_view k_openCaption = L"Open";   // on the root
        constexpr std::wstring_view k_openTooltip = L"Open a project's folder";

        [[nodiscard]] Runs folderRuns(const AppContext& context, const std::filesystem::path& path)
        {
            const Text text = context.fileLink(path);
            const std::wstring& full = text.plainText();
            const auto link = text.firstLinkSpan();
            if (!link)
                return { Run{ .text = full, .style = RunStyle::Muted } };
            const std::size_t length = link->range.length;
            Runs runs{ Run{ .text = full.substr(0, length), .style = RunStyle::Muted,
                .link = std::wstring{ *text.firstLink() } } };
            if (length < full.size())
                runs.push_back(Run{ .text = full.substr(length), .style = RunStyle::Muted });
            return runs;
        }
        constexpr std::wstring_view k_projectsHeading = L"Projects";   // the root's open ones
        constexpr std::wstring_view k_recentHeading = L"Recent";   // the root's opened before
        constexpr std::wstring_view k_noProjectLead = L"No project is open.";
        constexpr std::wstring_view k_projectWord = L"project";     // the home's badge
        constexpr std::wstring_view k_categoryWord = L"category";   // a category page's badge
        // What a tab's file keeps its tree's open nodes under, an entry per project.
        constexpr std::wstring_view k_treeNodeName = L"Tree";
        // What a tab's file keeps the trees' bar's width under; zero is a bar never resized.
        constexpr std::wstring_view k_treeWidthName = L"TreeWidth";

        // The root's own targets - a dot first, where a home path has the separator.
        namespace RootTargets
        {
            constexpr std::wstring_view Create = L".create";
            constexpr std::wstring_view Open = L".open";
            constexpr std::wstring_view Recent = L".recent=";   // before a recent row's folder
        }

        namespace TreeKeys
        {
            constexpr std::wstring_view Project = L"Project";   // the project's folder
            constexpr std::wstring_view Home = L"Home";         // its own node open
            constexpr std::wstring_view Items = L"Items";       // the sidebar's, by path
            constexpr std::wstring_view Folders = L"Folders";   // by path, under an item's
            constexpr std::wstring_view Modules = L"Modules";   // by link, under an item's
        }

        using TreeEntries = Dom::Sequence<Dom::Section>;
        using NodeNames = Dom::Sequence<std::wstring>;
        constexpr wchar_t k_segmentSlash = L'-';   // a slash in a project's name, in its segment

        // The names down a path, the root's empty one left out: the project's first.
        [[nodiscard]] std::vector<std::wstring_view> segmentsOf(const PageData& data)
        {
            std::vector<std::wstring_view> result;
            for (const PageData* walk = &data; walk && walk->parent; walk = walk->parent)
                result.push_back(walk->name);
            std::ranges::reverse(result);
            return result;
        }

        // The segment a module stands under in a path: its name, or a header's file name - a
        // header being named by its path, whose folders are segments of their own.
        [[nodiscard]] std::wstring_view segmentOf(const ContentsModule& module)
        {
            return module.header ? module.shownName : module.name;
        }

        // A folder's path with one more folder under it; the root's is the folder alone.
        [[nodiscard]] std::wstring joinFolder(const std::wstring_view folder,
            const std::wstring_view name)
        {
            if (folder.empty())
                return std::wstring{ name };
            std::wstring result{ folder };
            result.append(1, ConfigNames::PathSeparator).append(name);
            return result;
        }

        // **A query is one segment of a url**, so a slash in it is written as %2F, and a % that
        // would read as the start of one as %25.
        [[nodiscard]] std::wstring escapedQuery(const std::wstring_view query)
        {
            std::wstring result;
            for (const wchar_t current : query)
            {
                if (current == L'%')
                    result += L"%25";
                else if (current == ConfigNames::PathSeparator)
                    result += L"%2F";
                else
                    result += current;
            }
            return result;
        }

        [[nodiscard]] std::wstring unescapedQuery(const std::wstring_view segment)
        {
            std::wstring result;
            for (std::size_t i = 0; i < segment.size(); ++i)
            {
                const std::wstring_view rest = segment.substr(i);
                if (rest.starts_with(L"%2F") || rest.starts_with(L"%2f"))
                {
                    result += ConfigNames::PathSeparator;
                    i += 2;
                }
                else if (rest.starts_with(L"%25"))
                {
                    result += L'%';
                    i += 2;
                }
                else
                {
                    result += segment[i];
                }
            }
            return result;
        }

        // A path as a paragraph of its own, indented and in spot ink, the way SeeDocs' words quote
        // one. The indent is in effect after it until the words after it state another.
        void writePath(Text& text, const std::wstring_view path)
        {
            text << k_endLine << TextIndent{ k_wordsIndent };
            text << ColoredText{ InkWell::spotInk(), path };
        }

        // The item of the list a segment names: one of its name with a page of its own, the first
        // where a hand-written file repeats one.
        [[nodiscard]] const SidebarItem* itemNamed(const SidebarItems& items,
            const std::wstring_view segment)
        {
            for (const SidebarItem& item : items)
            {
                if (hasOwnPage(item) && item.name == segment)
                    return &item;
            }
            return nullptr;
        }

        // Where the first All the APIs item at any depth, reading in order, puts the folders: its
        // own path in a subgroup, else the path of the list it stands in; nothing for none.
        [[nodiscard]] std::optional<std::wstring> apisPathOf(const SidebarItems& items,
            const std::wstring_view under)
        {
            for (const SidebarItem& item : items)
            {
                const std::wstring path = joinFolder(under, item.name);
                if (item.kind == SidebarKind::AllTheApis)
                    return item.subgroup ? path : std::wstring{ under };
                if (item.kind != SidebarKind::Category)
                    continue;
                if (std::optional<std::wstring> found = apisPathOf(item.items, path))
                    return found;
            }
            return std::nullopt;
        }

        // Whether the list names any page: an item's own, or the folders standing in it.
        [[nodiscard]] bool listsAny(const SidebarItems& items, const ContentsFolders& folders)
        {
            if (listsFolders(items) && !folders.empty())
                return true;
            return std::ranges::any_of(items, [](const SidebarItem& item) {
                return hasOwnPage(item);
            });
        }

        // The root's table of projects: the name, then the folder taking the room left.
        [[nodiscard]] Section projectsTable(const std::wstring_view heading, TableGroup projects)
        {
            const std::size_t count = projects.rows.size();
            Section section;
            section.kind = SectionKind::Table;
            section.heading = { Run{ .text = std::wstring{ heading } } };
            section.tooltip = std::to_wstring(count) + (count == 1 ? L" element" : L" elements");
            section.table.columns = {
                TableColumn{ .name = L"Project" },
                TableColumn{ .name = L"Folder", .fills = true }
            };
            section.table.header = false;
            section.table.groups.push_back(std::move(projects));
            return section;
        }
    }

    // OpenProject

    OpenProject::OpenProject(Project opened, Surface read, StyleSheet& sheet)
        :
        project{ std::move(opened) },
        styles{ sheet },
        surface{ std::move(read) },
        notes{ project.footnotesFolder() }
    {
        readStyles(project, styles);
    }

    // ProjectShownEvent

    ProjectShownEvent::ProjectShownEvent(const OpenProject* shown)
        :
        ::ClaFi::Event{},
        project{ shown }
    {
    }

    // CloseProjectEvent

    CloseProjectEvent::CloseProjectEvent(OpenProject& closing)
        :
        ::ClaFi::Event{},
        project{ closing }
    {
    }

    // OrderProjectsEvent

    OrderProjectsEvent::OrderProjectsEvent(std::vector<OpenProject*> ordered)
        :
        ::ClaFi::Event{},
        projects{ std::move(ordered) }
    {
    }

    // RescanProjectEvent

    RescanProjectEvent::RescanProjectEvent(OpenProject& rescanned)
        :
        ::ClaFi::Event{},
        project{ rescanned }
    {
    }

    // SurfaceEditedEvent

    SurfaceEditedEvent::SurfaceEditedEvent(OpenProject& edited)
        :
        ::ClaFi::Event{},
        project{ edited }
    {
    }

    // SidebarEditedEvent

    SidebarEditedEvent::SidebarEditedEvent(OpenProject& edited, SidebarItems toBe,
        std::optional<IndexPath> renamedAt)
        :
        ::ClaFi::Event{},
        project{ edited },
        items{ std::move(toBe) },
        renamedItem{ std::move(renamedAt) }
    {
    }

    // NewProjectEvent

    NewProjectEvent::NewProjectEvent(const InputStamp askStamp)
        :
        ::ClaFi::Event{},
        stamp{ askStamp }
    {
    }

    // OpenFolderEvent

    OpenFolderEvent::OpenFolderEvent(std::filesystem::path askedFolder, const HomeTab shownIn)
        :
        ::ClaFi::Event{},
        folder{ std::move(askedFolder) },
        homeTab{ shownIn }
    {
    }

    // Actions

    // Constructed before main, so nothing built here may touch the platform, the theme or the
    // text engine.
    namespace Actions
    {
        Action rescan{
            Text{ L"Rescan" },
            Shortcut{ Keys::F5 },
            Action::OnDrawIcon{ ::ClaFi::Icons::RefreshIcon::draw }
        };
    }

    // SurfacePage

    SurfaceBrowser& SurfacePage::browser() const
    {
        return static_cast<SurfaceBrowser&>(tab().browserControl());
    }

    // The link a menu is up for on the page, as the path it names - so Open and Open in new tab
    // are about that link, and grayed for one no project open carries.
    std::wstring SurfacePage::pathToOpen()
    {
        const std::wstring_view target = m_view.menuLink();
        if (target.empty())
            return {};
        const std::optional<Url> url = browser().urlOf(target, pageData());
        return url.has_value() ? url->path() : std::wstring{};
    }

    // An anchor is a move on the page standing, so nothing goes down and the move runs at once;
    // it replaces, so a walk through the footnotes leaves no trail. A page named is a move that
    // takes this page down with it, and waits for the click to unwind. See Browser
    void SurfacePage::followLink(const std::wstring_view target, Control& source)
    {
        if (target.starts_with(k_anchorPrefix))
        {
            const std::optional<Url> fragment = Url::Parse(target);
            if (fragment)
                browser().goTo(Url{ pageData().path(), fragment->fragment() }, HistoryEntry::Replace);
            return;
        }
        browser().followLink(pageData(), target, source);
    }

    // **The page answers Open and Open in new tab before the browser does** while its link menu
    // stands over a link naming namesakes: each drops the pages to pick from once the menu has
    // gone, the pick opening as the command would. See README#namesakes
    //
    // A recent row's link names a project no url reaches yet, so the two ask for it to be opened,
    // its home in this tab or in a new one.
    void SurfacePage::connectLinkActions()
    {
        const auto isAnOpenAction = [](const Action& action) {
            return &action == &Browser::Actions::Open || &action == &Browser::Actions::OpenInNewTab;
        };
        onGetActionState([this, isAnOpenAction](GetActionStateEvent& event) {
            if (!isAnOpenAction(event.action))
                return;
            const std::wstring_view link = m_view.menuLink();
            if (link.starts_with(RootTargets::Recent) || browser().namesSeveral(link, pageData()))
                event.claim({ .enabled = true });
        });
        onActionClick([this, isAnOpenAction](ActionClickEvent& event) {
            Control* owner = m_view.menuOwner2();
            if (!isAnOpenAction(event.action) || !owner)
                return;
            const bool here = &event.action == &Browser::Actions::Open;
            if (m_view.menuLink().starts_with(RootTargets::Recent))
            {
                browser().openRecent(m_view.menuLink(), here ? HomeTab::Here : HomeTab::Open);
                return;
            }
            const SelectTab select = here ? SelectTab::Yes : SelectTab::No;
            browser().pickLater(pageData(), m_view.menuLink(), *owner, select);
        });
    }

    void SurfacePage::runCommand(const std::wstring_view target, const InputStamp stamp)
    {
        browser().answerCommand(target, stamp);
    }

    void SurfacePage::orderRows(const std::span<const std::wstring> targets)
    {
        browser().answerOrder(targets);
    }

    void SurfacePage::openSource(const SourcePlace& source)
    {
        browser().openSource(pageData(), source);
    }

    void SurfacePage::arrive(const Url& url, const std::optional<float> position)
    {
        const Control& opening = m_view.showAnchor(url.fragment(), position);
        browser().pageArrived(*this, opening);
    }

    // SurfaceBrowser::Target

    bool SurfaceBrowser::Target::holdsFolders() const
    {
        if (!project)
            return false;
        if (!item)
            return project->apisPath.empty() || listsFolders(project->open.project.sidebar);
        if (item->kind == SidebarKind::AllTheApis)
            return true;
        return item->kind == SidebarKind::Category && listsFolders(item->items);
    }

    bool SurfaceBrowser::Target::isGone() const
    {
        std::size_t resolved = itemDepth + folderDepth;
        if (project)
            ++resolved;
        if (isOwnPage())
            ++resolved;
        if (module)
            ++resolved;
        if (type || !exportName.empty())
            ++resolved;
        if (!method.empty())
            ++resolved;
        if (searching || list)
            ++resolved;
        return depth > resolved;
    }

    // SurfaceBrowser::ShownProject

    SurfaceBrowser::ShownProject::ShownProject(SurfaceBrowser& shownBy, OpenProject& opened,
        const ProjectId given)
        :
        browser{ shownBy },
        open{ opened },
        id{ given }
    {
    }

    void SurfaceBrowser::ShownProject::read()
    {
        readSidebar();
        contents = contentsOf(open.surface);
        contentsTree = ContentsTree{ contents };
        index = SearchIndex{ open.surface, contents };
        targets.clear();
        namesakes.clear();
        folders.clear();
        for (const ContentsFolder& folder : contents)
        {
            targets[folder.path] = { .folder = folder.path, .contents = &folder };
            // Every folder on the way to this one is a folder, whether or not it holds modules
            // of its own, and a link names it by its path.
            std::wstring way;
            std::wstring_view rest = folder.path;
            while (!rest.empty())
            {
                const std::size_t slash = rest.find(ConfigNames::PathSeparator);
                way = joinFolder(way, rest.substr(0, slash));
                folders.try_emplace(way, nullptr);
                targets.try_emplace(way, Target{ .folder = way });
                rest = slash == std::wstring_view::npos ? std::wstring_view{} : rest.substr(slash + 1);
            }
            folders[folder.path] = &folder;
            for (const ContentsModule& module : folder.modules)
            {
                const Target moduleTarget{
                    .folder = folder.path,
                    .contents = &folder,
                    .module = &module
                };
                targets.try_emplace(moduleLink(folder.path, module.name), moduleTarget);
                for (const Type* type : module.types)
                {
                    const Target typeTarget{
                        .folder = folder.path,
                        .contents = &folder,
                        .module = &module,
                        .type = type
                    };
                    targets.try_emplace(typeLink(*type), typeTarget);
                    namesakes[type->qualifiedName].push_back(typeTarget);
                }
            }
        }
    }

    void SurfaceBrowser::ShownProject::readSidebar()
    {
        apisPath = apisPathOf(open.project.sidebar, {}).value_or(std::wstring{});
    }

    // **A scan is how the pages catch up with the disk**, so Rescan is the answer. The notice goes
    // with the project, which is all the answer could act on.
    void SurfaceBrowser::ShownProject::noteGone(const std::filesystem::path& path, const std::error_code error)
    {
        Text message{};
        if (path.empty())
            message << L"The project no longer reads this file's source folder.";
        else
        {
            message << L"Could not open " << browser.appContext().fileLink(path) << L".";
            if (error)
                message << L" " << errorDescription(error);
        }
        message << L" Rescan the project to bring its pages up to date.";
        goneSource = notices().post(Notice{
            .icon = MessageIcon::Warning,
            .title = std::wstring{ k_openInEditorCaption },
            .message = std::move(message),
            .answers = {
                NoticeAnswer{
                    .caption = L"Rescan",
                    .run = [this](ClickEvent&) {
                        RescanProjectEvent event{ open };
                        browser.emitEvent(event);
                    }
                }
            }
        });
    }

    // The writer puts words where the project's rules read them from; a surface read by other
    // rules than the project now asks is written into by nothing until it is scanned again.
    bool SurfaceBrowser::ShownProject::writesHint(const CommentSite& site) const
    {
        const Surface& surface = open.surface;
        if (!open.project.writesHints() || surface.hintRules() != open.project.hints)
            return false;
        return site.place.file < surface.files().size();
    }

    std::wstring SurfaceBrowser::ShownProject::writeHint(const CommentSite& site,
        const std::wstring_view hint)
    {
        // Unchanged words are no edit, so the database and the page stay as they are.
        if (!changesHint(site, hint))
            return {};
        if (!writesHint(site))
            return L"The project does not write hints into its sources.";
        const Refusal refusal = SeeDocs_App::writeHint(open.surface, open.project.sourceRoots(),
            site, hint);
        if (!refusal.empty())
            return refusal;
        SurfaceEditedEvent edited{ open };
        browser.emitEvent(edited);
        browser.refreshPages(*this, std::nullopt);
        return {};
    }

    // The editor's bar names the note and the section, and how many comments reach it - or that
    // none does, the section being the type's by its name.
    FootnoteDraft SurfaceBrowser::ShownProject::draftFootnote(const Reference& reference)
    {
        FootnoteDraft draft;
        draft.reference = reference;
        draft.file = open.notes.folder() / (reference.note + std::wstring{ k_noteExtension });
        std::error_code error;
        const NoteSection* section = open.notes.section(reference.note, reference.anchor, error);
        if (!section)
        {
            draft.refusal = error ? L"Could not read the footnote. " + errorDescription(error)
                : L"The note no longer holds this section.";
            return draft;
        }
        draft.text = flowedText(section->lines);
        draft.place = std::wstring{ k_sourceJoin } + section->heading;
        const std::size_t uses = referencesTo(open.surface, reference);
        draft.place += k_separator;
        if (uses == 0)
            draft.place += L"matched by name";
        else if (uses == 1)
            draft.place += L"reached from 1 declaration";
        else
            draft.place += L"reached from " + std::to_wstring(uses) + L" declarations";
        return draft;
    }

    FootnoteDraft SurfaceBrowser::ShownProject::draftFootnote(const CommentSite& site,
        const FootnoteHome& home)
    {
        FootnoteDraft draft;
        if (!home.note.empty())
            draft.file = open.notes.folder() / (home.note + std::wstring{ k_noteExtension });
        std::optional<NewFootnote> placed = placeFootnote(open.notes, site, home.note, home.after,
            home.owner, draft.refusal);
        if (!placed)
            return draft;
        draft.reference = placed->reference;
        draft.place = std::wstring{ k_sourceJoin } + placed->heading + std::wstring{ k_separator }
            + L"new, matched by name";
        draft.placed = std::move(placed);
        return draft;
    }

    std::wstring SurfaceBrowser::ShownProject::writeFootnote(const FootnoteDraft& draft,
        const std::wstring_view text)
    {
        if (draft.placed)
        {
            const Refusal refusal = addFootnote(open.notes, *draft.placed, text);
            if (!refusal.empty())
                return refusal;
            browser.refreshPages(*this, draft.placed->reference);
            return {};
        }
        const Refusal refusal = SeeDocs_App::writeFootnote(open.notes, draft.reference, text);
        if (!refusal.empty())
            return refusal;
        browser.refreshPages(*this, std::nullopt);
        return {};
    }

    // SurfaceBrowser

    // The pages a project reaches go, whatever was built on its paths while it was not open.
    void SurfaceBrowser::addProject(OpenProject& open, const HomeTab homeTab)
    {
        const ProjectId id = m_nextId;
        ++m_nextId;
        std::unique_ptr<ShownProject> made = std::make_unique<ShownProject>(*this, open, id);
        ShownProject& shown = *made;
        shown.segment = segmentFor(open.project.name, nullptr);
        shown.read();
        m_projects.push_back(std::move(made));
        for (const TabTree& entry : m_tabTrees)
            addToTree(entry, shown);
        refreshPageTree();
        rebuildPages(&shown, nullptr);
        showProject(open, homeTab);
    }

    void SurfaceBrowser::showProject(const OpenProject& open, const HomeTab homeTab)
    {
        const ShownProject* shown = projectOf(open);
        if (!shown)
            return;
        switch (homeTab)
        {
            case HomeTab::Open:
                addTab(Url{ homePath(*shown) });
                break;
            case HomeTab::Here:
                goTo(Url{ homePath(*shown) });
                break;
            case HomeTab::Options:
                addTab(Url{ pathOf(*shown, OwnPage::Options) });
                break;
            case HomeTab::None:
                break;
        }
    }

    // **The selected tab's page of the project itself stands**, where it is this project's: the
    // options page's own buttons are what read the sources again, and neither page shows the
    // surface. Each tree's open nodes are asked for before the contents they were made over go.
    void SurfaceBrowser::rebindProject(OpenProject& open)
    {
        ShownProject* shown = projectOf(open);
        if (!shown)
            return;
        std::vector<OpenRows> opened;
        for (const TabTree& entry : m_tabTrees)
            opened.push_back(entry.tree->openRows(shown->id));
        dropListed();
        shown->read();
        for (std::size_t i = 0; i != m_tabTrees.size(); ++i)
        {
            m_tabTrees[i].tree->rebuildProject(shown->id, open.project.sidebar,
                shown->contentsTree, opened[i]);
        }
        refreshPageTree();
        rebuildPages(shown, selectedOwnPage(*shown));
    }

    // **The selected tab's page of the project itself stands**, as in rebindProject. The surface
    // and the sidebar stand too, so the trees, the contents and the search index are left alone.
    void SurfaceBrowser::rebuildProjectPages(const OpenProject& open)
    {
        const ShownProject* shown = projectOf(open);
        if (!shown)
            return;
        rebuildPages(shown, selectedOwnPage(*shown));
    }

    // **The selected tab's sidebar page stands**, being what asked, and reads the items back for
    // itself; the home, the items' pages and the folders' - under the item the sidebar now hangs
    // them from - are built again, as are every tree's nodes, the ones open standing open.
    void SurfaceBrowser::rebindSidebar(OpenProject& open)
    {
        ShownProject* shown = projectOf(open);
        if (!shown)
            return;
        std::vector<OpenRows> opened;
        for (const TabTree& entry : m_tabTrees)
            opened.push_back(entry.tree->openRows(shown->id));
        dropListed();
        shown->readSidebar();
        for (std::size_t i = 0; i != m_tabTrees.size(); ++i)
        {
            m_tabTrees[i].tree->rebuildProject(shown->id, open.project.sidebar,
                shown->contentsTree, opened[i]);
        }
        refreshPageTree();
        const BrowserPage* keep = nullptr;
        for (BrowserTab& tab : tabs())
        {
            if (!tab.selected() || !tab.page())
                continue;
            const BrowserPage& page = static_cast<const BrowserPage&>(*tab.page());
            const Target target = resolve(page.pageData());
            if (target.project == shown && target.ownPage == OwnPage::Sidebar)
                keep = &page;
        }
        rebuildPages(shown, keep);
    }

    // The segment follows the name, and the browser takes every tab and history entry under it to
    // the new path - see BrowserControl::renamePageData - so the pages standing keep their place.
    void SurfaceBrowser::renameProject(OpenProject& open)
    {
        ShownProject* shown = projectOf(open);
        if (!shown)
            return;
        const std::wstring segment = segmentFor(open.project.name, shown);
        if (segment != shown->segment)
        {
            PageData* page = homePageData().findSubItem(shown->segment);
            shown->segment = segment;
            if (page)
                renamePageData(*page, segment);
        }
        for (const TabTree& entry : m_tabTrees)
            entry.tree->renameProject(shown->id, open.project.name);
        refreshPageTree();
        BrowserTab* selected = nullptr;
        for (BrowserTab& tab : tabs())
        {
            if (tab.selected())
                selected = &tab;
            if (!tab.pageData())
                continue;
            const Target target = resolve(*tab.pageData());
            if (target.project != shown || !target.isHome())
                continue;
            // A tab on the project's home is captioned with its name.
            storeTabSettings(tab);
            tab.invalidate();
        }
        refreshPages(*shown, std::nullopt);
        // Sent to the url it stands on, the selected tab builds its crumbs again.
        if (selected && selected->pageData())
            goTo(*selected->pageData(), selected->anchor(), *selected);
    }

    // **No tab closes while it is shown**: the selected one gives way first, to a tab standing
    // elsewhere or to a new one on the root, and only then do the project's tabs go.
    void SurfaceBrowser::removeProject(OpenProject& open)
    {
        const Projects::iterator found = std::ranges::find_if(m_projects,
            [&open](const std::unique_ptr<ShownProject>& shown) {
                return &shown->open == &open;
            });
        if (found == m_projects.end())
            return;
        const ShownProject* removed = found->get();
        std::vector<BrowserTab*> closing;
        BrowserTab* survivor = nullptr;
        bool selectedCloses = false;
        for (BrowserTab& tab : tabs())
        {
            if (!tab.pageData() || resolve(*tab.pageData()).project != removed)
            {
                if (!survivor)
                    survivor = &tab;
                continue;
            }
            closing.push_back(&tab);
            if (tab.selected())
                selectedCloses = true;
        }
        if (selectedCloses && survivor)
            survivor->select();
        else if (selectedCloses)
            addTab();
        for (BrowserTab* tab : closing)
        {
            deleteTabSettings(*tab);
            tab->deleteSelf();
        }
        for (const TabTree& entry : m_tabTrees)
            entry.tree->removeProject(removed->id);
        dropListed();
        m_projects.erase(found);
        refreshPageTree();
        rebuildPages(nullptr, nullptr);
    }

    // **The page the rows were carried on stands**: its rows are in the order asked already, and
    // the carry that asked is still unwinding on it. Every other root page is built again.
    void SurfaceBrowser::orderProjects(const std::span<OpenProject* const> order)
    {
        Projects ordered{};
        ordered.reserve(m_projects.size());
        std::vector<ProjectId> ids{};
        for (OpenProject* open : order)
        {
            const Projects::iterator found = std::ranges::find_if(m_projects,
                [open](const std::unique_ptr<ShownProject>& shown) {
                    return &shown->open == open;
                });
            if (found == m_projects.end())
                continue;
            ids.push_back((*found)->id);
            ordered.push_back(std::move(*found));
            m_projects.erase(found);
        }
        for (std::unique_ptr<ShownProject>& shown : m_projects)
        {
            ids.push_back(shown->id);
            ordered.push_back(std::move(shown));
        }
        m_projects = std::move(ordered);
        for (const TabTree& entry : m_tabTrees)
            entry.tree->orderProjects(ids);
        refreshPageTree();
        const BrowserPage* keep = nullptr;
        for (BrowserTab& tab : tabs())
        {
            if (!tab.selected() || !tab.page())
                continue;
            const BrowserPage& page = static_cast<const BrowserPage&>(*tab.page());
            if (resolve(page.pageData()).isRoot())
                keep = &page;
        }
        rebuildPages(nullptr, keep);
    }

    void SurfaceBrowser::showRecent(RecentProjects recent)
    {
        if (recent == m_recent)
            return;
        m_recent = std::move(recent);
        rebuildPages(nullptr, nullptr);
    }

    void SurfaceBrowser::connectProjectPage(ProjectPageBuilder builder)
    {
        m_projectPageBuilder = std::move(builder);
    }

    std::optional<Url> SurfaceBrowser::urlOf(const std::wstring_view target,
        const PageData& from) const
    {
        const LinkedPlaces places = placesOf(target, from);
        if (places.size() != 1)
            return std::nullopt;
        return places.front().url;
    }

    bool SurfaceBrowser::namesSeveral(const std::wstring_view target, const PageData& from) const
    {
        return placesOf(target, from).size() > 1;
    }

    const Type* SurfaceBrowser::typeOf(const std::wstring_view target, const PageData& from) const
    {
        const LinkedPlaces places = placesOf(target, from);
        if (places.size() != 1 || !places.front().target || !places.front().member.empty())
            return nullptr;
        return places.front().target->type;
    }

    void SurfaceBrowser::followLink(const PageData& from, const std::wstring_view target,
        Control& source)
    {
        if (target.starts_with(RootTargets::Recent))
        {
            openRecent(target, HomeTab::Here);
            return;
        }
        const std::wstring_view scheme = Url::schemeOf(target);
        if (!scheme.empty() && !target.substr(scheme.size()).starts_with(L"::"))
            return;
        const LinkedPlaces places = placesOf(target, from);
        if (places.size() == 1)
            openLinked(from, places.front().url);
        else if (places.size() > 1)
            showPicks(from, places, source, SelectTab::Yes);
    }

    bool SurfaceBrowser::openPageLink(const Url& url)
    {
        if (url.authority() || !url.query().empty() || !url.path().starts_with(L'/'))
            return false;
        const std::wstring_view path = url.path() == L"/" ? std::wstring_view{} : url.path();
        BrowserPage* page = currentPage();
        if (!page)
            return false;
        PageData* destination = findPageData(path);
        if (!destination || resolve(*destination).isGone())
            return false;
        openLinked(page->pageData(), Url{ path, url.fragment() });
        return true;
    }

    void SurfaceBrowser::openRecent(const std::wstring_view target, const HomeTab homeTab)
    {
        const std::filesystem::path folder = target.substr(RootTargets::Recent.size());
        OpenFolderEvent event{ folder, homeTab };
        emitEvent(event);
    }

    void SurfaceBrowser::pickLater(const PageData& from, const std::wstring_view target,
        Control& owner, const SelectTab select)
    {
        m_pendingPick = PendingPick{
            .from = &from,
            .target = std::wstring{ target },
            .owner = &owner,
            .select = select
        };
        m_pickTimer.start(MilliSeconds{ 0u });
    }

    // **The click is still unwinding on the page that asked**, and the answer may take that page
    // down, so the owner is told and does the work when it sees fit. A home path - the project's
    // segment after the separator, see closeCommand - closes the project, and a root target makes
    // or opens one.
    void SurfaceBrowser::answerCommand(const std::wstring_view target, const InputStamp stamp)
    {
        if (target == RootTargets::Create)
        {
            NewProjectEvent event{ stamp };
            emitEvent(event);
            return;
        }
        if (target == RootTargets::Open)
        {
            OpenFolderEvent event{ std::filesystem::path{}, HomeTab::Open };
            emitEvent(event);
            return;
        }
        if (!target.starts_with(ConfigNames::PathSeparator))
            return;
        ShownProject* shown = projectOf(target.substr(1));
        if (!shown)
            return;
        CloseProjectEvent event{ shown->open };
        emitEvent(event);
    }

    void SurfaceBrowser::answerOrder(const std::span<const std::wstring> targets)
    {
        std::vector<OpenProject*> projects{};
        for (const std::wstring& target : targets)
        {
            const std::optional<Url> url = Url::Parse(target);
            if (!url || url->scheme() != k_pageLinkScheme || !url->path().starts_with(L'/'))
                continue;
            if (ShownProject* shown = projectOf(std::wstring_view{ url->path() }.substr(1)))
                projects.push_back(&shown->open);
        }
        if (projects.empty())
            return;
        OrderProjectsEvent event{ std::move(projects) };
        emitEvent(event);
    }

    // **The database keeps a file by its path under its source's folder**, so the place is read
    // against the folders the project reads now, as a hint written into the file is. A page shows
    // what the last scan read, so a file gone since is said to be gone before anything runs.
    void SurfaceBrowser::openSource(const PageData& from, const SourcePlace& source)
    {
        ShownProject* shown = resolve(from).project;
        if (!shown)
            return;
        const SourceFile& file = shown->open.surface.files()[source.place.file];
        const SourceRoots roots = shown->open.project.sourceRoots();
        if (file.root >= roots.size())
        {
            shown->noteGone({}, {});
            return;
        }
        const std::filesystem::path path = (roots[file.root] / file.path).lexically_normal();
        std::error_code error{};
        if (!std::filesystem::is_regular_file(path, error))
        {
            shown->noteGone(path, error);
            return;
        }
        m_editors.open(source.language, path, source.place.line);
    }

    // Said for every page as it is built, which is before anything asks for its list: a page
    // with a list carries a strip from the start. The root holds the projects, a home its
    // sidebar's items and a category its own, by construction, as a folder holds folders or
    // modules and a module what it exports; an All the APIs item holds the folders where its
    // project has any, and a type holds methods where it has any.
    void SurfaceBrowser::initPageData(PageData& data)
    {
        const Target target = resolve(data);
        data.title = titleOf(data, target);
        bool hasList = target.isRoot();
        const bool pageOfProject = target.project && !target.isGone() && !target.isOwnPage()
            && !target.searching && !target.list && target.method.empty()
            && target.exportName.empty();
        if (pageOfProject && target.isHome())
            hasList = listsAny(target.project->open.project.sidebar, target.project->contents);
        else if (pageOfProject && target.isItem())
        {
            if (target.item->kind == SidebarKind::Category)
                hasList = listsAny(target.item->items, target.project->contents);
            else if (target.item->kind == SidebarKind::AllTheApis)
                hasList = !target.project->contents.empty();
        }
        else if (pageOfProject)
            hasList = !target.type || !methodNames(*target.type).empty();
        if (hasList)
            data.fetchState = FetchState::HasChildren;
    }

    // The set under a page stands while the projects do, so the page is marked Fetched; a change
    // to them puts the mark back - see refreshPageData.
    void SurfaceBrowser::fetchSubItems(PageData& data)
    {
        const Target target = resolve(data);
        if (target.isRoot())
        {
            for (const std::unique_ptr<ShownProject>& shown : m_projects)
                addSubItem(data, shown->segment);
            data.fetchState = FetchState::Fetched;
            return;
        }
        if (target.isGone() || target.isOwnPage() || target.searching || target.list)
            return;
        const ShownProject& project = *target.project;
        const auto addFolderItems = [this, &data, &project](const std::wstring_view folder,
            const ContentsFolder* contents) {
            for (const std::wstring& name : subfolderNames(project, folder))
                addSubItem(data, name);
            if (contents)
            {
                for (const ContentsModule& module : contents->modules)
                    addSubItem(data, segmentOf(module));
            }
        };
        const auto addItems = [this, &data, &target, &addFolderItems](const SidebarItems& items) {
            for (const SidebarItem& item : items)
            {
                if (hasOwnPage(item))
                    addSubItem(data, item.name);
                else if (item.kind == SidebarKind::AllTheApis)
                    addFolderItems({}, target.contents);
            }
        };
        if (target.isHome())
        {
            addItems(project.open.project.sidebar);
        }
        else if (target.isItem())
        {
            if (target.item->kind == SidebarKind::Category)
                addItems(target.item->items);
            else if (target.item->kind == SidebarKind::AllTheApis)
                addFolderItems({}, target.contents);
        }
        else if (target.isFolder())
        {
            addFolderItems(target.folder, target.contents);
        }
        else if (!target.type)
        {
            for (const Type* type : target.module->types)
                addSubItem(data, type->qualifiedName);
            for (const std::wstring_view name : exportNames(*target.module))
                addSubItem(data, name);
        }
        else if (target.method.empty())
        {
            for (const std::wstring_view name : methodNames(*target.type))
                addSubItem(data, name);
        }
        data.fetchState = FetchState::Fetched;
    }

    // **A page is built for one page data**, so a tab that has moved to another needs a new page
    // even where the kind of page is the same. The tab's tree is shown and follows the tab wherever
    // it has gone, and the project it stands in is told when it is another than before. A search
    // page puts its words back in the box, for every page to band from then on - unless the box
    // holds them already, spaced as typed.
    void SurfaceBrowser::showPage(BrowserTab& tab)
    {
        PageData& data = *tab.pageData();
        const Target target = resolve(data);
        data.title = titleOf(data, target);

        BrowserPage* page = static_cast<BrowserPage*>(tab.page());
        // **The page replaced goes after its successor shows**, so the page control carries a focus
        // held inside it over to the new page as it switches - see Item-Containers. The tab stands
        // on the new page by then, off the one that goes, as the browser wants it.
        BrowserPage* replacedPage = page && &page->pageData() != &data ? page : nullptr;
        if (replacedPage)
            page = nullptr;
        if (!page)
        {
            if (target.ownPage == OwnPage::Sidebar)
            {
                OpenProject& open = target.project->open;
                SidebarPage& sidebarPage = tab.createPage<SidebarPage>(
                    open.project.name,
                    open.project.sidebar,
                    MinSize{ k_leastPageWidth, 0.0f });
                sidebarPage.head().write(iconOf(target), data.title);
                connectSidebarPage(sidebarPage, *target.project);
                page = &sidebarPage;
            }
            else if (target.isOwnPage())
            {
                ProjectPage& projectPage = tab.createPage<ProjectPage>(
                    MinSize{ k_leastPageWidth, 0.0f });
                projectPage.head().write(iconOf(target), data.title);
                if (m_projectPageBuilder)
                    m_projectPageBuilder(projectPage.options(), target.project->open);
                page = &projectPage;
            }
            else
            {
                SurfacePage& surfacePage = tab.createPage<SurfacePage>(
                    MinSize{ k_leastPageWidth, 0.0f });
                if (target.project)
                    surfacePage.view().setWriter(*target.project);
                fill(surfacePage, target, data);
                page = &surfacePage;
            }
            tab.setPage(page);
            // The page is what the icon comes from once there is one, and the tab last asked
            // before it existed.
            tab.updateIconMode();
            page->show();
        }
        if (replacedPage)
            replacedPage->deleteSelf();

        TabTree& tabTree = treeOf(tab);
        m_trees.setCurrentItem(tabTree.box);
        showTreeWidth(tab);
        followPage(*tabTree.tree, target);

        const OpenProject* shown = target.project ? &target.project->open : nullptr;
        if (shown != m_shownProject)
        {
            m_shownProject = shown;
            ProjectShownEvent event{ shown };
            emitEvent(event);
            writeRescanTooltip();
        }
        if (target.searching && trimmed(m_search.searchText()) != target.search)
            m_search.setSearchText(target.search);
        writeFound();
    }

    // A search's or a list's page stands for the folder it is of, and for the item or the home
    // where it is of the whole project.
    void SurfaceBrowser::followPage(SidebarTree& tree, const Target& target)
    {
        if (!target.project)
        {
            tree.setCurrentItem(nullptr);
            return;
        }
        const ProjectId id = target.project->id;
        const bool standsForFolder = target.searching || target.list;
        if (target.isHome() || target.isOwnPage() || target.isGone())
            tree.followHome(id);
        else if (standsForFolder && target.folder.empty() && target.itemPath.empty())
            tree.followHome(id);
        else if (standsForFolder && target.folder.empty())
            tree.follow(id, target.itemPath, {}, nullptr, nullptr);
        else
            tree.follow(id, target.itemPath, target.folder, target.module, target.type);
    }

    // The editor's say goes to whoever owns the project as a browser event, answered before the
    // editor goes on to read the items back.
    void SurfaceBrowser::connectSidebarPage(SidebarPage& page, ShownProject& shown)
    {
        SidebarEditor& editor = page.editor();
        editor.addCommands(page.head().titleCommandBar());
        OpenProject* open = &shown.open;
        editor.onEdit([this, open](SidebarEditEvent& event) {
            SidebarEditedEvent edited{ *open, std::move(event.items),
                std::move(event.renamedItem) };
            emitEvent(edited);
        });
    }

    // **Asked as a tab's page goes with the tab**, which is the one time it is: the nodes the tree
    // has open were written into the tab's file as they opened, and the file goes too.
    void SurfaceBrowser::saveViewState(BrowserTab& tab)
    {
        const TabTrees::iterator found = std::ranges::find_if(m_tabTrees,
            [&tab](const TabTree& entry) {
                return entry.tab == &tab;
            });
        if (found == m_tabTrees.end())
            return;
        found->box->deleteSelf();
        m_tabTrees.erase(found);
    }

    IconSize SurfaceBrowser::pageIconSize(PageData& data)
    {
        return iconOf(resolve(data)).has_value() ? k_pageIconSize : IconSize{ 0.0f };
    }

    void SurfaceBrowser::drawPageIcon(PageData& data, DrawIconEvent& event)
    {
        if (const std::optional<RowIcon> icon = iconOf(resolve(data)))
            drawRowIcon(event, *icon);
    }

    IconSize SurfaceBrowser::tabIconSize(BrowserTab& tab)
    {
        if (!tab.pageData())
            return IconSize{ 0.0f };
        return pageIconSize(*tab.pageData());
    }

    void SurfaceBrowser::drawTabIcon(BrowserTab& tab, DrawIconEvent& event)
    {
        if (tab.pageData())
            drawPageIcon(*tab.pageData(), event);
    }

    // The project is taken by its segment, its sidebar's items as far as the segments after it
    // name items down from the top - a category's items after it - then, where the items reach the
    // folders, the folders as far as the segments spell folders its surface has, and what follows
    // is a search's segment, or a module of the last folder and what stands in it, so a module's
    // name under the wrong folder resolves to nothing, as a path no project carries does.
    SurfaceBrowser::Target SurfaceBrowser::resolve(const PageData& data) const
    {
        const std::vector<std::wstring_view> segments = segmentsOf(data);
        Target result{ .depth = segments.size() };
        if (segments.empty())
            return result;
        if (segments.size() == 1 && segments.front().starts_with(k_searchPrefix))
        {
            result.searching = true;
            result.search = unescapedQuery(segments.front().substr(k_searchPrefix.size()));
            return result;
        }
        ShownProject* project = projectOf(segments.front());
        if (!project)
            return result;
        result.project = project;
        if (segments.size() == 2 && segments[1] == k_optionsSegment)
        {
            result.ownPage = OwnPage::Options;
            return result;
        }
        if (segments.size() == 2 && segments[1] == k_sidebarSegment)
        {
            result.ownPage = OwnPage::Sidebar;
            return result;
        }

        std::size_t next = 1;
        const SidebarItems* level = &project->open.project.sidebar;
        while (next < segments.size())
        {
            const SidebarItem* item = itemNamed(*level, segments[next]);
            if (!item)
                break;
            result.item = item;
            result.itemPath = joinFolder(result.itemPath, item->name);
            ++next;
            if (item->kind != SidebarKind::Category)
                break;
            level = &item->items;
        }
        result.itemDepth = next - 1;
        if (!result.holdsFolders())
            return result;

        const std::size_t folderStart = next;
        while (next < segments.size())
        {
            const std::wstring candidate = joinFolder(result.folder, segments[next]);
            if (!project->folders.contains(candidate))
                break;
            result.folder = candidate;
            ++next;
        }
        result.folderDepth = next - folderStart;
        if (next + 1 == segments.size() && segments[next].starts_with(k_searchPrefix))
        {
            result.searching = true;
            result.search = unescapedQuery(segments[next].substr(k_searchPrefix.size()));
            return result;
        }
        if (next + 1 == segments.size())
            result.list = listKindOf(segments[next]);
        const Folders::const_iterator folder = project->folders.find(result.folder);
        if (folder != project->folders.end())
            result.contents = folder->second;
        if (next == segments.size() || !result.contents || result.list)
            return result;

        // **A module is one of the folder's own**, by its segment - a header's file name - so a
        // namesake in another folder is never taken for it, and a type is the module's own.
        const std::wstring_view moduleSegment = segments[next];
        const ContentsModules::const_iterator module = std::ranges::find_if(
            result.contents->modules, [moduleSegment](const ContentsModule& each) {
                return segmentOf(each) == moduleSegment;
            });
        if (module == result.contents->modules.end())
            return result;
        result.module = &*module;
        if (++next == segments.size())
            return result;

        const std::wstring_view typeSegment = segments[next];
        const TypeList::const_iterator type = std::ranges::find_if(result.module->types,
            [typeSegment](const Type* each) {
                return each->qualifiedName == typeSegment;
            });
        if (type == result.module->types.end())
        {
            if (exports(*result.module, typeSegment))
                result.exportName = typeSegment;
            return result;
        }
        result.type = *type;
        if (++next == segments.size())
            return result;

        if (hasMethod(*result.type, segments[next]))
            result.method = segments[next];
        return result;
    }

    SurfaceBrowser::ShownProject* SurfaceBrowser::projectOf(const std::wstring_view segment) const
    {
        for (const std::unique_ptr<ShownProject>& shown : m_projects)
        {
            if (shown->segment == segment)
                return shown.get();
        }
        return nullptr;
    }

    SurfaceBrowser::ShownProject* SurfaceBrowser::projectOf(const ProjectId id) const
    {
        for (const std::unique_ptr<ShownProject>& shown : m_projects)
        {
            if (shown->id == id)
                return shown.get();
        }
        return nullptr;
    }

    SurfaceBrowser::ShownProject* SurfaceBrowser::projectOf(const OpenProject& open) const
    {
        for (const std::unique_ptr<ShownProject>& shown : m_projects)
        {
            if (&shown->open == &open)
                return shown.get();
        }
        return nullptr;
    }

    // A slash would split the segment in two. A project whose own segment is asked for again
    // keeps it where its name still gives it, so a project is never renumbered against itself.
    std::wstring SurfaceBrowser::segmentFor(const std::wstring_view name,
        const ShownProject* self) const
    {
        std::wstring base{ name };
        std::ranges::replace(base, ConfigNames::PathSeparator, k_segmentSlash);
        if (base.empty())
            base = k_unnamedSegment;
        std::wstring result = base;
        for (std::size_t number = 2; ; ++number)
        {
            const bool taken = std::ranges::any_of(m_projects,
                [self, &result](const std::unique_ptr<ShownProject>& shown) {
                    return shown.get() != self && shown->segment == result;
                });
            if (!taken)
                return result;
            result = base + L" " + std::to_wstring(number);
        }
    }

    void SurfaceBrowser::openPicked(const TreePickEvent& event)
    {
        const ShownProject* project = projectOf(event.project);
        if (!project)
            return;
        std::wstring path;
        switch (event.kind)
        {
            case RowKind::Home:
                path = homePath(*project);
                break;
            case RowKind::Item:
                path = itemPathOf(*project, event.item);
                break;
            case RowKind::Contents:
                path = pathUnder(*project, event.item, event.folder, event.module, event.type);
                break;
        }
        if (event.tab == PickTab::New)
            addTab(Url{ path }, SelectTab::No);
        else
            goTo(Url{ path });
    }

    // The move is done once goTo returns, unless the page shown refused to be left.
    void SurfaceBrowser::editSidebar(const TreeEditSidebarEvent& event)
    {
        const ShownProject* project = projectOf(event.project);
        if (!project)
            return;
        goTo(Url{ pathOf(*project, OwnPage::Sidebar) });
        BrowserPage* page = currentPage();
        if (!page)
            return;
        const Target target = resolve(page->pageData());
        if (target.project == project && target.ownPage == OwnPage::Sidebar)
            static_cast<SidebarPage*>(page)->editor().select(event.item);
    }

    void SurfaceBrowser::openProjectOptions(const TreeProjectOptionsEvent& event)
    {
        if (const ShownProject* project = projectOf(event.project))
            goTo(Url{ pathOf(*project, OwnPage::Options) });
    }

    // The tree stands apart from the page a pick's move takes down, so the move needs no wait.
    SurfaceBrowser::TabTree& SurfaceBrowser::treeOf(const BrowserTab& tab)
    {
        for (TabTree& entry : m_tabTrees)
        {
            if (entry.tab == &tab)
                return entry;
        }
        ScrollBox& box = m_trees.add<ScrollBox>(
            ScrollBars::Vertical,
            UiElement::Section
        );
        SidebarTree& tree = box.createBody<SidebarTree>(Padding{ 4.0f });
        m_tabTrees.push_back({ .tab = &tab, .box = &box, .tree = &tree });
        const std::size_t index = m_tabTrees.size() - 1;
        tree.onPick([this](TreePickEvent& event) {
            openPicked(event);
        });
        tree.onEditSidebar([this](TreeEditSidebarEvent& event) {
            editSidebar(event);
        });
        tree.onProjectOptions([this](TreeProjectOptionsEvent& event) {
            openProjectOptions(event);
        });
        const BrowserTab* owner = &tab;
        tree.onToggle([this, owner](TreeToggleEvent& event) {
            for (const TabTree& entry : m_tabTrees)
            {
                if (entry.tab == owner)
                    storeTreeState(entry, event.project);
            }
        });
        for (const std::unique_ptr<ShownProject>& shown : m_projects)
            addToTree(m_tabTrees[index], *shown);
        return m_tabTrees[index];
    }

    // A project the tab's file says nothing of comes in closed.
    void SurfaceBrowser::addToTree(const TabTree& entry, const ShownProject& shown)
    {
        entry.tree->addProject(shown.id, shown.open.project.name, shown.open.project.sidebar,
            shown.contentsTree, shown.open.styles);
        const Dom::Section& config = settings().tabConfig(entry.tab->id());
        const TreeEntries& states = (config / k_treeNodeName).as<TreeEntries>();
        const std::wstring folder = shown.open.project.folder.wstring();
        for (const Dom::Section& state : states)
        {
            if ((state / TreeKeys::Project).get<std::wstring>() != folder)
                continue;
            OpenRows open{ .home = (state / TreeKeys::Home).get<bool>() };
            for (const std::wstring& name : (state / TreeKeys::Items).as<NodeNames>().get())
                open.items.push_back(name);
            for (const std::wstring& name : (state / TreeKeys::Folders).as<NodeNames>().get())
                open.folders.push_back(name);
            for (const std::wstring& name : (state / TreeKeys::Modules).as<NodeNames>().get())
                open.modules.push_back(name);
            entry.tree->restoreRows(shown.id, open);
            return;
        }
    }

    // Kept by the project's folder, which a rename leaves where it was, so a project opened again
    // comes back as the tab left it.
    void SurfaceBrowser::storeTreeState(const TabTree& entry, const ProjectId id)
    {
        const ShownProject* shown = projectOf(id);
        if (!shown)
            return;
        const OpenRows open = entry.tree->openRows(id);
        const std::wstring folder = shown->open.project.folder.wstring();
        Dom::Section& config = settings().tabConfig(entry.tab->id());
        TreeEntries& states = (config / k_treeNodeName).as<TreeEntries>();
        Dom::Section* found = states.childWhere(TreeKeys::Project, folder);
        Dom::Section& state = found ? *found : states.add();
        (state / TreeKeys::Project).set(folder);
        (state / TreeKeys::Home).set(open.home);
        NodeNames& items = (state / TreeKeys::Items).as<NodeNames>();
        items.clear();
        for (const std::wstring& name : open.items)
            items.add().set(name);
        NodeNames& folders = (state / TreeKeys::Folders).as<NodeNames>();
        folders.clear();
        for (const std::wstring& name : open.folders)
            folders.add().set(name);
        NodeNames& modules = (state / TreeKeys::Modules).as<NodeNames>();
        modules.clear();
        for (const std::wstring& name : open.modules)
            modules.add().set(name);
    }

    void SurfaceBrowser::showTreeWidth(const BrowserTab& tab)
    {
        const float width = (settings().tabConfig(tab.id()) / k_treeWidthName).get<float>();
        if (width > 0.0f)
            setBarExtent(PanelSlot::Left, width);
        else
            resetBarExtent(PanelSlot::Left);
    }

    void SurfaceBrowser::storeTreeWidth(const float width)
    {
        const BrowserPage* page = currentPage();
        if (!page)
            return;
        (settings().tabConfig(page->tabId()) / k_treeWidthName).set(width);
    }

    Dom::Dt::Section SurfaceBrowser::createTabConfigSchema()
    {
        return Dom::Dt::Section{
            Dom::Dt::Value{ k_treeWidthName, 0.0f },
            Dom::Dt::Sequence{
                k_treeNodeName,
                Dom::Dt::Section{
                    Dom::Dt::Value{ TreeKeys::Project, std::wstring{} },
                    Dom::Dt::Value{ TreeKeys::Home, false },
                    Dom::Dt::Sequence{ TreeKeys::Items, std::wstring{} },
                    Dom::Dt::Sequence{ TreeKeys::Folders, std::wstring{} },
                    Dom::Dt::Sequence{ TreeKeys::Modules, std::wstring{} }
                }
            }
        };
    }

    std::wstring SurfaceBrowser::homePath(const ShownProject& project)
    {
        std::wstring result;
        result.append(1, ConfigNames::PathSeparator).append(project.segment);
        return result;
    }

    std::wstring SurfaceBrowser::pathOf(const ShownProject& project, const OwnPage ownPage)
    {
        const std::wstring_view segment = ownPage == OwnPage::Sidebar
            ? k_sidebarSegment
            : k_optionsSegment;
        std::wstring result = homePath(project);
        result.append(1, ConfigNames::PathSeparator).append(segment);
        return result;
    }

    // An item's path spells its names with the url's own separator, as a folder's does.
    std::wstring SurfaceBrowser::itemPathOf(const ShownProject& project,
        const std::wstring_view item)
    {
        std::wstring result = homePath(project);
        if (!item.empty())
            result.append(1, ConfigNames::PathSeparator).append(item);
        return result;
    }

    std::wstring SurfaceBrowser::pathOf(const ShownProject& project,
        const std::wstring_view folder, const ContentsModule* module, const Type* type,
        const std::wstring_view member)
    {
        return pathUnder(project, project.apisPath, folder, module, type, member);
    }

    // A folder's path spells its folders with the url's own separator.
    std::wstring SurfaceBrowser::pathUnder(const ShownProject& project,
        const std::wstring_view item, const std::wstring_view folder,
        const ContentsModule* module, const Type* type, const std::wstring_view member)
    {
        std::wstring result = itemPathOf(project, item);
        if (!folder.empty())
            result.append(1, ConfigNames::PathSeparator).append(folder);
        if (!module)
            return result;
        result.append(1, ConfigNames::PathSeparator).append(segmentOf(*module));
        if (type)
            result.append(1, ConfigNames::PathSeparator).append(type->qualifiedName);
        if (!member.empty())
            result.append(1, ConfigNames::PathSeparator).append(member);
        return result;
    }

    // The folders directly under one are read off the path of every folder with modules, in
    // the order the folders read, each once.
    std::vector<std::wstring> SurfaceBrowser::subfolderNames(const ShownProject& project,
        const std::wstring_view folder)
    {
        std::vector<std::wstring> result;
        for (const ContentsFolder& contents : project.contents)
        {
            std::wstring_view rest = contents.path;
            if (!folder.empty())
            {
                const bool under = rest.starts_with(folder) && rest.size() > folder.size()
                    && rest[folder.size()] == ConfigNames::PathSeparator;
                if (!under)
                    continue;
                rest.remove_prefix(folder.size() + 1);
            }
            if (rest.empty())
                continue;
            const std::wstring name{ rest.substr(0, rest.find(ConfigNames::PathSeparator)) };
            if (std::ranges::find(result, name) == result.end())
                result.push_back(name);
        }
        return result;
    }

    // A page no project carries is titled off its own segment still, so a crumb or a history
    // line names what was there.
    std::wstring SurfaceBrowser::titleOf(const PageData& data, const Target& target) const
    {
        if (target.isRoot())
            return appContext().appName().plainText();
        if (target.searching)
            return searchTitle(target.search, searchPlaceOf(target));
        if (!target.project)
            return data.name;
        if (target.isHome())
            return target.project->open.project.name;
        if (target.ownPage == OwnPage::Options)
            return std::wstring{ k_optionsTitle };
        if (target.ownPage == OwnPage::Sidebar)
            return std::wstring{ k_sidebarTitle };
        if (target.list)
            return std::wstring{ listTitle(*target.list) };
        if (target.depth <= target.itemDepth + 1)
            return data.name;
        const std::size_t folders = target.itemDepth + target.folderDepth + 1;
        if (target.depth <= folders)
            return folderNameOf(data.name);
        if (target.module && target.depth == folders + 1)
            return target.module->shownName;
        if (target.type && target.depth == folders + 2)
            return target.type->name;
        return data.name;
    }

    std::optional<RowIcon> SurfaceBrowser::iconOf(const Target& target)
    {
        if (target.isRoot())
            return RowIcon::Home;
        if (target.searching)
            return RowIcon::Search;
        if (!target.project || target.isGone() || target.list || !target.method.empty()
            || !target.exportName.empty())
        {
            return std::nullopt;
        }
        if (target.ownPage == OwnPage::Options)
            return RowIcon::Options;
        if (target.ownPage == OwnPage::Sidebar)
            return RowIcon::Sidebar;
        if (target.isHome())
            return RowIcon::Project;
        if (target.isItem())
            return rowIconOf(target.item->kind);
        if (target.type)
            return rowIconOf(*target.type);
        if (target.module)
            return RowIcon::Module;
        return RowIcon::Folder;
    }

    std::optional<Page> SurfaceBrowser::pageOf(const Target& target) const
    {
        if (target.isRoot())
            return rootPage();
        if (target.searching)
        {
            if (m_projects.empty())
                return rootPage();
            return searchPageOf(target);
        }
        if (target.isGone() || target.isOwnPage())
            return std::nullopt;
        const ShownProject& project = *target.project;
        OpenProject& open = project.open;
        if (target.list)
        {
            return listPage(open.surface, project.contents, target.folder, *target.list,
                open.project.name);
        }
        if (target.isHome())
            return homePageOf(project);
        if (target.isItem())
        {
            switch (target.item->kind)
            {
                case SidebarKind::Category:
                    return itemsPageOf(project, target.item, target.itemPath);
                case SidebarKind::AllTheApis:
                    return apisPageOf(project, *target.item);
                case SidebarKind::Content:
                case SidebarKind::Divider:
                    return std::nullopt;
            }
        }
        const PathRoots roots = {
            .project = open.project.name,
            .folders = open.project.sourceRoots()
        };
        if (target.isFolder())
            return folderPage(open.surface, open.notes, project.contents, target.folder, roots);
        if (!target.exportName.empty())
        {
            return exportPage(open.surface, open.notes, *target.contents, *target.module,
                target.exportName, roots);
        }
        if (!target.type)
            return modulePage(open.surface, open.notes, *target.contents, *target.module, roots);
        if (target.method.empty())
            return typePage(open.surface, open.notes, *target.type, roots);
        return methodPage(open.surface, open.notes, *target.type, target.method, roots);
    }

    Page SurfaceBrowser::homePageOf(const ShownProject& project)
    {
        Page page = itemsPageOf(project, nullptr, {});
        page.titleCommands.push_back({
            .text = std::wstring{ k_optionsCaption },
            .link = Url::Build(k_pageLinkScheme, pathOf(project, OwnPage::Options)).str(),
            .pageKind = PageKind::Options
        });
        page.titleCommands.push_back({
            .text = std::wstring{ k_sidebarCaption },
            .link = Url::Build(k_pageLinkScheme, pathOf(project, OwnPage::Sidebar)).str(),
            .pageKind = PageKind::Sidebar
        });
        page.commands.push_back(closeCommand(project, std::wstring{ k_closeProjectCaption }));
        return page;
    }

    // **A divider parts the list into tables**, each standing on the page bare; a row wears the
    // mark of its item's kind and links to the item's page by path. An All the APIs item without
    // a subgroup puts what its page would say in its place.
    Page SurfaceBrowser::itemsPageOf(const ShownProject& project, const SidebarItem* category,
        const std::wstring_view itemPath)
    {
        const SidebarItems& items = category ? category->items : project.open.project.sidebar;
        Page page;
        page.surface = &project.open.surface;
        if (category)
        {
            page.kind = PageKind::Category;
            page.title = category->name;
            page.badges.push_back({ .text = std::wstring{ k_categoryWord },
                .style = RunStyle::Muted });
        }
        else
        {
            page.kind = PageKind::Project;
            page.title = project.open.project.name;
            page.badges.push_back({ .text = std::wstring{ k_projectWord },
                .style = RunStyle::Muted });
        }
        TableRows rows;
        const auto addTable = [&page, &rows]() {
            if (rows.empty())
                return;
            Section section;
            section.kind = SectionKind::Table;
            section.table.columns = { TableColumn{ .name = L"Item", .fills = true } };
            section.table.header = false;
            section.table.groups.push_back({ .rows = std::move(rows) });
            page.sections.push_back(std::move(section));
            rows = {};
        };
        for (const SidebarItem& item : items)
        {
            if (item.kind == SidebarKind::Divider)
            {
                addTable();
                continue;
            }
            if (!hasOwnPage(item))
            {
                addTable();
                addApisContents(page, project);
                continue;
            }
            std::optional<PageKind> kind;
            switch (item.kind)
            {
                case SidebarKind::Category:
                    kind = PageKind::Category;
                    break;
                case SidebarKind::AllTheApis:
                    kind = PageKind::AllTheApis;
                    break;
                case SidebarKind::Content:
                    kind = PageKind::Content;
                    break;
                case SidebarKind::Divider:
                    break;
            }
            const Url link = Url::Build(k_pageLinkScheme,
                itemPathOf(project, joinFolder(itemPath, item.name)));
            rows.push_back({
                .cells = { { Run{ .text = item.name, .link = link.str() } } },
                .pageKind = kind
            });
        }
        addTable();
        return page;
    }

    Page SurfaceBrowser::apisPageOf(const ShownProject& project, const SidebarItem& item)
    {
        OpenProject& open = project.open;
        Page page = homePage(open.surface, open.notes, project.contents, item.name);
        page.kind = PageKind::AllTheApis;
        page.badges.clear();
        if (project.contents.empty())
            explainEmpty(page, open.project);
        return page;
    }

    // The holdings and the words for a project with nothing to document go to the head, the
    // folders and the root's modules where the page stands so far.
    void SurfaceBrowser::addApisContents(Page& page, const ShownProject& project)
    {
        OpenProject& open = project.open;
        Page apis = homePage(open.surface, open.notes, project.contents, {});
        if (project.contents.empty())
            explainEmpty(apis, open.project);
        if (page.lead.empty())
            page.lead = std::move(apis.lead);
        for (Fact& fact : apis.facts)
            page.facts.push_back(std::move(fact));
        for (Section& section : apis.sections)
            page.sections.push_back(std::move(section));
        if (!page.footnoteHome.has_value())
            page.footnoteHome = std::move(apis.footnoteHome);
    }

    // **Create and Open are marked as the application menu marks the same commands**, and the
    // lead says why the projects are missing while none is open.
    Page SurfaceBrowser::rootPage() const
    {
        Page page;
        page.kind = PageKind::Projects;
        page.title = appContext().appName().plainText();
        page.titleCommands.push_back({
            .text = std::wstring{ k_createCaption },
            .tooltip = std::wstring{ k_createTooltip },
            .target = std::wstring{ RootTargets::Create },
            .mark = CommandMark::NewProject,
            .opensWindow = true
        });
        page.titleCommands.push_back({
            .text = std::wstring{ k_openCaption },
            .tooltip = std::wstring{ k_openTooltip },
            .target = std::wstring{ RootTargets::Open },
            .mark = CommandMark::Open,
            .opensWindow = true
        });
        if (m_projects.empty())
            page.lead = { Run{ .text = std::wstring{ k_noProjectLead } } };
        else
            page.sections.push_back(projectsSection());
        if (!m_recent.empty())
            page.sections.push_back(recentSection());
        return page;
    }

    // Each project links to its home by path, beside the folder it reads, and closes from its row.
    Section SurfaceBrowser::projectsSection() const
    {
        TableGroup projects;
        for (const std::unique_ptr<ShownProject>& shown : m_projects)
        {
            TableRow row;
            row.pageKind = PageKind::Project;
            row.cells.push_back({
                Run{
                    .text = shown->open.project.name,
                    .link = Url::Build(k_pageLinkScheme, homePath(*shown)).str()
                }
            });
            row.cells.push_back(folderRuns(appContext(), shown->open.project.folder));
            row.command = closeCommand(*shown, std::wstring{ k_closeCaption });
            projects.rows.push_back(std::move(row));
        }
        Section section = projectsTable(k_projectsHeading, std::move(projects));
        section.table.rearrangeable = true;
        return section;
    }

    // A project opened before is linked by its folder, which followLink opens it from.
    Section SurfaceBrowser::recentSection() const
    {
        TableGroup projects;
        for (const RecentProject& project : m_recent)
        {
            TableRow row;
            row.pageKind = PageKind::Project;
            row.cells.push_back({
                Run{
                    .text = project.name,
                    .link = std::wstring{ RootTargets::Recent } + project.folder.wstring()
                }
            });
            row.cells.push_back(folderRuns(appContext(), project.folder));
            projects.rows.push_back(std::move(row));
        }
        return projectsTable(k_recentHeading, std::move(projects));
    }

    // The command is about the project's home path, which answerCommand reads the project off.
    Command SurfaceBrowser::closeCommand(const ShownProject& project, std::wstring text)
    {
        return {
            .text = std::move(text),
            .tooltip = std::wstring{ k_closeTooltip },
            .target = homePath(project)
        };
    }

    void SurfaceBrowser::fill(SurfacePage& page, const Target& target, const PageData& data) const
    {
        PageView& view = page.view();
        if (target.isRoot() || (target.searching && m_projects.empty()))
        {
            view.show(rootPage(), StyleSheet::application());
            return;
        }
        if (target.searching)
        {
            view.show(searchPageOf(target), stylesOf(target));
            return;
        }
        if (target.isGone())
        {
            view.showText(goneWords(data));
            return;
        }
        if (target.isItem() && target.item->kind == SidebarKind::Content)
        {
            const std::vector<std::wstring_view> segments = segmentsOf(data);
            SidebarNames names{ segments.begin() + 1, segments.end() };
            for (const std::wstring& name : names)
            {
                const std::wstring refusal = refusalOf(name, {}, nullptr);
                if (!refusal.empty())
                {
                    view.showText(Text{ L"Could not open the article. ", refusal });
                    return;
                }
            }
            view.showArticle(Articles::pathOf(target.project->open.project, names), stylesOf(target));
            return;
        }
        if (std::optional<Page> built = pageOf(target))
            view.show(std::move(*built), stylesOf(target));
    }

    // The page datas standing are the ones restored from the settings and the ones walked since;
    // their titles were worked out against whatever projects stood then, and their lists are
    // those projects'. So were the tabs' icons, which a tab asks for again only when its page is
    // shown; a tab standing on a restored page is asked here, so it wears its mark before it is
    // selected. Rescan's tooltip names those projects, and is put right with them.
    void SurfaceBrowser::refreshPageTree()
    {
        refreshPageData(homePageData());
        for (BrowserTab& tab : tabs())
            tab.updateIconMode();
        writeRescanTooltip();
    }

    void SurfaceBrowser::refreshPageData(PageData& data)
    {
        data.title.clear();
        data.fetchState = FetchState::Unfetched;
        initPageData(data);
        for (const PageDataPtr& item : data.items)
            refreshPageData(*item);
    }

    // The root's search reads every project, as the root lists them.
    bool SurfaceBrowser::reaches(const Target& target, const ShownProject* project)
    {
        if (target.isRoot() || (target.searching && !target.project))
            return true;
        return project && target.project == project;
    }

    const BrowserPage* SurfaceBrowser::selectedOwnPage(const ShownProject& shown)
    {
        for (BrowserTab& tab : tabs())
        {
            if (!tab.selected() || !tab.page())
                continue;
            const BrowserPage& page = static_cast<const BrowserPage&>(*tab.page());
            const Target target = resolve(page.pageData());
            if (target.project == &shown && target.isOwnPage())
                return &page;
        }
        return nullptr;
    }

    // The selected tab's page is built again where it stands; any other tab's page is built
    // when the tab is selected.
    //
    // **A page a project reaches was built since the project was added** - adding one drops every
    // page on its paths - so the target a standing page resolves to says which kind of page it is.
    void SurfaceBrowser::rebuildPages(const ShownProject* project, const BrowserPage* keep)
    {
        for (BrowserTab& tab : tabs())
        {
            const BrowserPage* page = static_cast<const BrowserPage*>(tab.page());
            if (!page || page == keep || !reaches(resolve(page->pageData()), project))
                continue;
            rebuildPage(tab);
        }
    }

    // **The edit that asked stands on the selected tab's page**, so that page takes the new words
    // in place - nothing under the edit is deleted - and is built again only once the edit has
    // unwound, where the words changed what the page is made of: a footnote added. Any other
    // tab's page the project reaches goes, and is built when its tab is selected. A page of the
    // project itself takes no words from the files, and stands as it is.
    void SurfaceBrowser::refreshPages(const ShownProject& project,
        std::optional<Reference> show)
    {
        for (BrowserTab& tab : tabs())
        {
            BrowserPage* standing = static_cast<BrowserPage*>(tab.page());
            if (!standing)
                continue;
            const Target target = resolve(standing->pageData());
            if (!reaches(target, &project))
                continue;
            if (!tab.selected())
            {
                rebuildPage(tab);
                continue;
            }
            if (target.isOwnPage() || (target.isItem() && target.item->kind == SidebarKind::Content))
                continue;
            SurfacePage& page = static_cast<SurfacePage&>(*standing);
            std::optional<Page> built = pageOf(target);
            if (built && page.view().refresh(std::move(*built)))
                continue;
            m_rebuildFootnote = std::move(show);
            m_rebuildTimer.start(MilliSeconds{ 0u });
        }
        writeFound();
    }

    // A footnote waiting to be shown is reached the way a click on its mark reaches it, once the
    // page stands again.
    void SurfaceBrowser::rebuildCurrentPage()
    {
        const std::optional<Reference> show = std::exchange(m_rebuildFootnote, std::nullopt);
        BrowserTab* tab = nullptr;
        for (BrowserTab& each : tabs())
        {
            if (each.selected())
                tab = &each;
        }
        if (!tab || !tab->pageData())
            return;
        rebuildPage(*tab);
        if (!show || !tab->page() || resolve(*tab->pageData()).isOwnPage())
            return;
        const SurfacePage& page = static_cast<const SurfacePage&>(*tab->page());
        const std::wstring anchor = page.view().anchorOf(*show);
        if (!anchor.empty())
            goTo(Url{ tab->pageData()->path(), anchor }, HistoryEntry::Replace);
    }

    const StyleSheet& SurfaceBrowser::stylesOf(const Target& target)
    {
        return target.project ? target.project->open.styles : StyleSheet::application();
    }

    Text SurfaceBrowser::goneWords(const PageData& data) const
    {
        const Target target = resolve(data);
        const ShownProject* project = target.project;
        Text text{ stylesOf(target) };
        text << StyledText{ TextStyles::Title, L"No such page" };
        text << k_endLine << k_endLine;
        if (project)
            text << project->open.project.name << L" has no page at this path:";
        else
            text << L"No project open has a page at this path:";
        writePath(text, data.path());
        text << k_endLine << TextIndent{ 0.0f } << k_endLine;
        if (project)
            text << L"The tree may have been scanned again since the page was last open.";
        else
            text << L"The project may have been closed or renamed since the page was last open.";
        return text;
    }

    // The folders read are facts, the first one labeled, so that each path has a row of its own.
    void SurfaceBrowser::explainEmpty(Page& page, const Project& project)
    {
        if (project.sources.empty())
        {
            page.lead = {
                Run{ .text = L"There is nothing to document yet: the project reads no folder of "
                    L"sources. Its options page adds them." }
            };
            return;
        }
        if (project.mode == ScanMode::ClaFiModules)
        {
            page.lead = {
                Run{ .text = L"There is nothing to document: no source in its folders exports a "
                    L"type. A third-party library is read as any C++ and Delphi, which the "
                    L"project's options page sets." }
            };
        }
        else
        {
            page.lead = {
                Run{ .text = L"There is nothing to document: no source in its folders declares a "
                    L"type." }
            };
        }
        std::wstring_view label = L"reads";
        for (const SourceFolder& source : project.sourceFolders())
        {
            page.facts.push_back({
                .label = std::wstring{ label },
                .value = { Run{ .text = source.path.wstring(), .style = RunStyle::Path } },
                .fullValue = source.path.wstring(),
                .folder = source.path
            });
            label = {};
        }
    }

    // Any function of the name, an accessor included: a crumb's line is painted every frame, and
    // the lists a type gives out are the ones that leave the accessors out.
    bool SurfaceBrowser::hasMethod(const Type& type, const std::wstring_view name)
    {
        return std::ranges::any_of(type.functions, [name](const Function& function) {
            return function.name == name;
        });
    }

    bool SurfaceBrowser::exports(const ContentsModule& module, const std::wstring_view name)
    {
        const bool isFunction = std::ranges::any_of(module.functions,
            [name](const FreeFunction* free) {
                return free->function.name == name;
            });
        const bool isConstant = std::ranges::any_of(module.constants,
            [name](const Variable* variable) {
                return variable->field.name == name;
            });
        return isFunction || isConstant;
    }

    bool SurfaceBrowser::hasRow(const Type& type, const std::wstring_view name)
    {
        const bool property = std::ranges::any_of(type.properties,
            [name](const Property& value) {
                return value.name == name;
            });
        const bool event = std::ranges::any_of(type.events, [name](const Event& value) {
            return value.alias == name;
        });
        const bool field = std::ranges::any_of(type.fields, [name](const Field& value) {
            return value.name == name;
        });
        const bool member = std::ranges::any_of(type.members, [name](const EnumMember& value) {
            return value.name == name;
        });
        return property || event || field || member;
    }

    // Read from no page, a name alone names every namesake going by it.
    std::optional<Url> SurfaceBrowser::urlIn(const ShownProject& project,
        const std::wstring_view target) const
    {
        const LinkedPlaces places = placesIn(project, target, Target{});
        if (places.size() != 1)
            return std::nullopt;
        return places.front().url;
    }

    SurfaceBrowser::LinkedPlaces SurfaceBrowser::placesOf(const std::wstring_view target,
        const PageData& from) const
    {
        const std::wstring_view scheme = Url::schemeOf(target);
        if (!scheme.empty() && !target.substr(scheme.size()).starts_with(L"::"))
        {
            std::optional<Url> url = Url::Parse(target);
            if (!url || url->authority() || !url->query().empty()
                || url->scheme() != k_pageLinkScheme
                || !url->path().starts_with(ConfigNames::PathSeparator))
            {
                return {};
            }
            return { { .url = std::move(*url) } };
        }
        const Target page = resolve(from);
        if (!page.project)
            return {};
        return placesIn(*page.project, target, page);
    }

    // **A link spelled by moduleLink and its kin names one page**, and a name alone names every
    // namesake going by it, narrowed by the page it is read from. A member that has no page of its
    // own is a row of its type's page, which the anchor names. A list stands under its folder's
    // path, the root's under the home's.
    SurfaceBrowser::LinkedPlaces SurfaceBrowser::placesIn(const ShownProject& project,
        const std::wstring_view target, const Target& from) const
    {
        if (const std::optional<ListLink> list = readListLink(target))
        {
            const std::wstring folder{ list->folder };
            if (!folder.empty() && !project.folders.contains(folder))
                return {};
            std::wstring path = pathOf(project, folder, nullptr, nullptr);
            path.append(1, ConfigNames::PathSeparator).append(listSegment(list->kind));
            return { { .url = Url{ path } } };
        }
        const auto pageOfTarget = [&project](const Target& named) {
            return Url{ pathOf(project, named.folder, named.module, named.type) };
        };
        const Targets::const_iterator found = project.targets.find(std::wstring{ target });
        if (found != project.targets.end())
            return { { .url = pageOfTarget(found->second), .target = &found->second } };
        LinkedPlaces result;
        const Namesakes::const_iterator named = project.namesakes.find(std::wstring{ target });
        if (named != project.namesakes.end())
        {
            for (const Target* each : narrowed(named->second, from))
                result.push_back({ .url = pageOfTarget(*each), .target = each });
            return result;
        }

        const std::optional<MemberLink> link = readMemberLink(target);
        if (!link.has_value())
            return {};
        const auto memberPage = [&project](const Target& owner,
            const std::wstring_view member) -> std::optional<Url> {
            if (!owner.module)
                return std::nullopt;
            if (owner.type && hasMethod(*owner.type, member))
                return Url{ pathOf(project, owner.folder, owner.module, owner.type, member) };
            if (owner.type && hasRow(*owner.type, member))
                return Url{ pathOf(project, owner.folder, owner.module, owner.type), member };
            if (!owner.type && exports(*owner.module, member))
                return Url{ pathOf(project, owner.folder, owner.module, nullptr, member) };
            return std::nullopt;
        };
        TargetList owners;
        const std::wstring ownerSpelling{ link->type };
        const Targets::const_iterator exact = project.targets.find(ownerSpelling);
        const Namesakes::const_iterator ownerNamesakes = project.namesakes.find(ownerSpelling);
        if (exact != project.targets.end())
            owners.push_back(&exact->second);
        else if (ownerNamesakes != project.namesakes.end())
            owners = narrowed(ownerNamesakes->second, from);
        for (const Target* owner : owners)
        {
            std::optional<Url> url = memberPage(*owner, link->member);
            if (url.has_value())
            {
                result.push_back({
                    .url = std::move(*url),
                    .target = owner,
                    .member = link->member
                });
            }
        }
        return result;
    }

    // **The namesake in the page's own module is the one it means**, and else the one in its
    // folder. A page that stands in no module or folder of its own - a search's, a list's, the
    // root's - means any of them, and so does one with several there.
    SurfaceBrowser::TargetList SurfaceBrowser::narrowed(const std::vector<Target>& namesakes,
        const Target& from)
    {
        TargetList all;
        for (const Target& each : namesakes)
            all.push_back(&each);
        if (all.size() < 2 || !from.project || from.searching || from.list)
            return all;
        TargetList inModule;
        TargetList inFolder;
        for (const Target* each : all)
        {
            if (from.module && each->module == from.module)
                inModule.push_back(each);
            if (each->folder == from.folder)
                inFolder.push_back(each);
        }
        if (inModule.size() == 1)
            return inModule;
        if (inFolder.size() == 1)
            return inFolder;
        return all;
    }

    // **A line per page**: its mark, its name, and its folder muted at the line's end, as a
    // namesake reads apart wherever it is listed. See README#namesakes
    void SurfaceBrowser::showPicks(const PageData& from, const LinkedPlaces& places,
        Control& owner, const SelectTab select)
    {
        const ShownProject* project = resolve(from).project;
        if (!project)
            return;
        Menu menu{ owner };
        for (const LinkedPlace& place : places)
        {
            const Target* target = place.target;
            if (!target || !target->module)
                continue;
            const RowIcon icon = target->type ? rowIconOf(*target->type) : RowIcon::Module;
            Text line;
            line << (target->type ? target->type->name : target->module->shownName);
            if (!place.member.empty())
                line << k_scope << place.member;
            line << FlexSpace{ k_kindGap };
            line << StyledText{
                TextStyles::SubBody,
                ColoredText{ InkGrade::Muted, treePath(project->open.project.name, target->folder) }
            };
            menu.add(
                line,
                MenuItem::OnDrawIcon{ [icon](DrawIconEvent& event) {
                    drawRowIcon(event, icon);
                } },
                MenuItem::OnClick{ [this, &from, url = place.url, select](ClickEvent&) {
                    if (select == SelectTab::No)
                        addTab(url, SelectTab::No);
                    else
                        openLinked(from, url);
                } }
            );
        }
        menu.execute();
    }

    // The menu that asked has gone, and the pages the link names are read again: a surface read
    // in between may name another set.
    void SurfaceBrowser::showPendingPick()
    {
        const std::optional<PendingPick> pick = std::exchange(m_pendingPick, std::nullopt);
        if (!pick.has_value() || !pick->owner)
            return;
        const LinkedPlaces places = placesOf(pick->target, *pick->from);
        if (places.size() > 1)
            showPicks(*pick->from, places, *pick->owner, pick->select);
    }

    SurfaceBrowser::ShownProjects SurfaceBrowser::searchedProjects() const
    {
        ShownProjects result;
        if (m_shownProject)
        {
            if (const ShownProject* shown = projectOf(*m_shownProject))
            {
                result.push_back(shown);
                return result;
            }
        }
        for (const std::unique_ptr<ShownProject>& shown : m_projects)
            result.push_back(shown.get());
        return result;
    }

    std::wstring SurfaceBrowser::searchPath(const ShownProject* project,
        const std::wstring_view folder, const std::wstring_view query)
    {
        std::wstring result = project
            ? pathOf(*project, folder, nullptr, nullptr)
            : std::wstring{};
        result.append(1, ConfigNames::PathSeparator);
        result.append(k_searchPrefix);
        result.append(escapedQuery(query));
        return result;
    }

    SurfaceBrowser::ShownProjects SurfaceBrowser::searchedProjects(const Target& target) const
    {
        ShownProjects result;
        if (target.project)
        {
            result.push_back(target.project);
            return result;
        }
        for (const std::unique_ptr<ShownProject>& shown : m_projects)
            result.push_back(shown.get());
        return result;
    }

    std::wstring SurfaceBrowser::searchTitle(const std::wstring_view typed,
        const std::wstring_view place)
    {
        std::wstring result = L"Search \"";
        result.append(typed);
        result.append(L"\"");
        if (!place.empty())
            result.append(L" in ").append(place);
        return result;
    }

    std::wstring SurfaceBrowser::rootSearchPlace() const
    {
        if (m_projects.size() == 1)
            return m_projects.front()->open.project.name;
        if (m_projects.empty())
            return {};
        return L"all projects";
    }

    // A folder is named as its own crumb is, by its last segment.
    std::wstring SurfaceBrowser::searchPlaceOf(const Target& target) const
    {
        if (!target.project)
            return rootSearchPlace();
        if (!target.folder.empty())
            return folderNameOf(target.folder);
        return target.project->open.project.name;
    }

    // A project's search page links in the project, as its other pages do; the root's by url,
    // which names the project each row stands in.
    Page SurfaceBrowser::searchPageOf(const Target& target) const
    {
        const ShownProjects projects = searchedProjects(target);
        SearchedProjects searched;
        for (const ShownProject* project : projects)
        {
            searched.push_back({
                .name = project->open.project.name,
                .surface = &project->open.surface,
                .notes = &project->open.notes,
                .index = &project->index,
                .folder = target.folder,
                .home = homePath(*project)
            });
        }
        const bool rooted = !target.project;
        const LinkSpeller spell = [this, &projects, rooted](const std::size_t at,
            const std::wstring_view link) {
            if (!rooted)
                return std::wstring{ link };
            const std::optional<Url> url = urlIn(*projects[at], link);
            return url.has_value() ? url->str() : std::wstring{};
        };
        return searchPage(searched, target.search, spell);
    }

    // **Ctrl+F, F3 and Shift+F3 are the search's from anywhere in the window**: the browser
    // stands over every control in it, and an action asks each control from the focused one
    // upwards.
    void SurfaceBrowser::connectSearch()
    {
        m_search.setCountPlace(L"on page");
        m_search.onSearch([this](SearchEvent& event) {
            searchRequested(event);
        });
        onGetActionState([this](GetActionStateEvent& event) {
            if (&event.action == &StdActions::find)
                event.claim({});
            else if (&event.action == &StdActions::findNext
                || &event.action == &StdActions::findPrevious)
            {
                const SurfacePage* page = surfacePage();
                event.claim({ .enabled = page && page->view().found().count() != 0 });
            }
        });
        onActionClick([this](ActionClickEvent& event) {
            if (&event.action == &StdActions::find)
                m_search.startSearch();
            else if (&event.action == &StdActions::findNext)
                stepFound(FindTarget::Next);
            else if (&event.action == &StdActions::findPrevious)
                stepFound(FindTarget::Previous);
        });
    }

    // Enter, the list taken down, steps through the page's matches; the search's own page is
    // opened from its line of the list.
    void SurfaceBrowser::searchRequested(const SearchEvent& event)
    {
        switch (event.request)
        {
            case SearchRequest::Search:
                takeWords();
                return;
            case SearchRequest::Next:
                stepFound(FindTarget::Next);
                return;
            case SearchRequest::Previous:
                stepFound(FindTarget::Previous);
                return;
            case SearchRequest::Pick:
                openListed(event.line, event.modifiers);
                return;
            case SearchRequest::End:
                handBackFocus();
                return;
        }
    }

    // **One box for both searches**: the names of the projects drop under it while it is typed
    // in, and the pages band its words however they came there - typed, or put back by a search
    // page shown.
    void SurfaceBrowser::takeWords()
    {
        // The searcher knows nothing of the pages, so the bands are repainted from here. A page
        // not shown is painted afresh when it is.
        const std::wstring words = searchedWords(m_search.searchText());
        if (m_searcher.setText(words, SearchSplit::Words))
        {
            if (BrowserPage* page = currentPage())
                page->invalidate();
        }
        if (m_search.containsNested(Input::focusHolder()))
            listMatches();
        else
            dropListed();
        writeFound();
    }

    SurfacePage* SurfaceBrowser::surfacePage()
    {
        BrowserPage* page = currentPage();
        if (!page || resolve(page->pageData()).isOwnPage())
            return nullptr;
        return static_cast<SurfacePage*>(page);
    }

    // **The focus goes with the match from the page**, so the keys that follow act where the
    // match stands; in the box it stays, for the next step.
    void SurfaceBrowser::stepFound(const FindTarget target)
    {
        SurfacePage* page = surfacePage();
        if (!page)
            return;
        const bool fromPage = page->containsNested(Input::focusHolder());
        page->view().found().step(target);
        if (fromPage)
            page->view().focusFound();
        writeFound();
    }

    // A page of a project itself counts as a page holding none.
    void SurfaceBrowser::writeFound()
    {
        if (const SurfacePage* page = surfacePage())
        {
            const SearchResult& found = page->view().found();
            m_search.setResult(found.currentIndex(), found.count());
        }
        else
            m_search.setResult(std::nullopt, 0);
        // A presenter keeps the answer it was last given until it is asked again.
        StdActions::findNext.invalidateState();
        StdActions::findPrevious.invalidateState();
    }

    void SurfaceBrowser::openLinked(const PageData& from, const Url& url)
    {
        m_searchOpens.reset();
        if (resolve(from).searching)
            m_searchOpens = url;
        goToLater(url);
    }

    // **Asked of the url the tab arrived at**, so an opening refused, or one that moved nothing,
    // is not taken up by the next page shown.
    void SurfaceBrowser::pageArrived(SurfacePage& page, const Control& opening)
    {
        const std::optional<Url> opened = std::exchange(m_searchOpens, std::nullopt);
        if (opened == page.tab().url())
            page.view().found().stepFrom(opening);
        writeFound();
    }

    // **What was searched for takes the focus first**: the page's current match. A tab not
    // selected keeps its tree and its page, hidden, so a control there is passed over, and a page
    // with nothing to take the focus leaves it in the box.
    void SurfaceBrowser::handBackFocus()
    {
        SurfacePage* page = surfacePage();
        if (page && page->view().focusFound())
            return;
        if (m_focusOrigin && m_focusOrigin->trySetFocus())
            return;
        if (page)
            page->view().focusContent();
    }

    // Read before the walk ends, while the focus is still where it comes from - and only inside the
    // browser, which is told of its controls' deletion.
    void SurfaceBrowser::nestedControlFocusing(FocusEvent& event)
    {
        Control* from = Input::focusHolder();
        if (m_search.containsNested(event.control)
            && containsNested(from)
            && !m_search.containsNested(from))
        {
            m_focusOrigin = from;
        }
        BrowserControl::nestedControlFocusing(event);
    }

    void SurfaceBrowser::nestedControlDeleted(Control* value)
    {
        if (value == m_focusOrigin)
            m_focusOrigin = nullptr;
        if (m_pendingPick.has_value() && value == m_pendingPick->owner)
            m_pendingPick->owner = nullptr;
        BrowserControl::nestedControlDeleted(value);
    }

    // **The searches lead**, a divider under the last, and the names follow. No line is current
    // until the keys go down the list, so Enter steps through the page's matches. The best names of
    // each project searched are merged by how they hold the words, and a line names its project
    // where several are searched.
    void SurfaceBrowser::listMatches()
    {
        m_listed.clear();
        const std::wstring_view typed = trimmed(m_search.searchText());
        if (typed.empty())
        {
            m_search.hideList();
            return;
        }

        // A name found, and the project it was found in.
        struct Found
        {
            NameHit hit;
            const ShownProject* project{ nullptr };
        };

        const ShownProjects projects = searchedProjects();
        std::vector<Found> found;
        for (const ShownProject* project : projects)
        {
            for (const NameHit& hit : project->index.find(typed, k_listedNames))
                found.push_back({ .hit = hit, .project = project });
        }
        std::ranges::stable_sort(found, [](const Found& left, const Found& right) {
            return left.hit.rank < right.hit.rank;
        });
        if (found.size() > k_listedNames)
            found.resize(k_listedNames);

        const bool namesProject = projects.size() > 1;
        DropListLines lines;
        for (const SearchPlace& place : searchPlaces())
        {
            m_listed.push_back({
                .project = nullptr,
                .entry = nullptr,
                .searchPath = searchPath(place.project, place.folder, typed)
            });
            lines.push_back(searchLine(typed, place.name));
        }
        lines.back().dividerBelow = true;
        for (const Found& each : found)
        {
            m_listed.push_back({
                .project = each.project,
                .entry = each.hit.entry,
                .searchPath = {}
            });
            lines.push_back(lineOf(m_listed.back(), each.hit, namesProject));
        }
        m_search.showList(std::move(lines), std::nullopt);
    }

    // **The narrowest place first**: the folder the shown page stands in, its project, then all
    // projects. A place that searches what the one before it does is left out - the home's folder
    // is its project, and one project open is all of them - and the root offers its own search.
    SurfaceBrowser::SearchPlaces SurfaceBrowser::searchPlaces()
    {
        const BrowserPage* page = currentPage();
        const Target target = page ? resolve(page->pageData()) : Target{};
        SearchPlaces result;
        if (target.project)
        {
            if (!target.folder.empty())
            {
                result.push_back({
                    .project = target.project,
                    .folder = target.folder,
                    .name = folderNameOf(target.folder)
                });
            }
            result.push_back({
                .project = target.project,
                .folder = {},
                .name = target.project->open.project.name
            });
        }
        if (!target.project || m_projects.size() > 1)
            result.push_back({ .project = nullptr, .folder = {}, .name = rootSearchPlace() });
        return result;
    }

    // The mark of what the name is - a member's line keeps the room blank - a member's type muted
    // before it, the typed words in the spot and the kind at the line's end, a namesake's folder
    // after it; the tooltip is the declaration's words and where it stands.
    DropListLine SurfaceBrowser::lineOf(const ListedLine& listed, const NameHit& hit,
        const bool namesProject) const
    {
        const NamedEntry& entry = *listed.entry;
        DropListLine line;
        Text& text = line.text;
        if (entry.kind == NameKind::Type)
            text << rowIcon(rowIconOf(*entry.type)) << Space{ k_iconGap };
        else if (entry.kind == NameKind::Folder)
            text << rowIcon(RowIcon::Folder) << Space{ k_iconGap };
        else if (entry.kind == NameKind::Module)
            text << rowIcon(RowIcon::Module) << Space{ k_iconGap };
        else
            text << Space{ Icons::RowIcons::Size + k_iconGap };
        if (entry.type && entry.kind != NameKind::Type)
            text << ColoredText{ InkGrade::Muted, entry.type->name, k_scope };
        const std::wstring_view name = entry.name;
        if (hit.start.has_value() && *hit.start + hit.length <= name.size())
        {
            text << name.substr(0, *hit.start);
            text << ColoredText{ InkWell::spotInk(), name.substr(*hit.start, hit.length) };
            text << name.substr(*hit.start + hit.length);
        }
        else
        {
            text << name;
        }
        Text kind{};
        kind << entry.kindWord;
        // A namesake's folder is written from the project's name, which names the project too.
        const std::wstring_view projectName = listed.project->open.project.name;
        if (entry.namesake)
        {
            const std::wstring_view folder = entry.kind == NameKind::Folder
                ? std::wstring_view{ entry.owner }
                : std::wstring_view{ entry.folder };
            kind << k_separator << treePath(projectName, folder);
        }
        else if (namesProject)
        {
            kind << k_separator << projectName;
        }
        text << FlexSpace{ k_kindGap };
        text << StyledText{ TextStyles::SubBody, ColoredText{ InkGrade::Muted, kind } };

        if (entry.comment && !entry.comment->text.empty())
        {
            writeRuns(line.tooltip, hintRunsOf(listed.project->open.surface, *entry.comment,
                entry.scope));
            line.tooltip << k_endLine;
        }
        std::wstring place = treePath(listed.project->open.project.name, entry.folder);
        if (entry.module && entry.kind != NameKind::Module)
        {
            place += k_sourceJoin;
            place += entry.module->shownName;
        }
        line.tooltip << ColoredText{ InkGrade::Muted, place };
        return line;
    }

    DropListLine SurfaceBrowser::searchLine(const std::wstring_view typed,
        const std::wstring_view place)
    {
        DropListLine line;
        line.text << rowIcon(RowIcon::Search) << Space{ k_iconGap } << searchTitle(typed, place);
        return line;
    }

    void SurfaceBrowser::openListed(const std::size_t line, const KeyModifiers modifiers)
    {
        if (line >= m_listed.size())
            return;
        const ListedLine& listed = m_listed[line];
        if (!listed.entry)
        {
            openSearch(Url{ listed.searchPath }, modifiers);
            return;
        }
        const std::optional<Url> url = urlIn(*listed.project, listed.entry->link);
        if (!url.has_value())
            return;
        if (modifiers.alt)
        {
            addTab(*url, SelectTab::No);
            return;
        }
        m_searchOpens = *url;
        goTo(*url);
    }

    void SurfaceBrowser::openSearch(const Url& url, const KeyModifiers modifiers)
    {
        if (modifiers.alt)
            addTab(url, SelectTab::No);
        else
            goTo(url);
    }

    void SurfaceBrowser::dropListed()
    {
        m_search.hideList();
        m_listed.clear();
    }

    // **F5 is Rescan's from anywhere in the window**, as Ctrl+F is the search's. A scan builds the
    // shown page again, so it waits for the press that asked to unwind.
    void SurfaceBrowser::connectRescan()
    {
        AppActions::get().add(Actions::rescan);
        addNavigationButton(Actions::rescan);
        onGetActionState([this](GetActionStateEvent& event) {
            if (&event.action == &Actions::rescan)
                event.claim({ .enabled = !m_projects.empty() });
        });
        onActionClick([this](ActionClickEvent& event) {
            if (&event.action == &Actions::rescan)
                m_rescanTimer.start(MilliSeconds{ 0u });
        });
        m_rescanTimer.onTick([this](TimerEvent&) {
            rescanShown();
        });
    }

    // **A scan keeps the selected tab's options page standing** - see rebindProject - and the page
    // says when its project was scanned as it was built. No press stands on it by now, so it is
    // built again.
    void SurfaceBrowser::rescanShown()
    {
        for (const ShownProject* project : searchedProjects())
        {
            RescanProjectEvent event{ project->open };
            emitEvent(event);
        }
        const BrowserPage* page = currentPage();
        if (page && resolve(page->pageData()).ownPage == OwnPage::Options)
            rebuildCurrentPage();
    }

    // **The words are kept, not asked for**: an action's tooltip is its own, and this browser is
    // the one place that answers Rescan. They follow the shown tab's project and the projects
    // open, and the action puts the key after them.
    void SurfaceBrowser::writeRescanTooltip()
    {
        const ShownProject* shown = m_shownProject ? projectOf(*m_shownProject) : nullptr;
        const std::wstring place = shown ? shown->open.project.name : rootSearchPlace();
        Actions::rescan.tooltipText() = place.empty()
            ? TooltipText{}
            : TooltipText{ L"Rescan " + place };
    }
}
