export module ClaFi.App.WindowApplication;

export import ClaFi.Dom;
export import ClaFi.App.ApplicationProperties;
export import ClaFi.App.CommandLine;

import ClaFi.App.AppMenu;
import ClaFi.App.Notices;
import ClaFi.Application.ThemesManager;
import ClaFi.Application.ThemesManager_Elements;

import ClaFi.StdActions.Transfer;
import ClaFi.StdActions;

import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;

import ClaFi.Core.Foundation;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Context.UpdateCheck;

import ClaFi.Core.AppTheme_Theme;
import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.TextEngine.StyleSheet;
import ClaFi.Core.TextEngine.Text;

import ClaFi.Diagnostic.Log;

import ClaFi.StdLib;

namespace ClaFi
{
    export class WindowApplicationBase
    {
    public:
        WindowApplicationBase(Platform& platform, const ApplicationProperties&, BackendFactory,
            Dom::Dt::Section&&, std::span<const CommandLine::Option> = {},
            std::vector<std::wstring> arguments = {});
        virtual ~WindowApplicationBase();
        WindowApplicationBase(const WindowApplicationBase&) = delete;
    public:
        AppContext& context() { return m_context; }
        [[nodiscard]] const Text& name() const { return m_context.appName(); }
        // What the command line asked for, read where this application was constructed.
        [[nodiscard]] const CommandLine& commandLine() const { return m_commandLine; }
        [[nodiscard]] AppTheme& theme() { return m_context.theme(); };
        [[nodiscard]] const AppTheme& theme() const { return m_context.theme(); };
        [[nodiscard]] ThemeColors& themeColors() { return m_context.themeColors(); }
        [[nodiscard]] const ThemeColors& themeColors() const { return m_context.themeColors(); }
        [[nodiscard]] const ControlIndices& indices() const { return m_context.indices(); }
        // The sizes an element's style resolves to, as the layout reads them. See Context
        [[nodiscard]] const ControlMetrics& styleMetrics(ElementIndex element) const { return m_context.styleMetrics(element); }
        //
        [[nodiscard]] std::wstring_view publisher() const { return m_context.publisher(); }
        void ensureConfigFolderExists() { m_context.ensureConfigFolder(); }
        void deleteConfigFolder() { m_context.deleteConfigFolder(); }
        [[nodiscard]] bool configFolderExists() const { return m_context.configFolderExists(); }
        const std::wstring_view configFolder() { return m_configFolder; }
        const std::wstring_view configSysPath() { return m_configSysPath; }
        const std::wstring_view configPublisherPath() { return m_configPublisherPath; }
        // Where the publisher's applications keep what they share. See Application
        const std::wstring_view configSharePath() { return m_configSharePath; }
        const std::wstring_view configSubPath() { return m_configSubPath; }
        const std::wstring& configFileName() const { return m_configFileName; }
        const std::wstring& themesPath() const { return m_themesPath; }
        [[nodiscard]] ThemesManager& themes() { return m_themesManager; }
        void saveConfig(bool evenIfNotExists);
        Dom::DocumentBase& config() { return m_context.config(); }
        // Builds a dialog window and its root, which answers for its own focus - see the
        // definition.
        template<ClassOfFormControl ControlClass, typename... Args>
        std::unique_ptr<Form<ControlClass>> createDialog(Args&&... args);
        template<ClassOfFormControl ControlClass, typename... Args>
        [[nodiscard]] std::unique_ptr<Form<ControlClass>> createMainForm(Args&&... args);
    protected:
        template<ClassOfFormControl ControlClass, typename Initialize, typename... Args>
        [[nodiscard]] std::unique_ptr<Form<ControlClass>> createInitializedMainForm(Initialize initialize, Args&&... args);
        // initialize and finalize are called from derived WindowApplication<Platform, Backend>
        // constructor and destructor, to make sure the Platform is in valid state
        // during that calls
        void initialize(const ApplicationProperties&);
        // Runs once. An application whose own members the exit save reaches - a BrowserApplication
        // and its settings - calls it from its destructor, while they stand; the call from
        // ~WindowApplication then finds it done.
        void finalize();
    private:
        std::filesystem::path& initializeConfigPath(const ApplicationProperties&);
        // Tells of a newer release at start, where Check automatically is on.
        void connectUpdateNotice();
        void postUpdateNotice(); // puts the newer release up as a notice, where there is one
    private:
        bool m_finalized{ false };
        // --- Paths ---
        std::wstring m_configSysPath;
        std::wstring m_configPublisherPath;
        std::wstring m_configSharePath;
        std::wstring m_configSubPath;
        std::wstring m_configFolder;
        std::wstring m_configFileName;
        std::filesystem::path m_configFilePath;
        std::wstring m_themesPath{};
        // What the arguments asked for, read before anything else this application builds.
        CommandLine m_commandLine;
        //
        AppContext m_context;
        // Built over the path above, which initializeConfigPath has filled in by the time the
        // context is constructed.
        ThemesManager m_themesManager;
        ScopedEventConnection m_appMenuConnection{};
        NoticeHandle m_updateNotice{};
        // Whether the check made at start is still to answer - its answer alone is told.
        bool m_startAnswerAwaited{ false };
        ScopedEventConnection m_updateCheckConnection{};
        // The style names logged as found nowhere, each once.
        std::vector<std::wstring> m_unknownStyles{};
        ScopedEventConnection m_unknownStyleConnection{};
    };

    template<typename T>
        concept IsWindowApplication = std::derived_from<T, WindowApplicationBase>;

    // **The platform stands first and falls last.** Held in a base ahead of WindowApplicationBase
    // rather than as a member behind it, so the context, the themes manager and every window are
    // built on a standing platform and go down on one. See Application
    template <IsPlatform PlatformType>
    class PlatformHolder
    {
    protected:
        explicit PlatformHolder(const typename PlatformType::Params& params);
    protected:
        PlatformType m_platform;
    };

    // The GPU backend is the application's to name, and naming none is an answer. See Application
    export template <IsPlatform PlatformType, IsOptionalGpuBackend GpuBackend = void>
    class WindowApplication : private PlatformHolder<PlatformType>, public WindowApplicationBase
    {
    public:
        WindowApplication(PlatformType::Params&& platformParams, const ApplicationProperties&,
            Dom::Dt::Section&&, std::span<const CommandLine::Option> = {},
            std::vector<std::wstring> arguments = {});
        ~WindowApplication() override;
    };

//-----------------------------------------------------------------------------

    using namespace Dom::Dt;

    // What stands between the folder Platform::appDataPath answers and the names the application
    // adds under it. The file system reads the result back, so the separator is its own.
    constexpr wchar_t k_pathSeparator{ std::filesystem::path::preferred_separator };

    constexpr std::wstring_view k_themesFolderName{ L"Themes" };

    [[nodiscard]] std::filesystem::path themesDirectoryIn(const std::wstring_view directory)
    {
        if (directory.empty())
        {
            return {};
        }
        return std::filesystem::path{ directory } / k_themesFolderName;
    }

    // WindowApplicationBase

    WindowApplicationBase::WindowApplicationBase(Platform& platform,
        const ApplicationProperties& properties, BackendFactory createBackend, Section&& schema,
        const std::span<const CommandLine::Option> options, std::vector<std::wstring> arguments)
        :
        m_commandLine{ std::move(arguments), properties.name.plainText(), properties.version,
            properties.description.plainText(), options },
        m_context{
            platform,
            properties.name,
            properties.publisher,
            properties.description,
            properties.version,
            properties.site,
            properties.updates,
            applicationElements(properties.elements),
            initializeConfigPath(properties),
            createBackend,
            properties.offersRenderScale,
            properties.defaults,
            Section{
                Section{
                    AppContext::k_formsSectionName,
                    Platform::createFormsConfigSchema({
                        AppContext::k_mainFormName,
                        k_diagnosticFormName
                    })
                },
                createAppMenuConfigSchema(),
                createDiagnosticLogConfigSchema(),
                std::forward<Section>(schema)
            }
        },
        m_themesManager{
            m_context, m_themesPath, properties.themesOffered, properties.defaultTheme,
            properties.additionalThemes,
            themesDirectoryIn(m_configFolder), themesDirectoryIn(Platform::executableDirectory())
        }
    {
        // Ahead of the config, which may hold a text naming one of them.
        StyleSheet::setApplicationSheet(properties.styleSheet);
    }

    // The sheet the application stated may be gone already, and nothing reads through it now.
    WindowApplicationBase::~WindowApplicationBase()
    {
        StyleSheet::setApplicationSheet(nullptr);
    }

    void WindowApplicationBase::saveConfig(bool evenIfNotExists)
    {
        if (!(configFolderExists() || evenIfNotExists))
            return;
        ensureConfigFolderExists();
        // The diagnostic window is up for as long as the application, so what it stands at is
        // read here, on the way to the file, rather than on a hide that never comes.
        storeDiagnosticLogState();
        config().save();
    }

    void WindowApplicationBase::initialize(const ApplicationProperties& properties)
    {
        // **First**, before any window exists: the identity a toplevel is made under.
        Platform::setApplicationId(publisher(), name().plainText());
        // The standard commands, in the application's shortcut scope. Every application has
        // them from here; one that wants a key for itself clears that action's shortcut.
        StdActions::registerAll();
        // The framework's own clipboard formats, in the Transfer tables. Registered by a call
        // rather than at static initialization: a static library drops a translation unit nothing
        // references, and the tables would be filled in some builds and empty in others.
        StdActions::registerTransferFormats(m_context.platform().clipboard());
        // The application menu under every AppButton.
        m_appMenuConnection = connectAppMenu(
            m_context, m_themesManager, properties.linkScheme, properties.linkHandler);
        // The notices over the main window, from the moment it takes the root loop.
        connectNotices(m_context);
        // Built before the config is read, so a line logged while reading it has somewhere to
        // go; shown after, because whether it is shown is in the config.
        initializeDiagnosticLog(m_context);
        for (const std::wstring& line : m_context.platform().diagnosticLines())
            diagnosticLog(line);
        // **A style name no sheet holds is logged** the first time it is met, written in code or
        // read from a file, and the words are set in no style.
        m_unknownStyleConnection = ScopedEventConnection{
            StyleSheet::events().connect<UnknownStyleEvent>([this](UnknownStyleEvent& event) {
                const std::wstring_view name = event.name();
                if (std::ranges::find(m_unknownStyles, name) != m_unknownStyles.end())
                    return;
                m_unknownStyles.emplace_back(name);
                diagnosticLog(std::format(L"no style named {}", name));
            })
        };
        // **Before the config is read**, so that the theme the file names is carried in by the load
        // itself rather than applied a second time after it. No window exists yet, so what the
        // node states is what the first one opens in - see AppContext::takeTheme.
        m_themesManager.restoreSelectedTheme();
        // Every write of the config is on record, whoever asked for it.
        config().connectEvent([](Dom::SaveEvent& event) {
            diagnosticLog(std::format(L"config written {}", event.sender().path().wstring()));
        });
        if (configFolderExists())
        {
            const bool read = config().load();
            if (auto* limit = m_context.frameLimit(); read && limit && limit->get() == AppContext::k_useDetectedRefresh)
                limit->set(m_context.playbackFrameRate());
            diagnosticLog(std::format(
                L"config {} {}", read ? L"read" : L"absent", config().path().wstring()));
        }
        restoreDiagnosticLogState();
        // After the config is read, which is where Check automatically is kept.
        if (properties.checkForUpdatesAtStartup)
            connectUpdateNotice();
    }

    // **What the user allowed to be kept is kept**, whether or not the application saves for
    // itself. Keep settings on this PC is the framework's offer, so honoring it is the framework's
    // work; an application that wants its config written earlier still saves it itself. Nothing is
    // written where no folder was allowed - that is what saveConfig(false) answers.
    //
    // Ahead of the diagnostic window going, because saveConfig reads the state that window is
    // standing in.
    void WindowApplicationBase::finalize()
    {
        if (m_finalized)
            return;
        m_finalized = true;
        saveConfig(false);
        finalizeDiagnosticLog();
    }

    std::filesystem::path& WindowApplicationBase::initializeConfigPath(const ApplicationProperties& properties)
    {
        std::wstring sysPath = Platform::appDataPath();
        if (!sysPath.empty())
        {
            std::wstring subPath{ properties.publisher };
            if (!subPath.empty())
                subPath.push_back(k_pathSeparator);
            subPath.append(properties.name.plainText());

            m_configSysPath = sysPath;
            m_configSubPath = subPath;
            m_configPublisherPath.reserve(sysPath.size() + properties.publisher.size() + 1ull);
            m_configPublisherPath = sysPath;
            if (!properties.publisher.empty())
            {
                m_configPublisherPath.append(properties.publisher);
                m_configPublisherPath.push_back(k_pathSeparator);
            }
            m_configFolder.reserve(m_configSysPath.size() + m_configSubPath.size());
            m_configFolder = m_configSysPath + m_configSubPath;

            constexpr std::wstring_view k_fileName = L"Settings";
            m_configFileName.reserve(configFolder().size() + 1ull + k_fileName.size());
            m_configFileName = configFolder();
            m_configFileName.push_back(k_pathSeparator);
            m_configFileName.append(k_fileName);
        }
        m_configFilePath = m_configFileName + L".cfg";

        // **What the publisher's applications share stands under** Share, apart from their own
        // folders, so an application named after one of them takes no directory it shares.
        constexpr std::wstring_view k_shareFolderName = L"Share";
        m_configSharePath = m_configPublisherPath;
        m_configSharePath.append(k_shareFolderName);
        m_configSharePath.push_back(k_pathSeparator);
        if (properties.usePublisherThemes && !sysPath.empty())
        {
            m_themesPath = m_configSharePath;
            m_themesPath.append(k_themesFolderName);
        }
        return m_configFilePath;
    }

    // **Told once, at start.** An answer kept by an earlier run is told at once where no check is
    // due, and a check that is due is told when it answers. A later answer is the Information
    // page's to show. The connection stays for the application's life: a handler that dropped it
    // would take down the listener it is running in.
    void WindowApplicationBase::connectUpdateNotice()
    {
        UpdateCheck& updates = m_context.updateCheck();
        if (!updates.automatic())
            return;
        updates.startIfDue();
        if (updates.state() != UpdateState::Checking)
        {
            postUpdateNotice();
            return;
        }
        m_startAnswerAwaited = true;
        m_updateCheckConnection = ScopedEventConnection{ updates.onChange(
            [this](UpdateCheckEvent& event) {
                if (!m_startAnswerAwaited || event.sender().state() == UpdateState::Checking)
                    return;
                m_startAnswerAwaited = false;
                postUpdateNotice();
            }) };
    }

    void WindowApplicationBase::postUpdateNotice()
    {
        const UpdateCheck& updates = m_context.updateCheck();
        if (updates.state() != UpdateState::Newer)
            return;
        const std::wstring address = updates.releaseAddress();
        Text message{};
        message << L"Version ";
        message << updates.newerVersion();
        message << L" is available (you have ";
        message << m_context.version();
        message << L").";
        m_updateNotice = notices().post(Notice{
            .icon = MessageIcon::Information,
            .title = L"Update available",
            .message = std::move(message),
            .answers = {
                NoticeAnswer{
                    .caption = L"View update",
                    .run = [address](ClickEvent& event) {
                        event.appContext().openLink(address, &event.form, event.stamp);
                    },
                    .tooltip = address
                }
            }
        });
    }

    // WindowApplicationBase

    template <ClassOfFormControl ControlClass, typename ... Args>
    std::unique_ptr<Form<ControlClass>> WindowApplicationBase::createDialog(Args&&... args)
    {
        // **The root answers for its own focus**, and nothing is offered to it here. The window is
        // a dialog - that is FormBase's answer. A root that wants Home, End and the page keys,
        // which address the nearest focus scope, and a current item the focus returns to when the
        // window is shown again, says FocusScope::Yes itself, in its props or its constructor.
        return std::make_unique<Form<ControlClass>>(
            m_context, WindowRole::Dialog, nullptr, std::forward<Args>(args)...);
    }

    template<ClassOfFormControl ControlClass, typename... Args>
    std::unique_ptr<Form<ControlClass>> WindowApplicationBase::createMainForm(Args&&... args)
    {
        return createInitializedMainForm<ControlClass>([](ControlClass&) {
        }, std::forward<Args>(args)...);
    }

    template<ClassOfFormControl ControlClass, typename Initialize, typename... Args>
    std::unique_ptr<Form<ControlClass>> WindowApplicationBase::createInitializedMainForm(
        Initialize initialize, Args&&... args)
    {
        std::unique_ptr<Form<ControlClass>> form = createDialog<ControlClass>(std::forward<Args>(args)...);
        initialize(form->content());
        form->setConfigName(AppContext::k_mainFormName);
        return form;
    }

    // PlatformHolder

    template <IsPlatform PlatformType>
    PlatformHolder<PlatformType>::PlatformHolder(const typename PlatformType::Params& params)
        :
        m_platform{ params }
    {
    }

    // WindowApplication

    template <IsPlatform PlatformType, IsOptionalGpuBackend GpuBackend>
    WindowApplication<PlatformType, GpuBackend>::WindowApplication(
        typename PlatformType::Params&& platform,
        const ApplicationProperties& properties,
        Dom::Dt::Section&& configSchema,
        const std::span<const CommandLine::Option> options,
        std::vector<std::wstring> arguments)
        :
        PlatformHolder<PlatformType>{ platform },
        WindowApplicationBase{
            this->m_platform,
            properties,
            gpuBackendFactory<GpuBackend>(),
            std::forward<Dom::Dt::Section>(configSchema),
            options,
            std::move(arguments)
        }
    {
        //m_platform.initialize(context());
        initialize(properties);
    }

    template <IsPlatform PlatformType, IsOptionalGpuBackend GpuBackend>
    WindowApplication<PlatformType, GpuBackend>::~WindowApplication()
    {
        finalize();
    }

}
