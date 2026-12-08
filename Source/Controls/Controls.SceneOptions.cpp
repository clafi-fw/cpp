module ClaFi.Controls.SceneOptions;

import ClaFi.PathArt.Scene;
import ClaFi.PathArt.ThemeBlend;
import ClaFi.PathArt.Themes;
import ClaFi.PathArt.Types;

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

namespace ClaFi::Controls
{
    namespace
    {
        constexpr float k_pickerCaptionSpacing{ 4.0f };
        constexpr float k_sceneOptionsGroupSpacing{ 12.0f };
        constexpr std::size_t k_themeLaneSize{ 8 };
        constexpr float k_themeIconSize{ 24.0f };
        constexpr std::array<std::optional<bool>, 3> k_lightningChoices{ std::nullopt, true, false };
        constexpr std::array<std::wstring_view, 2> k_looks{ L"Stylized", L"Realistic" };

        template<typename Pick>
        void connectPick(Control& root, Control& item, Pick pick)
        {
            const auto select = [&root, pick](ClickEventBase& event) {
                event.stopPropagation();
                pick();
                root.invalidate();
            };
            item.onClick([select](ClickEvent& event) { select(event); });
            item.onContextPopup([select](ContextPopupEvent& event) {
                if (event.mousePos)
                {
                    select(event);
                }
            });
        }

        class SceneOptionList : public SingleSelectionStackView
        {
        public:
            using SingleSelectionStackView::SingleSelectionStackView;
            void followSelection();
        protected:
            void focusChanged() override;
        };

        Button& addChoiceButton(SceneOptionList& row, const std::wstring_view caption, const bool illustrated)
        {
            return row.add<ToolButton>(Text{ caption }, MouseFocus::Self, HorizontalTextAnchor::Center, WordWrap::No,
                illustrated ? VerticalTextAnchor::Top : VerticalTextAnchor::Center,
                illustrated ? ButtonViewMode::TopCenterIcon : ButtonViewMode::TextLabel,
                illustrated ? MinSize{ 80.0f, 70.0f } : MinSize{ 54.0f, 28.0f },
                IconSize{ 36.0f }, Spacing{ 2.0f }, Padding{ 5.0f, 3.0f }, ShowSelectionOnSurface::Yes);
        }

        template<typename Pick>
        void connectChoiceButton(Control& root, Button& button, Control& row, Pick pick)
        {
            const auto select = [&row, &button, pick]() {
                button.makeCurrentItem();
                pick();
                row.invalidateChildrenStates();
            };
            connectPick(root, button, select);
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
            followSelection();
        }
    }

    void SceneOptionList::followSelection()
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

    bool SceneOptions::available(const PathArt::Scene& scene)
    {
        return scene.offersPlaybackResume() || scene.offersThemes() || scene.offersLooks() || !scene.choices().empty() || !scene.switches().empty();
    }

    SceneOptions::SceneOptions(const CreateParams& params, PathArt::Scene& scene, SceneOptionBindings bindings)
        : StackPanel{ params, Orientation::Vertical, VerticalAlign::Top, Spacing{ 8.0f } },
          m_scene{ scene }, m_bindings{ std::move(bindings) }, m_pickedLook{ static_cast<std::size_t>(scene.look()) }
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
            if (std::ranges::any_of(choices, [index](const PathArt::SceneChoice& choice) {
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
            resume.onGetState([this](GetStateEvent& event) {
                event.state.selected = m_scene.resumePlayback();
            });
            connectPick(*this, resume, [this, &resume] {
                m_scene.setResumePlayback(!m_scene.resumePlayback());
                resume.invalidateState();
            });
        }
    }

    void SceneOptions::addSwitch(StackPanel& group, const std::size_t index)
    {
        CheckBox& box = group.add<CheckBox>(Text{ m_scene.switches()[index] }, TooltipText{ m_scene.switchTooltip(index) });
        box.onGetState([this, index](GetStateEvent& event) {
            event.state.selected = m_scene.isSwitchOn(index);
        });
        connectPick(*this, box, [this, &box, index] {
            m_bindings.toggle(index);
            box.invalidateState();
            m_bindings.viewChanged();
        });
    }

    void SceneOptions::restorePreview()
    {
        for (const auto& restore : m_restore)
        {
            restore();
        }
    }

    Text SceneOptions::weatherEffectText(const PathArt::WeatherEffect effect) const
    {
        if (effect == PathArt::WeatherEffect::ThemeDefault)
        {
            const PathArt::SceneTheme& theme = PathArt::Themes::allThemes[m_bindings.theme];
            const PathArt::WeatherEffect themeEffect = PathArt::activeWeatherEffect(theme);
            return themeDefaultText(k_weatherEffectNames[static_cast<std::size_t>(themeEffect)]);
        }
        return Text{ k_weatherEffectNames[static_cast<std::size_t>(effect)] };
    }

    Text SceneOptions::lightningText(const std::optional<bool> lightning) const
    {
        const bool enabled = lightning.value_or(PathArt::Themes::allThemes[m_bindings.theme].hasLightning > 0.0f);
        const std::wstring_view value = enabled ? L"On" : L"Off";
        return lightning.has_value() ? Text{ value } : themeDefaultText(value);
    }

    void SceneOptions::buildLooks()
    {
        SceneOptionList& looks = add<SceneOptionList>(Orientation::Vertical, PreviewMode::Hover);
        looks.onPreview([this](PreviewEvent& event) {
            m_bindings.setLook(event.item.tag().value, SceneOptionEdit::Preview);
        });
        m_restore.emplace_back([this] {
            m_bindings.setLook(m_pickedLook, SceneOptionEdit::Preview);
        });
        for (std::size_t index = 0; index != k_looks.size(); ++index)
        {
            RadioButton& item = looks.add<RadioButton>(Text{ k_looks[index] }, Tag{ index });
            item.onAdjustPaint([](AdjustPaintEvent& event) {
                event.replaceRing(1.0f);
            });
            item.onGetState([this, index](GetStateEvent& event) {
                event.state.selected = m_pickedLook == index;
            });
            const auto pick = [this, &item, &looks, index]() {
                item.makeCurrentItem();
                m_pickedLook = index;
                m_bindings.setLook(index, SceneOptionEdit::Pick);
                looks.invalidateChildrenStates();
            };
            connectPick(*this, item, pick);
            if (index == m_pickedLook)
            {
                looks.setCurrentItem(item);
            }
        }
    }

    void SceneOptions::buildThemes()
    {
        StackPanel& column = add<StackPanel>(Orientation::Vertical, Spacing{ k_sceneOptionsGroupSpacing / 2.0f });
        const auto addSection = [&column](const std::wstring_view caption) -> StackPanel& {
            StackPanel& section = column.add<StackPanel>(Orientation::Vertical, Spacing{ k_pickerCaptionSpacing });
            section.add<Label>(Text{ StyledText{ TextStyles::SubHeading, caption } });
            return section;
        };
        SceneOptionList& themes = addSection(L"Theme:").add<SceneOptionList>(Orientation::VerticalWrap,
            LaneSize{ k_themeLaneSize }, VerticalAlign::Top, PreviewMode::Hover);
        column.add<Divider>();
        StackPanel& weatherRow = addSection(L"Weather effects:").add<StackPanel>(
            Orientation::Horizontal, HorizontalAlign::Left, Spacing{ k_sceneOptionsGroupSpacing });
        buildWeatherControls(weatherRow);
        themes.onPreview([this](PreviewEvent& event) {
            m_bindings.setTheme(event.item.tag().value, SceneOptionEdit::Preview);
        });
        m_restore.emplace_back([this] {
            m_bindings.setTheme(m_bindings.theme, SceneOptionEdit::Preview);
            m_bindings.setWeather(m_bindings.weather, SceneOptionEdit::Preview);
        });

        for (std::size_t index = 0; index != PathArt::Themes::allThemes.size(); ++index)
        {
            ToolButton& button = themes.add<ToolButton>(Text{ PathArt::Themes::allThemes[index].name },
                Tag{ index }, MouseFocus::Self, ButtonViewMode::LeftIcon, IconSize{ k_themeIconSize },
                ShowSelectionOnSurface::Yes);
            button.onDrawIcon([](DrawIconEvent& event) {
                PathArt::Themes::allThemes[event.tag().value].drawIcon(event.canvas(), event.iconRect(),
                    event.iconWidth() / 6.0f, 1.0f);
            });
            button.onGetState([this, index](GetStateEvent& event) {
                event.state.selected = m_bindings.theme == index;
            });
            connectChoiceButton(*this, button, themes, [this, index, &weatherRow]() {
                if (index != m_bindings.theme)
                {
                    m_bindings.setTheme(index, SceneOptionEdit::Pick);
                    weatherRow.invalidate();
                }
            });
            if (index == m_bindings.theme)
            {
                themes.setCurrentItem(button);
            }
        }
    }

    void SceneOptions::buildWeatherControls(StackPanel& row)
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
                m_bindings.setWeather(weatherAt(event.itemIndex()), SceneOptionEdit::Preview);
            });
            picker.onPick([this, weatherAt](ComboBoxPickEvent& event) {
                m_bindings.setWeather(weatherAt(event.itemIndex()), SceneOptionEdit::Pick);
            });
        };

        addPicker(L"Particles:", k_weatherEffectNames.size(), ItemIndex{ static_cast<std::size_t>(m_bindings.weather.effect) },
            [this](const std::size_t index) {
                return weatherEffectText(static_cast<PathArt::WeatherEffect>(index));
            },
            [this](const std::size_t index) {
                return PathArt::SceneWeather{ static_cast<PathArt::WeatherEffect>(index), m_bindings.weather.lightning };
            });
        const auto lightningChoice = std::ranges::find(k_lightningChoices, m_bindings.weather.lightning);
        const auto lightningIndex = static_cast<std::size_t>(lightningChoice - k_lightningChoices.begin());
        addPicker(L"Lightning:", k_lightningChoices.size(), ItemIndex{ lightningIndex },
            [this](const std::size_t index) {
                return lightningText(k_lightningChoices[index]);
            },
            [this](const std::size_t index) {
                return PathArt::SceneWeather{ m_bindings.weather.effect, k_lightningChoices[index] };
            });
    }

    void SceneOptions::buildChoices()
    {
        PathArt::Scene& scene = m_scene;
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
        const auto addOptions = [&](SceneOptionList& row, const std::size_t index) {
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
                        scene.drawCanvasChoiceIcon(event.canvas(), event.iconRect(), index, option, m_bindings.time());
                    });
                }
                item.onGetState([&scene, index, option, combined](GetStateEvent& event) {
                    event.state.selected = (!combined || !scene.isSwitchOn(*combined)) && scene.chosenOption(index) == option;
                });
                connectChoiceButton(*this, item, row, [this, index, option]() {
                    m_bindings.choose(index, option);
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
                            index, 0, m_bindings.time());
                        scene.drawCanvasChoiceIcon(event.canvas(), { bounds.left, middle, bounds.right, bounds.bottom },
                            index, 1, m_bindings.time());
                    });
                }
                connectChoiceButton(*this, item, row, [this, &scene, split]() {
                    if (!scene.isSwitchOn(split))
                    {
                        m_bindings.toggle(split);
                    }
                });
            }
            row.followSelection();
        };
        const auto addCheckbox = [this](StackPanel& group, const PathArt::SceneChoice& choice) {
            if (choice.checkboxSwitch)
                addSwitch(group, *choice.checkboxSwitch);
        };
        for (std::size_t index = 0; index != choices.size(); ++index)
        {
            if (!choices[index].isLocalTheme && !choices[index].optionIcons.empty())
            {
                StackPanel& group = addIconGroup(choices[index].name);
                addOptions(group.add<SceneOptionList>(Orientation::Horizontal, Spacing{ 3.0f }), index);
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
        if (iconGroups && std::ranges::any_of(choices, [](const PathArt::SceneChoice& choice) {
            return !choice.isLocalTheme && choice.optionIcons.empty();
        }))
        {
            add<Divider>();
        }
        for (std::size_t index = 0; index != choices.size(); ++index)
        {
            if (!choices[index].isLocalTheme && choices[index].optionIcons.empty())
            {
                SceneOptionList& row = add<SceneOptionList>(Orientation::Horizontal, Spacing{ k_pickerCaptionSpacing });
                row.add<Label>(Text{ choices[index].name, L":" }, TextFormat{ InkGrade::Strong }, VerticalAlign::Center);
                addOptions(row, index);
                addCheckbox(*this, choices[index]);
            }
        }
    }

    void SceneOptions::addLocalThemeOptions(const std::size_t choiceIndex, StackPanel& group)
    {
        PathArt::Scene& scene = m_scene;
        const PathArt::SceneChoice& choice = scene.choices()[choiceIndex];
        SceneOptionList& themes = group.add<SceneOptionList>(Orientation::Horizontal, Spacing{ 3.0f }, PreviewMode::Hover);
        // A host can supply a theme for one session. Restore the one worn when the panel opened.
        const auto picked = std::make_shared<std::size_t>(scene.chosenOption(choiceIndex));
        const auto preview = [this, &scene, &choice, choiceIndex](const std::size_t option) {
            if (scene.chosenOption(choiceIndex) == option || !scene.wearLocalTheme(choice.options[option]))
            {
                return;
            }
            m_bindings.viewChanged();
        };
        themes.onPreview([preview](PreviewEvent& event) {
            preview(event.item.tag().value);
        });
        m_restore.emplace_back([picked, preview] {
            preview(*picked);
        });
        for (std::size_t option = 0; option != choice.options.size(); ++option)
        {
            Button& item = addChoiceButton(themes, choice.options[option], !choice.optionIcons.empty());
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
            connectChoiceButton(*this, item, themes, [this, picked, choiceIndex, option]() {
                *picked = option;
                m_bindings.choose(choiceIndex, option);
            });
            if (option == *picked)
            {
                themes.setCurrentItem(item);
            }
        }
    }

}
