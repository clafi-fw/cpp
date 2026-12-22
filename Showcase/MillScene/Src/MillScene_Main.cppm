module;
#include <cstdio>
#include <cstring>
export module MillScene_App.Main;

import ClaFiApps.SceneViewPanel;
import ClaFiApps.StarterTheme;

import MillScene_App.Icon;
import MillScene_App.Options;

import ClaFi.App.ApplicationProperties;
import ClaFi.App.CommandLine;
import ClaFi.App.WindowApplication;
import ClaFi.App.AppMenu;
import ClaFi.App.Settings;

import ClaFi.PathArt.Controls.SceneOptions;
import ClaFi.Controls.Base.ButtonBase;
import ClaFi.PathArt.Scenes;
import ClaFi.PathArt.Scene;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.PathArt.ThemeBlend;
import ClaFi.PathArt.Themes;
import ClaFi.PathArt.Types;

import ClaFi.Diagnostic.Benchmark;
import ClaFiApps.PlaybackClock;
import ClaFi.Diagnostic.FpsChart;

import ClaFi.Controls.Panel;
import ClaFi.Controls.DialogTitle;
import ClaFi.Controls.Stack;
import ClaFi.Controls.AppButton;
import ClaFi.Controls.Label;
import ClaFi.Controls.SplitButton;
import ClaFi.Controls.Button;
import ClaFi.Controls.Menu;

import ClaFi.Icons.DoorIcon;

import ClaFi.Core.Context.DrawIconEvent;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;

import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Dom_StdSerializers;
import ClaFi.Core.DomEngine_Dt;
import ClaFi.Core.DomEngine;

import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Cpu.Canvas;
import ClaFi.Core.Graphics.Types;

import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.Foundation;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Animation;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

// **Nothing here names a platform or a backend.** What the project file keeps is the entry point
// its operating system asks for and the two types the application is built out of; everything
// else - the form, its size, its title and what is built into it - stands here and would run over
// any platform the framework has.
namespace MillScene_App
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;
    using namespace ::ClaFi::PathArt::Controls;

    // The scenes stand as tiles in rows of four, the mill first.
    constexpr std::size_t k_sceneTilesPerRow{ 4 };
    // A tile's picture slot is wider than the figure it centers, room for a name on one line.
    constexpr IconSize k_sceneIconSize{ 96.0f, 64.0f };
    constexpr float k_sceneTilePadding{ 6.0f };
    constexpr float k_scenePadding{ 8.0f };
    constexpr float k_choiceButtonHeight{ 82.0f };
    constexpr float k_choiceIconSize{ 52.0f };
    constexpr float k_canvasSwitchHeight{ 28.0f };
    // The units and the chart's readings are written at this share of the readout's ink.
    constexpr float k_mutedInkOpacity{ 0.67f };
    // A scene taken up fades in over the one before it, as long as a theme's crossfade.
    constexpr float k_sceneFadeSeconds{ 0.555f };
    // A theme is worn through a crossfade timed on the clock, so a render waits this long and
    // lands its last step rather than writing a half-worn blend.
    constexpr std::chrono::milliseconds k_themeCrossfade{ 600 };
    constexpr int k_outgoingSceneImage{ 0 }; // the kept image the scene being left fades out of
    constexpr int k_pausedFrameImageId{ 1 };

    constexpr std::wstring_view k_linkScheme{ L"millscene" };

    // **What the picked scene theme is kept under**, and it is kept by name: an index moves the
    // moment the list gains a theme, and a name is what a config file read by hand should show.
    export constexpr std::wstring_view k_sceneThemeNodeName{ L"SceneTheme" };
    constexpr std::wstring_view k_weatherEffectNodeName{ L"WeatherEffect" };
    constexpr std::wstring_view k_lightningNodeName{ L"Lightning" };
    // What the picked scene is kept under, by name for the same reasons as the theme.
    export constexpr std::wstring_view k_sceneNodeName{ L"Scene" };
    // What the scenes keep their views and choices under, a section for each by its name.
    export constexpr std::wstring_view k_sceneViewsNodeName{ L"SceneViews" };

    // Enters fullscreen from a window, and leaves it for the placement the window had.
    void toggleFullscreen(FormBase&);

    class ScenePanel : public ClaFiApps::SceneViewPanel
    {
    public:
        using SceneViewPanel::SceneViewPanel;
    protected:
        [[nodiscard]] FloatRect contextMenuAnchor() const override;
        void paintSurface(PaintEvent&) override;
        void unhandledDoubleClick(NestedDoubleClickEvent&) override;
    };

    export class MillSceneForm : public Panel
    {
    public:
        MillSceneForm(const CreateParams& params, LaunchOptions&& launch);
    private:
        // Draw time and frame rate over the span the chart shows
        struct RecentFrameMetrics
        {
            double averagePaintTimeMs{ 0.0 };
            double fps{ 0.0 };
        };
    private:
        void detectGraphicsSettings(Control& owner);
        void paintScene(PaintEvent&);
        void captureOutgoingFrame(PaintEvent&);
        // Whether the scene is drawn at a share below the panel's own pixels this frame.
        [[nodiscard]] bool usesReducedRenderScale(const Graphics::Canvas&) const;
        // Draws the shown scene into `bounds`, through its own smaller canvas where the render
        // scale names a share below the whole. See Context
        void drawScene(PathArt::Scene&, Graphics::Canvas&, const FloatRect& bounds, Color background,
            PathArt::SceneTime, int scalePercent);
        // The pixels the scene is drawn at, the panel's own where the setting names all of it.
        [[nodiscard]] static IntSize sceneRenderSize(const FloatRect& bounds, int scalePercent);
        // Lays `pixels` over `bounds`, each panel pixel the box average of the sources it covers.
        void drawScaledPixels(Graphics::Canvas&, const Graphics::Bitmap& pixels,
            const FloatRect& bounds);
        // The params the scene is prepared with: its own smaller bounds, or the panel's own.
        [[nodiscard]] PathArt::SceneParams sceneParamsFor(const Graphics::Canvas&,
            const FloatRect& bounds) const;
        void advanceSceneFade();
        void advanceSceneTime();
        // The picker's scenes: the mill at 0, then the others in their order.
        [[nodiscard]] PathArt::Scene& sceneAt(std::size_t index);
        [[nodiscard]] std::size_t sceneCount() const;
        void previewScene(std::size_t index);
        void pickScene(std::size_t index);
        // The readout's colors and the chart's, as the shown scene states them.
        void applySceneColors();
        [[nodiscard]] Color mutedReadoutInk() const;
        void applyThemeToScenes(std::size_t themeIndex);
        void previewSceneTheme(std::size_t index);
        // One pick for every scene that offers themes, which every theme picker shows.
        void pickSceneTheme(std::size_t index);
        void applyWeather(const PathArt::SceneWeather&);
        void pickWeather(const PathArt::SceneWeather&);
        // The scene the look picker serves: the first that offers looks, none where none does.
        [[nodiscard]] std::optional<std::size_t> firstSceneIndexWithLooks();
        // Previews a look by its SceneLook index.
        void previewLook(std::size_t index);
        void pickLook(std::size_t index);
        void rebuildCanvasChoices();
        void selectSceneOption(std::size_t sceneIndex, std::size_t choiceIndex, std::size_t option);
        void toggleSceneSwitch(PathArt::Scene&, std::size_t switchIndex);
        // Whether a scene offers an option: themes, a look, a choice, a switch.
        [[nodiscard]] bool sceneOffersOptions(std::size_t index);

        // The Scene page of the backstage: the tiles a scene is picked on.
        void buildScenePickerPage(AppMenuPage&);
        // The page closes on a double click. The context menu stays open.
        void addSceneTileList(StackPanel& column, SingleSelectionStackView*& scenePicker,
            bool closesOnDoubleClick);
        void storeScene();
        void restoreSceneTheme();
        void storeSceneTheme();
        void storeWeather();
        void restoreLook();
        // Each scene that keeps its view takes it back from its section of SceneViews.
        void restoreSceneViews();
        void storeSceneViews();
        void storeSceneView(const PathArt::Scene&);

        void logFrameMetrics();
        // Refreshes the performance readout before each frame.
        void updateMetricsReadout();
        [[nodiscard]] RecentFrameMetrics recentFrameMetrics() const;
        void buildMetricsTooltip(AdjustTooltipEvent&);

        // The ways in and out of full screen, the bars following; answers the full-screen toggle.
        [[nodiscard]] Action& connectFullscreen();
        // Shows the title bar and the strip under the scene in a window, and neither fullscreen.
        void updateFullscreenLayout();
        // Populates the Scene submenu in the context menu.
        void buildScenePickerSubmenu(Menu& list);
        void showSceneOptionsMenu(SplitButton& button, std::size_t sceneIndex);
        void populateSceneOptionsMenu(Menu&, std::size_t sceneIndex);

        void showSceneContextMenu(ContextPopupEvent&, Action& fullscreenToggle);

    private:
        LaunchOptions m_launchOptions;
        DialogTitle& m_titleBar{ createTopBar<DialogTitle>(
            appContext().appName())
        };

        std::size_t m_selectedSceneIndex{ m_launchOptions.sceneIndex };
        // A preview can change the requested scene until the next full paint displays it.
        std::size_t m_requestedSceneIndex{ m_selectedSceneIndex };
        std::size_t m_displayedSceneIndex{ m_selectedSceneIndex };
        PathArt::SceneReadoutColors m_readoutColors{};
        std::size_t m_selectedSceneThemeIndex{ 0 };
        PathArt::SceneWeather m_weather{};
        // Closing during a preview saves the last accepted look.
        PathArt::SceneLook m_selectedLook{ PathArt::SceneLook::Realistic };

        // The backstage's Scene page, refilled every time that page is built: a pick repaints the
        // button it left as well as the one it took, and the stack is what the preview returns to.
        SingleSelectionStackView* m_pageScenePicker{};
        SingleSelectionStackView* m_submenuScenePicker{}; // Set while the submenu is open.
        SubmenuOpener* m_sceneOptionsSubmenuOpener{};
        std::optional<std::size_t> m_optionsMenuSceneIndex{};
        // Limit frame metrics on stderr to one line per second.
        Diagnostic::TimePoint m_lastMetricsTrace{ Diagnostic::Clock::now() };

        Diagnostic::FpsBenchmark m_fpsBenchmark{};

        // The time the scene is drawn at.
        PathArt::SceneTime m_sceneTime{};
        PathArt::SceneTime m_savedLoopTime{};
        // What the last frame was drawn with; the scene is prepared once two frames running agree.
        PathArt::SceneParams m_lastSceneParams{};
        // The canvas the scene is drawn into when the render scale names a share below the whole,
        // and the size it stands at. See drawScene
        std::unique_ptr<Graphics::Canvas> m_sceneRenderCanvas{};
        IntSize m_sceneRenderCanvasSize{};
        // The share the last frame was drawn at, so a change starts the readings again.
        int m_lastRenderScalePercent{ AppContext::k_defaultRenderScalePercent };
        // How much of the frame is the shown scene; the kept picture of the one before is the rest.
        float m_sceneFadeProgress{ 1.0f };
        // When the shown scene began to fade in; empty once it covers the frame.
        std::optional<Diagnostic::TimePoint> m_sceneFadeStart{};
        Diagnostic::TimePoint m_lastCycleUpdate{ Diagnostic::Clock::now() };

        AppButton& m_appButton{ m_titleBar.createLeftBar<AppButton>(
            VerticalAlign::Center,
            AppButton::OnDrawIcon{ AppIcon::drawIcon }
        ) };
        ScenePanel& m_scenePanel{ createBody<ScenePanel>(
            NavigationReach::Yes,
            MouseFocus::Self,
            Padding{ k_scenePadding }
        ) };
        ClaFiApps::PlaybackClock m_playbackClock;
        ScopedEventConnection m_graphicsDetectionConnection{};
        bool m_detectingGraphics{};
        bool m_pausedFrameCapturePending{};
        Color m_sceneBackground{};

        StackPanel& m_canvasChoices{ m_scenePanel.createBody<StackPanel>(
            Orientation::Vertical, ItemSizing::Equal, Spacing{ 2 * k_scenePadding }, HorizontalAlign::Left
        ) };
        std::vector<std::function<void()>> m_refreshCanvasChoices;
        float m_paneChoiceButtonHeight{ k_choiceButtonHeight };
        // The tooltip is anchored to the readings and chart. The scene receives drags below them.
        StackPanel& m_readoutBlock{ m_scenePanel.createRightBar<StackPanel>(
            Orientation::Vertical, VerticalAlign::Top
        ) };
        LabelWithTextLayout& m_metricsReadout{ m_readoutBlock.add<LabelWithTextLayout>(
            // **The width is stated**, and it is the chart's. The reading is rewritten every frame,
            // so a readout sized by its own words asks the bar for a new width every time a number
            // gains a digit - and an align pass per frame is paid by the whole form.
            FixedWidth{ Diagnostic::k_fpsChartWidth },
            WordWrap::No
        ) };

        Diagnostic::FpsChart& m_fpsChart{
            m_readoutBlock.add<Diagnostic::FpsChart>(m_fpsBenchmark) };

        // To move the scene away from the bottom edge, so the window rounded corners remain intact.
        // RichControl rather than Spacer, because Spacer doesn't have color
        Control& m_bottomSpacer{ createBottomBar<RichControl>(
            MinSize{ 6.0f },
            Elements::Section
        ) };
    };

    // What the application is called, wherever its name is shown and wherever its config is kept.
    export [[nodiscard]] ApplicationProperties millSceneApplicationProperties();

    // **What this application keeps of its own**, handed to the application beside the framework's
    // schema and merged with it: the picked scene, the theme picked for the scenes that offer
    // themes and the look picked for the scene that offers looks. Empty is no pick yet, and the
    // showcase then opens on the mill in the theme it starts with, and that scene in the look it
    // starts with.
    export [[nodiscard]] Dom::Dt::Section createMillSceneConfigSchema();

    export template <IsPlatform PlatformType, IsOptionalGpuBackend GpuBackend = void>
    class MillSceneApplication : public WindowApplication<PlatformType, GpuBackend>
    {
    public:
        using Base = WindowApplication<PlatformType, GpuBackend>;
    public:
        MillSceneApplication(PlatformType::Params&& platformParams,
            std::vector<std::wstring> arguments);
    public:
        [[nodiscard]] int run();
    };

    template <IsPlatform PlatformType, IsOptionalGpuBackend GpuBackend>
    MillSceneApplication<PlatformType, GpuBackend>::MillSceneApplication(
        typename PlatformType::Params&& platformParams, std::vector<std::wstring> arguments)
        :
        Base{
            std::move(platformParams),
            millSceneApplicationProperties(),
            createMillSceneConfigSchema(),
            k_windowOptions,
            std::move(arguments)
        }
    {
    }

    template <IsPlatform PlatformType, IsOptionalGpuBackend GpuBackend>
    int MillSceneApplication<PlatformType, GpuBackend>::run()
    {
        const CommandLine& commandLine = this->commandLine();
        if (const std::optional<int> answer = handleStandardOptionsAndErrors(commandLine))
        {
            return *answer;
        }

        std::wstring error{};
        const std::wstring savedScene = (this->config() / k_sceneNodeName).template get<std::wstring>();
        std::optional<LaunchOptions> options = parseLaunchOptions(commandLine, savedScene, error);
        if (!options)
        {
            return reportCommandLineMisuse(commandLine, error);
        }

        const std::unique_ptr<Form<MillSceneForm>> form =
            this->template createMainForm<MillSceneForm>(std::move(*options));
        return form->execute();
    }


//-----------------------------------------------------------------------------


void toggleFullscreen(FormBase& form)
{
    form.setFullscreen(!form.isFullscreen());
}

void ScenePanel::paintSurface(PaintEvent& event)
{
    emitEvent(event);
}

void ScenePanel::unhandledDoubleClick(NestedDoubleClickEvent& event)
{
    toggleFullscreen(form());
    event.stopPropagation();
}

void MillSceneForm::paintScene(PaintEvent& event)
{
    Graphics::Canvas& canvas = event.canvas();
    const FloatRect& sceneRect = event.controlBounds();
    const bool scaled = usesReducedRenderScale(canvas);
    const IntSize renderSize = scaled ? sceneRenderSize(sceneRect, appContext().renderScalePercent())
        : sceneRect.dimensions().rounded();
    m_fpsBenchmark.setDimensions(scaled ? renderSize.toFloat() : sceneRect.dimensions());

    // **A change of the share is a change of load**, so the readings start again, as they do for a
    // scene or a theme.
    const int renderScalePercent = appContext().renderScalePercent();
    if (renderScalePercent != m_lastRenderScalePercent)
    {
        m_lastRenderScalePercent = renderScalePercent;
        m_fpsBenchmark.reset();
    }

    // Measure frames that cover more than 80% of the scene. Small repaints, such
    // as a slider update, would inflate the frame rate.
    const IntRect& clipRect = canvas.clipBox().toInt();
    const double clipArea = clipRect.area();
    const double sceneArea = sceneRect.area();
    const bool coversMostOfScene = (clipArea / sceneArea) > 0.8;

    // Wait for a repaint of most of the scene before capturing the outgoing frame.
    const bool switchesScene = coversMostOfScene && m_displayedSceneIndex != m_requestedSceneIndex;
    if (switchesScene)
    {
        captureOutgoingFrame(event);
        if (!sceneAt(m_displayedSceneIndex).offersPlaybackResume())
            m_savedLoopTime = m_sceneTime;
        m_displayedSceneIndex = m_requestedSceneIndex;
        PathArt::Scene& incoming = sceneAt(m_displayedSceneIndex);
        m_sceneTime = incoming.offersPlaybackResume()
            ? incoming.timeAt(incoming.playbackSeconds()) : m_savedLoopTime;
        m_lastCycleUpdate = Diagnostic::Clock::now();
        rebuildCanvasChoices();
        applySceneColors();
    }
    advanceSceneFade();

    advanceSceneTime();
    m_scenePanel.showScene(sceneAt(m_displayedSceneIndex), sceneRect,
        scaled ? FloatRect::FromSize(renderSize.toFloat()) : sceneRect);
    m_scenePanel.advanceView();

    // **A scene keeps its layers for the size it settles on.** While a resize changes the size
    // from one frame to the next the scene draws everything live, and the first frame drawn at an
    // unchanged size prepares it.
    const PathArt::SceneParams sceneParams = sceneParamsFor(canvas, sceneRect);
    if (sceneParams == m_lastSceneParams)
        sceneAt(m_displayedSceneIndex).prepare(sceneParams);
    m_lastSceneParams = sceneParams;

    // **The fade starts once this frame is drawn.** The frame is the kept picture whole, so the
    // scene taken up is not drawn under it, and the time the frame takes - the picture and the
    // new scene's layers - is not taken out of the fade.
    if (switchesScene)
    {
        canvas.drawImage(k_outgoingSceneImage, 1.0f);
        m_sceneFadeProgress = 0.0f;
        m_sceneFadeStart = Diagnostic::Clock::now();
        return;
    }

    const Color background = event.parentEvent()->surfaceRgb();
    m_sceneBackground = background;
    if (coversMostOfScene)
    {
        m_fpsBenchmark.measureFrame([this, &event, background]() {
            drawScene(sceneAt(m_displayedSceneIndex), event.canvas(), event.controlBounds(),
                background, m_sceneTime, appContext().renderScalePercent());
            });
        logFrameMetrics();
    }
    else
    {
        drawScene(sceneAt(m_displayedSceneIndex), canvas, sceneRect,
            background, m_sceneTime, appContext().renderScalePercent());
    }
    if (m_sceneFadeProgress < 1.0f)
        canvas.drawImage(k_outgoingSceneImage, 1.0f - m_sceneFadeProgress);
}

// **The picture kept is the frame the panel shows**, drawn again at the time that frame was drawn
// at. The form's surface goes under it: the mill leaves parts of its frame open and draws on that
// surface. Mid-fade the frame is a blend, so the shown scene is laid over the picture kept before
// at the share it has reached - or whole, where a resize has emptied the kept images.
void MillSceneForm::captureOutgoingFrame(PaintEvent& event)
{
    Graphics::Canvas& canvas = event.canvas();
    const float sceneOpacity =
        canvas.hasImage(k_outgoingSceneImage) ? m_sceneFadeProgress : 1.0f;
    const Graphics::ScopedCanvasImage picture{ canvas, k_outgoingSceneImage };
    const Graphics::ScopedCanvasOpacity layer{ canvas, sceneOpacity };
    const Color background = event.parentEvent()->surfaceRgb();
    canvas.fillRectangle(event.controlBounds(), background);
    drawScene(sceneAt(m_displayedSceneIndex), canvas, event.controlBounds(),
        background, m_sceneTime, appContext().renderScalePercent());
}

bool MillSceneForm::usesReducedRenderScale(const Graphics::Canvas& canvas) const
{
    return appContext().renderScalePercent() < AppContext::k_defaultRenderScalePercent
        && canvas.backend()->type() == Graphics::BackendType::Cpu;
}

IntSize MillSceneForm::sceneRenderSize(const FloatRect& bounds, const int scalePercent)
{
    const float share = static_cast<float>(scalePercent) / 100.0f;
    return Graphics::roundedRenderSize(bounds.dimensions() * share);
}

void MillSceneForm::drawScene(PathArt::Scene& scene, Graphics::Canvas& canvas, const FloatRect& bounds,
    const Color background, const PathArt::SceneTime time, const int scalePercent)
{
    if (scalePercent == 100 || canvas.backend()->type() != Graphics::BackendType::Cpu)
    {
        scene.drawPlayback(canvas, bounds, time);
        return;
    }

    const IntSize renderSize = sceneRenderSize(bounds, scalePercent);
    if (!m_sceneRenderCanvas || m_sceneRenderCanvasSize != renderSize)
    {
        m_sceneRenderCanvas = std::make_unique<Graphics::Canvas>(
            std::make_unique<Graphics::Cpu::CpuBackend>(renderSize));
        m_sceneRenderCanvasSize = renderSize;
    }

    // **What this paint covers, in the render canvas's own pixels.** A partial paint stays a
    // partial paint: only the rows the panel asked for are drawn again and laid in.
    const FloatRect painted = FloatRect::intersection(bounds, canvas.clipBox());
    if (painted.empty())
        return;
    const FloatPoint scale = renderSize.toFloat() / bounds.dimensions();
    const FloatPoint first = (painted.topLeft() - bounds.topLeft()) * scale;
    const FloatPoint last = (painted.bottomRight() - bounds.topLeft()) * scale;
    IntRect dirty = FloatRect::FromPoints(first, last).roundedOut().inflated(1);
    if (!dirty.intersectWith(IntRect::FromSize(renderSize)))
        return;

    const FloatRect renderBounds = FloatRect::FromSize(renderSize.toFloat());
    Graphics::Bitmap* pixels = nullptr;
    m_sceneRenderCanvas->beginPaint(nullptr, dirty);
    m_sceneRenderCanvas->fillRectangle(dirty.toFloat(), background);
    scene.drawPlayback(*m_sceneRenderCanvas, renderBounds, time);
    m_sceneRenderCanvas->endPaint(nullptr, dirty, pixels);
    if (!pixels)
    {
        // A backend that hands back no pixels has no smaller frame to lay in; the panel's own
        // pixels still draw the scene whole.
        scene.drawPlayback(canvas, bounds, time);
        return;
    }
    drawScaledPixels(canvas, *pixels, bounds);
}

namespace
{
    // A destination pixel's box support in one axis: at most two source pixels and their shares
    // in 256ths. See drawScaledPixels
    struct BoxSupport
    {
        int first;
        int second;
        int firstWeight;
        int secondWeight;
    };

    // The source pixels a destination pixel's source interval covers, and their shares.
    BoxSupport boxSupportOf(const float sourceStart, const float sourceStep,
        const int sourceExtent)
    {
        const int first = std::clamp(static_cast<int>(std::floor(sourceStart)), 0,
            sourceExtent - 1);
        const float sourceEnd = sourceStart + sourceStep;
        const int last = std::clamp(static_cast<int>(std::floor(sourceEnd - 1.0e-4f)), 0,
            sourceExtent - 1);
        if (last <= first)
        {
            return { first, first, 256, 0 };
        }
        const float firstOverlap = std::max(0.0f,
            std::min(static_cast<float>(first + 1), sourceEnd)
            - std::max(sourceStart, static_cast<float>(first)));
        const float secondOverlap = std::max(0.0f, sourceEnd - static_cast<float>(first + 1));
        const float total = std::max(firstOverlap + secondOverlap, 0.0001f);
        const int firstWeight = std::clamp(
            static_cast<int>(std::round(firstOverlap / total * 256.0f)), 0, 256);
        return { first, last, firstWeight, 256 - firstWeight };
    }

    // Four channels summed in 256ths, a column of the box under one destination row.
    struct BoxColumn
    {
        int red;
        int green;
        int blue;
        int alpha;
    };
}

void MillSceneForm::drawScaledPixels(Graphics::Canvas& canvas,
    const Graphics::Bitmap& pixels, const FloatRect& bounds)
{
    const FloatRect painted = FloatRect::intersection(bounds, canvas.clipBox());
    if (painted.empty() || pixels.empty() || bounds.empty())
    {
        return;
    }

    const int sourceWidth = pixels.width();
    const int sourceHeight = pixels.height();
    const auto [panelWidth, panelHeight] = bounds.dimensions().rounded();
    const auto [leftIndex, topIndex] = bounds.topLeft().flooredToInt();
    const auto [shareX, shareY] = pixels.size().toFloat() / bounds.dimensions();
    // **Two source pixels for every panel pixel is a block copy**, the box's answer at that
    // ratio, and the one fast enough to keep the 50% share worth taking.
    const bool doubled = panelWidth == 2 * sourceWidth && panelHeight == 2 * sourceHeight
        && bounds.left == static_cast<float>(leftIndex)
        && bounds.top == static_cast<float>(topIndex);
    constexpr int k_stripeRows{ 32 };

    canvas.stagingDraw(painted, [&](const Graphics::PixelView view,
        const Graphics::Matrix3x2&) {
        const IntRect area = view.clippedPixels();
        if (area.empty())
        {
            return;
        }
        const int stripeCount = (area.height() + k_stripeRows - 1) / k_stripeRows;
        if (doubled)
        {
            spreadOverCores(stripeCount, [&](const int stripe) {
                const int top = area.top + stripe * k_stripeRows;
                const int bottom = std::min(top + k_stripeRows, area.bottom);
                std::vector<Color> expanded(panelWidth);
                int expandedSourceRow = -1;
                for (int y = top; y != bottom; ++y)
                {
                    const int sourceRow = (y - topIndex) / 2;
                    if (sourceRow != expandedSourceRow)
                    {
                        const Color* row = pixels.pixel(0, sourceRow);
                        Graphics::expandDoubledRow(
                            { row, static_cast<std::size_t>(sourceWidth) }, expanded);
                        expandedSourceRow = sourceRow;
                    }
                    Color* row = view.scanLineAbs({ area.left, y });
                    std::memcpy(row,
                        expanded.data() + (area.left - leftIndex),
                        static_cast<std::size_t>(area.width()) * sizeof(Color));
                }
            });
            return;
        }

        // The column's shares are the same at every destination row, so they are worked out once.
        std::vector<BoxSupport> horizontal(panelWidth + 1);
        for (int i = 0; i != panelWidth + 1; ++i)
        {
            const float dx = static_cast<float>(leftIndex + i) - bounds.left;
            horizontal[i] = boxSupportOf(dx * shareX, shareX, sourceWidth);
        }
        spreadOverCores(stripeCount, [&](const int stripe) {
            const int top = area.top + stripe * k_stripeRows;
            const int bottom = std::min(top + k_stripeRows, area.bottom);
            std::vector<BoxColumn> columns(sourceWidth);
            for (int y = top; y != bottom; ++y)
            {
                const float dy = static_cast<float>(y) - bounds.top;
                const BoxSupport vertical = boxSupportOf(dy * shareY, shareY, sourceHeight);
                const Color* firstRow = pixels.pixel(0, vertical.first);
                const Color* secondRow = vertical.second != vertical.first
                    ? pixels.pixel(0, vertical.second) : firstRow;
                std::fill(columns.begin(), columns.end(), BoxColumn{});
                for (int u = 0; u != sourceWidth; ++u)
                {
                    columns[u].red = firstRow[u].red * vertical.firstWeight
                        + secondRow[u].red * vertical.secondWeight;
                    columns[u].green = firstRow[u].green * vertical.firstWeight
                        + secondRow[u].green * vertical.secondWeight;
                    columns[u].blue = firstRow[u].blue * vertical.firstWeight
                        + secondRow[u].blue * vertical.secondWeight;
                    columns[u].alpha = firstRow[u].alpha * vertical.firstWeight
                        + secondRow[u].alpha * vertical.secondWeight;
                }
                Color* row = view.scanLineAbs({ area.left, y });
                for (int x = area.left; x != area.right; ++x)
                {
                    const BoxSupport& span = horizontal[x - leftIndex];
                    const BoxColumn& first = columns[span.first];
                    const BoxColumn& second = columns[span.second];
                    const int red = (first.red * span.firstWeight
                        + second.red * span.secondWeight + 32768) >> 16;
                    const int green = (first.green * span.firstWeight
                        + second.green * span.secondWeight + 32768) >> 16;
                    const int blue = (first.blue * span.firstWeight
                        + second.blue * span.secondWeight + 32768) >> 16;
                    const int alpha = (first.alpha * span.firstWeight
                        + second.alpha * span.secondWeight + 32768) >> 16;
                    row[x - area.left] = Color{ static_cast<ColorByte>(red),
                        static_cast<ColorByte>(green), static_cast<ColorByte>(blue),
                        static_cast<ColorByte>(alpha) };
                }
            }
        });
    });
}

PathArt::SceneParams MillSceneForm::sceneParamsFor(const Graphics::Canvas& canvas,
    const FloatRect& bounds) const
{
    if (!usesReducedRenderScale(canvas))
    {
        return PathArt::SceneParams::FromCanvas(canvas, bounds);
    }
    return {
        .bounds = FloatRect::FromSize(sceneRenderSize(bounds, appContext().renderScalePercent()).toFloat()),
        .transform = Graphics::Matrix3x2::Identity(),
        .backend = Graphics::BackendType::Cpu
    };
}

void MillSceneForm::advanceSceneFade()
{
    if (!m_sceneFadeStart)
        return;
    const float seconds =
        std::chrono::duration<float>(Diagnostic::Clock::now() - *m_sceneFadeStart).count();
    m_sceneFadeProgress = smoothStep(0.0f, k_sceneFadeSeconds, seconds);
    if (m_sceneFadeProgress >= 1.0f)
        m_sceneFadeStart.reset();
}

void MillSceneForm::advanceSceneTime()
{
    if (m_fpsBenchmark.buckets().empty())
        return;

    using namespace std::chrono;
    const seconds cycleDuration = sceneAt(m_displayedSceneIndex).cycleDuration();

    const Diagnostic::TimePoint now = Diagnostic::Clock::now();
    const Diagnostic::Clock::duration elapsedSinceLastUpdate = now - m_lastCycleUpdate;
    m_lastCycleUpdate = now;
    // The step is a ratio of the time a full cycle of the scene takes.
    const float elapsedCycles = static_cast<float>(elapsedSinceLastUpdate.count())
        / duration_cast<Diagnostic::Clock::duration>(cycleDuration).count();

    m_sceneTime.advanceCycles(elapsedCycles);
}

PathArt::Scene& MillSceneForm::sceneAt(const std::size_t index)
{
        return *m_launchOptions.scenes[index];
}

std::size_t MillSceneForm::sceneCount() const
{
        return m_launchOptions.scenes.size();
}

// A different scene is a different load, so the readings start again.
void MillSceneForm::previewScene(const std::size_t index)
{
    if (m_requestedSceneIndex == index)
        return;
    m_requestedSceneIndex = index;
    m_fpsBenchmark.reset();
}

void MillSceneForm::pickScene(const std::size_t index)
{
    const std::size_t previousSceneIndex = m_selectedSceneIndex;
    m_selectedSceneIndex = index;
    previewScene(index);
    storeScene();

    for (SingleSelectionStackView* picker : { m_pageScenePicker, m_submenuScenePicker })
    {
        if (picker)
        {
            picker->syncCurrentItemToSelection(ScrollIntoView::Yes);
        }
    }
    if (previousSceneIndex != index && m_sceneOptionsSubmenuOpener)
    {
        m_sceneOptionsSubmenuOpener->invalidateState(AnimationMode::Off);
    }
}

Color MillSceneForm::mutedReadoutInk() const
{
    return m_readoutColors.ink.withOpacity(k_mutedInkOpacity);
}

void MillSceneForm::previewSceneTheme(const std::size_t index)
{
    applyThemeToScenes(index);
    m_fpsBenchmark.reset();
    applySceneColors();
}

void MillSceneForm::pickSceneTheme(const std::size_t index)
{
    m_selectedSceneThemeIndex = index;
    previewSceneTheme(index);
    storeSceneTheme();
}

void MillSceneForm::applyWeather(const PathArt::SceneWeather& weather)
{
    for (std::size_t index = 0; index != sceneCount(); ++index)
    {
        PathArt::Scene& scene = sceneAt(index);
        if (scene.offersThemes())
        {
            scene.setWeather(weather);
        }
    }
    m_fpsBenchmark.reset();
}

void MillSceneForm::pickWeather(const PathArt::SceneWeather& weather)
{
    applyWeather(weather);
    if (m_weather == weather)
    {
        return;
    }
    m_weather = weather;
    storeWeather();
}

std::optional<std::size_t> MillSceneForm::firstSceneIndexWithLooks()
{
    for (std::size_t index = 0; index != sceneCount(); ++index)
    {
        if (sceneAt(index).offersLooks())
            return index;
    }
    return std::nullopt;
}

// A different look is a different load, so the readings start again.
void MillSceneForm::previewLook(const std::size_t index)
{
    const std::optional<std::size_t> scene = firstSceneIndexWithLooks();
    const auto look = static_cast<PathArt::SceneLook>(index);
    if (!scene || sceneAt(*scene).look() == look)
        return;
    sceneAt(*scene).setLook(look);
    m_fpsBenchmark.reset();
}

void MillSceneForm::pickLook(const std::size_t index)
{
    const std::optional<std::size_t> sceneIndex = firstSceneIndexWithLooks();
    if (!sceneIndex)
    {
        return;
    }
    m_selectedLook = static_cast<PathArt::SceneLook>(index);
    PathArt::Scene& scene = sceneAt(*sceneIndex);
    scene.setLook(m_selectedLook);
    m_fpsBenchmark.reset();
    storeSceneView(scene);
}

void MillSceneForm::selectSceneOption(const std::size_t sceneIndex, const std::size_t choiceIndex,
    const std::size_t option)
{
    PathArt::Scene& scene = sceneAt(sceneIndex);
    scene.chooseOption(choiceIndex, option);
    if (sceneIndex == m_displayedSceneIndex)
    {
        applySceneColors();
        m_scenePanel.invalidate();
    }
    m_fpsBenchmark.reset();
    storeSceneView(scene);
}

void MillSceneForm::toggleSceneSwitch(PathArt::Scene& scene, const std::size_t switchIndex)
{
    scene.setSwitch(switchIndex, !scene.isSwitchOn(switchIndex));
    if (&scene == &sceneAt(m_displayedSceneIndex) && scene.showsSwitchOnCanvas(switchIndex))
    {
        applySceneColors();
        m_scenePanel.invalidate();
    }
    m_fpsBenchmark.reset();
    storeSceneView(scene);
}

bool MillSceneForm::sceneOffersOptions(const std::size_t index)
{
    return SceneOptions::available(sceneAt(index));
}

void MillSceneForm::buildScenePickerPage(AppMenuPage& page)
{
    StackPanel& group = page.addGroup(L"Scene");
    addSceneTileList(group, m_pageScenePicker, true);
}

void MillSceneForm::storeScene()
{
    (appContext().config() / k_sceneNodeName).set(
        std::wstring{ sceneAt(m_selectedSceneIndex).name() });
}

void MillSceneForm::restoreSceneTheme()
{
    const std::wstring effect = (appContext().config() / k_weatherEffectNodeName).get<std::wstring>();
    const std::wstring lightning = (appContext().config() / k_lightningNodeName).get<std::wstring>();
    m_weather.readNames(effect, lightning);

    const bool localTheme = !m_launchOptions.themeName.empty() &&
        sceneAt(m_displayedSceneIndex).wearLocalTheme(m_launchOptions.themeName);
    const std::wstring name = m_launchOptions.themeName.empty() || localTheme
        ? (appContext().config() / k_sceneThemeNodeName).get<std::wstring>()
        : m_launchOptions.themeName;
    if (const std::optional<std::size_t> theme = PathArt::Themes::themeNamed(name))
    {
        m_selectedSceneThemeIndex = *theme;
    }
    applyThemeToScenes(m_selectedSceneThemeIndex);
    applyWeather(m_weather);
}

void MillSceneForm::storeSceneTheme()
{
    (appContext().config() / k_sceneThemeNodeName).set(
        std::wstring{ PathArt::Themes::allThemes[m_selectedSceneThemeIndex].name });
}

void MillSceneForm::storeWeather()
{
    (appContext().config() / k_weatherEffectNodeName).set(std::wstring{ PathArt::weatherEffectName(m_weather.effect) });
    (appContext().config() / k_lightningNodeName).set(std::wstring{ PathArt::lightningName(m_weather.lightning) });
}

void MillSceneForm::restoreLook()
{
    const std::optional<std::size_t> sceneIndex = firstSceneIndexWithLooks();
    if (!sceneIndex)
    {
        return;
    }
    const PathArt::SceneLook look = sceneAt(*sceneIndex).look();
    if (!enumName(look).empty())
        m_selectedLook = look;
}

// A scene with no section under its name keeps no view.
void MillSceneForm::restoreSceneViews()
{
    const Dom::Section& views = appContext().config().childSection(k_sceneViewsNodeName);
    for (std::size_t index = 0; index != sceneCount(); ++index)
        sceneAt(index).restorePlaybackFrom(views);
}

void MillSceneForm::storeSceneViews()
{
    // Closing can interrupt a hover preview.
    if (const std::optional<std::size_t> sceneIndex = firstSceneIndexWithLooks())
    {
        sceneAt(*sceneIndex).setLook(m_selectedLook);
    }
    for (std::size_t index = 0; index != sceneCount(); ++index)
    {
        storeSceneView(sceneAt(index));
    }
}

void MillSceneForm::storeSceneView(const PathArt::Scene& scene)
{
    Dom::Section& views = appContext().config().childSection(k_sceneViewsNodeName);
    scene.storePlaybackIn(views);
}

void MillSceneForm::logFrameMetrics()
{
#pragma warning(push)
#pragma warning(disable : 4996) // 'getenv': the **crt's** alternative is Windows-only
    static const bool s_enabled = std::getenv("CLAFI_FPS_TRACE") != nullptr;
#pragma warning(pop)
    if (!s_enabled)
        return;

    using namespace std::chrono;
    const Diagnostic::TimePoint now = Diagnostic::Clock::now();
    if (now - m_lastMetricsTrace < seconds{ 1 })
        return;

    m_lastMetricsTrace = now;
    const RecentFrameMetrics readings = recentFrameMetrics();
    std::fprintf(stderr,
        "[fps] %.0fx%.0f  draw %6.2f ms (%5.1f fps)  frame %6.2f ms (%5.1f fps)  cpu %5.1f%%\n",
        m_fpsBenchmark.dimensions().x, m_fpsBenchmark.dimensions().y,
        readings.averagePaintTimeMs,
        readings.averagePaintTimeMs > 0.0 ? 1000.0 / readings.averagePaintTimeMs : 0.0,
        readings.fps > 0.0 ? 1000.0 / readings.fps : 0.0, readings.fps,
        m_fpsBenchmark.cpuUsage().lastValue());
}

void MillSceneForm::updateMetricsReadout()
{
    double cpuUsagePercent = m_fpsBenchmark.cpuUsage().lastValue();
    if (cpuUsagePercent > 10000.0)
        cpuUsagePercent = 0.0;

    const RecentFrameMetrics readings = recentFrameMetrics();

    // TODO: the text disappears under some conditions - which ones?
    const Color ink = m_readoutColors.ink;
    const Color muted = mutedReadoutInk();
    Text lines;
    lines << ColoredText{ ink, std::format(L"{:.0f}", m_fpsBenchmark.dimensions().x) };
    lines << ColoredText{ muted, L"x" };
    lines << ColoredText{ ink, std::format(L"{:.0f} ", m_fpsBenchmark.dimensions().y) };
    lines << ColoredText{ muted, L"pix\u202F", Space{ 0.0f } } << k_endLine;
    lines << ColoredText{ ink, std::format(L"{:.2f} ", cpuUsagePercent) };
    lines << ColoredText{ muted, L"CPU\u202F", Space{ 0.0f } } << k_endLine;
    lines << ColoredText{ ink, std::format(L"{:.2f} ", readings.averagePaintTimeMs) };
    lines << ColoredText{ muted, L"ms\u202F\u202F", Space{ 0.0f } } << k_endLine;
    lines << ColoredText{ ink,
        std::format(L"{:.0f} ",
            readings.averagePaintTimeMs > 0.0 ? 1000.0 / readings.averagePaintTimeMs : 0.0) };
    lines << ColoredText{ muted, L"draw" } << k_endLine;
    lines << ColoredText{ ink, std::format(L"{:.0f} ", readings.fps) };
    lines << ColoredText{ muted, L"FPS\u202F", Space{ 0.0f } } << k_endLine;
    m_metricsReadout.text() = Text{ TextAlign::Right, StyledText{ TextStyles::Code, lines } };
}

// The same window and the same sums as the FPS page - see FpsPage::paintTimeMs and
// FpsPage::frameRateOf. A window with no frame in it reads zero.
MillSceneForm::RecentFrameMetrics MillSceneForm::recentFrameMetrics() const
{
    const Diagnostic::FpsBenchmark::FrameSummary recent =
        m_fpsBenchmark.recentFrameSummary(Diagnostic::FpsBenchmark::k_historySpan,
            Diagnostic::Clock::now());
    RecentFrameMetrics result;
    result.averagePaintTimeMs = recent.averagePaintTimeMs;
    result.fps = recent.fps;
    return result;
}

// **The bars follow the state and not the request**: a compositor may put the window fullscreen
// itself, or refuse to. Escape's action is enabled in fullscreen alone, and the key goes on
// to whatever else answers it in a window.
Action& MillSceneForm::connectFullscreen()
{
    Actions& formActions = form().actions();
    const auto fullscreenCaption = [this]() {
        return Text{ form().isFullscreen() ? L"Exit fullscreen" : L"Enter full screen" };
    };
    Action& fullscreenToggle = formActions.add(
        fullscreenCaption(),
        Shortcut{ Keys::F11 },
        Action::OnDrawIcon{ drawFullscreenIcon },
        // The form is named here: run from a menu line, the event's form is the menu.
        Action::OnClick{ [this](ActionClickEvent&) {
            toggleFullscreen(form());
        } }
    );
    form().onFullscreenChange([this, &fullscreenToggle, fullscreenCaption](FormFullscreenChangeEvent&) {
        updateFullscreenLayout();
        fullscreenToggle.text() = fullscreenCaption();
        fullscreenToggle.invalidateText();
    });
    formActions.add(
        Text{ L"Exit fullscreen" },
        Shortcut{ Keys::Escape },
        Action::OnGetState{ [this](GetActionStateEvent& event) {
            event.claim({ .enabled = form().isFullscreen() });
        } },
        // The form is named here: run from a menu line, the event's form is the menu.
        Action::OnClick{ [this](ActionClickEvent&) {
            form().setFullscreen(false);
        } }
    );

    connectAppCommand(L"Enter full screen", drawFullscreenIcon, EndIcon::None,
        [](ClickEvent& event) {
            event.closeForm();
            event.form.rootForm().setFullscreen(true);
        });
    return fullscreenToggle;
}

void MillSceneForm::updateFullscreenLayout()
{
    const bool inWindow = !form().isFullscreen();
    m_titleBar.setVisible(inWindow);
    m_bottomSpacer.setVisible(inWindow);
}


void MillSceneForm::buildScenePickerSubmenu(Menu& list)
{
    StackPanel& column = list.addControl<StackPanel>(Orientation::Vertical);
    addSceneTileList(column, m_submenuScenePicker, false);
}

void MillSceneForm::showSceneOptionsMenu(SplitButton& button, const std::size_t sceneIndex)
{
    // Opening the options also selects the scene.
    pickScene(sceneIndex);
    Menu options{ button };
    populateSceneOptionsMenu(options, sceneIndex);

    m_optionsMenuSceneIndex = sceneIndex;
    previewScene(sceneIndex);
    options.executeUnder(button);
    m_optionsMenuSceneIndex.reset();
    previewScene(m_selectedSceneIndex);
}

void MillSceneForm::populateSceneOptionsMenu(Menu& options, const std::size_t sceneIndex)
{
    PathArt::Scene& scene = sceneAt(sceneIndex);
    options.setPadding(8.0f);
    SceneOptions& panel = options.addControl<SceneOptions>(scene, SceneOptionBindings{
        .selectedThemeIndex = m_selectedSceneThemeIndex, .weather = m_weather,
        .setTheme = [this](std::size_t index, SceneOptionEdit edit) {
            if (edit == SceneOptionEdit::Pick)
                pickSceneTheme(index);
            else
                previewSceneTheme(index);
        },
        .setWeather = [this](const PathArt::SceneWeather& weather, SceneOptionEdit edit) {
            if (edit == SceneOptionEdit::Pick)
                pickWeather(weather);
            else
                applyWeather(weather);
        },
        .setLook = [this](std::size_t index, SceneOptionEdit edit) {
            if (edit == SceneOptionEdit::Pick)
                pickLook(index);
            else
                previewLook(index);
        },
        .chooseOption = [this, sceneIndex](const std::size_t choiceIndex,
            const std::size_t optionIndex) {
            selectSceneOption(sceneIndex, choiceIndex, optionIndex);
        },
        .toggleSwitch = [this, &scene](const std::size_t switchIndex) {
            toggleSceneSwitch(scene, switchIndex);
        },
        .viewChanged = [this] { applySceneColors(); m_scenePanel.invalidate(); },
        .time = [this] { return m_sceneTime; }
    });
    options.onClose(&panel, &SceneOptions::restoreSelectedOptions);
}

// **A fullscreen window shows no bar to leave it by**, so the menu holds the full-screen toggle
// and the application's Exit. It holds both in a window too, where the toggle shows the way in.
void MillSceneForm::showSceneContextMenu(ContextPopupEvent& event, Action& fullscreenToggle)
{
    event.stopPropagation();
    Menu menu{ m_scenePanel };
    menu.addSubmenu(
        [this](Menu& list) {
            buildScenePickerSubmenu(list);
        },
        Text{ L"Scene" },
        MenuItem::OnDrawIcon{ drawSceneIcon }
    );
    SubmenuOpener& sceneOptions = menu.addSubmenu(
        [this](Menu& list) {
            populateSceneOptionsMenu(list, m_selectedSceneIndex);
        },
        Text{ L"Scene options" },
        Control::enabledWhen([this]() {
            return sceneOffersOptions(m_selectedSceneIndex);
        }),
        OnEvent{ [this](DrawIconEvent& iconEvent) {
            sceneAt(m_selectedSceneIndex).drawIcon(iconEvent.canvas(), iconEvent.iconRect());
        } }
    );
    const ScopedPushPop<SubmenuOpener*> optionsWhileOpen{
        m_sceneOptionsSubmenuOpener, &sceneOptions };
    if (GraphicsSettings::available(appContext()))
    {
        menu.addSubmenu([](Menu& list) {
            list.addControl<GraphicsSettings>();
        }, Text{ L"Graphics" });
    }
    menu.addSeparator();
    menu.add(fullscreenToggle);
    menu.addSeparator();
    menu.add(
        Text{ L"Exit ", appContext().appName() },
        MenuItem::OnDrawIcon{ Icons::DoorIcon::draw },
        // The menu closes ahead of the window, as the app menu's Exit does.
        MenuItem::OnClick{ [this](ClickEvent& event) {
            event.closeForm();
            form().requestClose();
        } }
    );
    menu.execute();
}


    ApplicationProperties millSceneApplicationProperties()
    {
        ApplicationProperties properties = millSceneProperties(L"MillScene");
        properties.defaultTheme = { L"Default", ClaFiApps::starterTheme() };
        properties.linkScheme = k_linkScheme;
        properties.usePublisherThemes = true;
        properties.offersRenderScale = true;
        properties.defaults = AppDefaults{
            .colorMode = ColorModeSetting::Dark,
            .backend = BackendChoice::Cpu,
            .renderScalePercent = 50,
            .frameLimit = 0
        };
        return properties;
    }

    Dom::Dt::Section createMillSceneConfigSchema()
    {
        return Dom::Dt::Section{
            Dom::Dt::Value{ k_sceneNodeName, L"" },
            Dom::Dt::Value{ k_sceneThemeNodeName, L"" },
            Dom::Dt::Value{ k_weatherEffectNodeName, L"" },
            Dom::Dt::Value{ k_lightningNodeName, L"" },
            Dom::Dt::Section{ k_sceneViewsNodeName, PathArt::createSceneViewsSchema() }
        };
    }
}
