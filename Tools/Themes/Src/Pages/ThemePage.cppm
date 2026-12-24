export module Themes_App.ThemePage;

import Themes_App.WithPreview;
import Themes_App.CodeOptions;
import Themes_App.Consts;
import Themes_App.DesignPage;
import Themes_App.ElementPage;
import Themes_App.FloorSlider;
import Themes_App.HueRuleControl;
import Themes_App.RuleSlider;
import Themes_App.ThemeToCppCode;
import Themes_App.Utils;
import Themes_App.ValueRuleControl;
import Themes_App.Palette.Controls;

// Icons
import ClaFi.Icons.SaveIcon;
import ClaFi.Icons.HueIcon;
import ClaFi.Icons.SaturationIcon;
import ClaFi.Icons.LightnessIcon;
import ClaFi.Icons.SlidersIcon;

import ClaFi.Documents.Page;

import ClaFi.Browser.Control;

import ClaFi.Controls.Base.StackBase;
import ClaFi.Controls.Button;
import ClaFi.Controls.CheckBox;
import ClaFi.Controls.CodeView;
import ClaFi.Controls.ColorSlider;
import ClaFi.Controls.Grids;
import ClaFi.Controls.Grids_Dt;
import ClaFi.Controls.Label;
import ClaFi.Controls.PageControl;
import ClaFi.Controls.Panel;
import ClaFi.Controls.RadioButton;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.Divider;
import ClaFi.Controls.Slider;
import ClaFi.Controls.Spacer;
import ClaFi.Controls.Stack;
import ClaFi.Controls.TabbedBox;
import ClaFi.Controls.TabStrip;
import ClaFi.Controls.TextItems;
import ClaFi.Controls.Base.SliderBase;

import ClaFi.App.ThemeIcon;

import ClaFi.Core.DomEngine;
import ClaFi.Core.Dom_StdSerializers;
import ClaFi.Core.DomEngine_Document;

import ClaFi.Core.Foundation;
import ClaFi.Core.Foundation.EditHistory;

import ClaFi.Core.Syntax.Languages;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Theme;
import ClaFi.Core.AppTheme_Baked;
import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.AppTheme_Palette;
import ClaFi.Core.AppTheme_Metrics;

import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;

import ClaFi.Core.Context.FormContext;

import ClaFi.Core.System.Events;
import ClaFi.Core.System.InkWell;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.Timer;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace Themes_App
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;
    using namespace ::ClaFi::Controls::Grids::Dt;

    // The options panel sits to the left of the generated code. Add page-specific controls
    // through optionsPanel().
    export class ThemeCodePage : public Panel
    {
    public:
        template<typename... Args>
        explicit ThemeCodePage(const CreateParams&, Args&&...);
        [[nodiscard]] StackPanel& optionsPanel() { return m_optionsPanel; }
        [[nodiscard]] StackPanel& contentOptionsPanel() { return m_contentOptionsPanel; }
        void hideContentOptions();
        [[nodiscard]] CodeView& codeView() { return m_codeView; }
    private:
        StackPanel& m_optionsPanel{ createLeftBar<ScrollBox>(
            ScrollBars::Vertical,
            Elements::Section
        ).createBody<StackPanel>(
            Orientation::Vertical,
            Padding{ 8.0f, 4.0f },
            Spacing{ 4.0f }
        ) };

        Label& m_contentHeading{ m_optionsPanel.add<Label>(
            Text{ StyledText{ TextStyles::Section, L"Content" } }
        ) };

        // One container per set of choices: a click repaints its siblings, so the group is what
        // bounds the buttons a choice excludes.
        StackPanel& m_contentOptionsPanel{ m_optionsPanel.add<StackPanel>(
            Orientation::Vertical
        ) };

        ScrollBox& m_codeScrollBox{ createBody<ScrollBox>(
            ScrollBars::Both
        ) };

        // The document the page shows, read in the language the page names.
        CodeView& m_codeView{ m_codeScrollBox.createBody<CodeView>(
            Orientation::Vertical,
            Padding{ 12.0f }
        ) };
    };

    // One theme, edited in place: the design page, the four code views and the edit history.
    export class ThemePage : public WithPreview<Documents::DocumentPage>, private IEditHistory
    {
    public:
        template<typename... Args>
        explicit ThemePage(const CreateParams&, Args&&...);
    public:
        void restoreViewState() override;
        void setRequiredElements(const RequiredElements&);
        // The theme this page's tab stands for - what its icon is drawn from, edits and all.
        [[nodiscard]] const AppTheme& tabTheme() const { return m_editTheme; }
        [[nodiscard]] const ThemeIconColors& tabIcon() const { return m_tabIconColors; }
    protected:
        const AppTheme* themeForPreview() override { return &m_editTheme; }
        void shownChanged() override;
        void refreshThemePreview() override;
    private:
        using Base = WithPreview<Documents::DocumentPage>;
        using ThemeCodeTab = TabbedBox::PageTab<ThemeCodePage>;
        using ViewTabs = std::array<Tab*, static_cast<std::size_t>(ThemeView::Count)>;
        using ThemeHistory = StateHistory<AppTheme, DesignPlace>;
        // The pigment grid's columns, as their tags name them.
        enum class PigmentColumn : TagValue
        {
            Name,
            Hue,
            Saturation,
            Elevation
        };
    private:
        ThemeColors& editColors() { return m_editTheme.colors; }
        //
        void anchorHueChanged(EditPhase);
        [[nodiscard]] const ColorHarmonyItem* selectedHarmonyItem() const;
        void harmonyChanged();
        // The panel's caption: the label and the harmony picked, or that none is.
        [[nodiscard]] Text harmonyCaption() const;
        void paletteMapChanged();
        void applySelectedPaletteMap();
        // The swatches depend on the anchor hue and harmony kind, independent of the map.
        void updatePigmentSwatches();
        // A row for a pigment the theme states itself: its name and an element page's editors.
        [[nodiscard]] Row pigmentRow(InkColor) const;
        // The name, and under it in gray what the pigment is used for.
        void pigmentNameCell(Grids::GetCellTextEvent&) const;
        void bindPigmentEditors(); // onto the rules they edit, which live in m_editTheme
        // What a change to one thing of the palette is called.
        [[nodiscard]] static Text changeStepName(std::wstring_view propertyName);
        // What a change to one column of a pigment is called.
        [[nodiscard]] static Text pigmentStepName(InkColor, std::wstring_view column);
        [[nodiscard]] Grids::Column& pigmentColumn(PigmentColumn);
        // What a pigment's value is about to change: the surface its element stands on.
        [[nodiscard]] RuleBase pigmentRuleBase(InkColor, RuleChannel);
        void pigmentChanged(EditPhase, const Text& stepName);
        void darkModeFloorChanged(EditPhase);
        //
        // Brings every control up on m_editTheme as it stands - what a restore and an undo share.
        void syncControlsFromTheme();
        void refreshTabIconAndPreview();
        // Every edit ends here: the tab node takes the theme, and the history takes the step and
        // where it was made - the picked page, and for a grid edit the cells it was made on.
        void recordThemeEdit(EditPhase, const Text& stepName, const RuleSelection& at = {});
        // The page's history is the theme's: what the page's Undo and Redo walk.
        [[nodiscard]] std::size_t undoDepth() const override { return m_history.undoDepth(); }
        [[nodiscard]] std::size_t redoDepth() const override { return m_history.redoDepth(); }
        void writeUndoStep(std::size_t i, Text&) const override;
        void writeRedoStep(std::size_t i, Text&) const override;
        void undo(std::size_t steps) override;
        void redo(std::size_t steps) override;
        // Puts a state of the history on as the theme - on screen and in the tab node - and the
        // selection back where the step was made.
        void restoreHistoryState(const ThemeHistory::Landing&);
        void writeThemeToDocument() const;
        void saveSelectedView() const;
        void restoreSelectedView();
        void designSelectionChanged(); // updates the preview and browser anchor
        void showAnchor(const Browser::ShowAnchorEvent&);
        void followElementLink(LinkClickEvent&);
        // A rule or a size was changed on the Design page, or a style reset.
        void rulesChanged(EditPhase, const Text& stepName, const RuleSelection& at);
        [[nodiscard]] Hsl restingSurfaceColor(std::wstring_view style);
        // Resolve the text color through the same style chain as restingSurfaceColor.
        [[nodiscard]] Hsl restingTextColor(std::wstring_view style);
        // Black in the hue of a style's resting stroke, where its shadow starts.
        [[nodiscard]] Hsl shadowBaseColor(std::wstring_view style);
        // What a value of a rule is about to change.
        [[nodiscard]] RuleBase elementRuleBase(std::wstring_view style, const ColorRule&,
            RuleChannel);
        // A rule on a base, applied on every channel but the one its value ramp draws.
        [[nodiscard]] RuleBase ruleBaseOn(Hsl base, const ColorEffect&, RuleChannel, ColorMode,
            float lightnessFloor);
        //
        void refreshActiveCodeView();
        // The theme as one document, written into a box in the format's own spelling.
        void showSerializedTheme(const Dom::FileFormatBase&, CodeView&);
        // The document a box shows, replacing the one it holds.
        void showCode(const std::wstring& code, CodeView&);
        // A pick was made on this page. The action has already moved the answer and refreshed
        // every presenter of it; what is left is the document this page is showing.
        void codeContentOptionPicked(ClickEvent&);
        void exportCppModule(ClickEvent&);
    private:
        static constexpr TagValue k_harmonyTag = 2ull;
        // The floor slider's end. Useful floors sit far below it; at 1 a surface has no room.
        static constexpr float k_maxDarkModeFloor = 0.5f;
        static constexpr float k_paletteWidth = 600.0f;
    private:
        OnSelectPaletteMap m_onSelectPaletteMap;
        OnHueRuleChanged m_onPigmentChanged; // what the pigment editors call, held by address

        AppTheme m_editTheme{};
        ThemeIconColors m_tabIconColors{};
        ThemeHistory m_history{}; // the states m_editTheme has been through
        // What the palette's edits are called in the history, held rather than spelled per edit.
        const Text m_anchorHueStepName{ changeStepName(L"Anchor hue") };
        const Text m_darkModeFloorStepName{ changeStepName(L"Dark mode floor") };
        const Text m_paletteMapStepName{ changeStepName(L"Palette map") };
        // Skip document writes and history entries while restoring the controls from a theme.
        bool m_restoringTheme{ false };
        // Set while showAnchor picks a design page, a pick the tab already stands on.
        bool m_selectingPageByAnchor{ false };
        std::wstring m_cppModuleText{};

        ColorHarmonySelector m_harmonySelector{ editColors().anchorHue };

        TabbedBox& m_tabbedBox{ createBody<TabbedBox>(
            TabPlacement::Bottom
        ) };

        const TabbedBox::PageTab<DesignPage> m_designTab{ m_tabbedBox.addPage<DesignPage>(
            BodyProps{},
            L"Design",
            IconSize{ 16.0f },
            ButtonLayout::IconLeft,
            Tab::OnDrawIcon{ Icons::SlidersIcon::draw }
        ) };
        const ThemeCodeTab m_cppView{ m_tabbedBox.addPage<ThemeCodePage>(
            BodyProps{}, Text{ StyledText{ TextStyles::Code, L"C++" } }
        ) };
        const ThemeCodeTab m_claFiView{ m_tabbedBox.addPage<ThemeCodePage>(
            BodyProps{}, Text{ StyledText{ TextStyles::Code, L"ClaFi" } }
        ) };
        const ThemeCodeTab m_xmlView{ m_tabbedBox.addPage<ThemeCodePage>(
            BodyProps{}, Text{ StyledText{ TextStyles::Code, L"XML" } }
        ) };
        const ThemeCodeTab m_jsonView{ m_tabbedBox.addPage<ThemeCodePage>(
            BodyProps{}, Text{ StyledText{ TextStyles::Code, L"JSON" } }
        ) };
        Button& m_exportCppButton{ m_cppView.page.optionsPanel().add<Button>(L"Export as C++") };

        // One tab per ThemeView, in its order.
        const ViewTabs m_viewTabs{
            &m_designTab.tab,
            &m_cppView.tab,
            &m_claFiView.tab,
            &m_xmlView.tab,
            &m_jsonView.tab
        };

        // As wide as it prefers, or as the page where the page is narrower.
        StackPanel& m_paletteBody{ m_designTab.page.paletteView().add<StackPanel>(
            Orientation::Vertical,
            Padding{ 8.0f, 8.0f },
            PreferredSize{ k_paletteWidth, 0.0f },
            HorizontalAlign::Left
        ) };

        MinSize m_paletteRowMinSize{ 0.0f, 40.04 };

        Panel& m_paletteAnchorLane = m_paletteBody.add<Panel>(
            m_paletteRowMinSize
        );

        TabTo m_paletteLabelTabStop{ 120.0f };

        const Text k_labelPush{};
        const Text k_labelPop{};

        // just because the slider (it's panel base) does not respect VerticalTextAnchor yet.
        // When it'll do, this label can be eliminated and replaced with uncommenting *** below
        Label& m_anchorHueLabel{ m_paletteAnchorLane.createLeftBar<Label>(
            VerticalTextAnchor::Center,
            Text{ k_labelPush, L"Anchor hue:", m_paletteLabelTabStop, k_labelPop })
        };

        ColorSlider& m_anchorHueSlider{ m_paletteAnchorLane.createBody<ColorSlider>(
            // *** Text{ k_subHeaderFont, L"Anchor hue:" },
            // *** TextPlacement::Left,
            // *** VerticalTextAnchor::Center,
            HslChannel::Hue,
            ScrollButtons::No,
            Spacing{ 0.0f, 4.0f },
            //MaxSize{ 600.0f, k_maxFloat },
            //MinSize{ 290.0f, 0.0f },
            HorizontalAlign::Fill
        ) };

        Panel& m_harmonyPanel{ m_paletteBody.add<Panel>(
            Text{ k_labelPush, L"Harmony:", m_paletteLabelTabStop, k_labelPop },
            TextPlacement::Top,
            VerticalAlign::Top,
            Padding{ 0.0f, 4.0f },
            Spacing{ 8.0f }
        ) };

        SingleSelectionStackView& m_harmonyStack{ m_harmonyPanel.createBody<SingleSelectionStackView>(
            Orientation::HorizontalWrap,
            FocusScope::Yes,
            Padding{ 12.0f, 4.0f },
            Spacing{ 4.0f },
            Events{
                [](CanFocusItemEvent& event) {
                    event.canFocus = event.item.tag() == k_harmonyTag;
                }
            }
        ) };

        Spacer& m_pigmentsSpacer{ m_paletteBody.add<Spacer>(16.0f) };

        Grid& m_pigmentGrid{ m_paletteBody.add<Grid>(
            Grids::GridLines::Horizontal,
            HorizontalAlign::Fill,
            Columns{
                Column{ Tag{ PigmentColumn::Name },
                    Text{ L"Pigment" },
                    ColumnWidthMode::Fill
                },
                Column{ Tag{ PigmentColumn::Hue },
                    Text{ InTextIcon{ 16.0f, 16.0f, Icons::HueIcon::draw }, L" Hue" }
                },
                Column{ Tag{ PigmentColumn::Saturation },
                    Text{ InTextIcon{ 16.0f, 16.0f, Icons::SaturationIcon::draw }, L" Saturation" }
                },
                Column{ Tag{ PigmentColumn::Elevation },
                    Text{ InTextIcon{ 16.0f, 16.0f, Icons::LightnessIcon::draw }, L" Elevation" }
                }
            },
            Header{},
            pigmentRow(InkColor::Accent),
            pigmentRow(InkColor::Spot)
        ) };

        // The selected harmony's pigments, drawn as marks in the label's own text.
        Label& m_otherPigmentsLabel{ m_paletteBody.add<Label>(
            VerticalTextAnchor::Center,
            Padding{ 0.0f, 4.0f },
            Text{ k_labelPush, L"Other pigments:", m_paletteLabelTabStop, k_labelPop },
            TooltipText{ L"Pigments safe to use in small doses" }
        ) };

        Spacer& m_floorSpacer{ m_paletteBody.add<Spacer>(16.0f) };

        Panel& m_darkModeFloorLane{ m_paletteBody.add<Panel>(
            m_paletteRowMinSize
        ) };

        Label& m_darkModeFloorLabel{ m_darkModeFloorLane.createLeftBar<Label>(
            VerticalTextAnchor::Center,
            Text{ k_labelPush, L"Dark mode floor:", m_paletteLabelTabStop, k_labelPop }
        ) };

        FloorSlider& m_darkModeFloorSlider{ m_darkModeFloorLane.createBody<FloorSlider>(
            ScrollButtons::No,
            Spacing{ 0.0f, 4.0f },
            HorizontalAlign::Fill
        ) };
    };


    //----------------------------------------------------------------------------


    template<typename ...Args>
    ThemeCodePage::ThemeCodePage(const CreateParams& params, Args&& ...args)
        :
        Panel{ params, Spacing{ 8.0f, 0.0f }, std::forward<Args>(args)... }
    {
        // A show enters the page at the document, past the choices beside it.
        setCurrentItem(m_codeView);
    }

    template<typename ...Args>
    ThemePage::ThemePage(const CreateParams& params, Args&& ...args)
        :
        Base{ params, std::forward<Args>(args)... },
        m_onSelectPaletteMap{ [this]() { paletteMapChanged(); } },
        m_onPigmentChanged{ [this](const EditPhase phase, const Text& stepName) {
            pigmentChanged(phase, stepName);
        } }
    {
        // The page's Undo and Redo walk the theme's history, wherever the focus stands.
        setEditHistory(*this);
        // A show enters the page at the view it shows, past the tool bar.
        m_designTab.tab.select();
        setCurrentItem(m_tabbedBox.pageControl());

        for (std::size_t i = 0ull; i != m_harmonySelector.harmonyCount(); ++i)
            m_harmonyStack.add<ColorHarmonyItem>(
                ColorHarmonyItemInitializer{ m_harmonySelector.harmonyAt(i), m_onSelectPaletteMap },
                Tag{ k_harmonyTag }
            );

        // Bound here rather than through a constructor property: the slider takes a bare hue, and
        // an argument list has no way to say which of the theme's floats a float* is.
        m_anchorHueSlider.setEditedHue(editColors().anchorHue);

        m_anchorHueSlider.onChange([this](SliderChangeEvent& event) {
            anchorHueChanged(event.slider.editPhase());
            });
        m_anchorHueSlider.onSettle([this](SliderSettleEvent&) {
            recordThemeEdit(EditPhase::Settled, m_anchorHueStepName);
            });

        m_darkModeFloorSlider.setMaxPosition(k_maxDarkModeFloor);
        m_darkModeFloorSlider.onChange([this](SliderChangeEvent& event) {
            darkModeFloorChanged(event.slider.editPhase());
            });
        m_darkModeFloorSlider.onSettle([this](SliderSettleEvent&) {
            recordThemeEdit(EditPhase::Settled, m_darkModeFloorStepName);
            });

        m_cppView.page.codeView().setLanguage(Syntax::Languages::Cpp);
        m_claFiView.page.codeView().setLanguage(Syntax::Languages::ClaFi);
        m_xmlView.page.codeView().setLanguage(Syntax::Languages::Xml);
        m_jsonView.page.codeView().setLanguage(Syntax::Languages::Json);

        m_cppView.page.hideContentOptions();
        for (ThemeCodePage* page : { &m_claFiView.page, &m_xmlView.page, &m_jsonView.page })
        {
            for (Action* action : { &CodeOptions::onlyDifferences, &CodeOptions::full })
            {
                RadioButton& button = page->contentOptionsPanel().add<RadioButton>(*action);
                button.connectEvent(this, &ThemePage::codeContentOptionPicked);
            }
        }
        m_exportCppButton.connectEvent(this, &ThemePage::exportCppModule);

        m_harmonyPanel.text() = harmonyCaption();

        updatePigmentSwatches();

        m_harmonyStack.onCurrentItemChange(this, &ThemePage::harmonyChanged);

        m_tabbedBox.pageControl().onCurrentItemChange([this](CurrentItemChangeEvent&)
            {
                refreshActiveCodeView();
                saveSelectedView();
            });

        m_designTab.page.onPagePick(bindEventMethod<CurrentItemChangeEvent>(
            this, &ThemePage::designSelectionChanged));

        connectEvent(this, &ThemePage::showAnchor);

        m_designTab.page.bind(m_editTheme,
            [this](const std::wstring_view style, const ColorRule& rule,
                const RuleChannel channel) {
                return elementRuleBase(style, rule, channel);
            },
            [this](const EditPhase phase, const Text& stepName, const RuleSelection& at) {
                rulesChanged(phase, stepName, at);
            },
            bindEventMethod<LinkClickEvent>(this, &ThemePage::followElementLink)
        );
        bindPigmentEditors();
    }

}
