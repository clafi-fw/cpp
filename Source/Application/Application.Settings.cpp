module ClaFi.App.Settings;

import ClaFi.App.ThemePick;
import ClaFi.Application.ThemesManager;

import ClaFi.Icons.DeleteIcon;
import ClaFi.Icons.MessageIcons;
import ClaFi.Icons.MoonIcon;
import ClaFi.Icons.SunIcon;
import ClaFi.Icons.SunMoonIcon;

import ClaFi.Controls.Base.SliderBase;
import ClaFi.Controls.Base.StackBase;
import ClaFi.Controls.Button;
import ClaFi.Controls.MessageDialog;
import ClaFi.Controls.CheckBox;
import ClaFi.Controls.Expander;
import ClaFi.Controls.Label;
import ClaFi.Controls.Panel;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.Slider;
import ClaFi.Controls.Stack;
import ClaFi.Controls.TextBox;
import ClaFi.Controls.Divider;

import ClaFi.Core.Foundation;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.FormContext;

import ClaFi.Core.DomEngine;
import ClaFi.Core.DomEngine_Document;
// Dom::Value<ColorModeSetting> is complete only with the enum serializer and the names it reads.
import ClaFi.Core.Dom_StdSerializers;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;

import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;

import ClaFi.Core.System.Events;
import ClaFi.Core.System.InkWell;
// HostProps and BodyProps are declared here - see WithBody, which the options box is one of.
import ClaFi.Core.System.Props;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi
{
    using namespace Controls;

    // The pages applications have asked for, as they last stated them. A function-local static
    // rather than a member of anything: the backstage is built afresh every time it opens, and
    // what an application put in it outlives each of those.
    static std::vector<AppMenuPageDescriptor>& mutableAppPages();

    using SettingsBuilders = std::vector<AppMenuPageBuilder>;
    // The groups applications add to the Settings page, kept the way the pages are.
    static SettingsBuilders& mutableAppSettings();

    // The two ways between a percent and a point along the scale slot. See the definitions
    [[nodiscard]] static int percentAt(float position);
    [[nodiscard]] static float positionOf(int percent);

    namespace
    {
        class RowCaption : public Label
        {
        public:
            RowCaption(const CreateParams&, std::wstring_view caption);
        };

        class FrameRateField : public TextBox
        {
        public:
            FrameRateField(const CreateParams&, Dom::Value<double>&);
        protected:
            void focusChanged() override;
            void nestedKeyDown(KeyDownEvent&) override;
        private:
            void showLimit();
            void showDisplayRate();
        private:
            Dom::Value<double>& m_limit;
            bool m_writing{};
            ScopedEventConnection m_connection{};
            ScopedEventConnection m_displayChange{};
        };

        enum class FolderDisplayPurpose
        {
            ToDisplay,
            ToCreate,     // the folder is still to be made, and only the system's part stands
            ToDelete      // the folder is asking to be deleted
        };
    }

    // The config folder as text: the system's part muted, the application's in spot ink.
    [[nodiscard]] static Text folderText(AppContext&, FolderDisplayPurpose);

    // What a page of options is drawn to: the room around the column, the gap between one
    // section and the next, and the gap between two options inside one.
    constexpr float k_pagePadding{ 12.0f };
    constexpr float k_pageSpacing{ 10.0f };
    constexpr float k_captionSpacing{ 3.0f };
    // **The gap down a group**, from one row to the next. The gap **across** a row - a caption and
    // what it names - is the one above, and the two are different questions: a row reads as one
    // thing by standing close, and two rows read as two by standing apart.
    constexpr float k_rowSpacing{ 6.0f };
    // The room a section holds its options in, under its heading.
    constexpr Padding k_groupPadding{ 12.0f };

    // **The widest the themes may make the page**, whatever the list asks for. The backstage is
    // measured from its pages - see AppMenu - so a page that widens widens it, and the themes
    // are the one thing here that grows with what the user has made.
    constexpr float k_themesWidth{ 360.0f };

    // The tallest the options may make the page - past it they scroll. The Graphics section ends
    // on the Render scale row, so the height covers that row too. See Application
    constexpr float k_optionsHeight{ 500.0f };

    // **What each row is called**, in a box the rows share, so what they name starts at one left
    // edge whichever word is the longer.
    constexpr float k_rowCaptionWidth{ 88.0f };
    // The box the percent is written in - wide enough for the widest of them, so the slot's left
    // edge holds still while the number under the pointer changes.
    constexpr float k_readoutWidth{ 44.0f };
    constexpr float k_graphicsButtonWidth{ 54.0f };
    // **The slot is stated, not filled.** A lane hands every item the width it measured and only a
    // FlexSpacer takes what is over - see Control::fillsLane - so this is what the row comes to,
    // and it is stated to leave the row about as wide as the themes above it are capped at.
    constexpr float k_sliderWidth{ 250.0f };


    // SettingsPage

    // **One unit of the slot is one percent**, so the slot runs from the floor to the ceiling and a
    // step of the slider - an arrow key, a click on an end button - is a step of one.
    int percentAt(const float position)
    {
        return AppContext::k_minScalePercent + static_cast<int>(std::round(position));
    }

    float positionOf(const int percent)
    {
        return static_cast<float>(percent - AppContext::k_minScalePercent);
    }


    // **The system's part is the platform's application data root**, the floor deleteConfigFolder
    // stops at. Each ink is given inside the link, which keeps the link's own ink off it.
    Text folderText(AppContext& context, const FolderDisplayPurpose purpose)
    {
        const std::wstring folder = context.configFolder().wstring();
        const std::wstring root = Platform::appDataPath();
        const std::size_t split = folder.starts_with(root) ? root.size() : 0;
        const std::wstring_view systemPart = std::wstring_view{ folder }.substr(0, split);
        const std::wstring_view appPart = std::wstring_view{ folder }.substr(split);

        Text result{};
        result << VSpace{ 8.0f } << L"\n" << TextIndent{ 12.0f };
        if (purpose == FolderDisplayPurpose::ToCreate)
        {
            const auto linkedPathInInk = [&context](const std::filesystem::path& path, const Ink ink) {
                TextPieces pieces = context.fileLink(path).pieces();
                for (TextPiece& piece : pieces)
                    piece.style.ink = ink;
                return Text{ std::move(pieces) };
            };
            const Text linkedFolder = linkedPathInInk(folder, InkWell::spotInk());
            const std::size_t appStart = linkedFolder.plainText().size() - appPart.size();
            result << linkedFolder.selectedText({ appStart, appPart.size() });
            if (!systemPart.empty())
            {
                result << ColoredText{ InkGrade::Muted, L"\nin " };
                result << linkedPathInInk(systemPart, InkWell::textInk(InkGrade::Muted));
            }
            return result;
        }

        const bool toDelete = purpose == FolderDisplayPurpose::ToDelete;
        const Text systemWords{ ColoredText{
            InkGrade::Muted,
            toDelete ? L"\nfrom " : L"\nin ",
            systemPart
        } };
        Text path{ ColoredText{ InkWell::spotInk(), appPart } };
        result << context.fileLink(folder, path, systemWords);
        return result;
    }

    // connectAppPage

    std::vector<AppMenuPageDescriptor>& mutableAppPages()
    {
        static std::vector<AppMenuPageDescriptor> pages{};
        return pages;
    }

    const std::vector<AppMenuPageDescriptor>& appPages()
    {
        return mutableAppPages();
    }

    void connectAppPage(const std::wstring_view caption, DrawIconFunc drawIcon,
        AppMenuPageBuilder build)
    {
        mutableAppPages().push_back(
            AppMenuPageDescriptor{ std::wstring{ caption }, std::move(drawIcon), std::move(build) });
    }

    // connectAppSettings

    SettingsBuilders& mutableAppSettings()
    {
        static SettingsBuilders builders{};
        return builders;
    }

    void connectAppSettings(AppMenuPageBuilder build)
    {
        mutableAppSettings().push_back(std::move(build));
    }

    // allowSettingsStorage

    // **Asked before the folder is made**, because the folder is what is being allowed: the path is
    // in the question so that what appears on the disk is what was read there.
    bool allowSettingsStorage(Control& owner)
    {
        AppContext& context = owner.appContext();
        // The name stands as it is spelled.
        Text message{};
        message << context.appName();
        message << L" will create a folder to store your settings:";
        message << k_endLine;
        message << folderText(context, FolderDisplayPurpose::ToCreate);

        MessageDialog dialog{
            owner,
            L"Set up settings storage",
            message,
            MessageIcon::Question
        };
        dialog.add(DialogAnswer::Ok);
        dialog.add(DialogAnswer::Cancel);
        if (dialog.execute() != DialogAnswer::Ok)
            return false;

        try
        {
            context.ensureConfigFolder();
            context.config().saveOrThrow();
        }
        catch (const std::system_error& failure)
        {
            ContextMessage::show(owner, Text{ Icons::messageText(MessageIcon::Error, L"Could not store settings in "),
                context.fileLink(context.configFolder()), L". ", errorDescription(failure.code()) });
            return false;
        }
        return true;
    }

    // OptionsPage

    // **The page is the stack.** One column down the page, a group at a time, each item handed the
    // page's width by the lane it stands in.
    AppMenuPage::AppMenuPage(const CreateParams& params)
        :
        StackPanel{
            params,
            FocusScope::Yes,
            NavigationReach::Yes,
            MouseFocus::Self,
            Orientation::Vertical,
            Padding{ k_pagePadding },
            Spacing{ k_pageSpacing }
        }
    {
    }

    // **A group is a section that can be put away.** The caption heads the column its options stand
    // in and that column is its body, so the two are one control and collapsing the caption takes
    // the options with it. It wears the divider look with the caption in the heading style - a
    // labeled line with the chevron at its end, and no surface of its own under the options.
    //
    // VerticalAlign::Top **is what lets a section grow**, the same as it is there: a wrapping panel
    // deeper in measures one lane and wraps into as many as it needs once the width arrives, and
    // every group between it and the page has to follow.
    AppMenuPage::Section& AppMenuPage::addSection(const std::wstring_view caption)
    {
        return add<Section>(
            HostProps{
                VerticalAlign::Top,
                ExpanderViewMode::Divider,
                HeaderText{ StyledText{ TextStyles::Heading, caption } }
            },
            BodyProps{
                Orientation::Vertical,
                k_groupPadding,
                Spacing{ k_rowSpacing }
            }
        );
    }

    void AppMenuPage::anchorOption(const std::wstring_view anchor, Control& option)
    {
        if (anchor.empty() || !containsNested(option))
            noReach("anchorOption: a Settings anchor needs a name and an option on the page");
        m_anchoredOptions.try_emplace(std::wstring{ anchor }, &option);
    }

    Control* AppMenuPage::optionAtAnchor(const std::wstring_view anchor) const
    {
        const auto found = m_anchoredOptions.find(anchor);
        return found == m_anchoredOptions.end() ? nullptr : found->second;
    }

    void AppMenuPage::nestedControlDeleted(Control* control)
    {
        StackPanel::nestedControlDeleted(control);
        std::erase_if(m_anchoredOptions, [control](const auto& entry) {
            return entry.second == control;
        });
    }

    // ScaleSlider

    // **Before the base**, which sends the position to the point under the pointer and raises the
    // change that writes the config. See Application
    void ScaleSlider::nestedPressDown(PressDownEvent& event)
    {
        form().holdScale();
        Slider::nestedPressDown(event);
    }

    // The same hold, taken again: a press on the thumb never reaches the slot. See Application
    void ScaleSlider::thumbPressDown()
    {
        form().holdScale();
        Slider::thumbPressDown();
    }

    // **After the base**, which is what clears the pointer's claim on the position.
    void ScaleSlider::nestedPressUp(PressUpEvent& event)
    {
        Slider::nestedPressUp(event);
        form().followScale();
    }

    FrameRateField::FrameRateField(const CreateParams& params, Dom::Value<double>& limit)
        :
        TextBox{ params, Elements::Field, WordWrap::No, VerticalTextAnchor::Center,
            TooltipText{ L"Enter 1 to 2000 FPS. Clear the field to follow the playback display." } },
        m_limit{ limit }
    {
        setFixedWidth(166.0f);
        showDisplayRate();
        m_displayChange = ScopedEventConnection{ appContext().events().connect<PlaybackDisplayRateChangeEvent>(
            [this](PlaybackDisplayRateChangeEvent&) {
                showDisplayRate();
            }) };
        showLimit();
        onTextEdit([this](TextEditEvent&) {
            const std::wstring& value = text().plainText();
            double fps{};
            if (!value.empty())
            {
                Dom::ScalarSerializer<double>::fromWString(value, fps);
                if (!AppContext::validFrameRate(fps))
                    return;
            }
            const ScopedPushPop<bool> writing{ m_writing, true };
            m_limit.set(fps);
        });
        m_connection = ScopedEventConnection{ limit.connectEvent([this](Dom::ChangeEvent&) {
            if (!m_writing)
                showLimit();
        }) };
    }

    void FrameRateField::showLimit()
    {
        const double fps = m_limit.get();
        const std::wstring value = AppContext::validFrameRate(fps) ? std::format(L"{}", fps) : std::wstring{};
        if (text().plainText() != value)
        {
            text() = Text{ value };
            invalidate();
        }
    }

    void FrameRateField::showDisplayRate()
    {
        const double hz = std::round(appContext().playbackDisplayRate() * 1000.0) / 1000.0;
        setPlaceHolderText(PlaceHolderText{ std::format(L"Auto ({} FPS)", hz) });
    }

    void FrameRateField::focusChanged()
    {
        TextBox::focusChanged();
        if (!isFocused())
            showLimit();
    }

    void FrameRateField::nestedKeyDown(KeyDownEvent& event)
    {
        if (event.key == Keys::Return && event.modifiers.empty())
        {
            showLimit();
            event.handled = true;
            return;
        }
        TextBox::nestedKeyDown(event);
    }

    RowCaption::RowCaption(const CreateParams& params,
        const std::wstring_view caption)
        :
        Label{
            params,
            Text{ caption },
            TextFormat{ InkGrade::Strong },
            MinSize{ k_rowCaptionWidth, 0.0f },
            MaxSize{ k_rowCaptionWidth, k_maxFloat },
            WordWrap::No,
            VerticalTextAnchor::Center
        }
    {
    }

    SettingsChoiceRow::SettingsChoiceRow(const CreateParams& params)
        : SingleSelectionStackView{ params, Orientation::Horizontal, Spacing{ k_captionSpacing } }
    {
    }

    void SettingsChoiceRow::followSelection()
    {
        for (const ControlPtr& item : controls())
        {
            if (item->state().selected)
            {
                // A settings change can arrive while the user is reading another part of the page.
                recordCurrentItem(*item);
                break;
            }
        }
        invalidateChildrenStates();
    }

    void SettingsChoiceRow::focusChanged()
    {
        SingleSelectionStackView::focusChanged();
        if (!isFocused())
        {
            followSelection();
        }
    }

    unsigned frameIntervalMs(const int limit)
    {
        switch (limit)
        {
        case 15: return 67;
        case 30: return 34;
        case 60: return 17;
        default: return 0;
        }
    }

    static SettingsChoiceRow& addGraphicsRow(StackPanel& panel, const bool available)
    {
        if (available && std::ranges::any_of(panel.controls(), [](const ControlPtr& child) {
            return child->visible();
        }))
        {
            panel.add<Divider>();
        }
        SettingsChoiceRow& row = panel.add<SettingsChoiceRow>();
        row.setVisible(available);
        return row;
    }

    GraphicsSettings::GraphicsSettings(const CreateParams& params, AppMenuPage* anchors)
        : GraphicsSettings{ params, GraphicsPreferences{ params.form.appContext().backendChoice(),
            params.form.appContext().renderScale(), params.form.appContext().frameLimit() }, anchors }
    {
    }

    GraphicsSettings::GraphicsSettings(const CreateParams& params, const GraphicsPreferences preferences,
        AppMenuPage* anchors)
        : StackPanel{ params, Orientation::Vertical, Spacing{ k_rowSpacing / 2.0f }, Padding{ 0.0f } },
        m_backendRow{ addGraphicsRow(*this, preferences.backend != nullptr) },
        m_renderScaleRow{ addGraphicsRow(*this, preferences.renderScale != nullptr) },
        m_frameLimitRow{ addGraphicsRow(*this, preferences.frameLimit != nullptr) },
        m_detectionRow{ addGraphicsRow(*this, appContext().events().hasListeners<DetectGraphicsSettingsEvent>()) }
    {
        const auto usingGpu = [backend = preferences.backend] { return backend && backend->get() == BackendChoice::Gpu; };
        const auto addButton = [anchors](SettingsChoiceRow& row, Text text, auto selected, auto pick) -> ToolButton& {
            ToolButton& button = row.add<ToolButton>(
                std::move(text), MouseFocus::Self,
                ButtonViewMode::TextLabel, ShowSelectionOnSurface::Yes,
                MinSize{ k_graphicsButtonWidth, 0.0f }, MaxSize{ k_graphicsButtonWidth, k_maxFloat },
                HorizontalTextAnchor::Center, VerticalTextAnchor::Center, VerticalAlign::Center
            );
            button.onGetState([selected](GetStateEvent& event) {
                event.state.selected = selected();
            });
            const auto select = [&button, selected, pick](ClickEventBase& event) {
                event.stopPropagation();
                if (!button.enabled(true))
                {
                    return;
                }
                button.makeCurrentItem();
                if (!selected())
                {
                    pick();
                }
            };
            button.onClick([select](ClickEvent& event) {
                select(event);
            });
            if (!anchors)
            {
                button.onContextPopup([select](ContextPopupEvent& event) {
                    if (event.mousePos)
                    {
                        select(event);
                    }
                });
            }
            return button;
        };

        if (preferences.backend)
        {
            m_backendRow.add<RowCaption>(L"Backend:");
            for (const BackendChoice choice : { BackendChoice::Gpu, BackendChoice::Cpu })
            {
                const bool gpu = choice == BackendChoice::Gpu;
                ToolButton& button = addButton(m_backendRow, Text{ gpu ? L"GPU" : L"CPU" },
                    [usingGpu, gpu]() {
                        return usingGpu() == gpu;
                    },
                    [backend = preferences.backend, choice]() {
                        backend->set(choice);
                    });
                button.onAdjustTooltip([this, anchors, gpu](AdjustTooltipEvent& event) {
                    if (!anchors)
                    {
                        const FloatRect bounds = boundsInForm();
                        const float gap = event.scale(6.0f);
                        event.anchorRect.left = bounds.left - gap;
                        event.anchorRect.right = bounds.right + gap;
                        event.placement = TooltipPlacement::Right;
                    }
                    event.header.caption = Text{ L"Backend" };
                    if (gpu)
                    {
                        event.text << L"Use hardware-accelerated rendering on your graphics card." << k_endLine;
                        event.text << L"Supports subpixel text antialiasing.";
                    }
                    else
                    {
                        event.text << L"Use software rendering on your processor." << k_endLine;
                        event.text << L"Subpixel text antialiasing is not supported.";
                    }
                });
                if (anchors && gpu == usingGpu())
                {
                    anchors->anchorOption(L"graphics-backend", button);
                }
            }
            m_backendSwitchConnection = ScopedEventConnection{ preferences.backend->connectEvent(
                [this, usingGpu](Dom::ChangeEvent&) {
                    m_backendRow.followSelection();
                    if (m_renderScaleRow.isFocused() && usingGpu())
                    {
                        m_backendRow.currentItem()->setFocus();
                    }
                    m_renderScaleRow.invalidateState();
                    m_renderScaleRow.followSelection();
                }) };
            m_backendRow.followSelection();
        }
        if (auto* renderScale = preferences.renderScale)
        {
            const auto renderScaleState = [usingGpu](GetStateEvent& event) {
                event.state.enabled = !usingGpu();
            };
            m_renderScaleRow.onGetState(renderScaleState);
            m_renderScaleRow.add<RowCaption>(L"Render scale:").onGetState(renderScaleState);
            for (const int percent : AppContext::k_renderScalePercents)
            {
                ToolButton& button = addButton(m_renderScaleRow, Text{ std::format(L"{}%", percent) },
                    [usingGpu, renderScale, percent]() {
                        const int currentScale = usingGpu() ? AppContext::k_defaultRenderScalePercent : renderScale->get();
                        return currentScale == percent;
                    },
                    [renderScale, percent]() {
                        renderScale->set(percent);
                    });
                button.onGetState(renderScaleState);
                button.onAdjustTooltip([percent](AdjustTooltipEvent& event) {
                    event.header.caption = Text{ L"Render scale" };
                    if (percent == 100)
                    {
                        event.text << L"Draw the scene at the window's pixels.";
                    }
                    else
                    {
                        event.text << L"Draw the scene at " << percent
                            << L"% of the window's pixels, then scale it to the window.";
                    }
                });
            }
            m_renderScaleConnection = ScopedEventConnection{ renderScale->connectEvent([this](Dom::ChangeEvent&) {
                m_renderScaleRow.followSelection();
            }) };
            m_renderScaleRow.followSelection();
            if (anchors)
            {
                anchors->anchorOption(L"render-scale", m_renderScaleRow);
                if (!preferences.backend)
                {
                    anchors->anchorOption(L"graphics-backend", m_renderScaleRow);
                }
            }
        }
        if (Dom::Value<double>* limit = preferences.frameLimit)
        {
            m_frameLimitRow.add<Label>(L"Max frame rate (FPS):", TextFormat{ InkGrade::Strong }, VerticalTextAnchor::Center);
            m_frameLimitRow.add<FrameRateField>(*limit);
            if (anchors)
            {
                anchors->anchorOption(L"frame-limit", m_frameLimitRow);
            }
        }
        if (m_detectionRow.visible())
        {
            m_detectButton = &m_detectionRow.add<Button>(L"Detect optimal settings");
            m_detectButton->onAdjustTooltip([this](AdjustTooltipEvent& event) {
                const IntSize size = appContext().playbackDisplaySize();
                if (size.x > 0 && size.y > 0)
                    event.text << std::format(L"Measure this scene at {} \u00d7 {}.", size.x, size.y);
                else
                    event.text << L"Measure this scene.";
            });
            m_detectButton->onClick([this](ClickEvent& event) {
                event.stopPropagation();
                DetectGraphicsSettingsEvent request{ *m_detectButton };
                appContext().events().emit(request);
            });
        }
    }

    void GraphicsSettings::nestedKeyDown(KeyDownEvent& event)
    {
        StackPanel::nestedKeyDown(event);
        if (event.handled || !event.modifiers.empty())
        {
            return;
        }
        if (event.key != Keys::Down && event.key != Keys::Up)
            return;

        std::array rows{ &m_backendRow, &m_renderScaleRow, &m_frameLimitRow, &m_detectionRow };
        if (event.key == Keys::Up)
            std::ranges::reverse(rows);

        Control* target = nullptr;
        bool pastFocus = false;
        for (SettingsChoiceRow* row : rows)
        {
            if (pastFocus && row->visible() && row->enabled(true))
            {
                target = row == &m_detectionRow ? m_detectButton : row->currentItem();
                if (!target && !row->controls().empty())
                    target = row->controls().back().get();
                break;
            }
            pastFocus |= row->isFocused();
        }
        if (target && target->trySetFocus())
        {
            target->scrollIntoView();
            event.handled = true;
        }
    }

    SettingsPage::SettingsPage(const CreateParams& params, ThemesManager& themes,
        const std::wstring_view optionAnchor)
        :
        // The room around the options is the column's own, and the divider is what parts it from
        // the foot, so the panel between them adds nothing of its own.
        Panel{ params, Padding{ 0.0f }, Spacing{ 0.0f } },
        // The bar always stands, so a section opening or closing moves nothing. See Application
        m_optionsBox{ createBody<ScrollBoxWith<AppMenuPage>>(
            HostProps{
                ScrollBars::Vertical,
                MaxSize{ k_maxFloat, k_optionsHeight }
            },
            BodyProps<>{}
        ) },
        m_options{ m_optionsBox.body() },
        m_interfaceGroup{ m_options.addGroup(L"Interface") },
        m_themeRow{ m_interfaceGroup.add<StackPanel>(
            Orientation::Horizontal,
            Spacing{ k_captionSpacing }
        ) },
        m_themeCaption{ m_themeRow.add<RowCaption>(L"Theme:") },
        m_themePick{ m_themeRow.add<ThemePick>(
            themes,
            // Its metrics too: a tool button's grow the surface in, and a button's stands at rest.
            Elements::Button,
            MaxSize{ k_themesWidth, k_maxFloat },
            VerticalTextAnchor::Center
        ) },
        m_colorModes{ m_themeRow.add<SettingsChoiceRow>() },
        m_scaleRow{ m_interfaceGroup.add<StackPanel>(
            Orientation::Horizontal,
            Padding{ 0.0f, 6.0f },
            Spacing{ k_captionSpacing }
        ) },
        m_scaleCaption{ m_scaleRow.add<RowCaption>(L"Scale:") },
        m_scaleSlider{ m_scaleRow.add<ScaleSlider>(
            MinSize{ k_sliderWidth, 0.0f },
            MaxSize{ k_sliderWidth, k_maxFloat },
            ScrollButtons::No,
            OnEvent{ [](AdjustTooltipEvent& event) {
                event.header.caption = Text{ L"Interface scale" };
                event.text << L"Adjust UI size on top of your system's display scaling.";
            } }
        ) },
        m_scaleReadout{ m_scaleRow.add<PercentReadout>(
            MinSize{ k_readoutWidth, 0.0f },
            MaxSize{ k_readoutWidth, k_maxFloat },
            WordWrap::No,
            HorizontalTextAnchor::Right,
            VerticalTextAnchor::Center
        ) },
        // **No room at the sides**, so the box stands where a label's text stands. A check box is
        // built on the theme's listItem metrics and a Label states none, so the indicator is
        // inset by that padding and the two start at different edges down one group. The room
        // above and below is the theme's, which is what holds the row's height.
        m_alwaysOnTop{ m_interfaceGroup.add<CheckBox>(
            L"Always on top",
            TooltipText{ L"Keep the ", params.appContext().appName(), L" window above all other open windows." },
            Padding{ 0.0f, params.styleMetrics(params.indices().listItem).padding.y }
        ) },
        m_alwaysShowFocus{ m_interfaceGroup.add<CheckBox>(
            L"Always show focus",
            TooltipText{ L"Show the focus ring even when using the mouse, instead of only during keyboard navigation." },
            Padding{ 0.0f, params.styleMetrics(params.indices().listItem).padding.y }
        ) },
        m_footer{ createBottomBar<StackPanel>(
            Orientation::Vertical,
            Padding{ k_pagePadding },
            Spacing{ k_pageSpacing }
        ) },
        m_footerDivider{ m_footer.add<Divider>() },
        m_keepSettings{ m_footer.add<CheckBox>(L"Save settings on this PC") }
    {
        const auto addMode = [this, &themes](const std::wstring_view caption, const ColorModeSetting mode,
            DrawIconFunc drawIcon) -> ToolButton& {
            ToolButton& button = m_colorModes.add<ToolButton>(Text{ caption }, Tag{ mode },
                MouseFocus::Self, ButtonViewMode::IconOnly, k_themeIconSize,
                ShowSelectionOnSurface::Yes, VerticalAlign::Center);
            button.onDrawIcon(std::move(drawIcon));
            button.onGetState([this, mode](GetStateEvent& event) {
                event.state.selected = appContext().colorMode().get() == mode;
            });
            button.onClick([&themes, mode](ClickEvent&) {
                themes.setColorMode(mode);
            });
            return button;
        };
        ToolButton& autoMode = addMode(L"Auto", ColorModeSetting::Auto, Icons::SunMoonIcon::draw);
        autoMode.tooltipText() = TooltipText{ L"Match your system's light or dark theme." };
        addMode(L"Dark", ColorModeSetting::Dark, Icons::MoonIcon::draw);
        addMode(L"Light", ColorModeSetting::Light, Icons::SunIcon::draw);
        m_colorModeConnection = ScopedEventConnection{ appContext().colorMode().connectEvent(
            [this](Dom::ChangeEvent&) {
                m_colorModes.followSelection();
            }) };
        m_colorModes.followSelection();

        m_scaleSlider.setMaxPosition(positionOf(AppContext::k_maxScalePercent));
        m_scaleSlider.setPosition(positionOf(appContext().scalePercent()), false);
        writeScaleReadout();
        // **Every window takes the new percent as it is written** - see AppContext::stateScale. The
        // menu is one of them, except while the pointer is moving the thumb: the slider holds
        // this form's size for the length of that gesture and lets it follow again at the
        // release - see ScaleSlider.
        m_scaleSlider.onChange([this](SliderChangeEvent& event) {
            appContext().scale().set(percentAt(event.newPosition));
            writeScaleReadout();
        });
        // The window the menu stands on, not the menu: a popup is held above its owner already,
        // and what the user means by this is where the application sits among other applications.
        m_alwaysOnTop.onGetState([this](GetStateEvent& event) {
            event.state.selected = form().rootForm().isAlwaysOnTop();
        });
        m_alwaysOnTop.onClick([this](ClickEvent&) {
            FormBase& root = form().rootForm();
            root.setAlwaysOnTop(!root.isAlwaysOnTop());
            m_alwaysOnTop.invalidateState();
        });
        // Hidden where the platform has no keep-above a client may ask for - see
        // IPlatformWindow::canSetAlwaysOnTop - since a check that could be turned on and would not
        // hold says something untrue about the window.
        if (!form().rootForm().canSetAlwaysOnTop())
            m_alwaysOnTop.setVisible(false);

        // Written, not acted on here: the node carries it to the context, which tells the focused
        // control - see AppContext::stateAlwaysShowFocus.
        m_alwaysShowFocus.onGetState([this](GetStateEvent& event) {
            event.state.selected = appContext().focusAlwaysShown();
        });
        m_alwaysShowFocus.onClick([this](ClickEvent&) {
            appContext().alwaysShowFocus().set(!appContext().focusAlwaysShown());
            m_alwaysShowFocus.invalidateState();
        });

        if (appContext().gpuAvailable() || appContext().renderScale() || appContext().frameLimit())
        {
            m_options.addGroup(L"Graphics").add<GraphicsSettings>(&m_options);
        }

        // Under the common options, so those stand in one place in every application.
        for (const AppMenuPageBuilder& build : mutableAppSettings())
            build(m_options);
        if (Control* option = m_options.optionAtAnchor(optionAnchor))
            form().focusOnShow(*option);

        // **The folder is the permission.** Nothing is stored until one exists, so the check reads
        // the folder rather than a value of its own - see AppContext::configFolderExists.
        m_keepSettings.onGetState([this](GetStateEvent& event) {
            event.state.selected = appContext().configFolderExists();
        });
        m_keepSettings.onClick([this](ClickEvent&) {
            if (appContext().configFolderExists())
                withdrawStorage();
            else
                allowSettingsStorage(m_keepSettings);
            m_keepSettings.invalidateState();
        });
        // Unticked, what the answer is for. Ticked, where the settings are kept.
        m_keepSettings.onAdjustTooltip([this](AdjustTooltipEvent& event) {
            if (appContext().configFolderExists())
            {
                event.text << L"Settings folder:\n";
                event.text << folderText(appContext(), FolderDisplayPurpose::ToDisplay);
            }
            else
            {
                event.text << L"Save your settings, window position, and preferences between sessions.";
            }
        });
        // **Another page can make the folder** while this one stands in the menu - see
        // allowSettingsStorage - so the check re-reads whenever the folder comes or goes.
        m_configFolderConnection = ScopedEventConnection{
            appContext().events().connect<ConfigFolderSwitchEvent>(
                [this](ConfigFolderSwitchEvent&) {
                    m_keepSettings.invalidateState();
                }) };
    }

    // The whole folder goes, which is what the question names. The publisher's folder above it
    // stands: it is shared with that publisher's other applications, and nothing was asked
    // about it.
    void SettingsPage::withdrawStorage()
    {
        Text message{};
        message << L"Are you sure you want to remove ";
        message << appContext().appName();
        message << L"'s saved settings?";
        message << k_endLine;
        message << L"This will permanently delete the folder:";
        message << k_endLine;
        message << folderText(appContext(), FolderDisplayPurpose::ToDelete);

        MessageDialog dialog{
            m_keepSettings,
            L"Delete stored settings",
            message,
            Icons::DeleteIcon::drawSettingsDelete
        };
        dialog.add(DialogAnswer::Yes).text() = Text{ L"Delete" };
        dialog.add(DialogAnswer::Cancel);
        if (dialog.execute() != DialogAnswer::Yes)
            return;

        std::error_code error;
        appContext().deleteConfigFolder(error);
        if (error)
        {
            ContextMessage::show(m_keepSettings, Text{ Icons::messageText(MessageIcon::Error, L"Could not delete "),
                appContext().fileLink(appContext().configFolder()), L". ", errorDescription(error) });
        }
    }

    // **What the application is drawn at**, not what the thumb names: a percent outside the band is
    // brought inside it - see AppContext::stateScale - and the readout states the answer that was
    // taken.
    void SettingsPage::writeScaleReadout()
    {
        Text reading{};
        reading << appContext().scalePercent() << L'%';
        m_scaleReadout.text() = std::move(reading);
        m_scaleReadout.invalidate();
    }

}
