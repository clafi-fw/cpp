module Themes_App.ThemePage;

import Themes_App.WithPreview;
import Themes_App.CodeOptions;
import Themes_App.Consts;
import Themes_App.DesignPage;
import Themes_App.ElementPage;
import Themes_App.Elements;
import Themes_App.HueRuleControl;
import Themes_App.RuleSlider;
import Themes_App.Palette.Controls;
import Themes_App.ThemeToCppCode;
import Themes_App.Utils;
import Themes_App.ValueRuleControl;

import ClaFi.App.ThemeIcon;
import ClaFi.Application.ThemesManager;
import ClaFi.Application.ThemesManager_Elements;

import ClaFi.Documents.Page;
import ClaFi.Documents.TextFile;

import ClaFi.Icons.MessageIcons;

import ClaFi.Controls.Base.SliderBase;
import ClaFi.Controls.InPlaceEdit;
import ClaFi.Controls.Grids;
import ClaFi.Controls.Grids_Dt;
import ClaFi.Controls.Slider;

import ClaFi.Dom;
import ClaFi.Dom.Formats.ClaFi;
import ClaFi.Dom.Formats.Json;
import ClaFi.Dom.Formats.Xml;

import ClaFi.StdActions;

import ClaFi.Core.Foundation;
import ClaFi.Core.Foundation.EditHistory;
import ClaFi.Core.Context.FormContext;

import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;

import ClaFi.Core.AppTheme_Theme;
import ClaFi.Core.AppTheme_Styles;
import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Palette;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.InkWell;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Url;
import ClaFi.Browser.Control;
import ClaFi.Browser.PageData;
import ClaFi.Browser.Settings;

import ClaFi.Core.System.Utils;
import ClaFi.Core.Context.AppContext;
import ClaFi.StdLib;

namespace Themes_App
{
    namespace
    {
        [[nodiscard]] std::wstring_view themeModuleName(std::wstring_view name)
        {
            if (name.ends_with(k_themeFileExtension))
            {
                name.remove_suffix(k_themeFileExtension.size());
            }
            return name;
        }

        struct PaletteRow
        {
            std::wstring_view name{};
            std::wstring_view use{};
            ColorEffect ThemeColors::* effect{};
        };

        [[nodiscard]] PaletteRow paletteRow(const InkColor ink)
        {
            switch (ink)
            {
                case InkColor::Accent:
                    return { L"Accent", L"Focus, emphasis, on state", &ThemeColors::accent };
                case InkColor::Spot:
                    return { L"Spot", L"Brand, highlights, tooltips", &ThemeColors::spot };
                default:
                    noReach("A palette row must name an accent or spot ink.");
            }
        }
    }

    void CodePage::hideContentOptions()
    {
        m_contentLabel.hide();
        m_contentGroup.hide();
    }

    void ThemePage::restoreViewState()
    {
        const ScopedPushPop<bool> restoring{ m_restoring, true };
        Base::restoreViewState();
        // Application wide, so they are read from the root section rather than from the tab's.
        CodeOptions::restore(settings().appConfig());
        const auto& themeNode = documentNode().as<Dom::Value<AppTheme>>();
        UserTheme::loadTheme(themeNode, m_editTheme);
        if (addMissingElements(m_editTheme))
        {
            updateDocumentTheme();
        }
        showEditTheme();
        // The theme as the controls now show it, palette hues included, is where undo bottoms out.
        m_history.reset(m_editTheme);
        restoreSelectedView();
    }

    void ThemePage::setRequiredElements(const RequiredElements& required)
    {
        m_editTheme.properties.requiredElements = required;
        addMissingElements(m_editTheme);
        m_design.page.rebuildRules();
        edited(EditPhase::Settled, changeStepName(L"Required elements"));
        if (visible())
        {
            updateSamples();
            refreshActiveCodeView();
        }
    }

    void ThemePage::visibilityChanged()
    {
        Base::visibilityChanged();
        // The answer is the application's, so another theme tab may have moved it while this page
        // was off screen, and the document this page holds would state the choice it was left
        // with. The buttons need nothing: the actions refreshed them where they stand.
        if (visible())
            refreshActiveCodeView();
    }

    void ThemePage::refreshThemePreview()
    {
        m_darkModeFloorSlider.setBase(elementColor(Elements::Page.token));
        m_pigmentGrid.invalidate();
        Base::refreshThemePreview();
    }

    void ThemePage::anchorHueChanged(const EditPhase phase)
    {
        m_harmonySelector.anchorChanged();
        m_harmonyStack.invalidate();
        writeOtherPigments();
        mapHuesToColors();

        edited(phase, m_anchorHueStep);
    }

    const ColorHarmonyItem* ThemePage::selectedHarmony() const
    {
        return static_cast<const ColorHarmonyItem*>(m_harmonyStack.currentItem());
    }

    Text ThemePage::harmonyCaption() const
    {
        Text caption{ k_labelPush, L"Harmony:", m_labelsMargin, k_labelPop };
        const ColorHarmonyItem* item = selectedHarmony();
        caption << L" " << (item ? item->harmony().name() : L"Not selected");
        return caption;
    }

    void ThemePage::harmonyChanged()
    {
        const ColorHarmonyItem* item = selectedHarmony();
        editColors().harmonyKind = item ? item->harmony().kind() : k_defaultHarmonyKind;
        m_harmonyPanel.setDisplayText(harmonyCaption(), TextRefresh::Paint);
        writeOtherPigments();
        mapHuesToColors();

        const ColorHarmony& harmony = m_harmonySelector.harmony(
            static_cast<std::size_t>(editColors().harmonyKind));
        Text stepName{};
        stepName << ColoredText{ InkWell::accentInk(), L"Harmony" } << L" change to ";
        stepName << ColoredText{ InkWell::accentInk(), harmony.name() };
        edited(EditPhase::Settled, stepName);
    }

    void ThemePage::paletteMapChanged()
    {
        mapHuesToColors();
        edited(EditPhase::Settled, m_paletteMapStep);
    }

    void ThemePage::mapHuesToColors()
    {
        ColorHarmony& harmony = m_harmonySelector.harmony(static_cast<std::size_t>(editColors().harmonyKind));
        PaletteMap& map = *harmony.selectedMap();
        for (std::size_t i = 0; i != 3; ++i)
            editColors().paletteHues[i] = harmony.color(map[i]).hue();

        updateSamples();
    }

    void ThemePage::writeOtherPigments()
    {
        // The selector holds every harmony built against the current anchor, so the one the theme
        // names answers for itself. Which map is selected does not reach these hues: a map orders
        // the colors a palette takes, and a pigment is not one of them.
        const ColorHarmony& harmony = m_harmonySelector.harmony(static_cast<std::size_t>(editColors().harmonyKind));
        Text words{ k_labelPush, L"Other pigments:", m_labelsMargin, k_labelPop };
        for (const PaletteColor& color : harmony.pigmentColors())
            writeColorDot(words, color.rgb());
        m_otherPigmentsLabel.setDisplayText(std::move(words), TextRefresh::Paint);
    }

    Row ThemePage::pigmentRow(const InkColor ink) const
    {
        const ControlMetrics& item = styleMetrics(indices().listItem);
        const Padding padding = item.padding;
        const Spacing spacing = item.spacing;
        return Row{
            Tag{ ink },
            Cell{ Tag{ PigmentColumn::Name }, this, &ThemePage::pigmentNameCell },
            CellWith<HueRuleControl>{ Tag{ PigmentColumn::Hue }, padding, spacing,
                VerticalAlign::Fill },
            CellWith<ValueRuleControl>{ Tag{ PigmentColumn::Saturation }, padding, spacing,
                VerticalAlign::Fill },
            CellWith<ValueRuleControl>{ Tag{ PigmentColumn::Elevation }, padding, spacing,
                VerticalAlign::Fill }
        };
    }

    void ThemePage::pigmentNameCell(Grids::GetCellTextEvent& event) const
    {
        const PaletteRow row = paletteRow(event.row().tag<InkColor>());
        event.text() << StyledText{ TextStyles::SubHeading, row.name } << L'\n';
        event.text() << ColoredText{
            InkGrade::Muted,
            StyledText{ TextStyles::SubBody, row.use }
        };
    }

    // Bound again after a restore, which writes the theme over in place: the rules keep their
    // addresses, and a bind is what redraws the faces. A pigment is a color of its own rather
    // than a change to one, so its hue is never cleared and its values are stated ones only.
    void ThemePage::bindPigmentEditors()
    {
        m_pigmentGrid.forEachRow([this](Grids::Rt::RowContainer& row) {
            const InkColor ink = row.tag<InkColor>();
            ColorEffect& rule = editColors().*paletteRow(ink).effect;
            row.controlAtColumnAs<HueRuleControl>(pigmentColumn(PigmentColumn::Hue))
                .bind(rule.hue, editColors(), m_onPigmentChanged, false,
                    pigmentStepName(ink, L"Hue"));
            row.controlAtColumnAs<ValueRuleControl>(pigmentColumn(PigmentColumn::Saturation)).bind(
                rule.saturation,
                RuleChannel::Saturation,
                [this, ink]() {
                    return pigmentRuleBase(ink, RuleChannel::Saturation);
                },
                m_onPigmentChanged,
                ValueRuleOperations::SetOnly,
                pigmentStepName(ink, L"Saturation")
            );
            row.controlAtColumnAs<ValueRuleControl>(pigmentColumn(PigmentColumn::Elevation)).bind(
                rule.elevation,
                RuleChannel::Elevation,
                [this, ink]() {
                    return pigmentRuleBase(ink, RuleChannel::Elevation);
                },
                m_onPigmentChanged,
                ValueRuleOperations::SetOnly,
                pigmentStepName(ink, L"Elevation")
            );
        });
    }

    Text ThemePage::changeStepName(const std::wstring_view propertyName)
    {
        Text result{};
        result << ColoredText{ InkWell::accentInk(), propertyName } << L" change";
        return result;
    }

    Text ThemePage::pigmentStepName(const InkColor ink, const std::wstring_view column)
    {
        Text result{};
        result << ColoredText{ InkWell::accentInk(), column } << L" change in ";
        result << ColoredText{ InkWell::accentInk(), paletteRow(ink).name };
        return result;
    }

    Grids::Column& ThemePage::pigmentColumn(const PigmentColumn tag)
    {
        return m_pigmentGrid.columnByTag(Tag{ tag });
    }

    // On the surface a section stands on - the surface an accent or a spot is drawn over.
    RuleBase ThemePage::pigmentRuleBase(const InkColor ink, const RuleChannel channel)
    {
        const PaletteRow descriptor = paletteRow(ink);
        return ruleBaseOn(
            elementColor(Elements::Section.token),
            editColors().*descriptor.effect,
            channel,
            themesManager().resolvedColorMode(),
            editColors().darkModeFloor
        );
    }

    // Each ramp reads its rule's other channels, and the preview reads the pigment.
    void ThemePage::pigmentChanged(const EditPhase phase, const Text& stepName)
    {
        updateSamples();
        edited(phase, stepName);
    }

    void ThemePage::darkModeFloorChanged(const EditPhase phase)
    {
        editColors().darkModeFloor = m_darkModeFloorSlider.position();
        // Every swatch and every ramp that stands on a surface moves with the floor.
        updateSamples();
        edited(phase, m_floorStep);
    }

    // Called with m_restoring held: the handlers this goes through end in edited, and none of
    // what they store or record is an edit.
    void ThemePage::showEditTheme()
    {
        // Restoring a theme should not trigger a slider change or a tooltip.
        m_anchorHueSlider.syncFromChannel();
        m_darkModeFloorSlider.setPosition(editColors().darkModeFloor, false);

        // **The anchor first, then the map, then the palette.** Each step below is what the next
        // one reads, so the order is the whole of it and anchorHueChanged() cannot stand in for the
        // pair: it derives the palette, which is the last step, not the first.
        //
        // The anchor decides every color a harmony is built from - ColorHarmony::anchorChanged
        // fills m_colors out of it - and the search below matches on those colors.
        m_harmonySelector.anchorChanged();
        m_harmonyStack.invalidate();
        writeOtherPigments();

        for (ColorHarmonyItem& item : m_harmonyStack.controlsAs<ColorHarmonyItem>())
        {
            ColorHarmony& harmony = item.harmony();
            if (harmony.kind() == editColors().harmonyKind)
            {
                PaletteMap* map = harmony.findMapByHueDegrees({
                    hueDegreeOf(editColors().paletteHues[0]),
                    hueDegreeOf(editColors().paletteHues[1]),
                    hueDegreeOf(editColors().paletteHues[2])
                    });
                if (map)
                    harmony.selectMap(*map);
                m_harmonyStack.setCurrentItem(item);
                break;
            }
        }

        // **The palette is what the theme states**, so nothing derives it here. mapHuesToColors
        // fills the hues in from the selected map, and at restore that is one of two things: the
        // map the search above just matched, in which case it writes back the hues it was given, or
        // the harmony's first map where nothing matched, in which case it writes a palette nobody
        // chose over the one the file states. Never useful, and half the time a silent edit.
        //
        // What is wanted from it here is the invalidation at its end.
        //
        // TODO: a theme whose hues match no map of its harmony leaves the map selector standing on
        // one that does not describe them - which is every stock theme, the defaults included:
        // Monochromatic carries the single map {0,0,0} against defaults of 210/210/260, and the
        // built-in Dark and Light state 207 against an anchor of 210. Should the selector show no
        // map at all in that case, or should the theme carry the map it was built from rather than
        // the hues that came out of it?
        updateSamples();
        bindPigmentEditors();
        m_design.page.rebuildRules();
    }

    void ThemePage::updateSamples()
    {
        m_tabIcon = ThemeIconColors{ m_editTheme };
        refreshThemePreview();
    }

    void ThemePage::edited(const EditPhase phase, const Text& stepName, const RuleSelection& at)
    {
        // **A restore is not an edit.** showEditTheme brings the controls up by calling the same
        // handlers a user edit calls, and mapHuesToColors along the way fills the palette hues in
        // from the harmony rather than reading them. Stored, that normalization would stand in the
        // view state as a change nobody made, and the page would read as edited the moment it was
        // opened - which is exactly what a theme whose file does not carry those hues yet does.
        // Recorded, it would stand in the history as a step the user never took.
        if (m_restoring)
            return;

        updateDocumentTheme();
        m_history.record(m_editTheme, phase, stepName,
            DesignPlace{ .page = std::wstring{ m_design.page.currentPageAnchor() },
                .selection = at });
        // A presenter keeps the answer it was last given until it is told to ask again.
        StdActions::invalidateHistory();
    }

    void ThemePage::writeUndoStep(const std::size_t i, Text& text) const
    {
        text << m_history.undoStepName(i);
    }

    void ThemePage::writeRedoStep(const std::size_t i, Text& text) const
    {
        text << m_history.redoStepName(i);
    }

    void ThemePage::undo(const std::size_t steps)
    {
        if (const ThemeHistory::Landing landing = m_history.undo(steps))
            showHistoryState(landing);
    }

    void ThemePage::redo(const std::size_t steps)
    {
        if (const ThemeHistory::Landing landing = m_history.redo(steps))
            showHistoryState(landing);
    }

    void ThemePage::showHistoryState(const ThemeHistory::Landing& landing)
    {
        {
            const ScopedPushPop<bool> restoring{ m_restoring, true };
            m_editTheme = *landing.state;
            showEditTheme();
        }
        // After the sync, which has rebuilt the rows the selection names. The tree's pick reaches
        // the browser as the tab's anchor the way a click on it does - see designSelectionChanged.
        m_design.page.showPlace(*landing.place);
        updateDocumentTheme();
        // A code page states the theme, and one of them may be the page showing.
        refreshActiveCodeView();
        StdActions::invalidateHistory();
    }

    void ThemePage::updateDocumentTheme() const
    {
        themesManager().saveTheme(m_editTheme, documentNode().as<Dom::Value<AppTheme>>());
    }

    void ThemePage::saveSelectedView() const
    {
        const Control* page = m_tabbedBox.currentPage();
        for (std::size_t i = 0ull; i != m_viewTabs.size(); ++i)
            if (m_viewTabs[i]->page() == page)
                (tabConfig() / k_viewAttrName).set(static_cast<ThemeView>(i));
    }

    void ThemePage::restoreSelectedView()
    {
        const ThemeView view = (tabConfig() / k_viewAttrName).get<ThemeView>();
        m_viewTabs[static_cast<std::size_t>(view)]->select();
    }

    // The page the tree picked shows once the browser has taken the tab there - see showAnchor.
    // A step made by a key replaces the entry, so a walk down the tree leaves one entry behind.
    // The preview follows every pick, the ones showAnchor makes included.
    void ThemePage::designSelectionChanged()
    {
        showPreview(m_design.page.previewForCurrentEntry());
        if (m_showingAnchor || !visible())
        {
            return;
        }

        const Browser::HistoryAction historyAction = Input::mouse().active()
            ? Browser::HistoryAction::Push
            : Browser::HistoryAction::Replace;
        tab().browserControl().goTo(
            Url{ tab().pageData()->path(), m_design.page.currentPageAnchor() }, historyAction);
    }

    void ThemePage::showAnchor(const Browser::ShowAnchorEvent& event)
    {
        const ScopedPushPop<bool> showing{ m_showingAnchor, true };
        m_design.page.selectPageByAnchor(event.url.fragment());
    }

    void ThemePage::followElementLink(LinkClickEvent& event)
    {
        if (!event.target.starts_with(L'#'))
        {
            return;
        }

        const std::optional<Url> link = Url::Parse(event.target);
        if (!link || !m_editTheme.styles.find(link->fragment()))
        {
            return;
        }

        event.stopPropagation();
        tab().browserControl().goTo(Url{ pageData().path(), styleAnchor(link->fragment()) });
    }

    void ThemePage::rulesChanged(const EditPhase phase, const Text& stepName,
        const RuleSelection& at)
    {
        // A pigment's ramps stand on a surface the rules color.
        updateSamples();
        edited(phase, stepName, at);
    }

    Hsl ThemePage::elementColor(const std::wstring_view style)
    {
        return restingSurface(m_editTheme, style, themesManager().resolvedColorMode());
    }

    Hsl ThemePage::elementTextColor(const std::wstring_view style)
    {
        return restingInk(m_editTheme, style, themesManager().resolvedColorMode());
    }

    // The seed BakedColors::windowShadow takes: a stroke starts at the style's surface and its
    // resting stroke rules move it, and a shadow rule naming no hue keeps the stroke's.
    Hsl ThemePage::shadowBaseColor(const std::wstring_view style)
    {
        const Hsl stroke = restingStroke(m_editTheme, style, themesManager().resolvedColorMode());
        return { stroke.hue, 0.0f, 0.0f };
    }

    // What the style carries at rest, on the channel the rule writes.
    RuleBase ThemePage::elementRuleBase(const std::wstring_view style, const ColorRule& rule,
        const RuleChannel channel)
    {
        const bool shadow = rule.output == PaintChannel::Shadow;
        const ColorMode mode = shadow ? ColorMode::Dark : themesManager().resolvedColorMode();
        Hsl result{};
        if (shadow)
            result = shadowBaseColor(style);
        else if (rule.output == PaintChannel::Text)
            result = elementTextColor(style);
        else
            result = elementColor(style);

        const float lightnessFloor = shadow ? k_noFloor : editColors().darkModeFloor;
        return ruleBaseOn(result, rule.effect, channel, mode, lightnessFloor);
    }

    RuleBase ThemePage::ruleBaseOn(Hsl base, const ColorEffect& rule, const RuleChannel channel,
        const ColorMode mode, const float lightnessFloor)
    {
        base.hue = rule.hue.actualHue(editColors(), base.hue);
        if (channel != RuleChannel::Saturation)
            rule.saturation.applyToSaturation(base.saturation, 1.0f);
        if (channel != RuleChannel::Elevation)
            rule.elevation.applyToLightness(base.lightness, 1.0f, mode, lightnessFloor);
        return { base, mode, lightnessFloor };
    }

    void ThemePage::refreshActiveCodeView()
    {
        const Control* page = m_tabbedBox.currentPage();
        if (page == &m_cppView.page)
        {
            m_cppModuleText = themeToModule(m_editTheme, themeModuleName(pageData().name));
            showCode(m_cppModuleText, m_cppView.page.codeBox());
            return;
        }
        if (page == &m_claFiView.page)
        {
            writeThemeTo(Dom::FileFormat::ClaFi{}, m_claFiView.page.codeBox());
            return;
        }
        if (page == &m_xmlView.page)
        {
            writeThemeTo(Dom::FileFormat::Xml{}, m_xmlView.page.codeBox());
            return;
        }
        if (page == &m_jsonView.page)
            writeThemeTo(Dom::FileFormat::Json{}, m_jsonView.page.codeBox());
    }

    void ThemePage::writeThemeTo(const Dom::FileFormatBase& format, CodeBox& box)
    {
        Dom::Value<AppTheme> themeNode{ nullptr, m_editTheme };
        themesManager().saveTheme(m_editTheme, themeNode);
        ClaFi::detail::WideOutput output;
        std::wostream& stream = output.stream;
        // A format that has no header of its own writes nothing here.
        format.writeHeader(stream);
        if (CodeOptions::content() == CodeContent::Full)
        {
            format.saveSectionToStream(themeNode, stream);
        }
        else
        {
            format.saveSectionToStream(*themesManager().statedTheme(themeNode), stream);
        }
        if (!stream)
        {
            showCode({}, box);
            ContextMessage::show(box, Icons::messageText(MessageIcon::Error,
                L"Could not display the theme. A character cannot be written in this format."));
            return;
        }
        showCode(output.text(), box);
    }

    void ThemePage::showCode(const std::wstring& code, CodeBox& box)
    {
        box.setPlainDisplayText(code, TextRefresh::Layout);
    }

    void ThemePage::codeOptionPicked(ClickEvent&)
    {
        // The action ran first - it is connected when the button takes it as a property, before
        // this handler was added - so the answer has already moved and every presenter of it has
        // already been asked again. What is left is the document this page is showing.
        refreshActiveCodeView();
    }

    void ThemePage::exportCpp(ClickEvent& event)
    {
        std::wstring name{ themeModuleName(pageData().name) };
        name.append(L".cppm");
        const std::optional<std::filesystem::path> path =
            Platform::pickSaveFile(&form(), L"Export as C++", name);
        if (!path)
        {
            return;
        }

        std::error_code error;
        if (!Documents::writeTextFile(*path, m_cppModuleText, Documents::Utf8Bom::Omit, error))
        {
            ContextMessage::show(*event.control, Icons::fileErrorText(L"Could not export the C++ module to ",
                appContext().fileLink(*path), error));
        }
    }

}
