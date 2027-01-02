module ClaFi.PathArt.Controls.SceneOptions;

import ClaFi.PathArt.Scene;
import ClaFi.PathArt.ThemeBlend;
import ClaFi.PathArt.Themes;
import ClaFi.PathArt.Types;

import ClaFi.Controls.Base.ButtonBase;
import ClaFi.Controls.Button;
import ClaFi.Controls.CheckBox;
import ClaFi.Controls.ComboBox;
import ClaFi.Controls.TextItems;
import ClaFi.Controls.Divider;
import ClaFi.Controls.Label;
import ClaFi.Controls.Panel;
import ClaFi.Controls.RadioButton;
import ClaFi.Controls.Stack;
import ClaFi.Controls.Base.StackBase;

import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.System.Animation;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;

import ClaFi.StdLib;

namespace ClaFi::PathArt::Controls
{
    using namespace ::ClaFi::Controls;

    namespace
    {
        constexpr float k_pickerCaptionSpacing{ 4.0f };
        constexpr float k_sceneOptionsGroupSpacing{ 12.0f };
        constexpr std::size_t k_themeLaneSize{ 8 };
        constexpr float k_themeIconSize{ 24.0f };
        constexpr float k_compactThemeIconSize{ 20.0f };
        constexpr std::array<std::optional<bool>, 3> k_lightningChoices{ std::nullopt, true, false };
        constexpr auto k_looks = enumNames(SceneLook{});

        template<typename Selected, typename Pick>
        void connectPick(Control& root, ButtonBase& item, Selected selected, Pick pick)
        {
            item.bindChoice(std::move(selected), [&root, pick](ClickEventBase& event) {
                event.stopPropagation();
                pick();
                root.invalidate();
            }, { .pickOnContextClick = true });
        }

        Panel& addSection(StackPanel& parent, const std::wstring_view caption)
        {
            Panel& section = parent.add<Panel>(Spacing{ k_pickerCaptionSpacing });
            section.createTopBar<Label>(Text{ StyledText{ TextStyles::SubHeading, caption }, L":" });
            return section;
        }

        Button& addChoiceButton(SingleSelectionStackView& row, const std::wstring_view caption, const bool illustrated)
        {
            return row.add<ToolButton>(Text{ caption }, MouseFocus::Self, HorizontalTextAnchor::Center, WordWrap::No,
                illustrated ? VerticalTextAnchor::Top : VerticalTextAnchor::Center,
                illustrated ? ButtonLayout::IconTopCenter : ButtonLayout::TextOnly,
                illustrated ? MinSize{ 80.0f, 70.0f } : MinSize{ 54.0f, 28.0f },
                IconSize{ 36.0f }, Spacing{ 2.0f }, Padding{ 5.0f, 3.0f }, ShowSelectionOnSurface::Yes);
        }

        template<typename Selected, typename Pick>
        void connectChoiceButton(Control& root, ButtonBase& button, Selected selected, Pick pick)
        {
            connectPick(root, button, std::move(selected), [&button, pick]() {
                button.makeCurrentItem();
                pick();
                button.invalidateSiblingStates();
            });
        }

        [[nodiscard]] Text themeDefaultText(const std::wstring_view value)
        {
            return Text{ k_weatherEffectNames.front(), L" (", value, L")" };
        }
    }

    bool SceneOptions::available(const Scene& scene)
    {
        return scene.offersPlaybackResume() || scene.offersThemes() || scene.offersLooks() || !scene.choices().empty() || !scene.switches().empty();
    }

    SceneOptions::SceneOptions(const CreateParams& params, Scene& scene, SceneOptionBindings bindings)
        :
        StackPanel{ params, Orientation::Vertical, VerticalAlign::Top, Spacing{ 8.0f } },
        m_scene{ scene },
        m_bindings{ std::move(bindings) },
        m_selectedLookIndex{ static_cast<std::size_t>(scene.look()) }
    {
        if (!available(scene))
        {
            add<Label>(L"This scene has no options.");
            return;
        }
        StackPanel* themeRow = scene.offersThemes() ? &buildThemes() : nullptr;
        if (scene.offersLooks())
        {
            buildLooks();
        }
        buildChoices(themeRow);
        const auto choices = scene.choices();
        const auto switches = scene.switches();
        for (std::size_t index = 0; index != switches.size(); ++index)
        {
            if (std::ranges::any_of(choices, [index](const SceneChoice& choice) {
                return choice.checkboxSwitch == index;
            }))
            {
                continue;
            }

            addSwitch(*this, index);
        }
        if (scene.offersPlaybackResume())
        {
            add<Divider>();
            CheckBox& resume = add<CheckBox>(Text{ L"Resume playback on startup" },
                TooltipText{ L"Continue from the last time when this scene opens again." });
            connectPick(*this, resume, [this]() {
                return m_scene.resumePlayback();
            }, [this, &resume] {
                m_scene.setResumePlayback(!m_scene.resumePlayback());
                resume.invalidateState();
            });
        }
    }

    void SceneOptions::addSwitch(StackPanel& group, const std::size_t index)
    {
        CheckBox& box = group.add<CheckBox>(Text{ m_scene.switches()[index] },
            TooltipText{ m_scene.switchTooltip(index) }, VerticalAlign::Center);
        connectPick(*this, box, [this, index]() {
            return m_scene.isSwitchOn(index);
        }, [this, &box, index] {
            m_bindings.toggleSwitch(index);
            box.invalidateState();
            m_bindings.viewChanged();
        });
    }

    void SceneOptions::restoreSelectedOptions()
    {
        for (const auto& restore : m_restoreSelectionActions)
        {
            restore();
        }
    }

    Text SceneOptions::weatherEffectText(const WeatherEffect effect) const
    {
        if (effect == WeatherEffect::ThemeDefault)
        {
            const SceneTheme& theme = m_scene.themes().palettes[m_bindings.selectedThemeIndex];
            const WeatherEffect themeEffect = activeWeatherEffect(theme);
            return themeDefaultText(weatherEffectName(themeEffect));
        }
        return Text{ weatherEffectName(effect) };
    }

    Text SceneOptions::lightningText(const std::optional<bool> lightning) const
    {
        const bool enabled = lightning.value_or(
            m_scene.themes().palettes[m_bindings.selectedThemeIndex].hasLightning > 0.0f);
        const std::wstring_view value = lightningName(enabled);
        return lightning.has_value() ? Text{ value } : themeDefaultText(value);
    }

    void SceneOptions::buildLooks()
    {
        SingleSelectionStackView& looks = add<SingleSelectionStackView>(
            Orientation::Vertical, ItemPreviewMode::CurrentOrHoveredItem,
            CurrentItemSync::OnFocusLoss);
        looks.onItemPreview([this](StackViewBase::ItemPreviewEvent& event) {
            m_bindings.setLook(event.item.tag<std::size_t>(), SceneOptionEdit::Preview);
        });
        m_restoreSelectionActions.emplace_back([this] {
            m_bindings.setLook(m_selectedLookIndex, SceneOptionEdit::Preview);
        });
        for (std::size_t index = 0; index != k_looks.size(); ++index)
        {
            RadioButton& item = looks.add<RadioButton>(Text{ k_looks[index] }, Tag{ index });
            item.onAdjustPaint([](AdjustPaintEvent& event) {
                event.replaceRing(1.0f);
            });
            connectChoiceButton(*this, item, [this, index]() {
                return m_selectedLookIndex == index;
            }, [this, index]() {
                m_selectedLookIndex = index;
                m_bindings.setLook(index, SceneOptionEdit::Pick);
            });
        }
        looks.syncCurrentItemToSelection(ScrollIntoView::Yes);
    }

    StackPanel& SceneOptions::buildThemes()
    {
        StackPanel& column = add<StackPanel>(Orientation::Vertical, Spacing{ k_sceneOptionsGroupSpacing / 2.0f });
        const std::span<const SceneTheme> palettes = m_scene.themes().palettes;
        const std::span<const SceneChoice> choices = m_scene.choices();
        const auto shortcut = std::ranges::find(choices, true, &SceneChoice::selectsTheme);
        const bool hasShortcut = shortcut != choices.end();
        // Keep the theme buttons in two columns beside the camera controls.
        const std::size_t themesPerColumn = hasShortcut ? (palettes.size() + 1) / 2 : k_themeLaneSize;
        StackPanel& row = column.add<StackPanel>(Orientation::Horizontal, Spacing{ 8.0f });
        SingleSelectionStackView& themes = addSection(row, L"Theme").createBody<SingleSelectionStackView>(
            Orientation::VerticalWrap, LaneSize{ themesPerColumn },
            hasShortcut ? ItemSizing::Equal : ItemSizing::Natural,
            hasShortcut ? VerticalAlign::Fill : VerticalAlign::Top,
            ItemPreviewMode::CurrentOrHoveredItem, CurrentItemSync::OnFocusLoss);
        column.add<Divider>();
        StackPanel& weatherRow = addSection(column, L"Weather effects").createBody<StackPanel>(
            Orientation::Horizontal, HorizontalAlign::Left, Spacing{ k_sceneOptionsGroupSpacing });
        buildWeatherControls(weatherRow);
        themes.onHoverLeave([this, &themes](HoverLeaveEvent&) {
            if (Control* item = themes.currentItem())
            {
                m_scene.prepareTheme(item->tag<std::size_t>());
            }
        });
        themes.onItemPreview([this](StackViewBase::ItemPreviewEvent& event) {
            m_bindings.setTheme(event.item.tag<std::size_t>(), SceneOptionEdit::Preview);
        });
        m_restoreSelectionActions.emplace_back([this] {
            m_bindings.setTheme(m_bindings.selectedThemeIndex, SceneOptionEdit::Preview);
            m_bindings.setWeather(m_bindings.weather, SceneOptionEdit::Preview);
        });

        for (std::size_t index = 0; index != palettes.size(); ++index)
        {
            Button& button = themes.add<ToolButton>(Text{ palettes[index].name }, MouseFocus::Self,
                ButtonLayout::IconLeft, IconSize{ hasShortcut ? k_compactThemeIconSize : k_themeIconSize },
                ShowSelectionOnSurface::Yes);
            button.setTag(Tag{ index });
            button.onHoverEnter([this, index](HoverEnterEvent&) {
                m_scene.prepareTheme(index);
            });
            if (hasShortcut)
            {
                button.setVerticalTextAnchor(VerticalTextAnchor::Center);
                button.tooltipText() = TooltipText{ shortcut->tooltipFor(index) };
                button.onDrawIcon([this, choiceIndex = static_cast<std::size_t>(shortcut - choices.begin()),
                    index](DrawIconEvent& event) {
                    m_scene.drawCanvasChoiceIcon(event.canvas(), event.iconRect(), choiceIndex, index, m_bindings.time());
                });
            }
            else
            {
                button.onDrawIcon([palettes, index](DrawIconEvent& event) {
                    palettes[index].drawIcon(event.canvas(), event.iconRect(), event.iconWidth() / 6.0f, 1.0f);
                });
            }
            connectChoiceButton(*this, button, [this, index]() {
                return m_bindings.selectedThemeIndex == index;
            }, [this, index, &weatherRow]() {
                if (index != m_bindings.selectedThemeIndex)
                {
                    m_bindings.setTheme(index, SceneOptionEdit::Pick);
                    weatherRow.invalidate();
                }
            });
        }
        themes.syncCurrentItemToSelection(ScrollIntoView::Yes);
        return row;
    }

    void SceneOptions::buildWeatherControls(StackPanel& row)
    {
        const auto addPicker = [this, &row](const std::wstring_view caption, const std::size_t count,
            const SelectedItemIndex selection, const auto textAt, const auto weatherAt) {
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
            picker.onItemPreview([this, weatherAt](ComboBox::ItemPreviewEvent& event) {
                m_bindings.setWeather(weatherAt(event.itemIndex()), SceneOptionEdit::Preview);
            });
            picker.onPick([this, weatherAt](ComboBoxPickEvent& event) {
                m_bindings.setWeather(weatherAt(event.itemIndex()), SceneOptionEdit::Pick);
            });
        };

        addPicker(L"Particles:", k_weatherEffectNames.size(),
            SelectedItemIndex{ static_cast<std::size_t>(m_bindings.weather.effect) },
            [this](const std::size_t index) {
                return weatherEffectText(static_cast<WeatherEffect>(index));
            },
            [this](const std::size_t index) {
                return SceneWeather{ static_cast<WeatherEffect>(index), m_bindings.weather.lightning };
            });
        const auto lightningChoice = std::ranges::find(k_lightningChoices, m_bindings.weather.lightning);
        const auto lightningIndex = static_cast<std::size_t>(lightningChoice - k_lightningChoices.begin());
        addPicker(L"Lightning:", k_lightningChoices.size(), SelectedItemIndex{ lightningIndex },
            [this](const std::size_t index) {
                return lightningText(k_lightningChoices[index]);
            },
            [this](const std::size_t index) {
                return SceneWeather{ m_bindings.weather.effect, k_lightningChoices[index] };
            });
    }

    void SceneOptions::buildChoices(StackPanel* choiceGroups)
    {
        Scene& scene = m_scene;
        const auto choices = scene.choices();
        if (choices.empty())
        {
            return;
        }

        const auto hasGroup = [](const SceneChoice& choice) {
            return !choice.optionIcons.empty() || !choice.groupName.empty();
        };
        if (!choiceGroups && std::ranges::any_of(choices, hasGroup))
        {
            choiceGroups = &add<StackPanel>(Orientation::Horizontal, Spacing{ 8.0f });
            if (!std::ranges::all_of(choices, hasGroup))
            {
                add<Divider>();
            }
        }
        const auto addGroup = [choiceGroups](const std::wstring_view caption,
            const ItemSizing sizing = ItemSizing::Natural) -> StackPanel& {
            if (choiceGroups->hasControls())
            {
                choiceGroups->add<Divider>(VerticalAlign::Fill);
            }
            return addSection(*choiceGroups, caption).createBody<StackPanel>(
                Orientation::Vertical, sizing, sizing == ItemSizing::Equal ? Spacing{} : Spacing{ k_pickerCaptionSpacing });
        };
        const auto addOptions = [&](SingleSelectionStackView& row, const std::size_t index) {
            const SceneChoice& choice = choices[index];
            const bool illustrated = !choice.optionIcons.empty();
            for (std::size_t option = 0; option != choice.options.size(); ++option)
            {
                Button& item = addChoiceButton(row, choice.options[option], illustrated);
                item.tooltipText() = TooltipText{ choice.tooltipFor(option) };
                if (illustrated)
                {
                    item.onDrawIcon([this, &scene, index, option](DrawIconEvent& event) {
                        scene.drawCanvasChoiceIcon(event.canvas(), event.iconRect(), index, option, m_bindings.time());
                    });
                }
                connectChoiceButton(*this, item, [&scene, index, option]() {
                    return scene.chosenOption(index) == option;
                }, [this, index, option]() {
                    m_bindings.chooseOption(index, option);
                });
            }
            row.syncCurrentItemToSelection();
        };
        const auto addCheckbox = [this](StackPanel& group, const SceneChoice& choice) {
            if (choice.checkboxSwitch)
            {
                addSwitch(group, *choice.checkboxSwitch);
            }
        };
        for (std::size_t index = 0; index != choices.size(); ++index)
        {
            if (!choices[index].selectsTheme && !choices[index].optionIcons.empty())
            {
                StackPanel& group = addGroup(choices[index].name);
                addOptions(group.add<SingleSelectionStackView>(
                    Orientation::Horizontal, Spacing{ 3.0f }, CurrentItemSync::OnFocusLoss), index);
                addCheckbox(group, choices[index]);
            }
        }
        StackPanel* textGroup = this;
        std::wstring_view groupName{};
        for (std::size_t index = 0; index != choices.size(); ++index)
        {
            const SceneChoice& choice = choices[index];
            if (choice.selectsTheme || !choice.optionIcons.empty())
            {
                continue;
            }
            if (groupName != choice.groupName)
            {
                groupName = choice.groupName;
                textGroup = groupName.empty() ? this : &addGroup(groupName,
                    choice.showsCameraReset ? ItemSizing::Equal : ItemSizing::Natural);
            }
            if (!groupName.empty())
            {
                addCheckbox(*textGroup, choice);
            }
            SingleSelectionStackView& row = textGroup->add<SingleSelectionStackView>(
                Orientation::Horizontal, Spacing{ k_pickerCaptionSpacing }, CurrentItemSync::OnFocusLoss);
            row.add<Label>(Text{ choice.name, L":" }, TextFormat{ InkGrade::Strong }, VerticalAlign::Center);
            addOptions(row, index);
            if (groupName.empty())
            {
                addCheckbox(*textGroup, choice);
            }
            if (choice.showsCameraReset)
            {
                row.setVerticalAlign(VerticalAlign::Center);
                Panel& resetRow = textGroup->add<Panel>();
                Button& reset = resetRow.createBody<Button>(Text{ k_resetCameraCaption },
                    TooltipText{ k_resetCameraTooltip }, HorizontalAlign::Left, VerticalAlign::Center);
                reset.setVisible(scene.canResetCamera());
                reset.onClick([this](ClickEvent& event) {
                    event.stopPropagation();
                    m_scene.resetCamera();
                    m_bindings.viewChanged();
                });
                m_cameraChanged = scene.connectEvent([&scene, textGroup, &row, &reset](CameraSettingsChangedEvent&) {
                    reset.setVisible(scene.canResetCamera());
                    textGroup->invalidateChildrenStates();
                    row.syncCurrentItemToSelection();
                });
            }
        }
    }
}
