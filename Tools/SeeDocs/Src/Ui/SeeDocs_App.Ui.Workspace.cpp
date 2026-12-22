module SeeDocs_App.Ui.Workspace;

import SeeDocs_App.Ui.Browser;
import SeeDocs_App.Ui.NewProject;
import SeeDocs_App.Ui.FileWriter;
import SeeDocs_App.Articles;
import SeeDocs_App.Database;
import SeeDocs_App.Project;
import SeeDocs_App.Scanner;
import SeeDocs_App.ScanCache;
import SeeDocs_App.SidebarEdits;
import SeeDocs_App.Surface;

import ClaFi.Controls.AppButton;
import ClaFi.Controls.MessageDialog;

import ClaFi.App.WindowApplication;
import ClaFi.App.Notices;

import ClaFi.Icons.MessageIcons;
import ClaFi.Core.Foundation;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.DomEngine;
import ClaFi.Core.DomEngine_Document;
import ClaFi.Core.DomEngine_Dt;
// The std::wstring serializer, which is what makes the config's nodes readable as strings.
import ClaFi.Core.Dom_StdSerializers;
import ClaFi.Core.TextEngine.StyleSheet;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Timer;
import ClaFi.Core.System.UiTypes;

import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace SeeDocs_App::Ui
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;

    namespace
    {
        using FoldersNode = Dom::Sequence<std::wstring>;

        constexpr std::wstring_view k_titleSeparator = L" - ";

        // The running program's size and last write, which tell one build of it from another;
        // empty where the platform cannot name the program.
        [[nodiscard]] std::wstring programStamp()
        {
            const std::filesystem::path program{ Platform::executablePath() };
            if (program.empty())
                return {};
            std::error_code sizeError;
            std::error_code timeError;
            const std::uintmax_t size = std::filesystem::file_size(program, sizeError);
            const std::filesystem::file_time_type written =
                std::filesystem::last_write_time(program, timeError);
            if (sizeError || timeError)
                return {};
            const std::int64_t ticks =
                static_cast<std::int64_t>(written.time_since_epoch().count());
            return std::to_wstring(size) + L":" + std::to_wstring(ticks);
        }

        using DatabasePtr = std::shared_ptr<const Database>;

        // Hands the database to the writer, which lets it go once it is written.
        void writeDatabaseLater(FileWriter& writer, const Project& project, DatabasePtr database)
        {
            writer.queueWrite(project.databasePath(), [database](const std::filesystem::path& file) {
                database->saveOrThrow(file);
                return true;
            });
        }

        void writeCacheLater(FileWriter& writer, const Project& project, ScanCache cache)
        {
            const std::shared_ptr<const ScanCache> kept =
                std::make_shared<const ScanCache>(std::move(cache));
            writer.queueWrite(project.scanCachePath(), [kept](const std::filesystem::path& file) {
                return writeScanCache(*kept, file);
            });
        }

        // One spelling for a folder wherever it is compared or stored: absolute, normal, and
        // without a trailing separator.
        [[nodiscard]] std::filesystem::path cleanFolder(const std::filesystem::path& folder)
        {
            std::error_code error;
        std::filesystem::path result = normalizedFolder(folder, error);
        return error ? std::filesystem::path{} : result;
        }

        // Why the project cannot read the folder as a source, the one it replaces aside; empty
        // where it can.
        [[nodiscard]] std::wstring sourceRefusal(const Project& project,
            const std::filesystem::path& folder, const std::wstring_view replaced)
        {
            std::error_code error;
            if (!std::filesystem::is_directory(folder, error))
                return error ? operationError(L"Could not read the source folder.", error)
                    : L"The source must be a folder.";
            const bool known = std::ranges::any_of(project.sources,
                [&project, &folder, replaced](const ProjectSource& entry) {
                    return entry.written != replaced && project.readSource(entry.written) == folder;
                });
            if (known)
                return L"The project reads this folder already.";
            return {};
        }

        void writeFolder(Text& text, AppContext& context, const std::filesystem::path& folder)
        {
            text << VSpace{ 8.0f } << k_endLine;
            text << TextIndent{ 12.0f } << context.fileLink(folder);
        }
    }

    // Workspace

    Workspace::Workspace(WindowApplicationBase& application, FormBase& form, SurfaceBrowser& browser)
        :
        m_application{ application },
        m_form{ form },
        m_browser{ browser },
        m_dialogOwner{ browser.appButton() }
    {
        m_startupFolderTimer.onTick([this](TimerEvent&) {
            openFolder(std::exchange(m_pendingStartupFolder, {}));
        });
        m_closeProjectTimer.onTick([this](TimerEvent&) {
            if (OpenProject* closing = std::exchange(m_projectToClose, nullptr))
                closeProject(*closing);
        });
        m_openProjectTimer.onTick([this](TimerEvent&) {
            const std::optional<std::filesystem::path> folder =
                std::exchange(m_pendingOpenFolder, std::nullopt);
            if (!folder)
                return;
            if (folder->empty())
                browseForProject();
            else
                openFolder(*folder, m_pendingOpenAction);
        });
        m_openCreatedProjectTimer.onTick([this](TimerEvent&) {
            std::optional<Project> made = std::exchange(m_pendingCreatedProject, std::nullopt);
            if (made)
                openProject(std::move(*made), ProjectOpenAction::OptionsInNewTab);
        });
        // The window title names the project the tab shown stands in.
        m_projectShownConnection = m_browser.onProjectShown([this](ProjectShownEvent& event) {
            m_currentProject = event.project;
            updateWindowTitle();
        });
        m_closeProjectConnection = m_browser.onCloseProject([this](CloseProjectEvent& event) {
            scheduleProjectClose(event.project);
        });
        m_newProjectConnection = m_browser.onNewProject([this](NewProjectEvent& event) {
            showNewProjectDialog({}, event.stamp);
        });
        m_openFolderConnection = m_browser.onOpenFolder([this](OpenFolderEvent& event) {
            scheduleProjectOpen(event.folder, event.openAction);
        });
        m_orderProjectsConnection = m_browser.onOrderProjects([this](OrderProjectsEvent& event) {
            orderProjects(event.projects);
        });
        m_rescanProjectConnection = m_browser.onRescanProject([this](RescanProjectEvent& event) {
            rescanProject(event.project);
        });
        m_surfaceEditedConnection = m_browser.onSurfaceEdited([this](SurfaceEditedEvent& event) {
            queueDatabaseWrite(event.project);
        });
        m_sidebarEditedConnection = m_browser.onSidebarEdited([this](SidebarEditedEvent& event) {
            setSidebar(event.project, std::move(event.items), event.renamedItem);
        });
        m_writeFailedConnection = m_fileWriter.onWriteFailed([this](WriteFailedEvent& event) {
            reportDatabaseWriteFailure(event.failure);
        });
    }

    // A folder is named by the project it stands for, else by its own name.
    RecentProjects Workspace::recentProjects() const
    {
        RecentProjects result;
        for (const std::wstring& name : storedRecentProjectFolders())
        {
            if (findOpenProjectByFolder(name))
                continue;
            const std::filesystem::path folder = name;
            const std::optional<Project> project = readProject(folder);
            result.push_back({
                .name = project ? project->name : folder.filename().wstring(),
                .folder = folder
            });
        }
        return result;
    }

    // Projects that stand already open before the window is up, so the first frame shows them. A
    // folder that stands for no project is offered one once the window is up, since the offer
    // asks. A project left open whose properties cannot be read now is left out of those open.
    // Nothing is guessed from where SeeDocs stands: the project is the user's to name.
    void Workspace::start(const std::filesystem::path& stated)
    {
        for (const std::wstring& name : storedOpenProjectFolders())
        {
            std::optional<Project> project = readProject(name);
            if (project && !findOpenProjectByFolder(project->folder))
                openProject(std::move(*project), ProjectOpenAction::KeepTabs);
        }

        if (!stated.empty())
        {
            const std::filesystem::path folder = cleanFolder(stated);
            std::optional<Project> project = readProject(folder);
            if (!project)
            {
                m_pendingStartupFolder = folder;
                m_startupFolderTimer.post();
            }
            else if (!findOpenProjectByFolder(project->folder))
            {
                openProject(std::move(*project), ProjectOpenAction::HomeInNewTab);
            }
        }

        storeOpenProjectFolders();
        refreshRecentProjects();
    }

    bool Workspace::openFolder(const std::filesystem::path& stated,
        const ProjectOpenAction openAction)
    {
        const std::filesystem::path folder = cleanFolder(stated);
        std::error_code error;
        if (!std::filesystem::is_directory(folder, error))
        {
            if (!error || error == std::errc::no_such_file_or_directory)
                removeRecentProject(folder);
            Text message{ operationError(L"Could not open the project folder.", error) };
            writeFolder(message, m_form.appContext(), folder);
            showErrorDialog(L"Open project", message);
            return false;
        }

        if (OpenProject* open = findOpenProjectByFolder(folder))
        {
            m_browser.showProject(*open, openAction);
            recordOpenedProject(open->project);
            return true;
        }

        std::optional<Project> project = readProject(folder, error);
        if (!project && error && error != std::errc::no_such_file_or_directory)
        {
            showErrorDialog(L"Open project", Icons::fileErrorText(L"Could not read ",
                m_form.appContext().fileLink(folder / k_projectFileName), error, MessageIcon::None));
            return false;
        }
        if (!project)
        {
            if (confirmProjectCreation(folder))
                showNewProjectDialog(folder);
            return false;
        }

        openProject(std::move(*project), openAction);
        return true;
    }

    void Workspace::browseForProject()
    {
        std::filesystem::path start;
        if (m_currentProject)
            start = m_currentProject->project.folder;
        else
            start = std::filesystem::path{ Platform::documentsPath() };

        const std::optional<std::filesystem::path> picked =
            Platform::pickFolder(&m_form, L"Open a project", start);
        if (picked)
            openFolder(*picked);
    }

    // **The project is made while the dialog stands**, so a folder that cannot be made is said
    // there, with the name and the place still on screen; it opens once the dialog is down, on a
    // timer, since the click that made it is the dialog's and the dialog closes after it. A source
    // given is written in before it opens, so that its first scan reads it. A source asked for
    // while a dialog stands is a new question, and the dialog standing makes way for it. Where a
    // project is stored is kept whichever way the dialog closes.
    void Workspace::showNewProjectDialog(const std::filesystem::path& source,
        const InputStamp stamp)
    {
        if (m_newProjectDialog && m_newProjectDialog->visible() && source.empty())
        {
            m_newProjectDialog->showOrActivate(stamp);
            return;
        }
        if (m_newProjectDialog && m_newProjectDialog->visible())
            m_newProjectDialog->close();

        const std::wstring name = source.empty()
            ? std::wstring{}
            : cleanFolder(source).filename().wstring();
        m_newProjectDialog = std::make_unique<NewProjectDialog>(
            m_form,
            defaultProjectParentFolder(),
            name,
            [this, source](const std::filesystem::path& folder, const std::wstring_view stated) {
                std::error_code error;
                std::optional<Project> made = createProject(folder, stated, source, error);
                if (!made)
                    return operationError(L"Could not create the project.", error);
                m_pendingCreatedProject = std::move(made);
                m_openCreatedProjectTimer.post();
                return std::wstring{};
            }
        );
        NewProjectDialog& dialog = *m_newProjectDialog;
        dialog.onClose([this, &dialog](FormCloseEvent&) {
            storeProjectParentFolder(dialog.parentFolder());
        });
        dialog.showOrActivate(stamp);
    }

    ScanStamp Workspace::lastScanTime(const OpenProject& open)
    {
        return open.surface.scanned();
    }

    // An empty name in the file tracks the folder name. Leave it empty when the user
    // accepts the displayed name without changing it.
    bool Workspace::renameProject(OpenProject& open, const std::wstring_view name, Control& nameBox)
    {
        const std::wstring stated{ trimmed(name) };
        if (stated == open.project.name)
            return true;
        Project renamed = open.project;
        renamed.name = stated;
        if (!saveProperties(renamed, &nameBox))
            return false;
        const std::optional<Project> read = readSavedProperties(open.project.folder, &nameBox);
        if (!read)
            return false;
        open.project.name = read->name;
        m_browser.renameProject(open);
        updateWindowTitle();
        return true;
    }

    // **The surface shown is the database as scanned**, read off the document the file is written
    // from; a write that fails says so in a notice. See README#saving
    void Workspace::rescanProject(OpenProject& open)
    {
        ScopedWaitCursor wait{};
        open.unwritten.withdraw();
        readStyles(open.project, open.styles);
        open.surface = scan(open.project);
        open.notes.clearCache();
        m_browser.rebindProject(open);
    }

    std::wstring Workspace::addSource(OpenProject& open, const std::wstring_view written)
    {
        std::wstring refusal = sourceRefusal(open.project, open.project.readSource(written), {});
        if (!refusal.empty())
            return refusal;
        applyProjectChanges(open, [written](Project& project) {
            project.sources.push_back({ .written = std::wstring{ written } });
        }, ProjectRefresh::RescanSources);
        return {};
    }

    // **The words written take the source's place** in the order the roots count them, and keep
    // whether the folders under it are read. The same words again are no change, and the same
    // folder spelled another way is written without a scan.
    std::wstring Workspace::replaceSource(OpenProject& open, const std::wstring_view source,
        const std::wstring_view written)
    {
        if (written == source)
            return {};
        const std::filesystem::path folder = open.project.readSource(written);
        std::wstring refusal = sourceRefusal(open.project, folder, source);
        if (!refusal.empty())
            return refusal;
        const ProjectRefresh refresh = folder == open.project.readSource(source)
            ? ProjectRefresh::RebuildPages
            : ProjectRefresh::RescanSources;
        applyProjectChanges(open, [source, written](Project& project) {
            for (ProjectSource& entry : project.sources)
            {
                if (entry.written == source)
                    entry.written = written;
            }
        }, refresh);
        return {};
    }

    void Workspace::removeSource(OpenProject& open, const std::wstring_view source)
    {
        applyProjectChanges(open, [source](Project& project) {
            std::erase_if(project.sources, [source](const ProjectSource& entry) {
                return entry.written == source;
            });
        }, ProjectRefresh::RescanSources);
    }

    void Workspace::setIncludeSubfolders(OpenProject& open, const std::wstring_view source,
        const bool subfolders)
    {
        applyProjectChanges(open, [source, subfolders](Project& project) {
            for (ProjectSource& entry : project.sources)
            {
                if (entry.written == source)
                    entry.subfolders = subfolders;
            }
        }, ProjectRefresh::RescanSources);
    }

    void Workspace::orderSources(OpenProject& open,
        const std::span<const std::wstring_view> sources)
    {
        applyProjectChanges(open, [sources](Project& project) {
            reorderProjects(project.sources, sources, &ProjectSource::written);
        }, ProjectRefresh::RescanSources);
    }

    void Workspace::setScanMode(OpenProject& open, const ScanMode mode)
    {
        if (open.project.mode == mode)
            return;
        applyProjectChanges(open, [mode](Project& project) {
            project.mode = mode;
        }, ProjectRefresh::RescanSources);
    }

    void Workspace::setHintRules(OpenProject& open, const HintRules hints)
    {
        if (open.project.hints == hints)
            return;
        applyProjectChanges(open, [hints](Project& project) {
            project.hints = hints;
        }, ProjectRefresh::RescanSources);
    }

    void Workspace::setHintEdits(OpenProject& open, const HintEdits edits)
    {
        if (open.project.edits == edits)
            return;
        applyProjectChanges(open, [edits](Project& project) {
            project.edits = edits;
        }, ProjectRefresh::RebuildPages);
    }

    // A sidebar emptied reads back as the default, so the last item deleted gives way to it.
    void Workspace::setSidebar(OpenProject& open, SidebarItems items,
        const std::optional<IndexPath>& renamedItem)
    {
        Project changed = open.project;
        changed.sidebar = std::move(items);
        if (!saveProperties(changed))
            return;
        if (renamedItem)
        {
            const SidebarItem* before = itemAt(open.project.sidebar, *renamedItem);
            const SidebarItem* after = itemAt(changed.sidebar, *renamedItem);
            if (before && after && before->kind == after->kind)
            {
                try
                {
                    Articles::followRename(open.project,
                        itemNamesAlongPath(open.project.sidebar, *renamedItem),
                        itemNamesAlongPath(changed.sidebar, *renamedItem), after->kind);
                }
                catch (const std::filesystem::filesystem_error& failure)
                {
                    Text message{ operationError(L"Could not move the sidebar article or folder.", failure.code()),
                        k_endLine, m_form.appContext().fileLink(failure.path1()) };
                    if (!failure.path2().empty())
                        message << k_endLine << m_form.appContext().fileLink(failure.path2());
                    showErrorDialog(L"Rename sidebar item", message);
                    if (saveProperties(open.project))
                        return;
                }
            }
        }
        if (std::optional<Project> read = readSavedProperties(changed.folder))
            changed = std::move(*read);
        open.project = std::move(changed);
        m_browser.rebindSidebar(open);
    }

    void Workspace::scheduleProjectClose(OpenProject& open)
    {
        m_projectToClose = &open;
        m_closeProjectTimer.post();
    }

    Dom::Dt::Section Workspace::createConfigSchema()
    {
        return Dom::Dt::Section{
            Dom::Dt::Sequence{ k_openNodeName, std::wstring{} },
            Dom::Dt::Sequence{ k_recentNodeName, std::wstring{} },
            Dom::Dt::Value{ k_locationNodeName, std::wstring{} }
        };
    }

    // **The database is read before anything is shown**, once the writes asked for are done. A
    // project with no database is scanned first, and so is one whose database was read otherwise
    // than the project now asks; what is shown is always the database, read off the document a
    // fresh scan writes and off the file otherwise, by the one reader.
    void Workspace::openProject(Project project, const ProjectOpenAction openAction)
    {
        ScopedWaitCursor wait{};
        m_fileWriter.waitUntilIdle();
        std::optional<Surface> surface = readDatabase(project.databasePath());
        if (surface && (surface->mode() != project.mode || surface->hintRules() != project.hints))
            surface.reset();
        if (!surface)
            surface = scan(project);

        m_retainedStyleSheets.push_back(std::make_unique<StyleSheet>(&StyleSheet::application()));
        m_projects.push_back(std::make_unique<OpenProject>(std::move(project),
            std::move(*surface), *m_retainedStyleSheets.back()));
        OpenProject& open = *m_projects.back();
        recordOpenedProject(open.project);
        m_browser.addProject(open, openAction);
    }

    OpenProject* Workspace::findOpenProjectByFolder(const std::filesystem::path& folder) const
    {
        const std::filesystem::path projectFolder = cleanFolder(folder);
        for (const std::unique_ptr<OpenProject>& open : m_projects)
        {
            if (open->project.folder == projectFolder)
                return open.get();
        }
        return nullptr;
    }

    void Workspace::orderProjects(const std::span<OpenProject* const> order)
    {
        reorderProjects(m_projects, order, [](const std::unique_ptr<OpenProject>& project) {
            return project.get();
        });
        storeOpenProjectFolders();
        m_browser.orderProjects(order);
    }

    // The browser lets go of the project before it is dropped, and lists it among the recent after.
    void Workspace::closeProject(OpenProject& open)
    {
        m_browser.removeProject(open);
        std::erase_if(m_projects, [&open](const std::unique_ptr<OpenProject>& project) {
            return project.get() == &open;
        });
        storeOpenProjectFolders();
        refreshRecentProjects();
    }

    // **The page the click was on may be the root**, which a project opened or forgotten builds
    // again, so the folder waits on a timer for the click to unwind.
    void Workspace::scheduleProjectOpen(const std::filesystem::path& folder,
        const ProjectOpenAction openAction)
    {
        m_pendingOpenFolder = folder;
        m_pendingOpenAction = openAction;
        m_openProjectTimer.post();
    }

    bool Workspace::confirmProjectCreation(const std::filesystem::path& folder)
    {
        Text message;
        message << L"No project is stored in this folder:";
        writeFolder(message, m_form.appContext(), folder);
        message << k_endLine << TextIndent{ 0.0f } << k_endLine;
        message << L"Make a new project that reads it? The project is "
            L"stored in a folder of its own, wherever you choose, and the sources are left as "
            L"they are.";

        MessageDialog dialog{ m_dialogOwner, L"New project", message, MessageIcon::Question };
        return dialog.executeYesNo() == DialogAnswer::Yes;
    }

    bool Workspace::saveProperties(const Project& project, Control* field)
    {
        const std::error_code error = writeProject(project);
        if (!error)
            return true;
        showPropertiesError(field, L"Save project", L"Could not write ", project.folder, error);
        return false;
    }

    std::optional<Project> Workspace::readSavedProperties(const std::filesystem::path& folder,
        Control* field)
    {
        std::error_code error;
        std::optional<Project> read = readProject(folder, error);
        if (!read)
            showPropertiesError(field, L"Read saved project", L"Could not read ", folder, error);
        return read;
    }

    void Workspace::showPropertiesError(Control* field, const std::wstring_view title,
        const std::wstring_view operation, const std::filesystem::path& folder,
        const std::error_code& error)
    {
        const Text file = m_form.appContext().fileLink(folder / k_projectFileName);
        if (field)
            ContextMessage::show(*field, Icons::fileErrorText(operation, file, error));
        else
            showErrorDialog(title, Icons::fileErrorText(operation, file, error,
                MessageIcon::None));
    }

    void Workspace::showErrorDialog(const std::wstring_view title, const Text& message)
    {
        MessageDialog dialog{ m_dialogOwner, title, message, MessageIcon::Error };
        dialog.executeOk();
    }

    // **Written before anything is read again**, so a scan that fails leaves the project set as
    // asked all the same; what stands afterwards is what was read back. **A change only the pages
    // read is made in place** instead: a project read back brings a new sidebar, and every tree's
    // rows point into the one standing.
    void Workspace::applyProjectChanges(OpenProject& open,
        const std::function<void(Project&)>& edit, const ProjectRefresh refresh)
    {
        Project changed = open.project;
        edit(changed);
        if (!saveProperties(changed))
            return;
        if (refresh == ProjectRefresh::RebuildPages)
        {
            open.project.sources = std::move(changed.sources);
            open.project.edits = changed.edits;
            m_browser.rebuildProjectPages(open);
            return;
        }
        if (std::optional<Project> read = readSavedProperties(open.project.folder))
            open.project = std::move(*read);
        else
            open.project = std::move(changed);
        rescanProject(open);
    }

    // **Only the files changed since the last scan are read**, by the cache the last write left.
    // See README#scan-cache
    Surface Workspace::scan(const Project& project)
    {
        const std::wstring build = programStamp();
        m_fileWriter.waitUntilIdle();
        ScanCache cache = build.empty()
            ? ScanCache{}
            : readScanCache(project.scanCachePath(), build);
        const DatabasePtr database = std::make_shared<const Database>(
            scanSources(project.sourceFolders(), project.mode, project.hints, cache));
        Surface surface = database->surface();
        writeDatabaseLater(m_fileWriter, project, database);
        if (!build.empty())
        {
            cache.build = build;
            writeCacheLater(m_fileWriter, project, std::move(cache));
        }
        return surface;
    }

    void Workspace::queueDatabaseWrite(OpenProject& open)
    {
        open.unwritten.withdraw();
        writeDatabaseLater(m_fileWriter, open.project,
            std::make_shared<const Database>(open.surface));
    }

    // A cache that could not be written costs the next scan its speed, and says nothing.
    void Workspace::reportDatabaseWriteFailure(const WriteFailure& failure)
    {
        const std::filesystem::path& file = failure.file;
        const Projects::iterator found = std::ranges::find_if(m_projects,
            [&file](const std::unique_ptr<OpenProject>& open) {
                return open->project.databasePath() == file;
            });
        if (found == m_projects.end())
            return;
        OpenProject& open = **found;
        Text message;
        message << L"Target: " << StyledText{ TextStyles::Code, m_form.appContext().fileLink(file) }
            << L'\n';
        message << L"Error: " << StyledText{ TextStyles::Code, failure.reason } << L'\n';
        message << ItalicText{ L"Your latest scan is still open in memory." };
        open.unwritten = notices().post(Notice{
            .icon = MessageIcon::Error,
            .title = L"Couldn't save " + open.project.name,
            .message = std::move(message),
            .answers = {
                NoticeAnswer{
                    .caption = L"Try again",
                    .run = [this, &open](ClickEvent&) {
                        queueDatabaseWrite(open);
                    }
                }
            }
        });
    }

    void Workspace::recordOpenedProject(const Project& project)
    {
        const std::wstring folder = project.folder.wstring();
        Names recent = storedRecentProjectFolders();
        std::erase(recent, folder);
        recent.insert(recent.begin(), folder);
        if (recent.size() > k_recentLimit)
            recent.resize(k_recentLimit);
        storeRecentProjectFolders(recent);
        storeOpenProjectFolders();
        refreshRecentProjects();
    }

    void Workspace::removeRecentProject(const std::filesystem::path& folder)
    {
        Names recent = storedRecentProjectFolders();
        if (std::erase(recent, folder.wstring()) == 0)
            return;
        storeRecentProjectFolders(recent);
        refreshRecentProjects();
    }

    Workspace::Names Workspace::storedRecentProjectFolders() const
    {
        return (m_application.config() / k_recentNodeName).get<Names>();
    }

    void Workspace::storeRecentProjectFolders(const Names& names)
    {
        (m_application.config() / k_recentNodeName).set(names);
    }

    Workspace::Names Workspace::storedOpenProjectFolders() const
    {
        return (m_application.config() / k_openNodeName).get<Names>();
    }

    void Workspace::storeOpenProjectFolders()
    {
        FoldersNode& node = (m_application.config() / k_openNodeName).as<FoldersNode>();
        node.set(m_projects | std::views::transform([](const std::unique_ptr<OpenProject>& open) {
            return open->project.folder.wstring();
        }));
    }

    std::filesystem::path Workspace::defaultProjectParentFolder() const
    {
        const std::wstring stored =
            (m_application.config() / k_locationNodeName).get<std::wstring>();
        if (!stored.empty())
            return std::filesystem::path{ stored };
        const std::wstring documents = Platform::documentsPath();
        if (documents.empty())
            return {};
        return cleanFolder(std::filesystem::path{ documents } / k_defaultLocation);
    }

    void Workspace::storeProjectParentFolder(const std::filesystem::path& location)
    {
        if (!location.empty())
            (m_application.config() / k_locationNodeName).set(location.wstring());
    }

    void Workspace::refreshRecentProjects()
    {
        m_browser.showRecent(recentProjects());
    }

    // The browser's own bar carries the application's name; the project shown goes to the window.
    void Workspace::updateWindowTitle()
    {
        std::wstring title;
        if (m_currentProject)
            title.append(m_currentProject->project.name).append(k_titleSeparator);
        title.append(m_application.name().plainText());
        m_form.setWindowTitle(title);
    }
}
