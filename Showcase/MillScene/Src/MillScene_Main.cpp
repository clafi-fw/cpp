module MillScene_App.Main;

import MillScene_App.Options;

import ClaFi.App.Settings;
import ClaFi.PathArt.Scene;
import ClaFi.PathArt.ThemeBlend;
import ClaFi.PathArt.Themes;
import ClaFi.PathArt.Types;
import ClaFi.Diagnostic.Benchmark;
import ClaFi.Controls.ComboBox;
import ClaFi.Controls.TextItems;
import ClaFi.Controls.Label;
import ClaFi.Controls.Menu;
import ClaFi.Controls.Stack;
import ClaFi.Controls.Panel;

import ClaFi.Icons.DotMark;

import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.System.Animation;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.TextEngine.Text;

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
            L"The Earth scene is a piece of art and does not claim to be accurate.");
        appContext().addInformation(
            L"Made with Natural Earth. Free vector and raster map data @ "
            L"https://naturalearthdata.com.");
        appContext().addInformation(
            L"Soft Hours pays tribute to Salvador Dal\u00ED\u2019s The Persistence of Memory (1931). "
            L"View the original at https://www.moma.org/collection/works/79018.");

        // **Before anything reads the scene.** The info bar takes its colors from the theme, so
        // the stored one has to be the scene's by now.
        restoreSceneTheme();
        restoreScene();
        m_sceneTime = sceneTimeAt(m_launch.at, sceneAt(m_shownScene).cycleDuration());
        restoreSceneViews();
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
}
