module MillScene_App.Main;

import MillScene_App.Options;

import ClaFi.App.Settings;
import ClaFi.PathArt.Scene;
import ClaFi.PathArt.ThemeBlend;
import ClaFi.PathArt.Themes;
import ClaFi.PathArt.Types;
import ClaFi.Diagnostic.Benchmark;
import ClaFi.Controls.Button;
import ClaFi.Controls.CheckBox;
import ClaFi.Controls.ComboBox;
import ClaFi.Controls.TextItems;
import ClaFi.Controls.Divider;
import ClaFi.Controls.RadioButton;
import ClaFi.Controls.Label;
import ClaFi.Controls.Menu;
import ClaFi.Controls.Stack;
import ClaFi.Controls.Base.StackBase;
import ClaFi.Controls.Panel;

import MillScene_App.Icon;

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

        constexpr FixedSize k_canvasRadioSize{ 96.0f, 28.0f };

        class SceneOptionList : public SingleSelectionStackView
        {
        public:
            using SingleSelectionStackView::SingleSelectionStackView;
        protected:
            void focusChanged() override;
        };

        template<typename Row>
        Button& addChoiceButton(Row& row, const std::wstring_view caption, const bool illustrated)
        {
            return row.template add<ToolButton>(Text{ caption }, HorizontalTextAnchor::Center, WordWrap::No,
                illustrated ? VerticalTextAnchor::Top : VerticalTextAnchor::Center,
                illustrated ? ButtonViewMode::TopCenterIcon : ButtonViewMode::TextLabel,
                illustrated ? MinSize{ 80.0f, 70.0f } : MinSize{ 54.0f, 28.0f },
                IconSize{ 36.0f }, Spacing{ 2.0f }, Padding{ 5.0f, 3.0f }, ShowSelectionOnSurface::Yes);
        }

        template<typename Pick>
        void connectChoiceButton(Menu& menu, Button& button, Control& row, Pick pick)
        {
            const auto select = [&row, pick]() {
                pick();
                row.invalidateChildrenStates();
            };
            button.onClick([&menu, select](ClickEvent& event) {
                pickAndKeepMenuOpen(menu, event, select);
            });
            pickOnRightClick(menu, button, select);
        }

        template<typename Base>
        class CanvasChoiceButton : public Base
        {
        public:
            using Base::Base;
        public:
            void setColors(const PathArt::SceneReadoutColors&);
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
        void CanvasChoiceButton<Base>::setColors(const PathArt::SceneReadoutColors& colors)
        {
            m_colors = colors;
            const TextAlign align = this->viewMode() == ButtonViewMode::TopCenterIcon ? TextAlign::Center : TextAlign::Left;
            this->setTextFormat(TextFormat{ align, colors.ink });
            m_outlineText = Text{ ColoredText{ colors.field.withOpacity(.80f), this->text().plainText() } };
            this->invalidate();
        }

        template<typename Base>
        void CanvasChoiceButton<Base>::paintFrame(PaintEvent& event)
        {
            const float width = event.borderWidth();
            if (width <= 0.0f)
                return;
            FloatRect bounds = event.surfaceBounds();
            bounds.inflate(-.5f * width);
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
            const float radius = .5f * std::min(event.width(), event.height());
            if constexpr (std::is_same_v<Base, CheckBox>)
            {
                const float selected = this->selectedFactor();
                FloatRect box = event.controlBounds();
                box.inflate(-stroke);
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

        [[nodiscard]] Text themeDefaultText(const std::wstring_view value)
        {
            return Text{ k_weatherEffectNames.front(), L" (", value, L")" };
        }
    }

    void SceneOptionList::focusChanged()
    {
        SingleSelectionStackView::focusChanged();
        if (!isFocused())
        {
            for (const ControlPtr& item : controls())
            {
                if (item->state().selected)
                {
                    recordCurrentItem(*item);
                    break;
                }
            }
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
            // Leave room for the checkbox and both insets in the upper half of a short window.
            const float paneHeight = std::floor(event.unScale(event.height()) * .5f);
            const float buttonHeight = std::clamp(paneHeight - 2 * k_scenePadding - k_canvasSwitchHeight,
                48.0f, k_cameraButtonHeight);
            if (m_paneButtonHeight != buttonHeight)
            {
                m_paneButtonHeight = buttonHeight;
                for (const auto& refresh : m_refreshCanvasChoices)
                {
                    refresh();
                }
            }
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
        restoreScene();
        m_sceneTime = sceneTimeAt(m_launch.at, sceneAt(m_shownScene).cycleDuration());
        restoreSceneViews();
        restoreSceneTheme();
        buildCanvasChoices();
        restoreLook();
        // Written as the window closes, while every scene still stands.
        form().onClose([this](FormCloseEvent&) {
            storeSceneViews();
        });

        connectAppPage(L"Scene", drawSceneIcon, [this](AppMenuPage& page) {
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

    void MillSceneForm::applySceneColors()
    {
        m_readoutColors = sceneAt(m_shownScene).readoutColors();
        m_fpsChart.setColors(m_readoutColors.field, m_readoutColors.series, mutedReadoutInk());
        for (const auto& refresh : m_refreshCanvasChoices)
        {
            refresh();
        }
    }

    void MillSceneForm::buildCanvasChoices()
    {
        m_refreshCanvasChoices.clear();
        m_canvasChoices.clearControls();
        PathArt::Scene& scene = sceneAt(m_shownScene);
        StackPanel& upperChoices = m_canvasChoices.add<StackPanel>(Orientation::Vertical, VerticalAlign::Top);
        StackPanel& lowerChoices = m_canvasChoices.add<StackPanel>(Orientation::Vertical, VerticalAlign::Top);
        const std::span<const PathArt::SceneChoice> choices = scene.choices();
        for (std::size_t index = 0; index != choices.size(); ++index)
        {
            const PathArt::SceneChoice& choice = choices[index];
            if (!choice.showOnCanvas)
            {
                continue;
            }
            if (choice.options.size() == 2 && choice.optionIcons.size() == 2
                && choice.optionIcons[0] && choice.optionIcons[1])
            {
                for (std::size_t pane = 0; pane != 2; ++pane)
                {
                    StackPanel& controls = pane == 0 ? upperChoices : lowerChoices;
                    auto& button = controls.add<CanvasChoiceButton<Button>>(
                        ButtonViewMode::TopCenterIcon, FixedSize{ 112.0f, k_cameraButtonHeight },
                        Padding{ 3.0f }, Spacing{ 3.0f }, HorizontalTextAnchor::Center, WordWrap::No);
                    button.onDrawIcon([this, &scene, index, &button](DrawIconEvent& event) {
                        scene.drawCanvasChoiceIcon(event.canvas(), event.iconRect(), index, button.tag().value, m_sceneTime);
                    });
                    button.onClick([this, sceneIndex = m_shownScene, index, &button](ClickEvent&) {
                        pickOption(sceneIndex, index, button.tag().value);
                    });
                    button.onNestedDoubleClick([](NestedDoubleClickEvent& event) {
                        event.stopPropagation();
                    });
                    m_refreshCanvasChoices.emplace_back([this, &scene, &button, choice, index, pane]() {
                        const std::span<const PathArt::SceneReadoutColors> panes = scene.canvasChoicePanes(index);
                        const bool split = panes.size() == 2;
                        button.setVisible(pane == 0 || split);
                        const float height = split ? m_paneButtonHeight : k_cameraButtonHeight;
                        button.setFixedHeight(height);
                        button.setIconSize(IconSize{ k_cameraIconSize - (k_cameraButtonHeight - height) });
                        const std::size_t option = split ? pane : 1 - scene.chosenOption(index);
                        button.setTag(Tag{ option });
                        button.text() = Text{ choice.options[option] };
                        button.tooltipText() = TooltipText{ choice.tooltipFor(option) };
                        button.setColors(split ? panes[pane] : m_readoutColors);
                    });
                }
                continue;
            }
            for (std::size_t option = 0; option != choice.options.size(); ++option)
            {
                auto& button = upperChoices.add<CanvasChoiceButton<RadioButton>>(
                    Text{ choice.options[option] }, k_canvasRadioSize, Spacing{ 8.0f }, IndicatorStyle::Custom);
                m_refreshCanvasChoices.emplace_back([this, &button]() {
                    button.setColors(m_readoutColors);
                    button.invalidateState();
                });
                button.tooltipText() = TooltipText{ choice.tooltipFor(option) };
                button.onGetState([&scene, index, option](GetStateEvent& event) {
                    event.state.selected = scene.chosenOption(index) == option;
                });
                button.onClick([this, sceneIndex = m_shownScene, index, option](ClickEvent&) {
                    pickOption(sceneIndex, index, option);
                });
            }
        }
        const auto switches = scene.switches();
        for (std::size_t index = 0; index != switches.size(); ++index)
        {
            if (!scene.showsSwitchOnCanvas(index))
                continue;
            auto& box = upperChoices.add<CanvasChoiceButton<CheckBox>>(
                Text{ switches[index] }, FixedSize{ 112.0f, k_canvasSwitchHeight }, Spacing{ 6.0f }, IndicatorStyle::Custom);
            box.tooltipText() = TooltipText{ scene.switchTooltip(index) };
            box.onGetState([&scene, index](GetStateEvent& event) {
                event.state.selected = scene.isSwitchOn(index);
            });
            box.onClick([this, &scene, index](ClickEvent&) {
                toggleSceneSwitch(scene, index);
            });
            box.onNestedDoubleClick([](NestedDoubleClickEvent& event) {
                event.stopPropagation();
            });
            m_refreshCanvasChoices.emplace_back([this, &box]() {
                box.setColors(m_readoutColors);
                box.invalidateState();
            });
        }
        m_refreshCanvasChoices.emplace_back([this, &lowerChoices]() {
            const bool split = std::ranges::any_of(lowerChoices.controls(), &Control::visible);
            lowerChoices.setVisible(split);
            m_canvasChoices.setVerticalAlign(split ? VerticalAlign::Fill : VerticalAlign::Top);
        });
        m_canvasChoices.setVisible(!upperChoices.controls().empty());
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

    void MillSceneForm::buildLookOptions(Menu& menu, const std::size_t sceneIndex)
    {
        SceneOptionList& looks = menu.addControl<SceneOptionList>(Orientation::Vertical, PreviewMode::Hover);
        looks.onPreview([this](PreviewEvent& event) {
            previewLook(event.item.tag().value);
        });
        menu.onClose([this](FormCloseEvent&) {
            previewLook(m_pickedLook);
        });
        for (std::size_t index = 0; index != k_lookChoices.size(); ++index)
        {
            MenuItem& item = looks.add<MenuItem>(Text{ k_lookChoices[index].name }, Tag{ index },
                IndicatorVisibility::Always, IndicatorStyle::Radio);
            item.onGetState([this, index](GetStateEvent& event) {
                event.state.selected = m_pickedLook == index;
            });
            const auto pick = [this, &item, &looks, index]() {
                item.makeCurrentItem();
                pickLook(index);
                looks.invalidateChildrenStates();
            };
            item.onClick([this, &menu, sceneIndex, index, pick](ClickEvent& event) {
                if (m_pickedLook == index)
                {
                    event.stopPropagation();
                    return;
                }
                pickAndKeepMenuOpen(menu, event, [&]() {
                    pick();
                    pickScene(sceneIndex);
                });
            });
            pickOnRightClick(menu, item, pick);
            if (index == m_pickedLook)
            {
                looks.setCurrentItem(item);
            }
        }
    }

    void MillSceneForm::buildThemeAndWeatherOptions(Menu& menu)
    {
        menu.setPadding(k_sceneOptionsPadding);
        StackPanel& column = menu.addControl<StackPanel>(Orientation::Vertical, Spacing{ k_sceneOptionsGroupSpacing });
        const auto addSection = [&column](const std::wstring_view caption) -> StackPanel& {
            StackPanel& section = column.add<StackPanel>(Orientation::Vertical, Spacing{ k_pickerCaptionSpacing });
            section.add<Label>(Text{ StyledText{ TextStyles::SubHeading, caption } });
            return section;
        };
        SceneOptionList& themes = addSection(L"Theme:").add<SceneOptionList>(Orientation::VerticalWrap,
            LaneSize{ k_themeLaneSize }, VerticalAlign::Top, PreviewMode::Hover);
        StackPanel& weatherRow = addSection(L"Weather effects:").add<StackPanel>(
            Orientation::Horizontal, HorizontalAlign::Left, Spacing{ k_sceneOptionsGroupSpacing });
        buildWeatherControls(weatherRow);
        themes.onPreview([this](PreviewEvent& event) {
            previewSceneTheme(event.item.tag().value);
        });
        menu.onClose([this](FormCloseEvent&) {
            previewSceneTheme(m_pickedTheme);
            applyWeather(m_weather);
        });

        for (std::size_t index = 0; index != PathArt::Themes::allThemes.size(); ++index)
        {
            ToolButton& button = themes.add<ToolButton>(Text{ PathArt::Themes::allThemes[index].name },
                Tag{ index }, MouseFocus::Self, ButtonViewMode::LeftIcon, IconSize{ k_themeIconSize },
                ShowSelectionOnSurface::Yes);
            button.onDrawIcon([](DrawIconEvent& event) {
                drawThemeIcon(event, event.tag().value);
            });
            button.onGetState([this, index](GetStateEvent& event) {
                event.state.selected = m_pickedTheme == index;
            });
            connectChoiceButton(menu, button, themes, [this, &button, index, &weatherRow]() {
                button.makeCurrentItem();
                if (index != m_pickedTheme)
                {
                    pickSceneTheme(index);
                    weatherRow.invalidate();
                }
            });
            if (index == m_pickedTheme)
            {
                themes.setCurrentItem(button);
            }
        }
    }

    void MillSceneForm::buildWeatherControls(StackPanel& row)
    {
        const auto addPicker = [this, &row](const std::wstring_view caption, const std::size_t count,
            const ItemIndex selection, const auto textAt, const auto weatherAt) {
            StackPanel& field = row.add<StackPanel>(Orientation::Horizontal, Spacing{ k_pickerCaptionSpacing });
            field.add<Label>(Text{ caption }, VerticalAlign::Center);
            TextItems items{};
            for (std::size_t index = 0; index != count; ++index)
            {
                items.emplace_back(textAt(index));
            }
            ComboBox& picker = field.add<ComboBox>(std::move(items), selection);
            picker.onAdjustItemText([textAt](AdjustItemTextEvent& event) {
                if (&event.item() == &event.comboBox().items().front())
                {
                    event.text() = textAt(0);
                }
                else if (event.phase() == EventPhase::Calculate)
                {
                    // Reserve room for any effect the selected theme can supply.
                    event.text() = themeDefaultText(event.item().text().plainText());
                }
            });
            picker.onPreviewItem([this, weatherAt](PreviewItemEvent& event) {
                applyWeather(weatherAt(event.itemIndex()));
            });
            picker.onPick([this, weatherAt](ComboBoxPickEvent& event) {
                pickWeather(weatherAt(event.itemIndex()));
            });
        };

        addPicker(L"Particles:", k_weatherEffectNames.size(), ItemIndex{ static_cast<std::size_t>(m_weather.effect) },
            [this](const std::size_t index) {
                return weatherEffectText(static_cast<PathArt::WeatherEffect>(index));
            },
            [this](const std::size_t index) {
                return PathArt::SceneWeather{ static_cast<PathArt::WeatherEffect>(index), m_weather.lightning };
            });
        const auto lightningChoice = std::ranges::find(k_lightningChoices, m_weather.lightning);
        const auto lightningIndex = static_cast<std::size_t>(lightningChoice - k_lightningChoices.begin());
        addPicker(L"Lightning:", k_lightningChoices.size(), ItemIndex{ lightningIndex },
            [this](const std::size_t index) {
                return lightningText(k_lightningChoices[index]);
            },
            [this](const std::size_t index) {
                return PathArt::SceneWeather{ m_weather.effect, k_lightningChoices[index] };
            });
    }

    void MillSceneForm::buildSceneChoiceButtons(Menu& menu, const std::size_t sceneIndex)
    {
        PathArt::Scene& scene = sceneAt(sceneIndex);
        const auto choices = scene.choices();
        if (choices.empty())
        {
            return;
        }
        menu.setPadding(k_sceneOptionsPadding);
        StackPanel* iconGroups = nullptr;
        const auto addIconGroup = [&](const std::wstring_view caption) -> StackPanel& {
            if (!iconGroups)
            {
                iconGroups = &menu.addControl<StackPanel>(Orientation::Horizontal, Spacing{ 8.0f });
            }
            else
            {
                iconGroups->add<Divider>(VerticalAlign::Fill);
            }
            StackPanel& group = iconGroups->add<StackPanel>(Orientation::Vertical, Spacing{ k_pickerCaptionSpacing });
            group.add<Label>(Text{ caption, L":" }, TextFormat{ InkGrade::Strong });
            return group;
        };
        const auto addOptions = [&](StackPanel& row, const std::size_t index) {
            const PathArt::SceneChoice& choice = choices[index];
            const auto combined = choice.combinedViewSwitch;
            const bool illustrated = !choice.optionIcons.empty();
            for (std::size_t option = 0; option != choice.options.size(); ++option)
            {
                Button& item = addChoiceButton(row, choice.options[option], illustrated);
                item.tooltipText() = TooltipText{ choice.tooltipFor(option) };
                if (illustrated)
                {
                    item.onDrawIcon([this, &scene, index, option](DrawIconEvent& event) {
                        scene.drawCanvasChoiceIcon(event.canvas(), event.iconRect(), index, option, m_sceneTime);
                    });
                }
                item.onGetState([&scene, index, option, combined](GetStateEvent& event) {
                    event.state.selected = (!combined || !scene.isSwitchOn(*combined)) && scene.chosenOption(index) == option;
                });
                connectChoiceButton(menu, item, row, [this, sceneIndex, index, option]() {
                    pickOption(sceneIndex, index, option);
                });
            }
            if (combined)
            {
                const std::size_t split = *combined;
                Button& item = addChoiceButton(row, scene.switches()[split], illustrated);
                item.tooltipText() = TooltipText{ scene.switchTooltip(split) };
                item.onGetState([&scene, split](GetStateEvent& event) {
                    event.state.selected = scene.isSwitchOn(split);
                });
                if (illustrated)
                {
                    item.onDrawIcon([this, &scene, index](DrawIconEvent& event) {
                        const FloatRect bounds = event.iconRect();
                        const float middle = bounds.center().y;
                        scene.drawCanvasChoiceIcon(event.canvas(), { bounds.left, bounds.top, bounds.right, middle },
                            index, 0, m_sceneTime);
                        scene.drawCanvasChoiceIcon(event.canvas(), { bounds.left, middle, bounds.right, bounds.bottom },
                            index, 1, m_sceneTime);
                    });
                }
                connectChoiceButton(menu, item, row, [this, &scene, split]() {
                    if (!scene.isSwitchOn(split))
                    {
                        toggleSceneSwitch(scene, split);
                    }
                });
            }
        };
        for (std::size_t index = 0; index != choices.size(); ++index)
        {
            if (!choices[index].isLocalTheme && !choices[index].optionIcons.empty())
            {
                StackPanel& group = addIconGroup(choices[index].name);
                addOptions(group.add<StackPanel>(Orientation::Horizontal, Spacing{ 3.0f }), index);
            }
        }
        for (std::size_t index = 0; index != choices.size(); ++index)
        {
            if (choices[index].isLocalTheme)
            {
                addLocalThemeOptions(menu, sceneIndex, index, addIconGroup(choices[index].name));
            }
        }
        if (iconGroups)
        {
            menu.addSeparator();
        }
        for (std::size_t index = 0; index != choices.size(); ++index)
        {
            if (!choices[index].isLocalTheme && choices[index].optionIcons.empty())
            {
                StackPanel& row = menu.addControl<StackPanel>(Orientation::Horizontal, Spacing{ k_pickerCaptionSpacing });
                row.add<Label>(Text{ choices[index].name, L":" }, TextFormat{ InkGrade::Strong }, VerticalAlign::Center);
                addOptions(row, index);
            }
        }
    }

    void MillSceneForm::addLocalThemeOptions(Menu& list, const std::size_t sceneIndex,
        const std::size_t choiceIndex, StackPanel& group)
    {
        PathArt::Scene& scene = sceneAt(sceneIndex);
        const PathArt::SceneChoice& choice = scene.choices()[choiceIndex];
        SceneOptionList& themes = group.add<SceneOptionList>(Orientation::Horizontal, Spacing{ 3.0f }, PreviewMode::Hover);
        // A launch can supply a session theme. Restore the theme worn when the menu opened.
        const auto picked = std::make_shared<std::size_t>(scene.chosenOption(choiceIndex));
        const auto preview = [this, &scene, &choice, sceneIndex, choiceIndex](const std::size_t option) {
            if (scene.chosenOption(choiceIndex) == option || !scene.wearLocalTheme(choice.options[option]))
            {
                return;
            }
            if (sceneIndex == m_shownScene)
            {
                applySceneColors();
                m_scenePanel.invalidate();
            }
        };
        themes.onPreview([preview](PreviewEvent& event) {
            preview(event.item.tag().value);
        });
        list.onClose([picked, preview](FormCloseEvent&) {
            preview(*picked);
        });
        for (std::size_t option = 0; option != choice.options.size(); ++option)
        {
            Button& item = addChoiceButton(themes, choice.options[option], !choice.optionIcons.empty());
            item.setMouseFocus(MouseFocus::Self);
            item.setTag(Tag{ option });
            if (option < choice.optionIcons.size() && choice.optionIcons[option])
            {
                item.onDrawIcon([icon = choice.optionIcons[option]](DrawIconEvent& event) {
                    icon(event.canvas(), event.iconRect());
                });
            }
            item.onGetState([picked, option](GetStateEvent& event) {
                event.state.selected = *picked == option;
            });
            item.tooltipText() = TooltipText{ choice.tooltipFor(option) };
            connectChoiceButton(list, item, themes, [this, &item, picked, sceneIndex, choiceIndex, option]() {
                *picked = option;
                item.makeCurrentItem();
                pickOption(sceneIndex, choiceIndex, option);
            });
            if (option == *picked)
            {
                themes.setCurrentItem(item);
            }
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
