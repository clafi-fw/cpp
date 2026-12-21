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
import ClaFi.Controls.RadioButton;
import ClaFi.Controls.Stack;
import ClaFi.Controls.Base.StackBase;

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

namespace ClaFi::PathArt::Controls
{
    using namespace ::ClaFi::Controls;

    namespace
    {
        constexpr float k_pickerCaptionSpacing{ 4.0f };
        constexpr float k_sceneOptionsGroupSpacing{ 12.0f };
        constexpr std::size_t k_themeLaneSize{ 8 };
        constexpr float k_themeIconSize{ 24.0f };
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
        if (scene.offersThemes())
            buildThemes();

        if (scene.offersLooks())
            buildLooks();

        buildChoices();
        const auto choices = scene.choices();
        const auto switches = scene.switches();
        for (std::size_t index = 0; index != switches.size(); ++index)
        {
            if (std::ranges::any_of(choices, [index](const SceneChoice& choice) {
                return choice.combinedViewSwitch == index || choice.checkboxSwitch == index;
            }))
                continue;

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
        CheckBox& box = group.add<CheckBox>(Text{ m_scene.switches()[index] }, TooltipText{ m_scene.switchTooltip(index) });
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
            const SceneTheme& theme = Themes::allThemes[m_bindings.selectedThemeIndex];
            const WeatherEffect themeEffect = activeWeatherEffect(theme);
            return themeDefaultText(weatherEffectName(themeEffect));
        }
        return Text{ weatherEffectName(effect) };
    }

    Text SceneOptions::lightningText(const std::optional<bool> lightning) const
    {
        const bool enabled = lightning.value_or(
            Themes::allThemes[m_bindings.selectedThemeIndex].hasLightning > 0.0f);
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

    void SceneOptions::buildThemes()
    {
        StackPanel& column = add<StackPanel>(Orientation::Vertical, Spacing{ k_sceneOptionsGroupSpacing / 2.0f });
        const auto addSection = [&column](const std::wstring_view caption) -> StackPanel& {
            StackPanel& section = column.add<StackPanel>(Orientation::Vertical, Spacing{ k_pickerCaptionSpacing });
            section.add<Label>(Text{ StyledText{ TextStyles::SubHeading, caption } });
            return section;
        };
        SingleSelectionStackView& themes = addSection(L"Theme:").add<SingleSelectionStackView>(
            Orientation::VerticalWrap, LaneSize{ k_themeLaneSize }, VerticalAlign::Top,
            ItemPreviewMode::CurrentOrHoveredItem, CurrentItemSync::OnFocusLoss);
        column.add<Divider>();
        StackPanel& weatherRow = addSection(L"Weather effects:").add<StackPanel>(
            Orientation::Horizontal, HorizontalAlign::Left, Spacing{ k_sceneOptionsGroupSpacing });
        buildWeatherControls(weatherRow);
        themes.onItemPreview([this](StackViewBase::ItemPreviewEvent& event) {
            m_bindings.setTheme(event.item.tag<std::size_t>(), SceneOptionEdit::Preview);
        });
        m_restoreSelectionActions.emplace_back([this] {
            m_bindings.setTheme(m_bindings.selectedThemeIndex, SceneOptionEdit::Preview);
            m_bindings.setWeather(m_bindings.weather, SceneOptionEdit::Preview);
        });

        for (std::size_t index = 0; index != Themes::allThemes.size(); ++index)
        {
            ToolButton& button = themes.add<ToolButton>(Text{ Themes::allThemes[index].name },
                Tag{ index }, MouseFocus::Self, ButtonLayout::IconLeft, IconSize{ k_themeIconSize },
                ShowSelectionOnSurface::Yes);
            button.onDrawIcon([](DrawIconEvent& event) {
                const auto themeIndex = event.tag().get<std::size_t>();
                Themes::allThemes[themeIndex].drawIcon(event.canvas(), event.iconRect(),
                    event.iconWidth() / 6.0f, 1.0f);
            });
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

    void SceneOptions::buildChoices()
    {
        Scene& scene = m_scene;
        const auto choices = scene.choices();
        if (choices.empty())
        {
            return;
        }

        StackPanel* iconGroups = nullptr;
        const auto addIconGroup = [&](const std::wstring_view caption) -> StackPanel& {
            if (!iconGroups)
            {
                iconGroups = &add<StackPanel>(Orientation::Horizontal, Spacing{ 8.0f });
            }
            else
            {
                iconGroups->add<Divider>(VerticalAlign::Fill);
            }
            StackPanel& group = iconGroups->add<StackPanel>(Orientation::Vertical, Spacing{ k_pickerCaptionSpacing });
            group.add<Label>(Text{ caption, L":" }, TextFormat{ InkGrade::Strong });
            return group;
        };
        const auto addOptions = [&](SingleSelectionStackView& row, const std::size_t index) {
            const SceneChoice& choice = choices[index];
            const auto combined = choice.combinedViewSwitch;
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
                connectChoiceButton(*this, item, [&scene, index, option, combined]() {
                    return (!combined || !scene.isSwitchOn(*combined)) && scene.chosenOption(index) == option;
                }, [this, index, option]() {
                    m_bindings.chooseOption(index, option);
                });
            }
            if (combined)
            {
                const std::size_t split = *combined;
                Button& item = addChoiceButton(row, scene.switches()[split], illustrated);
                item.tooltipText() = TooltipText{ scene.switchTooltip(split) };
                if (illustrated)
                {
                    item.onDrawIcon([this, &scene, index](DrawIconEvent& event) {
                        const FloatRect bounds = event.iconRect();
                        const float middle = event.iconCenter().y;
                        scene.drawCanvasChoiceIcon(event.canvas(), { bounds.left, bounds.top, bounds.right, middle },
                            index, 0, m_bindings.time());
                        scene.drawCanvasChoiceIcon(event.canvas(), { bounds.left, middle, bounds.right, bounds.bottom },
                            index, 1, m_bindings.time());
                    });
                }
                connectChoiceButton(*this, item, [&scene, split]() {
                    return scene.isSwitchOn(split);
                }, [this, &scene, split]() {
                    if (!scene.isSwitchOn(split))
                    {
                        m_bindings.toggleSwitch(split);
                    }
                });
            }
            row.syncCurrentItemToSelection();
        };
        const auto addCheckbox = [this](StackPanel& group, const SceneChoice& choice) {
            if (choice.checkboxSwitch)
                addSwitch(group, *choice.checkboxSwitch);
        };
        for (std::size_t index = 0; index != choices.size(); ++index)
        {
            if (!choices[index].isLocalTheme && !choices[index].optionIcons.empty())
            {
                StackPanel& group = addIconGroup(choices[index].name);
                addOptions(group.add<SingleSelectionStackView>(
                    Orientation::Horizontal, Spacing{ 3.0f }, CurrentItemSync::OnFocusLoss), index);
                addCheckbox(group, choices[index]);
            }
        }
        for (std::size_t index = 0; index != choices.size(); ++index)
        {
            if (choices[index].isLocalTheme)
            {
                StackPanel& group = addIconGroup(choices[index].name);
                addLocalThemeOptions(index, group);
                addCheckbox(group, choices[index]);
            }
        }
        if (iconGroups && std::ranges::any_of(choices, [](const SceneChoice& choice) {
            return !choice.isLocalTheme && choice.optionIcons.empty();
        }))
        {
            add<Divider>();
        }
        for (std::size_t index = 0; index != choices.size(); ++index)
        {
            if (!choices[index].isLocalTheme && choices[index].optionIcons.empty())
            {
                SingleSelectionStackView& row = add<SingleSelectionStackView>(
                    Orientation::Horizontal, Spacing{ k_pickerCaptionSpacing },
                    CurrentItemSync::OnFocusLoss);
                row.add<Label>(Text{ choices[index].name, L":" }, TextFormat{ InkGrade::Strong }, VerticalAlign::Center);
                addOptions(row, index);
                addCheckbox(*this, choices[index]);
            }
        }
    }

    void SceneOptions::addLocalThemeOptions(const std::size_t choiceIndex, StackPanel& group)
    {
        Scene& scene = m_scene;
        const SceneChoice& choice = scene.choices()[choiceIndex];
        SingleSelectionStackView& themes = group.add<SingleSelectionStackView>(
            Orientation::Horizontal, Spacing{ 3.0f }, ItemPreviewMode::CurrentOrHoveredItem,
            CurrentItemSync::OnFocusLoss);
        // The initial choice can be a theme supplied for this session.
        const auto selectedThemeIndex =
            std::make_shared<std::size_t>(scene.chosenOption(choiceIndex));
        const auto previewTheme = [this, &scene, &choice, choiceIndex](
            const std::size_t optionIndex) {
            if (scene.chosenOption(choiceIndex) == optionIndex ||
                !scene.wearLocalTheme(choice.options[optionIndex]))
            {
                return;
            }
            m_bindings.viewChanged();
        };
        themes.onItemPreview([previewTheme](StackViewBase::ItemPreviewEvent& event) {
            previewTheme(event.item.tag<std::size_t>());
        });
        m_restoreSelectionActions.emplace_back([selectedThemeIndex, previewTheme] {
            previewTheme(*selectedThemeIndex);
        });
        for (std::size_t optionIndex = 0; optionIndex != choice.options.size(); ++optionIndex)
        {
            Button& item = addChoiceButton(themes, choice.options[optionIndex],
                !choice.optionIcons.empty());
            item.setTag(Tag{ optionIndex });
            if (optionIndex < choice.optionIcons.size() && choice.optionIcons[optionIndex])
            {
                item.onDrawIcon([icon = choice.optionIcons[optionIndex]](DrawIconEvent& event) {
                    icon(event.canvas(), event.iconRect());
                });
            }
            item.tooltipText() = TooltipText{ choice.tooltipFor(optionIndex) };
            connectChoiceButton(*this, item, [selectedThemeIndex, optionIndex]() {
                return *selectedThemeIndex == optionIndex;
            }, [this, selectedThemeIndex, choiceIndex, optionIndex]() {
                *selectedThemeIndex = optionIndex;
                m_bindings.chooseOption(choiceIndex, optionIndex);
            });
        }
        themes.syncCurrentItemToSelection(ScrollIntoView::Yes);
    }

}
