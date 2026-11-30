module;
#include "../Y-Core/System/Switches.h"

export module ClaFi.App.Settings;

import ClaFi.App.ThemePick;
import ClaFi.Application.ThemesManager;

import ClaFi.Controls.Button;
import ClaFi.Controls.CheckBox;
import ClaFi.Controls.Expander;
import ClaFi.Controls.Label;
import ClaFi.Controls.Panel;
import ClaFi.Controls.RadioButton;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.Slider;
import ClaFi.Controls.Stack;
import ClaFi.Controls.Divider;

import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi
{
    using namespace Controls;

    // A page of captioned option groups - the shape the backstage's pages share. See Application
    export class AppMenuPage : public StackPanel
    {
    public:
        // A caption and the column of options it heads, as one control.
        using Section = ExpanderWith<StackPanel>;
    public:
        explicit AppMenuPage(const CreateParams&);
    public:
        [[nodiscard]] std::wstring_view diagnosticText() const override { return L"OptionsPage"; }
        // A caption with a column of options under it, added down the page.
        [[nodiscard]] StackPanel& addGroup(std::wstring_view caption)
            { return addSection(caption).body(); }
        // The same, as the whole section - for a page that shows or hides one.
        [[nodiscard]] Section& addSection(std::wstring_view caption);
        void anchorOption(std::wstring_view anchor, Control& option); // names a Settings link target
        [[nodiscard]] Control* optionAtAnchor(std::wstring_view anchor) const;
    protected:
        void nestedControlDeleted(Control*) override;
    private:
        std::map<std::wstring, Control*, std::less<>> m_anchoredOptions;
    };

    // A slider that holds its form's size while the pointer moves it. See Application
    export class ScaleSlider : public Slider
    {
    public:
        template <typename... Args>
        explicit ScaleSlider(const CreateParams&, Args&&...);
    public:
        [[nodiscard]] std::wstring_view diagnosticText() const override { return L"ScaleSlider"; }
    protected:
        // A press on the slot, which is where the hold starts for a click on it.
        void nestedPressDown(PressDownEvent&) override;
        // A press on the thumb, which the slot never sees - see SliderBase::Thumb::nestedPressDown.
        void thumbPressDown() override;
        // The pointer lets go, and the form is drawn at the size it has named from here.
        void nestedPressUp(PressUpEvent&) override;
    };

    // The backstage's page of the options every application has. See Application
    export class SettingsPage : public Controls::Panel
    {
    public:
        explicit SettingsPage(const CreateParams&, ThemesManager&, std::wstring_view optionAnchor = {});
    public:
        [[nodiscard]] std::wstring_view diagnosticText() const override { return L"SettingsPage"; }
    private:
        // A percent as it stands, in a box of its own.
        using PercentReadout = WithTextLayout<Label>;
        // What a row is called, in the box every row shares.
        class RowCaption : public Label
        {
        public:
            RowCaption(const CreateParams&, std::wstring_view caption);
        };
    private:
        void withdrawStorage(); // asks, and takes the folder away where the answer allows it
        void writeScaleReadout(); // writes the percent the application is drawn at into the readout
        // Hides the render scale group where the GPU backend draws or the application offers none.
        void updateRenderScaleVisibility();
#if CLAFI_TEXT_MOVING
        // Writes the Z animation amount the application moves at into the readout.
        void writeZAnimationReadout();
#endif
    private:
        // **Every option the page holds, on one box that scrolls.** The sections are expanders on
        // this column and nothing inside it scrolls on its own, so a group opened past the foot
        // of the menu is reached by scrolling the page rather than through a bar of its own.
        ScrollBoxWith<AppMenuPage>& m_optionsBox;
        AppMenuPage& m_options;
        StackPanel& m_interfaceGroup;
        // The theme and the mode it is worn in, as one row.
        StackPanel& m_themeRow;
        RowCaption& m_themeCaption;
        ThemePick& m_themePick;
        ToolButton& m_autoButton;
        ToolButton& m_darkButton;
        ToolButton& m_lightButton;
        // The size everything is drawn at, as one row: what it is, the slot that moves it, and
        // what it stands at.
        StackPanel& m_scaleRow;
        RowCaption& m_scaleCaption;
        ScaleSlider& m_scaleSlider;
        // Stated after the slot, so the row's first control keeps the theme picker's left edge.
        PercentReadout& m_scaleReadout;
#if CLAFI_TEXT_MOVING
        // How far controls move in depth, as a row laid out the way the scale's is.
        StackPanel& m_zAnimationRow;
        RowCaption& m_zAnimationCaption;
        Slider& m_zAnimationSlider;
        PercentReadout& m_zAnimationReadout;
#endif
        CheckBox& m_alwaysOnTop;
        CheckBox& m_alwaysShowFocus;
        // Held whole: all of it goes where the application named no GPU backend.
        AppMenuPage::Section& m_performanceSection;
        StackPanel& m_performanceGroup;
        // What the window is drawn through, as a caption and a button per backend.
        StackPanel& m_backendRow;
        RowCaption& m_backendCaption;
        Button& m_gpuBackend;
        Button& m_cpuBackend;
        // **A button for each offered share**, in a row of its own. The share is hidden where
        // the GPU backend draws - see updateRenderScaleVisibility.
        StackPanel& m_renderScaleRow;
        RowCaption& m_renderScaleCaption;
        std::array<Button*, AppContext::k_renderScalePercents.size()> m_renderScaleButtons{};
        ScopedEventConnection m_backendSwitchConnection{};
        // The foot of the page, outside the box: the answer here is about the page as a whole,
        // so it stands where it can be seen rather than traveling with the options.
        StackPanel& m_footer;
        Controls::Divider& m_footerDivider;
        CheckBox& m_keepSettings;
        // Re-reads m_keepSettings where the folder comes or goes from another page.
        ScopedEventConnection m_configFolderConnection{};
    };

    // What an application puts on a page of the backstage, its own or Settings. See Application
    export using AppMenuPageBuilder = std::function<void(AppMenuPage&)>;

    // A page an application asked for, as it stated it.
    export struct AppMenuPageDescriptor
    {
        std::wstring caption;
        DrawIconFunc drawIcon;
        AppMenuPageBuilder build;
    };

    // The pages applications have asked for, in the order they asked.
    export [[nodiscard]] const std::vector<AppMenuPageDescriptor>& appPages();

    // Adds a page of the application's own beside Settings, once per application. See Application
    export void connectAppPage(std::wstring_view caption, DrawIconFunc drawIcon,
        AppMenuPageBuilder);

    // Adds the application's own groups to Settings, under the common ones. See Application
    export void connectAppSettings(AppMenuPageBuilder);

    // Asks to make the settings folder and makes it on Ok - true where it was made. See Application
    export bool allowSettingsStorage(Control& owner);


    //-------------------------------------------------------------------------


    template <typename... Args>
    ScaleSlider::ScaleSlider(const CreateParams& params, Args&&... args)
        :
        // Whole percents, and a finer slider would be drawn at the scale it moves.
        Slider{ params, FineAdjust::No, std::forward<Args>(args)... }
    {
    }
}
