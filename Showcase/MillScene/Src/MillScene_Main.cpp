module MillScene_App.Main;

import MillScene_App.Options;
import ClaFiApps.GraphicsDetection;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.Utils;

import ClaFi.App.Settings;
import ClaFi.PathArt.Scene;
import ClaFi.PathArt.Controls.SceneOptions;
import ClaFi.PathArt.Themes;
import ClaFi.PathArt.Types;
import ClaFi.Diagnostic.Benchmark;
import ClaFi.Controls.Button;
import ClaFi.Controls.SplitButton;
import ClaFi.Controls.CheckBox;
import ClaFi.Controls.RadioButton;
import ClaFi.Controls.Label;
import ClaFi.Controls.Menu;
import ClaFi.Controls.Stack;
import ClaFi.Controls.Base.ButtonBase;
import ClaFi.Controls.Base.StackBase;
import ClaFi.Controls.Panel;

import MillScene_App.Icon;

import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.DomEngine;
import ClaFi.Core.Dom_StdSerializers;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.System.Animation;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.StdLib;

namespace MillScene_App
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;

    namespace
    {

        constexpr FixedSize k_canvasRadioSize{ 96.0f, 28.0f };

        template<typename Base>
        class CanvasChoiceButton : public Base
        {
        public:
            using Base::Base;
        public:
            void setReadoutColors(const PathArt::SceneReadoutColors& colors);
        protected:
            void paintSurface(PaintEvent& event) override { this->paintIconLayer(event); }
            void paintFrame(PaintEvent&) override;
            void paintChildFrame(PaintEvent&) override;
            DrawTextResult drawText(PaintEvent&, const FloatRect& bounds, const Text& caption) override;
        private:
            PathArt::SceneReadoutColors m_colors{};
            Text m_outlineText{};
        };

        template<typename Base>
        void CanvasChoiceButton<Base>::setReadoutColors(const PathArt::SceneReadoutColors& colors)
        {
            m_colors = colors;
            const TextAlign captionAlign = std::is_same_v<Base, Button>
                ? TextAlign::Center
                : TextAlign::Left;
            this->setTextFormat(TextFormat{ captionAlign, colors.ink });
            m_outlineText = Text{ ColoredText{ colors.field.withOpacity(.80f), this->text().plainText() } };
            this->invalidate();
        }

        template<typename Base>
        void CanvasChoiceButton<Base>::paintFrame(PaintEvent& event)
        {
            const float width = event.borderWidth();
            if (width <= 0.0f)
                return;
            const FloatRect bounds = event.surfaceBounds().inflated(-0.5f * width);
            const float emphasis = std::max(event.hotFactor(), event.focusedFactor());
            const Color color = m_colors.series.withOpacity(std::lerp(.36f, 1.0f, emphasis));
            event.canvas().drawRoundedRectangle(bounds, event.radius(), event.radius(), color, width);
        }

        template<typename Base>
        void CanvasChoiceButton<Base>::paintChildFrame(PaintEvent& event)
        {
            if (&event.control() != this->indicator())
            {
                Base::paintChildFrame(event);
                return;
            }
            const FloatPoint center = event.center();
            const float stroke = event.scaleF(1.5f);
            const float radius = .5f * event.controlBounds().shortSide();
            if constexpr (std::is_same_v<Base, CheckBox>)
            {
                const float selected = this->selectedFactor();
                const FloatRect box = event.controlBounds().inflated(-stroke);
                event.canvas().fillRoundedRectangle(box, stroke, stroke, m_colors.field.withOpacity(.38f + .48f * selected));
                event.canvas().drawRoundedRectangle(box, stroke, stroke, m_colors.ink, stroke);
                if (selected > 0)
                {
                    const Color ink = m_colors.ink.withOpacity(selected);
                    const FloatPoint bend = center + FloatPoint{ -.13f, .30f } * radius;
                    event.canvas().drawLine(center + FloatPoint{ -.49f, -.06f } * radius, bend, ink, stroke);
                    event.canvas().drawLine(bend, center + FloatPoint{ .49f, -.38f } * radius, ink, stroke);
                }
                return;
            }
            event.canvas().fillCircle(center, radius, m_colors.field.withOpacity(.18f + .30f * this->hotFactor()));
            const float ringRadius = radius - .5f * stroke;
            event.canvas().drawCircle(center, ringRadius, m_colors.field, stroke + event.scaleF(1.5f));
            event.canvas().drawCircle(center, ringRadius, m_colors.series, stroke);
            if (const float selected = this->selectedFactor())
            {
                event.canvas().fillCircle(center, .5f * radius * selected, m_colors.ink);
            }
        }

        template<typename Base>
        DrawTextResult CanvasChoiceButton<Base>::drawText(PaintEvent& event, const FloatRect& bounds, const Text& caption)
        {
            const float edge = event.scaleF(.65f);
            for (const FloatPoint offset : { FloatPoint{ -edge, 0 }, { edge, 0 }, { 0, -edge }, { 0, edge } })
            {
                FloatRect outlineBounds = bounds;
                outlineBounds.offset(offset);
                Base::drawText(event, outlineBounds, m_outlineText);
            }
            return Base::drawText(event, bounds, caption);
        }

    }

    FloatRect ScenePanel::contextMenuAnchor() const
    {
        const FloatPoint anchor = visibleRectInForm().topLeft() + scaledPadding();
        return FloatRect::FromDimensions(anchor, { 1.0f, 1.0f });
    }

    MillSceneForm::MillSceneForm(const CreateParams& params, LaunchOptions&& launch)
        :
        Panel{
            params,
            Elements::Dialog,
            MinSize{ 320.0f, 240.0f },
            PreferredSize{ 840.0f, 680.0f }
        },
        m_launchOptions{ std::move(launch) },
        m_playbackClock{ params.form,
            [this] {
                applySceneColors();
                updateMetricsReadout();
                m_scenePanel.invalidate();
            }
        }
    {
        m_scenePanel.onMouseMove([this](MouseMoveEvent&) {
            sceneAt(m_displayedSceneIndex).animationTick();
        });
        m_scenePanel.onPaint([this](PaintEvent& event) {
            if (m_detectingGraphics && !m_playbackClock.active())
            {
                Graphics::Canvas& canvas = event.canvas();
                if (m_pausedFrameCapturePending || !canvas.hasImage(k_pausedFrameImageId))
                {
                    m_pausedFrameCapturePending = false;
                    const Graphics::ScopedCanvasImage frame{ canvas, k_pausedFrameImageId };
                    canvas.fillRectangle(event.controlBounds(), event.parentEvent()->surfaceRgb());
                    paintScene(event);
                }
                canvas.drawImage(k_pausedFrameImageId, 1.0f);
                return;
            }
            paintScene(event);
        });
        m_readoutBlock.connectEvent(this, &MillSceneForm::buildMetricsTooltip);

        appContext().addInformation(
            L"The Earth scene is an artistic interpretation and is not meant to be geographically accurate.");
        appContext().addInformation(
            L"Map data from Natural Earth (https://naturalearthdata.com)");
        appContext().addInformation(
            L"Soft Hours pays tribute to Salvador Dal\u00ED\u2019s The Persistence of Memory (1931). "
            L"View the original at https://www.moma.org/collection/works/79018");

        // **Before anything reads the scene.** The info bar takes its colors from the theme, so
        // the stored one has to be the scene's by now.
        restoreSceneViews();
        PathArt::Scene& startingScene = sceneAt(m_displayedSceneIndex);
        m_sceneTime = startingScene.timeAt(m_launchOptions.startTimeSeconds.value_or(0.0f));
        if (!m_launchOptions.startTimeSeconds && startingScene.offersPlaybackResume())
            m_sceneTime = startingScene.timeAt(startingScene.playbackSeconds());
        restoreSceneTheme();
        rebuildCanvasChoices();
        restoreLook();
        // Written as the window closes, while every scene still stands.
        form().onClose(this, &MillSceneForm::storeSceneViews);

        m_graphicsDetectionConnection = appContext().events().connect(
            [this](DetectGraphicsSettingsEvent& request) {
                detectGraphicsSettings(request.sender());
            });
        connectAppPage(L"Scene", drawSceneIcon, [this](AppMenuPage& page) {
            buildScenePickerPage(page);
        });
        Action& fullscreenToggle = connectFullscreen();
        m_scenePanel.onContextPopup([this, &fullscreenToggle](ContextPopupEvent& event) {
            showSceneContextMenu(event, fullscreenToggle);
        });
        form().setKeepsScreenOn(true);
        applySceneColors();

        // The readout has its lines before the first layout, so the first frame moves nothing.
        updateMetricsReadout();
        m_playbackClock.start();
    }

    void MillSceneForm::detectGraphicsSettings(Control& owner)
    {
        if (m_detectingGraphics)
            return;
        const ScopedPushPop<bool> detectingGraphics{ m_detectingGraphics, true };
        m_playbackClock.stop();
        m_pausedFrameCapturePending = true;
        m_scenePanel.invalidate();
        update();
        PathArt::Scene& scene = sceneAt(m_displayedSceneIndex);
        const auto draw = [this](PathArt::Scene& playback, Graphics::Canvas& canvas,
            const FloatRect& bounds, int scale, double seconds) {
            const bool scaled = scale < 100;
            if (scaled)
            {
                const auto size = sceneRenderSize(bounds, scale);
                playback.prepare({ FloatRect::FromSize(size.toFloat()),
                    Graphics::Matrix3x2::Identity(), canvas.backend()->type() });
            }
            else
                playback.prepare(PathArt::SceneParams::FromCanvas(canvas, bounds));
            playback.animationTick();
            if (!scaled)
                canvas.fillRectangle(bounds, m_sceneBackground);
            drawScene(playback, canvas, bounds, m_sceneBackground, playback.timeAt(seconds), scale);
        };
        const auto resumeScene = [this] {
            m_lastSceneParams = {};
            m_lastCycleUpdate = Diagnostic::Clock::now();
            m_fpsBenchmark.reset();
            m_playbackClock.start();
            form().invalidate();
            update();
        };
        ClaFiApps::detectGraphicsSettings(owner, scene, draw, {}, resumeScene);
    }

    void MillSceneForm::applySceneColors()
    {
        const PathArt::SceneReadoutColors colors = sceneAt(m_displayedSceneIndex).readoutColors();
        if (colors.field == m_readoutColors.field && colors.series == m_readoutColors.series
            && colors.ink == m_readoutColors.ink)
        {
            return;
        }
        m_readoutColors = colors;
        m_fpsChart.setColors(m_readoutColors.field, m_readoutColors.series, mutedReadoutInk());
        for (const auto& refresh : m_refreshCanvasChoices)
        {
            refresh();
        }
    }

    void MillSceneForm::previewSceneTheme(const PathArt::ThemeSet themes, const std::size_t index)
    {
        for (std::size_t sceneIndex = 0; sceneIndex != sceneCount(); ++sceneIndex)
        {
            PathArt::Scene& scene = sceneAt(sceneIndex);
            if (scene.themes().key == themes.key)
            {
                scene.setTheme(index);
            }
        }
        m_fpsBenchmark.reset();
        applySceneColors();
        m_scenePanel.invalidate();
    }

    void MillSceneForm::rebuildCanvasChoices()
    {
        m_cameraChanged = {};
        m_refreshCanvasChoices.clear();
        m_canvasChoices.clearControls();
        PathArt::Scene& scene = sceneAt(m_displayedSceneIndex);
        const auto stopDoubleClick = [](NestedDoubleClickEvent& event) {
            event.stopPropagation();
        };
        const auto registerChoiceRefresh = [this](auto& choice) {
            m_refreshCanvasChoices.emplace_back([this, &choice]() {
                choice.setReadoutColors(m_readoutColors);
                choice.invalidateState();
            });
        };
        const std::span<const PathArt::SceneChoice> choices = scene.choices();
        for (std::size_t index = 0; index != choices.size(); ++index)
        {
            const PathArt::SceneChoice& choice = choices[index];
            if (!choice.showOnCanvas)
            {
                continue;
            }
            if (choice.options.size() >= 2 && choice.optionIcons.size() == choice.options.size()
                && std::ranges::all_of(choice.optionIcons, [](const auto icon) { return icon != nullptr; }))
            {
                auto& button = m_canvasChoices.add<CanvasChoiceButton<Button>>(
                    ButtonLayout::IconTopCenter, FixedSize{ 112.0f, k_choiceButtonHeight },
                    IconSize{ k_choiceIconSize }, Padding{ 3.0f }, Spacing{ 3.0f },
                    HorizontalTextAnchor::Center, WordWrap::No);
                button.onDrawIcon([this, &scene, index, &button](DrawIconEvent& event) {
                    scene.drawCanvasChoiceIcon(event.canvas(), event.iconRect(), index,
                        button.tag<std::size_t>(), m_sceneTime);
                });
                button.onClick([this, sceneIndex = m_displayedSceneIndex, index, &button](ClickEvent&) {
                    selectSceneOption(sceneIndex, index, button.tag<std::size_t>());
                });
                button.onNestedDoubleClick(stopDoubleClick);
                m_refreshCanvasChoices.emplace_back([this, &scene, &button, choice, index]() {
                    const std::size_t option = (scene.chosenOption(index) + 1) % choice.options.size();
                    button.setTag(Tag{ option });
                    button.text() = Text{ choice.options[option] };
                    button.tooltipText() = TooltipText{ choice.tooltipFor(option) };
                    button.setReadoutColors(m_readoutColors);
                });
                continue;
            }
            for (std::size_t option = 0; option != choice.options.size(); ++option)
            {
                auto& button = m_canvasChoices.add<CanvasChoiceButton<RadioButton>>(
                    Text{ choice.options[option] }, k_canvasRadioSize, Spacing{ 8.0f }, IndicatorStyle::Custom);
                registerChoiceRefresh(button);
                button.tooltipText() = TooltipText{ choice.tooltipFor(option) };
                button.ButtonBase::bindChoice([&scene, index, option]() {
                    return scene.chosenOption(index) == option;
                }, [this, sceneIndex = m_displayedSceneIndex, index, option]() {
                    selectSceneOption(sceneIndex, index, option);
                });
            }
        }
        const auto switches = scene.switches();
        for (std::size_t index = 0; index != switches.size(); ++index)
        {
            if (!scene.showsSwitchOnCanvas(index))
                continue;
            auto& box = m_canvasChoices.add<CanvasChoiceButton<CheckBox>>(
                Text{ switches[index] }, FixedSize{ 112.0f, k_canvasSwitchHeight }, Spacing{ 6.0f },
                IndicatorStyle::Custom, VerticalTextAnchor::Center);
            box.tooltipText() = TooltipText{ scene.switchTooltip(index) };
            box.bindChoice([&scene, index]() {
                return scene.isSwitchOn(index);
            }, [this, &scene, index]() {
                scene.setSwitch(index, !scene.isSwitchOn(index));
                cameraControlsChanged(scene);
            });
            box.onNestedDoubleClick(stopDoubleClick);
            registerChoiceRefresh(box);
        }
        if (std::ranges::any_of(choices, &PathArt::SceneChoice::showsCameraReset))
        {
            auto& reset = m_canvasChoices.add<CanvasChoiceButton<Button>>(
                Text{ SceneOptions::k_resetCameraCaption }, TooltipText{ SceneOptions::k_resetCameraTooltip },
                ButtonLayout::TextOnly, FixedSize{ 112.0f, k_canvasSwitchHeight }, Padding{ 3.0f },
                HorizontalTextAnchor::Center, VerticalTextAnchor::Center, WordWrap::No);
            reset.setVisible(scene.canResetCamera());
            reset.onClick([this, &scene](ClickEvent&) {
                scene.resetCamera();
                cameraControlsChanged(scene);
            });
            reset.onNestedDoubleClick(stopDoubleClick);
            registerChoiceRefresh(reset);
            m_cameraChanged = scene.connectEvent([this, &scene, &reset](PathArt::CameraSettingsChangedEvent&) {
                reset.setVisible(scene.canResetCamera());
                m_canvasChoices.invalidateChildrenStates();
            });
        }
        m_canvasChoices.setVisible(m_canvasChoices.hasControls());
    }

    void MillSceneForm::addSceneTileList(StackPanel& column,
        SingleSelectionStackView*& scenePicker, const bool closesOnDoubleClick)
    {
        SingleSelectionStackView& sceneList = column.add<SingleSelectionStackView>(
            Orientation::HorizontalWrap,
            CurrentItemSync::OnFocusLoss,
            LaneSize{ k_sceneTilesPerRow },
            ItemSizing::Equal,
            Spacing{ 0.0f },
            VerticalAlign::Top
        );

        scenePicker = &sceneList;
        sceneList.setItemPreviewMode(ItemPreviewMode::CurrentOrHoveredItem);
        sceneList.onItemPreview([this](SingleSelectionStackView::ItemPreviewEvent& event) {
            previewScene(m_optionsMenuSceneIndex.value_or(event.item.tag<std::size_t>()));
        });
        sceneList.onDestroy([this, &scenePicker](DestroyEvent&) {
            previewScene(m_selectedSceneIndex);
            scenePicker = nullptr;
        });

        for (std::size_t sceneIndex = 0; sceneIndex != sceneCount(); ++sceneIndex)
        {
            if (sceneAt(sceneIndex).name() == L"Balloons")
            {
                continue;
            }
            const auto addTile = [&]<typename ButtonType>() -> ButtonType& {
                return sceneList.add<ButtonType>(
                    Text{ sceneAt(sceneIndex).name() },
                    Tag{ sceneIndex },
                    MouseFocus::Self,
                    ButtonLayout::IconTopCenter,
                    k_sceneIconSize,
                    HorizontalTextAnchor::Center,
                    TextFormat{ TextAlign::Center },
                    Padding{ k_sceneTilePadding },
                    HorizontalAlign::Fill,
                    ShowSelectionOnSurface::Yes
                );
            };
            ButtonBase* item = nullptr;
            if (sceneOffersOptions(sceneIndex))
            {
                SplitButton& button = addTile.operator()<SplitButton>();
                button.onDropdown([this, sceneIndex](DropdownEvent& event) {
                    showSceneOptionsMenu(event.button(), sceneIndex);
                });
                item = &button;
            }
            else
            {
                item = &addTile.operator()<ToolButton>();
            }
            item->onDrawIcon([this](DrawIconEvent& event) {
                sceneAt(event.tag().get<std::size_t>()).drawIcon(event.canvas(), event.iconRect());
            });
            item->bindChoice([this, sceneIndex]() {
                return m_selectedSceneIndex == sceneIndex;
            }, [this, sceneIndex]() {
                pickScene(sceneIndex);
            });
            if (closesOnDoubleClick)
            {
                // The first click has already picked the scene.
                item->onDoubleClick([](DoubleClickEvent& event) {
                    event.closeForm();
                });
            }
        }
        sceneList.syncCurrentItemToSelection(ScrollIntoView::Yes);
    }

    void MillSceneForm::buildMetricsTooltip(AdjustTooltipEvent& event)
    {
        event.placement = FormPlacement::BottomLeft;
        const InTextIcon bullet{ 0.0f, 18.0f, [](DrawIconEvent& icon) {
            FloatPoint center = icon.iconCenter();
            center.x -= icon.scaleF(10.0f);
            icon.canvas().fillCircle(center, icon.scaleF(3.0f), icon.textRgb(InkGrade::Strongest));
        } };

        Text& text = event.text;
        text.clear();
        text << StyledText{ TextStyles::Section, L"Performance Metrics" } << k_endLine;
        text << TextIndent{ 18.0f } << bullet << BoldText{ L"pix:" }
            << L" Scene resolution (width \u00D7 height)." << k_endLine;
        text << bullet << BoldText{ L"CPU:" }
            << L" Processor usage by this app relative to a single\u00A0core "
            << L"(can exceed 100% when using multiple threads)." << k_endLine;
        text << bullet << BoldText{ L"ms:" }
            << L" Average time to draw a single frame." << k_endLine;
        text << bullet << BoldText{ L"draw:" }
            << L" Maximum potential frame rate based on draw time alone ("
            << StyledText{ TextStyles::Code, L"1000 \u00F7 ms" } << L")." << k_endLine;
        text << bullet << BoldText{ L"FPS:" }
            << L" Actual frame rate measured by the app." << k_endLine;

        text << VSpace{ Tooltip::k_partSpacing } << k_endLine;
        text << TextIndent{ 0.0f } << StyledText{ TextStyles::Section, L"Note:" } << k_endLine;
        text << TextIndent{ 18.0f } << bullet;
        if (appContext().usingGpu())
        {
            text << L"Rendered on your " << BoldText{ L"GPU" } << L".";
        }
        else
        {
            text << L"Most drawing uses a " << BoldText{ L"single CPU thread" }
                << L". The Earth globe, Comet fog, and large water reflections can use multiple cores.";
            const int renderScale = appContext().renderScalePercent();
            if (renderScale < AppContext::k_defaultRenderScalePercent)
            {
                text << L" The scene is drawn at " << BoldText{ std::format(L"{}%", renderScale) }
                    << L" of the panel's pixels and scaled up to it, which can use multiple cores.";
            }
        }
        if (appContext().gpuAvailable())
        {
            text << L" You can switch the "
                << LinkText{ L"millscene://settings#graphics-backend", BoldText{ L"graphics backend" }, L" in Settings" }
                << L".";
        }
        const int renderScale = appContext().renderScalePercent();
        if (!appContext().usingGpu() && renderScale < AppContext::k_defaultRenderScalePercent)
        {
            text << L" The share is set under "
                << LinkText{ L"millscene://settings#render-scale", BoldText{ L"render scale" }, L" in Settings" }
                << L".";
        }
        text << k_endLine;

        text << VSpace{ Tooltip::k_partSpacing } << k_endLine;
        text << TextIndent{ 0.0f } << StyledText{ TextStyles::Section, L"Reading the Chart (Last 2 Seconds):" }
            << k_endLine;
        text << L"The " << BoldText{ L"filled area" } << L" is your actual " << BoldText{ L"FPS" }
            << L", and the " << BoldText{ L"line above it" } << L" is your potential "
            << BoldText{ L"draw" } << L" rate. A gap can reflect time spent drawing the rest of the UI, "
            << L"copying the frame to the screen, or matching your monitor's refresh rate.";
    }
}
