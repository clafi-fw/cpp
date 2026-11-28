module MillScene_App.Main;

import MillScene_App.Options;

import ClaFi.App.Settings;
import ClaFi.PathArt.Scene;
import ClaFi.PathArt.ThemeBlend;
import ClaFi.PathArt.Themes;
import ClaFi.PathArt.Types;
import ClaFi.Diagnostic.Benchmark;
import ClaFi.Controls.ComboBox;
import ClaFi.Controls.RadioButton;
import ClaFi.Controls.TextItems;
import ClaFi.Controls.Label;
import ClaFi.Controls.Menu;
import ClaFi.Controls.Stack;
import ClaFi.Controls.Panel;

import ClaFi.Icons.DotMark;

import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.System.Animation;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;

import ClaFi.StdLib;

namespace MillScene_App
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;

    namespace
    {
        constexpr std::array<std::optional<bool>, 3> k_lightningChoices{ std::nullopt, true, false };

        [[nodiscard]] Text themeDefaultText(const std::wstring_view value)
        {
            return Text{ k_weatherEffectNames.front(), L" (", value, L")" };
        }
    }

    FloatRect ScenePanel::contextMenuAnchor() const
    {
        const FloatPoint anchor = visibleRectInForm().topLeft() + scaledPadding();
        return FloatRect::FromDimensions(anchor, { 1.0f, 1.0f });
    }

    MillSceneForm::MillSceneForm(const CreateParams& params, const LaunchOptions& launch)
        :
        Panel{
            params,
            UiElement::Dialog,
            MinSize{ 320.0f, 240.0f },
            PreferredSize{ 840.0f, 680.0f }
        },
        m_launch{ launch },
        m_paintTimer{
            [this](RepeatEvent&) {
                writeMetrics();
                m_scenePanel.invalidate();
            },
            MilliSeconds{ 0 }
        }
    {
        m_scenePanel.onMouseMove([this](MouseMoveEvent&) {
            sceneAt(m_shownScene).animationTick();
        });
        m_scenePanel.onPaint([this](PaintEvent& event) {
            paintScene(event);
        });
        m_readoutBlock.onAdjustTooltip([this](AdjustTooltipEvent& event) {
            writeMetricsTooltip(event);
        });

        appContext().addInformation(
            L"The Earth scene is an artistic interpretation and is not meant to be geographically accurate.");
        appContext().addInformation(
            L"Map data from Natural Earth (https://naturalearthdata.com)");
        appContext().addInformation(
            L"Soft Hours pays tribute to Salvador Dal\u00ED\u2019s The Persistence of Memory (1931). "
            L"View the original at https://www.moma.org/collection/works/79018");

        // **Before anything reads the scene.** The info bar takes its colors from the theme, so
        // the stored one has to be the scene's by now.
        restoreSceneTheme();
        restoreScene();
        m_sceneTime = sceneTimeAt(m_launch.at, sceneAt(m_shownScene).cycleDuration());
        restoreSceneViews();
        buildCanvasChoices();
        restoreLook();
        // Written as the window closes, while every scene still stands.
        form().onClose([this](FormCloseEvent&) {
            storeSceneViews();
        });

        connectAppPage(L"Scene", Icons::DotMark::draw, [this](AppMenuPage& page) {
            buildScenePicker(page);
        });
        Action& fullscreenToggle = connectFullscreen();
        m_scenePanel.onContextPopup([this, &fullscreenToggle](ContextPopupEvent& event) {
            showSceneMenu(event, fullscreenToggle);
        });
        form().setKeepsScreenOn(true);
        applySceneColors();

        // The readout has its lines before the first layout, so the first frame moves nothing.
        writeMetrics();
        m_paintTimer.start();
    }

    void MillSceneForm::buildCanvasChoices()
    {
        m_canvasChoices.clearControls();
        PathArt::Scene& scene = sceneAt(m_shownScene);
        const std::span<const PathArt::SceneChoice> choices = scene.choices();
        for (std::size_t index = 0; index != choices.size(); ++index)
        {
            const PathArt::SceneChoice& choice = choices[index];
            if (!choice.showOnCanvas)
            {
                continue;
            }
            for (std::size_t option = 0; option != choice.options.size(); ++option)
            {
                RadioButton& button = m_canvasChoices.add<RadioButton>(Text{ choice.options[option] });
                button.tooltipText() = TooltipText{ choice.tooltipFor(option) };
                button.onGetState([&scene, index, option](GetStateEvent& event) {
                    event.state.selected = scene.chosenOption(index) == option;
                });
                button.onClick([this, sceneIndex = m_shownScene, index, option](ClickEvent&) {
                    pickOption(sceneIndex, index, option);
                });
            }
        }
        m_canvasChoices.setVisible(!m_canvasChoices.controls().empty());
    }

    Text MillSceneForm::weatherEffectText(const PathArt::WeatherEffect effect) const
    {
        if (effect == PathArt::WeatherEffect::ThemeDefault)
        {
            const PathArt::SceneTheme& theme = PathArt::Themes::allThemes[m_pickedTheme];
            const PathArt::WeatherEffect themeEffect = PathArt::activeWeatherEffect(theme);
            return themeDefaultText(k_weatherEffectNames[static_cast<std::size_t>(themeEffect)]);
        }
        return Text{ k_weatherEffectNames[static_cast<std::size_t>(effect)] };
    }

    Text MillSceneForm::lightningText(const std::optional<bool> lightning) const
    {
        const bool enabled = lightning.value_or(PathArt::Themes::allThemes[m_pickedTheme].hasLightning > 0.0f);
        const std::wstring_view value = enabled ? L"On" : L"Off";
        return lightning.has_value() ? Text{ value } : themeDefaultText(value);
    }

    void MillSceneForm::refreshWeatherControls()
    {
        const std::size_t particleIndex = static_cast<std::size_t>(m_weather.effect);
        const auto lightningChoice = std::ranges::find(k_lightningChoices, m_weather.lightning);
        const std::size_t lightningIndex = static_cast<std::size_t>(lightningChoice - k_lightningChoices.begin());
        for (const WeatherControls& controls : m_weatherControls)
        {
            controls.particles->setItemIndex(particleIndex);
            controls.lightning->setItemIndex(lightningIndex);
            controls.particles->invalidate();
            controls.lightning->invalidate();
        }
    }

    void MillSceneForm::buildWeatherControls(StackPanel& column, const std::size_t sceneIndex)
    {
        StackPanel& row = column.add<StackPanel>(
            Orientation::Horizontal, HorizontalAlign::Left, Spacing{ k_pickerSpacing });
        const auto addPicker = [this, &row, sceneIndex](const std::wstring_view caption,
            const std::size_t count, const auto textAt, const auto weatherAt) -> ComboBox& {
            StackPanel& field = row.add<StackPanel>(Orientation::Horizontal, Spacing{ k_pickerCaptionSpacing });
            field.add<Label>(Text{ caption }, VerticalAlign::Center);
            TextItems items{};
            for (std::size_t index = 0; index != count; ++index)
            {
                items.emplace_back(textAt(index));
            }
            ComboBox& picker = field.add<ComboBox>(std::move(items));
            picker.onAdjustItemText([textAt](AdjustItemTextEvent& event) {
                if (&event.item() == &event.comboBox().items().front())
                {
                    event.text() = textAt(0);
                }
                else if (event.phase() == EventPhase::Calculate)
                {
                    // Each choice can be the theme default, so measure its full default caption.
                    event.text() = themeDefaultText(event.item().text().plainText());
                }
            });
            picker.onPreviewItem([this, weatherAt](PreviewItemEvent& event) {
                applyWeather(weatherAt(event.itemIndex()));
            });
            picker.onPick([this, sceneIndex, weatherAt](ComboBoxPickEvent& event) {
                pickWeather(weatherAt(event.itemIndex()));
                if (m_pickedScene != sceneIndex)
                {
                    pickScene(sceneIndex);
                }
            });
            return picker;
        };

        ComboBox& particles = addPicker(L"Particles:", k_weatherEffectNames.size(),
            [this](const std::size_t index) {
                return weatherEffectText(static_cast<PathArt::WeatherEffect>(index));
            },
            [this](const std::size_t index) {
                return PathArt::SceneWeather{ static_cast<PathArt::WeatherEffect>(index), m_weather.lightning };
            });
        ComboBox& lightning = addPicker(L"Lightning:", k_lightningChoices.size(),
            [this](const std::size_t index) {
                return lightningText(k_lightningChoices[index]);
            },
            [this](const std::size_t index) {
                return PathArt::SceneWeather{ m_weather.effect, k_lightningChoices[index] };
            });
        m_weatherControls.push_back({ &particles, &lightning });
        refreshWeatherControls();
        row.onDestroy([this, particles = &particles](DestroyEvent&) {
            std::erase_if(m_weatherControls, [particles](const WeatherControls& controls) {
                return controls.particles == particles;
            });
        });
    }

    void MillSceneForm::buildWeatherList(Menu& list)
    {
        list.onClose([this](FormCloseEvent&) {
            applyWeather(m_weather);
        });
        list.body().onHoverLeave([this](HoverLeaveEvent&) {
            applyWeather(m_weather);
        });
        const auto addChoice = [this, &list](Text text, const auto member, const auto value) {
            const auto weatherForChoice = [this, member, value]() {
                PathArt::SceneWeather weather = m_weather;
                weather.*member = value;
                return weather;
            };
            const auto pick = [this, weatherForChoice]() {
                pickWeather(weatherForChoice());
            };
            MenuItem& item = list.add(
                std::move(text),
                IndicatorVisibility::Always,
                IndicatorStyle::Radio,
                MenuItem::OnGetState{ [this, member, value](GetStateEvent& event) {
                    event.state.selected = m_weather.*member == value;
                } },
                MenuItem::OnClick{ [&list, pick](ClickEvent& event) {
                    if (event.control->state().selected)
                    {
                        event.closeForm();
                        return;
                    }
                    pickAndKeepMenuOpen(list, event, pick);
                } }
            );
            pickOnRightClick(list, item, pick);
            item.onHoverEnter([this, weatherForChoice](HoverEnterEvent&) {
                applyWeather(weatherForChoice());
            });
        };

        list.addControl<Label>(Text{ L"Particles" }, TextFormat{ InkGrade::Strong });
        for (std::size_t index = 0; index != k_weatherEffectNames.size(); ++index)
        {
            const PathArt::WeatherEffect effect = static_cast<PathArt::WeatherEffect>(index);
            addChoice(weatherEffectText(effect), &PathArt::SceneWeather::effect, effect);
        }
        list.addSeparator();
        list.addControl<Label>(Text{ L"Lightning" }, TextFormat{ InkGrade::Strong });
        for (const std::optional<bool> lightning : k_lightningChoices)
        {
            addChoice(lightningText(lightning), &PathArt::SceneWeather::lightning, lightning);
        }
    }

    void MillSceneForm::writeMetricsTooltip(AdjustTooltipEvent& event)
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
        }
        if (appContext().gpuAvailable())
        {
            text << L" You can switch the "
                << LinkText{ L"millscene://settings#graphics-backend", BoldText{ L"graphics backend" }, L" in Settings" }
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
