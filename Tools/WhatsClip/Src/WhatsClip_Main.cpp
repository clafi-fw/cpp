module ClaFi.Tools.WhatsClip.Main;

import ClaFiApps.StarterTheme;

import ClaFi.Tools.WhatsClip.BytesPage;
import ClaFi.Tools.WhatsClip.FormatView;
import ClaFi.Tools.WhatsClip.HandlePage;
import ClaFi.Tools.WhatsClip.Icon;
import ClaFi.Tools.WhatsClip.Page;
import ClaFi.Tools.WhatsClip.PicturePage;
import ClaFi.Tools.WhatsClip.TextPage;
import ClaFi.Tools.WhatsClip.TextPreviewPage;

import ClaFi.StdActions.Transfer;

import ClaFi.Controls.AppButton;
import ClaFi.Controls.ColorEditDialog;
import ClaFi.Controls.ColorTextFormat;
import ClaFi.Controls.Divider;
import ClaFi.Controls.DialogTitle;
import ClaFi.Controls.InPlaceEdit;
import ClaFi.Controls.Label;
import ClaFi.Controls.Stack;
import ClaFi.Controls.PageControl;
import ClaFi.Controls.Panel;
import ClaFi.Controls.TabbedBox;
import ClaFi.Controls.TabStrip;
import ClaFi.Controls.Base.PanelBase;
import ClaFi.Controls.Base.StackBase;

import ClaFi.App.ApplicationProperties;
import ClaFi.App.Settings;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.Transfer.Clipboard;
import ClaFi.Core.Transfer.Conversion;
import ClaFi.Core.Transfer.Offer;
import ClaFi.Core.Transfer.Formats;

import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.DomEngine;
import ClaFi.Core.DomEngine_Document;
import ClaFi.Core.DomEngine_Dt;
import ClaFi.Core.Dom_StdSerializers;
import ClaFi.Core.Context.UpdateCheck;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.InkWell;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.Core.System.Props;
import ClaFi.StdLib;
import ClaFi.Core.Syntax.Types;

namespace ClaFi::Tools::WhatsClip
{
    using namespace ::ClaFi::Controls;

    namespace
    {
        constexpr std::wstring_view k_colorTextFormatKey = L"ColorFormat";
        constexpr std::wstring_view k_sidebarWidthKey = L"SidebarWidth";
        constexpr float k_defaultSidebarWidth = 232.0f;
        constexpr ColorTextFormat k_defaultColorTextFormat = ColorTextFormat::HexRgb;
        constexpr Color k_settingsSample{ 95, 57, 41, 128 };

        class ColorTextFormatRow : public StackPanel
        {
        public:
            ColorTextFormatRow(const CreateParams&, Dom::DomNodeBase& setting);
        private:
            ScopedEventConnection m_settingChanged;
        };

        ColorTextFormatRow::ColorTextFormatRow(const CreateParams& params,
            Dom::DomNodeBase& setting)
            :
            StackPanel{ params, Orientation::Horizontal, Spacing{ 3.0f } }
        {
            constexpr float k_captionWidth = 88.0f;
            add<Label>(L"Format:", TextFormat{ InkGrade::Strong },
                FixedWidth{ k_captionWidth },
                WordWrap::No, VerticalTextAnchor::Center);

            const ColorTextFormat configuredFormat = setting.get<ColorTextFormat>();
            const TooltipText tooltip{ L"Format used to recognize colors in text and copy color values" };
            ColorTextFormatPicker& picker = add<ColorTextFormatPicker>(
                k_settingsSample, configuredFormat,
                [&setting](const ColorTextFormat colorFormat) { setting.set(colorFormat); });
            picker.tooltipText() = tooltip;
            Label& name = add<Label>(Text{ nameOf(configuredFormat) }, tooltip,
                Padding{ 6.0f, 0.0f }, WordWrap::No, VerticalTextAnchor::Center);

            m_settingChanged = setting.onChange([&picker, &name](Dom::ChangeEvent& event) {
                const ColorTextFormat colorFormat = event.sender().get<ColorTextFormat>();
                picker.setReadout(k_settingsSample, colorFormat);
                name.setDisplayText(Text{ nameOf(colorFormat) }, TextRefresh::Layout);
            });
        }

        void buildColorSettings(AppMenuPage& page)
        {
            page.addGroup(L"Color").add<ColorTextFormatRow>(
                page.appContext().config() / k_colorTextFormatKey);
        }

        // The muted line under a tab's title, small against the title above it: what a preview
        // was read from, or that Windows derived the format.
        constexpr float k_tabNoteSize = 11.0f;
        constexpr std::wstring_view k_synthesizedNote = L"synthesized";
        constexpr std::wstring_view k_previewNote = L"from ";

        // What a tab keeps around its caption, and what the divider under the previews keeps
        // clear at the ends of its line.
        constexpr float k_tabPaddingX = 24.0f;
        constexpr float k_tabPaddingY = 12.0f;
        constexpr Padding k_dividerPadding = { 24.0f, 12.0f };

        // **What to call a format**: its platform name, in whatever spelling the platform handed
        // over. An offer lists platform formats alone - the framework's own are what a paste
        // asks for, and this viewer never does - so a nameless one cannot reach here.
        [[nodiscard]] std::wstring displayName(const Transfer::Format& format)
        {
            if (format.kind() == Transfer::Format::Kind::Custom)
                return format.name();

            return L"Unnamed framework format";
        }

        // **Which formats Windows makes from which.** Each group is listed richest first: a source
        // places one and the system derives the rest, so a format is synthesized when a richer one
        // in its group is also on the clipboard. There is no flag for this - it is read from the
        // rules, so a format a source placed alongside its richer form reads as synthesized too.
        constexpr std::wstring_view k_textGroup[] = { L"CF_UNICODETEXT", L"CF_TEXT", L"CF_OEMTEXT" };
        constexpr std::wstring_view k_pictureGroup[] = { L"CF_DIBV5", L"CF_DIB" };
        constexpr std::wstring_view k_metafileGroup[] = { L"CF_ENHMETAFILE", L"CF_METAFILEPICT" };

        // The image formats a CF_BITMAP handle stands in for. CF_BITMAP is a GDI object, not a
        // wire format a source serializes, so where any of these is on the clipboard the bitmap is
        // the system's derived form of it.
        constexpr std::wstring_view k_imageFormats[] = { L"PNG", L"image/png", L"CF_DIBV5", L"CF_DIB" };

        [[nodiscard]] bool anyPresent(const Transfer::FormatList& formats,
            const std::span<const std::wstring_view> group)
        {
            return std::ranges::any_of(group, [&formats](const std::wstring_view name) {
                return Transfer::findFormat(formats, name) != nullptr;
            });
        }

        // Whether a richer member of the group - one listed before this name - is on the clipboard.
        // A name the group does not hold answers false: the walk ends without ever meeting it.
        [[nodiscard]] bool derivedInGroup(const std::span<const std::wstring_view> group,
            const std::wstring_view name, const Transfer::FormatList& formats)
        {
            bool richerPresent = false;
            for (const std::wstring_view member : group)
            {
                if (member == name)
                    return richerPresent;
                if (Transfer::findFormat(formats, member))
                    richerPresent = true;
            }

            return false;
        }

        // Whether Windows derived this format rather than the source placing it - see k_textGroup.
        // CF_LOCALE is the companion the system adds beside any text.
        [[nodiscard]] bool isSynthesized(const Transfer::Format& format,
            const Transfer::FormatList& formats)
        {
            if (format.kind() != Transfer::Format::Kind::Custom)
                return false;

            const std::wstring_view name = format.name();
            if (name == L"CF_LOCALE")
                return anyPresent(formats, k_textGroup);

            // CF_BITMAP is the derived GDI handle whenever a real image format is present - see
            // k_imageFormats - not only when a richer DIB happens to be listed.
            if (name == L"CF_BITMAP")
                return anyPresent(formats, k_imageFormats);

            return derivedInGroup(k_textGroup, name, formats)
                || derivedInGroup(k_pictureGroup, name, formats)
                || derivedInGroup(k_metafileGroup, name, formats);
        }

        template<typename PageClass>
        [[nodiscard]] RepresentationPage& makeTextPage(PageControl& pages,
            const TextPageOptions& textOptions)
        {
            return pages.add<PageClass>(textOptions);
        }

        [[nodiscard]] RepresentationPage& makeBytesPage(PageControl& pages, const TextPageOptions&)
        {
            return pages.add<BytesPage>();
        }

        [[nodiscard]] RepresentationPage& makeHandlePage(PageControl& pages, const TextPageOptions&)
        {
            return pages.add<HandlePage>();
        }

        // **What a preview of one kind reads, and what to call where it came from**, which are not
        // the same format: the pixels are asked for as the framework's own Picture, and the name is
        // the platform spelling that answered for it.
        struct PreviewSource
        {
            Transfer::Format read;
            std::wstring name;
        };

        // **The framework's own rich text stands ahead of plain text** - the same words in their
        // looks. It is the one preference stated here rather than below: ClaFi.Text is
        // declared above the Transfer core, so no platform spelling table can name it.
        //
        // Nothing where the clipboard cannot serve the kind at all, which is what takes its tab
        // down.
        [[nodiscard]] std::optional<PreviewSource> previewSourceOf(const Transfer::Offer& offer,
            const Transfer::FormatList& formats, const Transfer::StandardFormat kind)
        {
            if (kind == Transfer::StandardFormat::Text)
            {
                const Transfer::Format own = Transfer::ClaFiText::format();
                if (Transfer::findFormat(formats, own))
                    return PreviewSource{ own, own.name() };
            }

            const Transfer::Format* served = offer.platformFormat(kind);
            if (!served)
                return std::nullopt;

            return PreviewSource{ Transfer::Format::Of(kind), served->name() };
        }

        // **The representation registry.** A format is not one thing to look at: it has bytes, and
        // a byte string meant to be read is text. **What the clipboard is worth seeing as** - a
        // picture, a text in its looks - is not one format's representation but a reading of
        // the whole clipboard, and stands on a tab of its own above the divider.
        //
        // **A format whose entry is a handle has neither of the two.** Nothing traveled for it, so
        // a hex dump would be of bytes this viewer made and a reading as text would be of the same;
        // what it has is one number, and the Handle representation is the only one it is offered.
        //
        // The order is the order the tabs stand in, and the first one is the one that opens.
        [[nodiscard]] RepresentationList representationsOf(const Transfer::Format& format)
        {
            RepresentationList result{};
            if (HandlePage::carriesHandle(format))
            {
                result.push_back({ L"Handle", &makeHandlePage });
                return result;
            }

            result.push_back({ L"Bytes", &makeBytesPage });
            result.push_back({ L"As Text", &makeTextPage<TextPage> });

            return result;
        }

        // A tab whose caption can be read whole and copied out. A format's name is what a user
        // takes away from this viewer, and a tab draws its caption without letting it be
        // selected - so F2, or a click on the name of the tab already open, puts a reader over it.
        class ClipboardTab : public WithInPlaceEdit<Tab>
        {
        public:
            using WithInPlaceEdit::WithInPlaceEdit;
        public:
            // The format name the reader copies, whatever else the caption shows.
            void setFormatName(std::wstring value) { m_formatName = std::move(value); }
            // The title, and the muted line under it where there is one to write.
            void setCaption(std::wstring_view title, std::wstring_view note);
        protected:
            [[nodiscard]] EditorAccess editorAccess() const override { return EditorAccess::ReadOnly; }
            // The caption may carry the note; the reader takes the format name alone.
            void getEditorText(Text& text) const override { text << m_formatName; }
            [[nodiscard]] bool useSelectionForClickEdit() const override { return true; }
        private:
            std::wstring m_formatName{};
        };

        void ClipboardTab::setCaption(const std::wstring_view title, const std::wstring_view note)
        {
            Text caption{};
            caption << title;
            if (!note.empty())
            {
                caption << L"\n";
                caption << ColoredText{ InkGrade::Muted, SizedText{ k_tabNoteSize, note } };
            }

            setDisplayText(std::move(caption), TextRefresh::Layout);
        }
    }

    // Reuse a format's tab when the format returns to the clipboard. All format views
    // share the selected representation. The previews above them cover the whole offer.
    // Clicking a tab keeps keyboard focus in the page. See PageControl.
    class MainForm::ClipboardViewer
    {
    public:
        ClipboardViewer(TabbedBox& clipboardTabs, TextPageOptions textOptions);

        // Brings the strip in line with the clipboard, and reads whichever page is open.
        void refresh();
    private:
        struct FormatTab
        {
            Transfer::Format format;
            ClipboardTab* tab;
            FormatView* view;
            // Read a format only when selected. The transfer can cross process boundaries.
            bool loadedForCurrentOffer;
        };

        struct PreviewTab
        {
            Transfer::StandardFormat kind;
            std::wstring_view name;
            ClipboardTab* tab;
            RepresentationPage* page;
            // What this clipboard serves the kind from, and nothing where it cannot serve it
            // at all - which is what hides the tab.
            std::optional<PreviewSource> source;
            bool loadedForCurrentOffer;
        };

        using FormatTabList = std::vector<FormatTab>;
        using PreviewTabList = std::vector<PreviewTab>;

        [[nodiscard]] FormatTab* formatTabForPage(const Control* page);
        [[nodiscard]] PreviewTab* previewTabForPage(const Control* page);
        [[nodiscard]] ClipboardTab& addClipboardTab(RichControl& page, std::wstring_view caption);
        void addPreviewTab(RepresentationPage&, Transfer::StandardFormat, std::wstring_view name);
        void showColorPreview(Transfer::Offer*);
        void addFormatTab(const Transfer::Format&);
        void showPreviews(const Transfer::Offer*, const Transfer::FormatList&);
        void orderFormatTabs(const Transfer::FormatList&);
        void selectFirstVisibleTab();
        void loadSelectedPage();
    private:
        TabbedBox& m_clipboardTabs;
        const TextPageOptions m_textOptions;
        Dom::DomNodeBase& m_colorFormatSetting;
        ColorEditor& m_colorEditor;
        ClipboardTab& m_colorPreviewTab;
        PreviewTabList m_previewTabs;
        FormatTabList m_formatTabs;
        // Between the readings of the clipboard and the formats it is made of, and down with
        // them where there is no reading to show. Set once, by the constructor.
        Divider* m_previewDivider{ nullptr };
        // Shared by all format views. Each view reads and writes this choice.
        std::wstring_view m_preferredRepresentation{};
        // **Scoped**, because the page control outlives this class. A handler left connected to
        // a live control after the object it captured is gone is called with a dangling this.
        ScopedEventConnection m_pageChangeConnection;
        ScopedEventConnection m_editorFormatChanged;
        ScopedEventConnection m_formatSettingChanged;
        // A new copy can reuse the previous offer's address.
        std::optional<std::uint64_t> m_clipboardGeneration{};
    };

    MainForm::ClipboardViewer::ClipboardViewer(TabbedBox& clipboardTabs,
        TextPageOptions textOptions)
        :
        m_clipboardTabs{ clipboardTabs },
        m_textOptions{ std::move(textOptions) },
        m_colorFormatSetting{ clipboardTabs.appContext().config() / k_colorTextFormatKey },
        m_colorEditor{ m_clipboardTabs.pageControl().add<ColorEditor>(L"",
            m_colorFormatSetting.get<ColorTextFormat>()) },
        m_colorPreviewTab{ addClipboardTab(m_colorEditor, L"Color preview") }
    {
        m_clipboardTabs.pageControl().setPlaceholderText(Text{ L"The clipboard is empty." });
        PicturePage& picture = m_clipboardTabs.pageControl().add<PicturePage>(
            [this](const ColorTextFormat colorFormat) {
                m_colorFormatSetting.set(colorFormat);
            });
        picture.setColorTextFormat(m_colorEditor.colorTextFormat());
        m_editorFormatChanged = m_colorEditor.onColorTextFormatChange(
            [this](ColorTextFormatChangeEvent& event) {
                m_colorFormatSetting.set(event.sender().colorTextFormat());
            });
        m_formatSettingChanged = m_colorFormatSetting.onChange([this, &picture](Dom::ChangeEvent&) {
            const ColorTextFormat colorFormat = m_colorFormatSetting.get<ColorTextFormat>();
            picture.setColorTextFormat(colorFormat);
            if (m_colorEditor.colorTextFormat() == colorFormat)
            {
                return;
            }
            m_colorEditor.setColorTextFormat(colorFormat);
            if (m_colorPreviewTab.visible() && m_colorEditor.edited())
            {
                return;
            }
            showColorPreview(m_clipboardTabs.formContext().clipboard().offer());
            if (!m_colorPreviewTab.visible() && m_clipboardTabs.currentPage() == &m_colorEditor)
            {
                selectFirstVisibleTab();
            }
        });
        addPreviewTab(picture, Transfer::StandardFormat::Picture, L"Picture preview");
        addPreviewTab(m_clipboardTabs.pageControl().add<TextPreviewPage>(m_textOptions),
            Transfer::StandardFormat::Text, L"Text preview");

        // **A strip takes a control that is not a tab**: its paint order draws those before the
        // tabs and its focus test answers for tabs alone, so the line is drawn and can never
        // become the current item. Added here, which puts it after every preview tab and
        // before every format tab - a container lays its children out in the order it holds
        // them.
        m_previewDivider = &m_clipboardTabs.tabStrip().add<Divider>(Thickness::Heavy, k_dividerPadding);

        m_pageChangeConnection = m_clipboardTabs.pageControl().onCurrentItemChange(
            this, &ClipboardViewer::loadSelectedPage);
        refresh();
    }

    void MainForm::ClipboardViewer::refresh()
    {
        const std::uint64_t generation = m_clipboardTabs.formContext().clipboard().generation();
        if (generation == m_clipboardGeneration)
            return;

        m_clipboardGeneration = generation;
        Transfer::Offer* offer = m_clipboardTabs.formContext().clipboard().offer();
        const Transfer::FormatList formats = offer
            ? offer->advertisedFormats()
            : Transfer::FormatList{};

        showColorPreview(offer);
        showPreviews(offer, formats);

        // **A tab is never taken away**, only hidden. One whose format comes back is the same
        // tab in the place it was, showing the page it always was.
        for (FormatTab& entry : m_formatTabs)
        {
            const bool onClipboard = Transfer::findFormat(formats, entry.format) != nullptr;
            entry.tab->setVisible(onClipboard);
            entry.loadedForCurrentOffer = false;
        }

        for (const Transfer::Format& format : formats)
        {
            const bool seen = std::ranges::any_of(m_formatTabs,
                [&format](const FormatTab& entry) {
                    return entry.format == format;
                });
            if (!seen)
                addFormatTab(format);
        }

        // The synthesized note follows the clipboard as it now stands - a format placed on one
        // copy can be derived on the next - so it is set on every refresh, not once when the
        // tab is made. A hidden tab stands for a format this clipboard does not carry.
        for (const FormatTab& entry : m_formatTabs)
        {
            if (!entry.tab->visible())
                continue;

            const std::wstring name = displayName(entry.format);
            const bool derived = isSynthesized(entry.format, formats);
            entry.tab->setCaption(name, derived ? k_synthesizedNote : std::wstring_view{});
        }

        orderFormatTabs(formats);

        // If the clipboard no longer has the selected format, choose a visible tab.
        const Control* selectedPage = m_clipboardTabs.currentPage();
        const PreviewTab* preview = previewTabForPage(selectedPage);
        const FormatTab* entry = formatTabForPage(selectedPage);
        const bool selectedTabVisible = (selectedPage == &m_colorEditor && m_colorPreviewTab.visible())
            || (preview && preview->tab->visible())
            || (entry && entry->tab->visible());
        if (!selectedTabVisible)
            selectFirstVisibleTab();

        loadSelectedPage();
    }

    auto MainForm::ClipboardViewer::formatTabForPage(const Control* page) -> FormatTab*
    {
        for (FormatTab& entry : m_formatTabs)
        {
            if (entry.view == page)
                return &entry;
        }

        return nullptr;
    }

    auto MainForm::ClipboardViewer::previewTabForPage(const Control* page) -> PreviewTab*
    {
        for (PreviewTab& entry : m_previewTabs)
        {
            if (entry.page == page)
                return &entry;
        }

        return nullptr;
    }

    ClipboardTab& MainForm::ClipboardViewer::addClipboardTab(RichControl& page,
        const std::wstring_view caption)
    {
        return m_clipboardTabs.tabStrip().addTabFor<ClipboardTab>(page,
            Text{ caption },
            WordWrap::Yes,
            Padding{ k_tabPaddingX, k_tabPaddingY }
        );
    }

    void MainForm::ClipboardViewer::addPreviewTab(RepresentationPage& page,
        const Transfer::StandardFormat kind, const std::wstring_view name)
    {
        ClipboardTab& tab = addClipboardTab(page, name);
        m_previewTabs.push_back(
            PreviewTab{ kind, name, &tab, &page, std::nullopt, false });
    }

    void MainForm::ClipboardViewer::addFormatTab(const Transfer::Format& format)
    {
        FormatView& view = m_clipboardTabs.pageControl().add<FormatView>();
        // **Before the representations**, which is what opens one of them.
        view.bindPreferredRepresentation(m_preferredRepresentation);
        view.setRepresentations(representationsOf(format), m_textOptions);
        ClipboardTab& tab = addClipboardTab(view, displayName(format));
        // The reader copies this name alone; the caption may also carry the synthesized note.
        tab.setFormatName(displayName(format));
        m_formatTabs.push_back(FormatTab{ format, &tab, &view, false });
    }

    void MainForm::ClipboardViewer::showColorPreview(Transfer::Offer* offer)
    {
        const auto showSource = [this](const Transfer::Format& source) {
            m_colorPreviewTab.setFormatName(source.name());
            m_colorPreviewTab.setCaption(L"Color preview", std::wstring{ k_previewNote } + source.name());
            m_colorPreviewTab.show();
        };

        if (offer)
        {
            if (const std::optional<Hsl> hsl = Transfer::take<Transfer::ClaFiHsl>(*offer))
            {
                m_colorEditor.setColor(*hsl);
                showSource(Transfer::ClaFiHsl::format());
                return;
            }
            if (const std::optional<Color> rgb = Transfer::take<Transfer::ClaFiRgb>(*offer))
            {
                m_colorEditor.setColor(*rgb);
                showSource(Transfer::ClaFiRgb::format());
                return;
            }
            if (const Transfer::Format* source = offer->platformFormat(Transfer::StandardFormat::Text))
            {
                const Transfer::Payload payload = offer->read(Transfer::PlainText::format());
                if (const std::wstring* text = std::any_cast<std::wstring>(&payload))
                {
                    if (const std::optional<Color> color = parseColor(*text,
                        m_colorEditor.colorTextFormat()))
                    {
                        m_colorEditor.setColor(*color);
                        showSource(*source);
                        return;
                    }
                }
            }
        }
        m_colorPreviewTab.hide();
    }

    // **What the clipboard is worth looking at**, asked of the offer rather than of its format
    // list: a kind is served by whichever spelling the platform ranks first, and the tab says
    // which that was. A kind this clipboard cannot serve takes its tab down, and with every
    // preview down the divider goes with them.
    void MainForm::ClipboardViewer::showPreviews(const Transfer::Offer* offer,
        const Transfer::FormatList& formats)
    {
        bool anyShown = m_colorPreviewTab.visible();
        for (PreviewTab& entry : m_previewTabs)
        {
            entry.source = offer ? previewSourceOf(*offer, formats, entry.kind) : std::nullopt;
            entry.loadedForCurrentOffer = false;
            entry.tab->setVisible(entry.source.has_value());
            if (!entry.source)
                continue;

            anyShown = true;
            const std::wstring note = std::wstring{ k_previewNote } + entry.source->name;
            entry.tab->setFormatName(entry.source->name);
            entry.tab->setCaption(entry.name, note);
        }

        m_previewDivider->setVisible(anyShown);
    }

    // **The order the platform gave them in**, which a strip made a tab at a time does not keep
    // on its own: a tab is added when its format is first seen and stays for good, so the strip
    // would stand in the order this viewer met the formats rather than the order this
    // clipboard lists them. The list is ordered, and an application that copies names its
    // best format first - so where a tab stands says something its name does not.
    //
    // **A format this clipboard does not carry has no place in that order**, its tab being
    // hidden. Those trail after the listed ones, keeping the order they had between them.
    //
    // **The previews and their divider are not in this walk.** They stand where they were made,
    // above the divider.
    void MainForm::ClipboardViewer::orderFormatTabs(const Transfer::FormatList& formats)
    {
        const auto formatIndex = [&formats](const FormatTab& entry) {
            const Transfer::FormatList::const_iterator found
                = std::ranges::find(formats, entry.format);
            return found - formats.begin();
        };

        std::ranges::stable_sort(m_formatTabs, std::ranges::less{}, formatIndex);

        // The color tab, the other previews and their divider precede the format tabs.
        std::size_t tabIndex = m_previewTabs.size() + 2;
        for (const FormatTab& entry : m_formatTabs)
        {
            m_clipboardTabs.tabStrip().moveControl(*entry.tab, tabIndex);
            ++tabIndex;
        }
    }

    // Open the first available preview, then the first native format.
    void MainForm::ClipboardViewer::selectFirstVisibleTab()
    {
        if (m_colorPreviewTab.visible())
        {
            m_colorPreviewTab.select();
            return;
        }

        for (const PreviewTab& entry : m_previewTabs)
        {
            if (!entry.tab->visible())
                continue;

            entry.tab->select();
            return;
        }

        for (const FormatTab& entry : m_formatTabs)
        {
            if (!entry.tab->visible())
                continue;

            entry.tab->select();
            return;
        }

        // Nothing to open. Clearing the strip takes the page of the tab that went down with
        // it, and the page control says why in its place.
        m_clipboardTabs.tabStrip().setCurrentItem(nullptr);
    }

    void MainForm::ClipboardViewer::loadSelectedPage()
    {
        const Control* selectedPage = m_clipboardTabs.currentPage();
        PreviewTab* preview = previewTabForPage(selectedPage);
        FormatTab* entry = formatTabForPage(selectedPage);
        if (!preview && !entry)
            return;

        // A different format may have changed the shared preference.
        if (entry)
            entry->view->selectPreferredRepresentation();

        if (preview && (preview->loadedForCurrentOffer || !preview->source))
            return;
        if (entry && entry->loadedForCurrentOffer)
            return;

        // **Asked for again rather than kept.** An offer belongs to Transfer and is freed the
        // moment anything else reads a clipboard that has moved on - the paste action polls
        // for its state far more often than this page is opened.
        Transfer::Offer* offer = m_clipboardTabs.formContext().clipboard().offer();
        if (!offer)
            return;

        if (preview)
        {
            preview->page->show(*offer, preview->source->read);
            preview->loadedForCurrentOffer = true;
            return;
        }

        entry->view->show(*offer, entry->format);
        entry->loadedForCurrentOffer = true;
    }

    Dom::Dt::Section rootConfigBlueprint()
    {
        return {
            Dom::Dt::Value{ k_colorTextFormatKey, k_defaultColorTextFormat },
            Dom::Dt::Value{ k_sidebarWidthKey, k_defaultSidebarWidth }
        };
    }

    ApplicationProperties applicationParams()
    {
        return {
            .name = Text{
                L"What",
                ColoredText{ InkGrade::Muted, L"s" },
                ColoredText{ InkWell::spotInk(), L"Clip" }
            },
            .publisher = L"ClaFi Framework",
            .description = Text{ L"A clipboard viewer done right." },
            .version = CLAFI_APP_VERSION,
            .site = L"https://whatsclip.app",
            .updates = UpdateSource{
                .repository = L"clafi-fw/cpp",
                .tagPrefix = L"WhatsClip-v"
            },
            .styleSheet = &RepresentationPage::styles(),
            .defaultTheme = { L"Default", ClaFiApps::starterTheme() },
            .usePublisherThemes = true
        };
    }

    ClipboardTabs::ClipboardTabs(const CreateParams& params)
        :
        TabbedBox{ params, TabPlacement::Left, TabStripPadding{ 8.0f, 12.0f } },
        m_sidebarSplitter{ createSplitter(PanelSlot::Left) }
    {
        constexpr float k_minSidebarWidth = 112.0f;
        constexpr float k_minPageWidth = 200.0f;
        tabStrip().setMinSize(MinSize{ k_minSidebarWidth, 0.0f });
        pageControl().setMinSize(MinSize{ k_minPageWidth, 0.0f });

        Dom::DomNodeBase& sidebarWidth = appContext().config() / k_sidebarWidthKey;
        restoreBarExtent(PanelSlot::Left, sidebarWidth.get<float>(), k_defaultSidebarWidth);
        onBarExtentChange(PanelSlot::Left, [&sidebarWidth](const float width) {
            sidebarWidth.set(width);
        });
    }

    void ClipboardTabs::adjustChildPaint(AdjustPaintEvent& event)
    {
        if (&event.control() != &m_sidebarSplitter)
        {
            TabbedBox::adjustChildPaint(event);
        }
    }

    MainForm::MainForm(const CreateParams& params, TextPageOptions textOptions)
        :
        WithBody{
            params,
            HostProps{
                Elements::Dialog,
                Padding{ 0.0f },
                MinSize{ 422.0f, 280.0f },
                PreferredSize{ 860.0f, 560.0f },
            },
            BodyProps<>{}
        },
        m_titleBar{ createTopBar<DialogTitle>(
            HorizontalTextAnchor::Left,
            appContext().appName(),
            Padding{ 0.0f },
            Spacing{ 4.0f }
        ) },
        m_appButton{ m_titleBar.createLeftBar<AppButton>(
            VerticalAlign::Center,
            AppButton::OnDrawIcon{ AppIcon::drawIcon }
        ) }
    {
        static std::once_flag settings;
        std::call_once(settings, [] { connectAppSettings(buildColorSettings); });

        body().pageControl().setBorder(Thickness::None);
        body().pageControl().setStyle(Elements::Page);
        setCurrentItem(body().pageControl());

        m_clipboardViewer = std::make_unique<ClipboardViewer>(body(), std::move(textOptions));
        m_clipboardChanged = formContext().clipboard().events()
            .connect<Transfer::ClipboardChangeEvent>(
                m_clipboardViewer.get(), &ClipboardViewer::refresh);
    }

    MainForm::~MainForm() = default;
}
