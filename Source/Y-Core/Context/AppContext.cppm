export module ClaFi.Core.Context.AppContext;

import ClaFi.Dom.Formats.ClaFi;

import ClaFi.Core.DomEngine;
import ClaFi.Core.DomEngine_Dt;
import ClaFi.Core.DomEngine_Document;
import ClaFi.Core.Dom_StdSerializers;

import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Context.UpdateCheck;
import ClaFi.Core.AppTheme_Theme;
import ClaFi.Core.AppTheme_Styles;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.AppTheme_Baked;
import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.Graphics.Cpu.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.AppTheme_AnimationSlots;
import ClaFi.Core.System.Animation;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Url;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi
{
    export template <class B>
        concept IsPlatform = requires (B & b, const typename B::Params & p) {
        typename B::Params;
        B(p);
    };

    // How the application's colors moved: a set taken outright, or a crossing's frame. See Context
    export enum class ThemeSwitchKind
    {
        Taken,          // worn at once, from inside whatever took it
        CrossingFrame   // one frame of a running crossing, stated by the animation controller
    };

    // The colors every window is painted from have moved. See Context
    export class ThemeSwitchEvent : public Event
    {
    public:
        explicit ThemeSwitchEvent(ThemeSwitchKind);
        [[nodiscard]] ThemeSwitchKind kind() const { return m_kind; }
    private:
        ThemeSwitchKind m_kind;
    };

    // The styles resolve to other sizes, and every window lays itself out again. See Context
    export struct StyleMetricsSwitchEvent : public Event
    {
    };

    // The backend the application uses to draw its windows.
    export enum class BackendChoice
    {
        Cpu,
        Gpu
    };

    export constexpr auto enumNames(BackendChoice)
    {
        return std::array{ L"CPU", L"GPU" };
    }

    // What a config holds until the user names other answers. See Application
    export struct AppDefaults
    {
        // The theme's side until the user picks one; Auto follows the system.
        ColorModeSetting colorMode{ ColorModeSetting::Auto };
        // Which backend draws, where the application named a GPU one.
        BackendChoice backend{ BackendChoice::Gpu };
        // The share of the window a scene draws at, the whole of it where 100.
        int renderScalePercent{ 100 };
        std::optional<double> frameLimit{};
    };

    // **The application has changed which backend its windows draw through.** See Context
    export struct BackendSwitchEvent : public Event
    {
    };

    // The playback display reports a different refresh rate. See Context
    export struct PlaybackDisplayRateChangeEvent : public Event
    {
    };

    // The size the application is drawn at has moved, and every window takes it. See Context
    export struct ScaleSwitchEvent : public Event
    {
    };

    // The input controllers' factors have moved, and every window repaints. See Context
    export struct InputSwitchEvent : public Event
    {
    };

    // Whether the focus is always shown has moved, and the focused control re-reads. See Context
    export struct FocusVisibilitySwitchEvent : public Event
    {
    };

    // The config folder has been made or deleted, and what shows it re-reads. See Context
    export struct ConfigFolderSwitchEvent : public Event
    {
    };


    export using InformationParagraphs = std::vector<std::wstring>;
    export using LinkHandler = std::function<bool(const Url&, IForm*, InputStamp)>;

    export struct DisplayRate
    {
        explicit DisplayRate(double refreshHz);
        [[nodiscard]] std::wstring label(bool automatic) const;

        double hz;
    };

    export class AppContext
    {
    public:
        AppContext(Platform&, const Text& appName, std::wstring_view publisher,
            const Text& description, std::wstring_view version, std::wstring_view site,
            const UpdateSource& updates, ElementTable elements,
            const std::filesystem::path& configPath, BackendFactory, bool offersRenderScale,
            const AppDefaults&, Dom::Dt::Section&&);
        AppContext(Platform&, const Text& appName, std::wstring_view publisher,
            const Text& description, std::wstring_view version, std::wstring_view site,
            const UpdateSource& updates, ElementTable elements,
            const std::filesystem::path& configPath, BackendFactory, bool offersRenderScale,
            const AppDefaults&, const Dom::Dt::Section&);
        ~AppContext();
        // The name as it is shown. Its plain text is what the platform and the config folder know.
        [[nodiscard]] const Text& appName() const { return m_appName; }
        // Who publishes the application - the folder its settings stand under.
        [[nodiscard]] std::wstring_view publisher() const { return m_publisher; }
        // What the application does, in a sentence or two - empty where it states none.
        [[nodiscard]] const Text& description() const { return m_description; }
        // The version the application states, major.minor.patch - empty where it states none.
        [[nodiscard]] std::wstring_view version() const { return m_version; }
        // The application's own web address - empty where it states none.
        [[nodiscard]] std::wstring_view site() const { return m_site; }
        [[nodiscard]] const ElementTable& elements() const { return m_elements; }
        [[nodiscard]] const ControlIndices& indices() const { return m_indices; }
        // The paragraphs the Information page shows after the description, in the order added.
        [[nodiscard]] const InformationParagraphs& information() const { return m_information; }
        // States a paragraph for the Information page - where a data file came from, say.
        void addInformation(std::wstring_view paragraph) { m_information.emplace_back(paragraph); }
        // Whether a newer release is published - asked only when the user asks.
        [[nodiscard]] UpdateCheck& updateCheck() { return m_updateCheck; }
        [[nodiscard]] const UpdateCheck& updateCheck() const { return m_updateCheck; }
        // A link that opens a file or folder, with the path as its default caption. See Context
        template<typename... Caption>
        [[nodiscard]] Text fileLink(const std::filesystem::path&, Caption&&...) const;
        bool registerLinkHandler(std::wstring_view scheme, LinkHandler);
        bool openLink(std::wstring_view target, IForm* source = nullptr, InputStamp stamp = {}) const;
        bool openLink(const Url&, IForm* source = nullptr, InputStamp stamp = {}) const;

        // The two-argument overload uses the application preference.
        [[nodiscard]] std::unique_ptr<Graphics::IBackend> createBackend(IPlatformWindow&, IntSize) const;
        [[nodiscard]] std::unique_ptr<Graphics::IBackend> createBackend(IPlatformWindow&, IntSize, BackendChoice) const;
        // **Whether the application has a GPU backend at all** - whether it named one. Where it did
        // not, the CPU backend is the whole of the choice and nothing is offered to the user.
        [[nodiscard]] bool gpuAvailable() const { return m_createGpuBackend != nullptr; }
        // Which of the two every window draws through now.
        [[nodiscard]] bool usingGpu() const { return m_usingGpu; }

        const Platform& platform() const { return m_platform; }
        Platform& platform() { return m_platform; }
        // **The application's animations**: every control's, every form's and the theme crossing's,
        // stepped by one timer. A control reaches it through its form - see Control::animator.
        [[nodiscard]] AnimationController& animator() { return m_animator; }
        AppTheme& theme() { return m_theme; }
        const AppTheme& theme() const { return m_theme; }
        ThemeColors& themeColors() { return m_theme.colors; }
        const ThemeColors& themeColors() const { return m_theme.colors; }
        // **What every window is painted from.** The theme above is what a file holds and an editor
        // edits; this is what that theme becomes, and the paint path reads only this.
        const BakedColors& bakedColors() const { return m_bakedColors; }
        // **What every window is laid out from**: the sizes each element's style resolves to.
        const StyleMetrics& styleMetrics() const { return m_styleMetrics; }
        const ControlMetrics& styleMetrics(ElementIndex element) const { return m_styleMetrics.of(element); }
        //
        // --- Switching themes ---:
        // **The application puts this theme on**, crossing to it over AnimationSlots::ThemeSwitch.
        // Baking and resolving are answered by ThemesManager, so the sets
        // arrive already made, every color of which has a half way, which is what the crossing
        // rests on.
        //
        // **The sizes land at once** - see StyleMetricsSwitchEvent - and the colors cross.
        //
        // The sets are copied, because what they were taken from is free to be edited from under
        // them: a theme editor previewing its own work in the application states the same set on
        // every slider step, and each one has to show.
        void takeTheme(const AppTheme&, const BakedColors&, const StyleMetrics&);
        // Where a form connects to be told that the theme has moved under it. Carried once per
        // frame for the length of a switch.
        [[nodiscard]] EventDispatcher& events() { return m_events; }
        //
        // --- Configuration ---:
        using ThemePathNode = Dom::Value<std::wstring>;
        using ColorModeNode = Dom::Value<ColorModeSetting>;
        using BackendChoiceNode = Dom::Value<BackendChoice>;
        using RenderScaleNode = Dom::Value<int>;
        using ScaleNode = Dom::Value<int>;
        using AlwaysShowFocusNode = Dom::Value<bool>;
        Dom::DocumentBase& config() { return m_config; }
        // The theme the application wears, as a path under a root - see AppTheme. The node holds
        // the path and nothing else: what a path names is answered where the themes are, which is
        // above the core - see Application
        [[nodiscard]] ThemePathNode& themePath() const { return m_themePath; }
        // The mode the user chose to wear the theme in, answered where the path is. See Application
        [[nodiscard]] ColorModeNode& colorMode() const { return m_colorMode; }
        // The config node for the selected backend, when a GPU backend is available. See Context
        [[nodiscard]] BackendChoiceNode* backendChoice() const { return m_backendChoice; }
        [[nodiscard]] Dom::Value<double>* frameLimit();
        [[nodiscard]] static bool validFrameRate(double fps) { return fps >= 1.0 && fps <= 2000.0; }
        [[nodiscard]] Dom::Value<int>* detectedRefreshMilliHz();
        void setPlaybackDisplaySize(IntSize pixels) { m_playbackDisplaySize = pixels; }
        [[nodiscard]] IntSize playbackDisplaySize() const { return m_playbackDisplaySize; }
        void setPlaybackDisplayRate(double hz);
        [[nodiscard]] double playbackDisplayRate() const { return m_playbackDisplayRate; }
        [[nodiscard]] double playbackFrameRate();
        static constexpr int k_useDetectedRefresh = -1;
        // The config node for the scene's render scale, where the application offers one. See Context
        [[nodiscard]] RenderScaleNode* renderScale() const { return m_renderScale; }
        // The share of the window's pixels the scene is drawn at, 100 where none is offered.
        [[nodiscard]] int renderScalePercent() const { return m_renderScalePercent; }
        // The shares the Settings page offers, growing from the smallest. See Context
        static constexpr std::array<int, 5> k_renderScalePercents{ 25, 33, 50, 75, 100 };
        static constexpr int k_defaultRenderScalePercent{ 100 };
        // **Where the user's answer about the size is kept**, and what the Settings slider writes:
        // the node's own change is what reaches stateScale. The node is the config's state
        // rather than this context's, so a const context hands it out.
        [[nodiscard]] ScaleNode& scale() const { return m_scale; }
        // The percent every window is drawn at, inside the band below.
        [[nodiscard]] int scalePercent() const { return m_scalePercent; }
        // The band an application may be drawn in, as a percent of the design it is written at.
        // A config naming anything outside it is brought inside - see stateScale.
        static constexpr int k_minScalePercent{ 75 };
        static constexpr int k_maxScalePercent{ 150 };
        static constexpr int k_defaultScalePercent{ 100 };
        // Where the answer about the focus ring is kept - the Settings check writes it. See Context
        [[nodiscard]] AlwaysShowFocusNode& alwaysShowFocus() const { return m_alwaysShowFocus; }
        // Whether the focused control wears its ring under the mouse too, not only under the keys.
        [[nodiscard]] bool focusAlwaysShown() const { return m_focusAlwaysShown; }
        // Whether the user has allowed storing - the config folder is that answer. See Context
        [[nodiscard]] bool configFolderExists() const { return m_configFolderExists; }
        void setConfigFolderExists(bool value) { m_configFolderExists = value; }
        // Where this application's settings are kept: the folder the config file stands in.
        [[nodiscard]] std::filesystem::path configFolder() const;
        // Makes that folder, which is the user allowing anything to be stored at all. See Context
        void ensureConfigFolder();
        // Takes that folder and everything in it away. See Context
        void deleteConfigFolder();
        void deleteConfigFolder(std::error_code&);
        // The placement kept under this form name, given to the form's window.
        void restoreFormPlacement(std::wstring_view formName, IForm&);
        // The form's placement, written under this name into the Forms section.
        void storeFormPlacement(std::wstring_view formName, IForm&);
        // The form whose loop the application stands on, where one stands.
        [[nodiscard]] const IForm* rootLoopForm() const { return m_rootLoopForm; }
        // Takes the root loop where none stands - the answer is what the caller releases by.
        [[nodiscard]] bool claimRootLoop(const IForm&);
        void releaseRootLoop(const IForm&);
        // Where a form's placement is kept: the section every form named in the schema has.
        static constexpr std::wstring_view k_formsSectionName = L"Forms";
        // The name an application's main window is kept under. See Context
        static constexpr std::wstring_view k_mainFormName = L"MainForm";
        //
    private:
        template<typename Schema>
        AppContext(Schema&& schema, Platform&, const Text& appName, std::wstring_view publisher,
            const Text& description, std::wstring_view version, std::wstring_view site,
            const UpdateSource& updates, ElementTable elements, const std::filesystem::path& configPath,
            BackendFactory createGpuBackend, bool offersRenderScale, const AppDefaults& defaults);
    private:
        void connectStandardLinks();
        // What the two factors make of the two sets, and every window told to repaint in it.
        void stateBakedColors();
        // Whether either of the two slots is still running.
    public: // Hunt Stagger
        [[nodiscard]] bool crossing() const;
    private:
        // The core's own section of an application's config - see the definition.
        [[nodiscard]] static Dom::Dt::Section coreConfigSchema(bool withGpuBackend,
            bool withRenderScale, bool withUpdateCheck, const AppDefaults&);
        // The backend choice node in the Performance section.
        [[nodiscard]] static BackendChoiceNode* backendChoiceIn(Dom::Section& config);
        // Takes the wish the config holds and stands on the node for what follows.
        void connectBackendChoice();
        // The application is on this kind from now on, and every window is told.
        void stateBackend(bool useGpu);
        // The render scale node in the Performance section.
        [[nodiscard]] static RenderScaleNode* renderScaleIn(Dom::Section& config);
        // The offered share nearest `percent`, so a config edited by hand is still one of them.
        [[nodiscard]] static int renderScaleNear(int percent);
        // Takes the share the config holds and stands on the node for what follows.
        void connectRenderScale();
        // The scene is drawn at this share from now on.
        void stateRenderScale(int percent);
        // Takes the size the config holds and stands on the node for what follows.
        void connectScale();
        // The application is drawn at this percent from now on, and every window is told.
        void stateScale(int percent);
        // Takes the answer the config holds and keeps every later one there. See Context
        void connectUpdateCheck(const UpdateSource&);
        // Takes the answer the config holds and stands on the node for what follows.
        void connectAlwaysShowFocus();
        // The focus is shown this way from now on, and the focused control is told.
        void stateAlwaysShowFocus(bool always);
    private:
        static constexpr std::wstring_view k_interfaceSectionName = L"Interface";
        static constexpr std::wstring_view k_themeNodeName = L"Theme";
        static constexpr std::wstring_view k_colorModeNodeName = L"ColorMode";
        static constexpr std::wstring_view k_scaleNodeName = L"Scale";
        static constexpr std::wstring_view k_alwaysShowFocusNodeName = L"AlwaysShowFocus";
        static constexpr std::wstring_view k_performanceSectionName = L"Performance";
        static constexpr std::wstring_view k_backendChoiceNodeName = L"BackEnd";
        static constexpr std::wstring_view k_renderScaleNodeName = L"RenderScale";
        static constexpr std::wstring_view k_updateCheckSectionName = L"UpdateCheck";
        static constexpr double k_fallbackFrameRate{ 60.0 };
        Platform& m_platform;
        Text m_appName;
        std::wstring_view m_publisher;
        Text m_description;
        std::wstring_view m_version;
        std::wstring_view m_site;
        const ElementTable m_elements;
        const ControlIndices m_indices{ m_elements };
        InformationParagraphs m_information{};
        std::map<std::wstring, LinkHandler, std::less<>> m_linkHandlers{};
        mutable std::set<std::wstring, std::less<>> m_fileLinks{};
        UpdateCheck m_updateCheck;
        // The GPU backend the application named, if it named one - see gpuAvailable. The CPU
        // backend needs no factory here: the core owns that type.
        BackendFactory m_createGpuBackend;
        bool m_configFolderExists;
        // The form whose loop ends the application when it returns - see claimRootLoop.
        const IForm* m_rootLoopForm{ nullptr };
        AnimationController m_animator{};
        // The application wears the default theme until it is told otherwise. The baked set
        // beside it is filled by ThemesManager before any window exists.
        AppTheme m_theme{};
        // **What every window is painted from**: part way between the two below while a crossing
        // runs, and the incoming set once it has landed.
        BakedColors m_bakedColors{};
        StyleMetrics m_styleMetrics{}; // what every window is laid out from
        // What the crossing started from - what stood on the screen when it did, itself part
        // way between two sets where a crossing was already running - and what it heads to.
        BakedColors m_outgoingColors{};
        BakedColors m_incomingColors{};
        // How far the crossing has come, and how far its lightness has - two of them because
        // lightness runs on a slot of its own. Both rest at 1, where what is worn is the
        // incoming set.
        float m_crossingFactor{ 1.0f };
        float m_lightnessFactor{ 1.0f };
        // Either factor moved in this tick; the repaint waits for the tick so it is made once.
        bool m_bakedColorsPending{ false };
        // **What is worn**, as an address and a lightness, which is what tells an edit from a
        // crossing.
        const AppTheme* m_taken{ nullptr };
        Lightness m_takenLightness{ k_darkLightness };
        Dom::Document<Dom::FileFormat::ClaFi> m_config;
        Dom::Section& m_interface{ m_config.childSection(k_interfaceSectionName) };
        ThemePathNode& m_themePath{
            *(static_cast<ThemePathNode*>(m_interface.child(k_themeNodeName))) };
        ColorModeNode& m_colorMode{
            *(static_cast<ColorModeNode*>(m_interface.child(k_colorModeNodeName))) };
        // Null where the schema carries no such node - see coreConfigSchema, which is the one
        // place the node's presence is decided.
        BackendChoiceNode* m_backendChoice{ backendChoiceIn(m_config) };
        // **Which backend every window draws through now.** Taken from the node above while the
        // context is built, so a stored answer is what the first window stands on rather than
        // something switched to once it is up.
        bool m_usingGpu{ false };
        ScopedEventConnection m_backendChoiceConnection{};
        // Null where the schema carries no such node - see coreConfigSchema, which is the one
        // place the node's presence is decided.
        RenderScaleNode* m_renderScale{ renderScaleIn(m_config) };
        // **The share the scene is drawn at.** Taken from the node above while the context is
        // built, so a stored share is what the first frame is drawn at rather than one it is
        // moved to once it is up.
        int m_renderScalePercent{ k_defaultRenderScalePercent };
        ScopedEventConnection m_renderScaleConnection{};
        ScaleNode& m_scale{
            *(static_cast<ScaleNode*>(m_interface.child(k_scaleNodeName))) };
        // **The percent every window is drawn at.** Taken from the node above while the context is
        // built, so a stored size is what the first window opens at rather than one it is moved
        // to once it is up.
        int m_scalePercent{ k_defaultScalePercent };
        ScopedEventConnection m_scaleConnection{};
        AlwaysShowFocusNode& m_alwaysShowFocus{
            *(static_cast<AlwaysShowFocusNode*>(m_interface.child(k_alwaysShowFocusNodeName))) };
        bool m_focusAlwaysShown{ false };
        ScopedEventConnection m_alwaysShowFocusConnection{};
        IntSize m_playbackDisplaySize{};
        double m_playbackDisplayRate{ k_fallbackFrameRate };
        EventDispatcher m_events{};
    };

    // ThemeSwitchEvent

    ThemeSwitchEvent::ThemeSwitchEvent(ThemeSwitchKind kind)
        :
        m_kind{ kind }
    {
    }

    // AppContext

    AppContext::AppContext(Platform& platform, const Text& appName, const std::wstring_view publisher,
        const Text& description, const std::wstring_view version, const std::wstring_view site,
        const UpdateSource& updates, ElementTable elements,
        const std::filesystem::path& configPath, BackendFactory createGpuBackend,
        const bool offersRenderScale, const AppDefaults& defaults, Dom::Dt::Section&& schema)
        :
        AppContext{ std::move(schema), platform, appName, publisher, description, version, site,
            updates, std::move(elements), configPath, createGpuBackend, offersRenderScale, defaults }
    {
    }

    AppContext::AppContext(Platform& platform, const Text& appName, const std::wstring_view publisher,
        const Text& description, const std::wstring_view version, const std::wstring_view site,
        const UpdateSource& updates, ElementTable elements,
        const std::filesystem::path& configPath, BackendFactory createGpuBackend,
        const bool offersRenderScale, const AppDefaults& defaults, const Dom::Dt::Section& schema)
        :
        AppContext{ schema, platform, appName, publisher, description, version, site,
            updates, std::move(elements), configPath, createGpuBackend, offersRenderScale, defaults }
    {
    }

    template<typename Schema>
    AppContext::AppContext(Schema&& schema, Platform& platform, const Text& appName,
        const std::wstring_view publisher, const Text& description, const std::wstring_view version,
        const std::wstring_view site, const UpdateSource& updates, ElementTable elements,
        const std::filesystem::path& configPath, BackendFactory createGpuBackend,
        const bool offersRenderScale, const AppDefaults& defaults)
        :
        m_platform{ platform },
        m_appName{ appName },
        m_publisher{ publisher },
        m_description{ description },
        m_version{ version },
        m_site{ site },
        m_elements{ std::move(elements) },
        m_updateCheck{ updates, version },
        m_createGpuBackend{ createGpuBackend },
        m_configFolderExists{ std::filesystem::exists(configPath.parent_path()) },
        m_config{ configPath, Dom::AutoSave::No,
            Dom::Dt::Section{
                std::forward<Schema>(schema),
                coreConfigSchema(createGpuBackend != nullptr, offersRenderScale,
                    m_updateCheck.isConfigured(), defaults)
            },
            Dom::WriteDefaults::No
        }
    {
        connectStandardLinks();
        connectBackendChoice();
        connectRenderScale();
        connectScale();
        connectUpdateCheck(updates);
        connectAlwaysShowFocus();
    }

    AppContext::~AppContext()
    {
        // A crossing outlives nothing: its callback reaches back into this context.
        m_animator.stop(this);
        m_animator.clearTickEndListener(this);
    }

    template<typename... Caption>
    Text AppContext::fileLink(const std::filesystem::path& path, Caption&&... caption) const
    {
        Text label{};
        if constexpr (sizeof...(Caption) == 0)
        {
            label << path.wstring();
        }
        else
        {
            (label << ... << std::forward<Caption>(caption));
        }
        if (path.empty() || path.native().find(std::filesystem::path::value_type{}) != path.native().npos)
        {
            return label;
        }
        std::error_code error;
        std::filesystem::path target = std::filesystem::absolute(path, error);
        if (error)
        {
            return label;
        }
        target.make_preferred();
        if (!std::filesystem::exists(target, error))
        {
            const std::wstring full = target.wstring();
            target = nearestDirectory(target.parent_path(), error);
            if (error)
                return Text{ full };
            const auto entry = m_fileLinks.emplace(target.wstring()).first;
            Text result{ LinkText{ *entry, *entry } };
            result << std::wstring_view{ full }.substr(entry->size());
            return result;
        }
        const auto entry = m_fileLinks.emplace(target.wstring()).first;
        return Text{ LinkText{ *entry, label } };
    }

    bool AppContext::registerLinkHandler(const std::wstring_view scheme, LinkHandler handler)
    {
        std::wstring spelling{ scheme };
        spelling.push_back(L':');
        if (!handler || Url::schemeOf(spelling) != scheme || scheme.empty())
            return false;
        const Url url = Url::Build(scheme, {});
        return m_linkHandlers.try_emplace(url.scheme(), std::move(handler)).second;
    }

    bool AppContext::openLink(const std::wstring_view target, IForm* source,
        const InputStamp stamp) const
    {
        const auto file = m_fileLinks.find(target);
        if (file != m_fileLinks.end())
        {
            Platform::shellExecute(source, *file);
            return true;
        }
        if (Url::schemeOf(target).empty())
            return false;
        const std::optional<Url> url = Url::Parse(target);
        return url && openLink(*url, source, stamp);
    }

    bool AppContext::openLink(const Url& url, IForm* source, const InputStamp stamp) const
    {
        const auto handler = m_linkHandlers.find(url.scheme());
        return handler != m_linkHandlers.end() && handler->second(url, source, stamp);
    }

    void AppContext::connectStandardLinks()
    {
        const auto openWeb = [](const Url& url, IForm* source, InputStamp) {
            if (!url.authority() || url.authority()->empty())
                return false;
            Platform::shellExecute(source, url.str());
            return true;
        };
        registerLinkHandler(L"http", openWeb);
        registerLinkHandler(L"https", openWeb);
        registerLinkHandler(L"mailto", [](const Url& url, IForm* source, InputStamp) {
            if (url.authority())
                return false;
            Platform::shellExecute(source, url.str());
            return true;
        });
    }

    // **The Performance section stands where either choice lives.** The backend node requires a
    // GPU backend; the render scale node requires an application that offers one. The UpdateCheck
    // section requires an update source. Every node starts on the answer the application states in
    // its AppDefaults - see ApplicationProperties.
    Dom::Dt::Section AppContext::coreConfigSchema(const bool withGpuBackend,
        const bool withRenderScale, const bool withUpdateCheck, const AppDefaults& defaults)
    {
        Dom::Dt::Section section = {};
        auto interfaceSection = std::make_unique<Dom::Dt::Section>(
            k_interfaceSectionName,
            Dom::Dt::Value{ k_themeNodeName, std::wstring{ k_defaultThemePath } },
            Dom::Dt::Value{ k_colorModeNodeName, defaults.colorMode },
            Dom::Dt::Value{ k_scaleNodeName, k_defaultScalePercent },
            Dom::Dt::Value{ k_alwaysShowFocusNodeName, false });
        section.children.push_back(std::move(interfaceSection));
        if (withGpuBackend || withRenderScale || defaults.frameLimit)
        {
            auto performanceSection = std::make_unique<Dom::Dt::Section>(k_performanceSectionName);
            if (withGpuBackend)
            {
                performanceSection->children.push_back(
                    std::make_unique<Dom::Dt::Value<BackendChoice>>(
                        k_backendChoiceNodeName, defaults.backend));
            }
            if (withRenderScale)
            {
                performanceSection->children.push_back(std::make_unique<Dom::Dt::Value<int>>(
                    k_renderScaleNodeName, defaults.renderScalePercent));
            }
            if (defaults.frameLimit)
            {
                performanceSection->children.push_back(std::make_unique<Dom::Dt::Value<double>>(
                    L"FrameLimit", *defaults.frameLimit));
                performanceSection->children.push_back(std::make_unique<Dom::Dt::Value<int>>(
                    L"DetectedRefreshMilliHz", 0));
            }
            section.children.push_back(std::move(performanceSection));
        }
        if (withUpdateCheck)
        {
            section.children.push_back(std::make_unique<Dom::Dt::Section>(
                k_updateCheckSectionName, UpdateCheck::createConfigSchema()));
        }
        return section;
    }

    // The section stands only where the node does - see coreConfigSchema.
    AppContext::BackendChoiceNode* AppContext::backendChoiceIn(Dom::Section& config)
    {
        if (!config.child(k_performanceSectionName))
            return nullptr;
        Dom::Section& performance = config.childSection(k_performanceSectionName);
        return static_cast<BackendChoiceNode*>(performance.child(k_backendChoiceNodeName));
    }

    // The connection is destroyed before the config node it observes.
    void AppContext::connectBackendChoice()
    {
        if (!m_backendChoice)
        {
            return;
        }
        m_usingGpu = m_backendChoice->get() == BackendChoice::Gpu;
        m_backendChoiceConnection = m_backendChoice->onChange(
            [this](Dom::ChangeEvent&) {
                stateBackend(m_backendChoice->get() == BackendChoice::Gpu);
            });
    }

    // **A window is built on what the application is wearing at that moment**, so one opened after
    // a switch matches the windows that swapped. m_usingGpu stands only where a factory does - the
    // node it is read from is in the schema on that condition alone.
    std::unique_ptr<Graphics::IBackend> AppContext::createBackend(IPlatformWindow& window,
        IntSize size) const
    {
        return createBackend(window, size, m_usingGpu ? BackendChoice::Gpu : BackendChoice::Cpu);
    }

    std::unique_ptr<Graphics::IBackend> AppContext::createBackend(IPlatformWindow& window,
        IntSize size, BackendChoice choice) const
    {
        if (choice == BackendChoice::Gpu && m_createGpuBackend)
            return m_createGpuBackend(window, size);
        return makeBackend<Graphics::Cpu::CpuBackend>(window, size);
    }

    // **The answer moves once and every window hears it.** A form takes it at the top of its next
    // frame rather than here - see FormBase::stateBackend - so a switch asked for from inside a
    // click cannot land between the passes of a frame that is being painted.
    void AppContext::stateBackend(const bool useGpu)
    {
        const bool wanted = useGpu and gpuAvailable();
        if (wanted == m_usingGpu)
            return;
        m_usingGpu = wanted;
        m_events.emit<BackendSwitchEvent>();
    }

    // **The render scale is one of the offered shares or it is not a scale at all**: a config is
    // text the user is free to edit, and the Settings page has a button for each of them.
    AppContext::RenderScaleNode* AppContext::renderScaleIn(Dom::Section& config)
    {
        if (!config.child(k_performanceSectionName))
            return nullptr;
        Dom::Section& performance = config.childSection(k_performanceSectionName);
        return static_cast<RenderScaleNode*>(performance.child(k_renderScaleNodeName));
    }

    Dom::Value<double>* AppContext::frameLimit()
    {
        if (!m_config.child(k_performanceSectionName))
            return nullptr;

        return static_cast<Dom::Value<double>*>(m_config.childSection(k_performanceSectionName).child(L"FrameLimit"));
    }

    Dom::Value<int>* AppContext::detectedRefreshMilliHz()
    {
        if (!frameLimit())
            return nullptr;
        return static_cast<Dom::Value<int>*>(m_config.childSection(k_performanceSectionName).child(L"DetectedRefreshMilliHz"));
    }

    int AppContext::renderScaleNear(const int percent)
    {
        int nearest = k_renderScalePercents.front();
        int distance = std::abs(percent - nearest);
        for (const int offered : k_renderScalePercents)
        {
            const int offeredDistance = std::abs(percent - offered);
            if (offeredDistance < distance)
            {
                nearest = offered;
                distance = offeredDistance;
            }
        }
        return nearest;
    }

    // The connection is destroyed before the config node it observes.
    void AppContext::connectRenderScale()
    {
        if (!m_renderScale)
        {
            return;
        }
        const int stored = m_renderScale->get();
        m_renderScalePercent = renderScaleNear(stored);
        if (m_renderScalePercent != stored)
        {
            m_renderScale->set(m_renderScalePercent);
        }
        m_renderScaleConnection = m_renderScale->onChange(
            [this](Dom::ChangeEvent&) {
                stateRenderScale(m_renderScale->get());
            });
    }

    // **The answer is kept where the next frame reads it**, and a value between two offered shares
    // is brought to the nearer one and written back, so the button row and the frame agree.
    void AppContext::stateRenderScale(const int percent)
    {
        const int wanted = renderScaleNear(percent);
        if (wanted == m_renderScalePercent)
        {
            return;
        }
        m_renderScalePercent = wanted;
        if (m_renderScale->get() != wanted)
        {
            m_renderScale->set(wanted);
        }
    }

    // **The node is what the answer travels on**, the same as the backend's: the Settings slider
    // writes it and the change arrives here. The connection is a member so that it goes before
    // the config the node stands in.
    void AppContext::connectScale()
    {
        m_scalePercent = std::clamp(m_scale.get(), k_minScalePercent, k_maxScalePercent);
        m_scaleConnection = m_scale.onChange(
            [this](Dom::ChangeEvent&) {
                stateScale(m_scale.get());
            });
    }

    // **The answer moves once and every window hears it.** The percent is brought inside the band
    // first: the config is text the user is free to edit, and a window drawn at a factor outside
    // it is one nothing on it can be reached in.
    void AppContext::stateScale(const int percent)
    {
        const int wanted = std::clamp(percent, k_minScalePercent, k_maxScalePercent);
        if (wanted == m_scalePercent)
            return;
        m_scalePercent = wanted;
        m_events.emit<ScaleSwitchEvent>();
    }

    void AppContext::connectUpdateCheck(const UpdateSource& updates)
    {
        if (!m_updateCheck.isConfigured())
            return;
        m_updateCheck.bindConfig(m_config.childSection(k_updateCheckSectionName),
            configFolder() / updates.historyFile);
    }

    void AppContext::connectAlwaysShowFocus()
    {
        m_focusAlwaysShown = m_alwaysShowFocus.get();
        m_alwaysShowFocusConnection = m_alwaysShowFocus.onChange(
            [this](Dom::ChangeEvent&) {
                stateAlwaysShowFocus(m_alwaysShowFocus.get());
            });
    }

    void AppContext::stateAlwaysShowFocus(const bool always)
    {
        if (always == m_focusAlwaysShown)
            return;
        m_focusAlwaysShown = always;
        m_events.emit<FocusVisibilitySwitchEvent>();
    }


    std::filesystem::path AppContext::configFolder() const
    {
        return m_config.path().parent_path();
    }

    // **The folder is the permission**, and this is the only place one is made. An application with
    // nowhere to put it - no appDataPath - has no folder to offer and asks for nothing.
    void AppContext::ensureConfigFolder()
    {
        if (m_configFolderExists)
            return;
        const std::filesystem::path folder = configFolder();
        if (folder.empty())
            return;
        std::filesystem::create_directories(folder);
        m_configFolderExists = true;
        m_events.emit<ConfigFolderSwitchEvent>();
    }

    // **Everything under the folder goes**, because the folder is what the user was asked about: a
    // permission withdrawn is not withdrawn from one file. The publisher's folder above it goes
    // with it once it is empty: an application that has stopped storing should leave nothing
    // behind, and a publisher folder still holding another application's settings or the shared
    // themes directory is not empty and stays.
    //
    // **The application data root is the floor.** Where a publisher is unnamed the folder above
    // this one **is** that root, shared with every other publisher, and its being empty says
    // nothing about who may still want it.
    void AppContext::deleteConfigFolder()
    {
        std::error_code error;
        deleteConfigFolder(error);
    }

    void AppContext::deleteConfigFolder(std::error_code& error)
    {
        error.clear();
        if (!m_configFolderExists)
            return;
        const std::filesystem::path folder = configFolder();
        std::filesystem::remove_all(folder, error);
        if (error)
            return;
        m_configFolderExists = false;
        m_events.emit<ConfigFolderSwitchEvent>();

        std::error_code cleanup;
        const std::filesystem::path publisher = folder.parent_path();
        if (publisher.empty())
            return;
        if (std::filesystem::equivalent(publisher, Platform::appDataPath(), cleanup) || cleanup)
            return;
        if (!std::filesystem::is_empty(publisher, cleanup) || cleanup)
            return;
        std::filesystem::remove(publisher, cleanup);
    }

    // **Nothing is asked for without the folder.** A placement is stored in the config, and on a
    // platform where the display server keeps it, against an id the config holds - so before the
    // user has allowed storing there is nothing to restore from, and no id may be created.
    void AppContext::restoreFormPlacement(std::wstring_view formName, IForm& form)
    {
        if (!m_configFolderExists)
            return;
        Platform::restoreFormPlacement(m_config.childSection(k_formsSectionName), formName, form);
    }

    // Written whether or not the folder exists: the config reaches the disk only through an
    // application that saves it, and that is where the folder decides.
    //
    // **The session is asked for here when it was not asked for at the restore.** The folder can be
    // made while the application runs - Keep settings on this PC - and a window standing since
    // before it was never named to a session. It is named now, while it is still up, so that the
    // compositor has its place to give back on the next launch.
    void AppContext::storeFormPlacement(std::wstring_view formName, IForm& form)
    {
        if (m_configFolderExists)
            Platform::addFormToSession(formName, form);
        Platform::storeFormPlacement(m_config.childSection(k_formsSectionName), formName, form);
    }

    // **The first loop entered is the one the application stands on**, so a nested one - a dialog,
    // a menu, an in-place editor - never takes it, and the form holding it ends the run by closing.
    bool AppContext::claimRootLoop(const IForm& form)
    {
        if (m_rootLoopForm)
            return false;
        m_rootLoopForm = &form;
        return true;
    }

    void AppContext::releaseRootLoop(const IForm& form)
    {
        if (m_rootLoopForm != &form)
            return;
        m_rootLoopForm = nullptr;
    }

    // **One repaint to a tick.** Both slots reach this while a mode is crossing, and a set blended
    // and painted from the first of them is overwritten by the second before anyone sees it -
    // half the painting of the first 330 ms of every light-dark crossing. Outside a tick there
    // is nothing to wait for and the answer is stated at once.
    void AppContext::stateBakedColors()
    {
        if (m_animator.ticking())
        {
            m_bakedColorsPending = true;
            return;
        }
        m_bakedColorsPending = false;
        m_bakedColors = blend(m_outgoingColors, m_incomingColors, m_crossingFactor,
            m_lightnessFactor);
        m_events.emit<ThemeSwitchEvent>(ThemeSwitchKind::CrossingFrame);
    }

    bool AppContext::crossing() const
    {
        return m_animator.isActive(AnimationSlots::ThemeSwitch)
            or m_animator.isActive(AnimationSlots::ThemeLightness);
    }

    void AppContext::takeTheme(const AppTheme& theme, const BakedColors& colors,
        const StyleMetrics& metrics)
    {
        if (colors.rules.table != &m_elements || metrics.table != &m_elements)
        {
            noReach("Theme rules and metrics must use the application element table.");
        }

        // **The same theme at the same lightness stated again is an edit.** The lightness is not an
        // edit: it inverts everything a set states, so the same theme in the other mode is a
        // crossing.
        const bool edited = &theme == m_taken and colors.lightness == m_takenLightness;
        m_taken = &theme;
        m_takenLightness = colors.lightness;
        m_theme = theme;

        if (m_styleMetrics != metrics)
        {
            m_styleMetrics = metrics;
            m_events.emit<StyleMetricsSwitchEvent>();
        }

        // **An edit restates what is worn**, and while a crossing runs what is worn is not the set
        // it is heading to - so an edit arriving then is a restatement of that destination and the
        // crossing carries on to it. Landing it instead would put the destination on the screen
        // until the next tick took it back off, which is what a preview committed through the
        // config path does: the item was tried on, and the commit states the same theme again.
        if (edited and crossing())
        {
            m_incomingColors = colors;
            return;
        }

        // Nothing is crossing, so an edit lands at once - which is what keeps a slider drag glued
        // to the pointer. A crossing nobody can see is not made either: no window exists until
        // the first form is built, and that is the state an application loads its theme in.
        if (edited or !m_events.hasListeners<ThemeSwitchEvent>())
        {
            m_bakedColors = colors;
            m_events.emit<ThemeSwitchEvent>(ThemeSwitchKind::Taken);
            return;
        }

        // The crossing starts from what is on the screen, so a theme arriving while one is
        // running leaves nothing to reconcile - there is no half way rule to choose and no
        // reversal case, because the set being left is a value and not a name. Stopping first
        // is what starts the factor over: a request naming the end value a running animation
        // already heads to is that animation, and would carry on from where it had reached.
        m_outgoingColors = m_bakedColors;
        m_incomingColors = colors;
        // **An axis two sets agree on has nothing to cross**, so its slot is left alone and its
        // factor states the answer outright. Two themes worn in one mode agree on the lightness;
        // one theme worn in the two modes agrees on every color - and a slot run over an axis
        // that does not move paints every form for a picture that has already stopped.
        const bool crossesColors = !sameColors(m_outgoingColors, m_incomingColors);
        const bool crossesLightness = m_outgoingColors.lightness != m_incomingColors.lightness;
        m_crossingFactor = crossesColors ? 0.0f : 1.0f;
        m_lightnessFactor = crossesLightness ? 0.0f : 1.0f;

        m_animator.stop(this, AnimationSlots::ThemeSwitch);
        m_animator.stop(this, AnimationSlots::ThemeLightness);

        // Neither axis moves, so there is no crossing to make and the set is worn at once. Two
        // themes stating the same colors at the same lightness are the same picture, whatever
        // else tells them apart.
        if (!crossesColors and !crossesLightness)
        {
            m_bakedColors = colors;
            m_events.emit<ThemeSwitchEvent>(ThemeSwitchKind::Taken);
            return;
        }

        m_animator.setTickEndListener(this,
            [this]() {
                if (m_bakedColorsPending)
                    stateBakedColors();
            });
        if (crossesColors)
        {
            m_animator.start(this, AnimationSlots::ThemeSwitch, 0.0f, 1.0f,
                [this](AnimateParams& params) {
                    m_crossingFactor = params.value;
                    stateBakedColors();
                });
        }
        if (crossesLightness)
        {
            m_animator.start(this, AnimationSlots::ThemeLightness, 0.0f, 1.0f,
                [this](AnimateParams& params) {
                    m_lightnessFactor = params.value;
                    stateBakedColors();
                });
        }
    }


}
