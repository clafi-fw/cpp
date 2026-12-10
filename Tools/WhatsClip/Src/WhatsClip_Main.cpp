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
import ClaFi.Controls.ColorSpelling;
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

import ClaFi.Core.AppTheme_Colors;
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
        constexpr std::wstring_view k_colorFormatKey = L"ColorFormat";
        constexpr std::wstring_view k_sidebarWidthKey = L"SidebarWidth";
        constexpr float k_defaultSidebarWidth = 232.0f;
        constexpr ColorSpelling k_defaultColorFormat = ColorSpelling::HexRgb;
        constexpr Color k_settingsSample{ 95, 57, 41, 128 };

        template<typename T>
        [[nodiscard]] Dom::DomNodeBase& settingNode(AppContext& context, const std::wstring_view key,
            const T& defaultValue)
        {
            Dom::DocumentBase& config = context.config();
            if (Dom::DomNodeBase* node = config.child(key))
            {
                return *node;
            }
            return config.addValue(key, defaultValue);
        }

        class ColorFormatRow : public StackPanel
        {
        public:
            ColorFormatRow(const CreateParams&, Dom::DomNodeBase& format);
        private:
            ScopedEventConnection m_changed;
        };

        ColorFormatRow::ColorFormatRow(const CreateParams& params, Dom::DomNodeBase& format)
            :
            StackPanel{ params, Orientation::Horizontal, Spacing{ 3.0f } }
        {
            constexpr float k_captionWidth = 88.0f;
            add<Label>(L"Format:", TextFormat{ InkGrade::Strong },
                MinSize{ k_captionWidth, 0.0f }, MaxSize{ k_captionWidth, k_maxFloat },
                WordWrap::No, VerticalTextAnchor::Center);

            const ColorSpelling current = format.get<ColorSpelling>();
            const TooltipText tooltip{ L"Format used to recognize colors in text and copy color values" };
            ColorSpellingPicker& picker = add<ColorSpellingPicker>(k_settingsSample, current,
                [&format](const ColorSpelling spelling) { format.set(spelling); });
            picker.tooltipText() = tooltip;
            Label& name = add<Label>(Text{ nameOf(current) }, tooltip, Padding{ 6.0f, 0.0f },
                WordWrap::No, VerticalTextAnchor::Center);

            m_changed = format.connectEvent([&picker, &name](Dom::ChangeEvent& event) {
                const ColorSpelling spelling = event.sender().get<ColorSpelling>();
                picker.setReadout(k_settingsSample, spelling);
                name.text() = Text{ nameOf(spelling) };
                name.invalidateFormAlign();
            });
        }

        void buildColorSettings(AppMenuPage& page)
        {
            page.addGroup(L"Color").add<ColorFormatRow>(
                settingNode(page.appContext(), k_colorFormatKey, k_defaultColorFormat));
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

        [[nodiscard]] bool isPresent(const Transfer::FormatList& formats, const std::wstring_view name)
        {
            return std::ranges::any_of(formats, [name](const Transfer::Format& format) {
                return format.kind() == Transfer::Format::Kind::Custom && format.name() == name;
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
                if (isPresent(formats, member))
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

            const std::wstring name = format.name();
            if (name == L"CF_LOCALE")
            {
                return isPresent(formats, L"CF_UNICODETEXT")
                    || isPresent(formats, L"CF_TEXT")
                    || isPresent(formats, L"CF_OEMTEXT");
            }

            // CF_BITMAP is the derived GDI handle whenever a real image format is present - see
            // k_imageFormats - not only when a richer DIB happens to be listed.
            if (name == L"CF_BITMAP")
            {
                return std::ranges::any_of(k_imageFormats, [&formats](const std::wstring_view image) {
                    return isPresent(formats, image);
                });
            }

            return derivedInGroup(k_textGroup, name, formats)
                || derivedInGroup(k_pictureGroup, name, formats)
                || derivedInGroup(k_metafileGroup, name, formats);
        }

        template<typename PageClass>
        [[nodiscard]] RepresentationPage& makeTextPage(PageControl& pages, const PickLists& picks)
        {
            return pages.add<PageClass>(picks);
        }

        [[nodiscard]] RepresentationPage& makeBytesPage(PageControl& pages, const PickLists&)
        {
            return pages.add<BytesPage>();
        }

        [[nodiscard]] RepresentationPage& makeHandlePage(PageControl& pages, const PickLists&)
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
            const Transfer::StandardFormat kind)
        {
            if (kind == Transfer::StandardFormat::Text)
            {
                const Transfer::Format own = Transfer::ClaFiText::format();
                const Transfer::FormatList advertised = offer.advertisedFormats();
                if (std::ranges::find(advertised, own) != advertised.end())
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
        class ReaderTab : public WithInPlaceEdit<Tab>
        {
        public:
            using WithInPlaceEdit::WithInPlaceEdit;
        public:
            // The format name the reader copies, whatever else the caption shows.
            void setFormatName(std::wstring value) { m_formatName = std::move(value); }
            // The title, and the muted line under it where there is one to write.
            void setCaption(std::wstring_view title, std::wstring_view note);
        protected:
            [[nodiscard]] EditorMode editorMode() const override { return EditorMode::ReadOnly; }
            // The caption may carry the note; the reader takes the format name alone.
            void getEditorText(Text& text) const override { text << m_formatName; }
            // A mouse click on the name of the tab already open.
            [[nodiscard]] bool clickOpensEditor() const override;
            void nestedPressDown(PressDownEvent&) override;
        private:
            std::wstring m_formatName{};
            bool m_openBeforePress{ false };   // whether the tab was open when the press came
        };

        void ReaderTab::setCaption(const std::wstring_view title, const std::wstring_view note)
        {
            Text caption{};
            caption << title;
            if (!note.empty())
            {
                caption << L"\n";
                caption << ColoredText{ InkGrade::Muted, SizedText{ k_tabNoteSize, note } };
            }

            text() = std::move(caption);
            invalidateFormAlign();
        }

        // **The open tab is the one the user is on.** A press moves no focus onto a tab, so the
        // framework's test - the focus resting on the control before the press - never passes on
        // one, and the tab the press found open stands in for it.
        bool ReaderTab::clickOpensEditor() const
        {
            return m_openBeforePress && isTextHovered();
        }

        // Read ahead of the base, whose press opens the tab.
        void ReaderTab::nestedPressDown(PressDownEvent& event)
        {
            if (event.control == this)
                m_openBeforePress = selected();
            WithInPlaceEdit::nestedPressDown(event);
        }
    }

    // **What is on screen against what is on the clipboard.** A tab per format ever seen,
    // hidden while its format is absent and shown again when it comes back - so the strip
    // settles rather than being rebuilt. **Which presentation is open is not the view's to
    // keep**: it is held here and every view reads and writes it, so walking the formats reads
    // them all the same way. Above them stand the previews, made once and belonging to the
    // clipboard rather than to any one format.
    //
    // **A tab is reached by the keys, and a press on it moves no focus**, so the focus stays in
    // the page being read and goes on into the page a press opens - see PageControl.
    class MainForm::Viewer
    {
    public:
        Viewer(TabbedBox& box, PickLists picks);

        // Brings the strip in line with the clipboard, and reads whichever page is open.
        void refresh();
    private:
        struct FormatTab
        {
            Transfer::Format format;
            ReaderTab* tab;
            FormatView* view;
            // Whether the view has read the clipboard as it now stands. A view reads when it
            // is opened and not before: reading is a transfer out of another process on one of
            // the two platforms, and the formats nobody is looking at would pay for it too.
            // Which of its representations reads is the view's own affair.
            bool current;
        };

        struct PreviewTab
        {
            Transfer::StandardFormat kind;
            std::wstring_view name;
            ReaderTab* tab;
            RepresentationPage* page;
            // What this clipboard serves the kind from, and nothing where it cannot serve it
            // at all - which is what hides the tab.
            std::optional<PreviewSource> source;
            // Whether the page has read the clipboard as it now stands - see FormatTab.
            bool current;
        };

        using FormatTabList = std::vector<FormatTab>;
        using PreviewTabList = std::vector<PreviewTab>;

        [[nodiscard]] FormatTab* entryFor(const Control*);
        [[nodiscard]] PreviewTab* previewFor(const Control*);
        [[nodiscard]] ReaderTab& addReaderTab(RichControl& page, std::wstring_view caption);
        void addPreviewTab(RepresentationPage&, Transfer::StandardFormat, std::wstring_view name);
        void showColorPreview(Transfer::Offer*);
        void addTabFor(const Transfer::Format&);
        void showPreviews(const Transfer::Offer*);
        void orderTabs(const Transfer::FormatList&);
        void selectFirstVisible();
        void showCurrentPage();
    private:
        TabbedBox& m_box;
        const PickLists m_picks;
        Dom::DomNodeBase& m_colorFormat;
        ColorEditor& m_colorEditor;
        ReaderTab& m_colorTab;
        PreviewTabList m_previewTabs;
        FormatTabList m_formatTabs;
        // Between the readings of the clipboard and the formats it is made of, and down with
        // them where there is no reading to show. Set once, by the constructor.
        Divider* m_divider{ nullptr };
        // The presentation being browsed in - Bytes or As Text - which every format view both
        // reads and writes. Empty until the first view with a choice in it settles one.
        std::wstring_view m_openRepresentation{};
        // **Scoped**, because the page control outlives this class. A handler left connected to
        // a live control after the object it captured is gone is called with a dangling this.
        ScopedEventConnection m_pageChanged;
        ScopedEventConnection m_spellingChanged;
        ScopedEventConnection m_formatChanged;
        // The clipboard the strip was last brought in line with. **A generation rather than the
        // offer**: two copies made here in a row are one static object at one address, and an
        // offer this side does not own can be freed and its address handed to the next one.
        std::optional<std::uint64_t> m_generation{};
    };

    MainForm::Viewer::Viewer(TabbedBox& box, PickLists picks)
        :
        m_box{ box },
        m_picks{ std::move(picks) },
        m_colorFormat{ settingNode(box.appContext(), k_colorFormatKey, k_defaultColorFormat) },
        m_colorEditor{ m_box.pageControl().add<ColorEditor>(L"", m_colorFormat.get<ColorSpelling>()) },
        m_colorTab{ addReaderTab(m_colorEditor, L"Color preview") }
    {
        m_box.pageControl().setPlaceHolderText(Text{ L"The clipboard is empty." });
        PicturePage& picture = m_box.pageControl().add<PicturePage>([this](const ColorSpelling spelling) {
            m_colorFormat.set(spelling);
        });
        picture.setSpelling(m_colorEditor.spelling());
        m_spellingChanged = m_colorEditor.onSpellingChange([this](ColorSpellingChangeEvent& event) {
            m_colorFormat.set(event.sender().spelling());
        });
        m_formatChanged = m_colorFormat.connectEvent([this, &picture](Dom::ChangeEvent&) {
            const ColorSpelling spelling = m_colorFormat.get<ColorSpelling>();
            picture.setSpelling(spelling);
            if (m_colorEditor.spelling() == spelling)
            {
                return;
            }
            m_colorEditor.setSpelling(spelling);
            if (m_colorTab.visible() && m_colorEditor.edited())
            {
                return;
            }
            showColorPreview(m_box.formContext().clipboard().offer());
            if (!m_colorTab.visible() && m_box.pageControl().currentItem() == &m_colorEditor)
            {
                selectFirstVisible();
            }
        });
        addPreviewTab(picture, Transfer::StandardFormat::Picture, L"Picture preview");
        addPreviewTab(m_box.pageControl().add<TextPreviewPage>(m_picks),
            Transfer::StandardFormat::Text, L"Text preview");

        // **A strip takes a control that is not a tab**: its paint order draws those before the
        // tabs and its focus test answers for tabs alone, so the line is drawn and can never
        // become the current item. Added here, which puts it after every preview tab and
        // before every format tab - a container lays its children out in the order it holds
        // them.
        m_divider = &m_box.strip().add<Divider>(Thickness::Heavy, k_dividerPadding);

        m_pageChanged = m_box.pageControl().connectEvent([this](CurrentItemChangeEvent&) {
            showCurrentPage();
        });
        refresh();
    }

    void MainForm::Viewer::refresh()
    {
        const std::uint64_t generation = m_box.formContext().clipboard().generation();
        if (generation == m_generation)
            return;

        m_generation = generation;
        Transfer::Offer* offer = m_box.formContext().clipboard().offer();
        const Transfer::FormatList formats = offer
            ? offer->advertisedFormats()
            : Transfer::FormatList{};

        showColorPreview(offer);
        showPreviews(offer);

        // **A tab is never taken away**, only hidden. One whose format comes back is the same
        // tab in the place it was, showing the page it always was.
        for (FormatTab& entry : m_formatTabs)
        {
            const bool onClipboard = std::ranges::find(formats, entry.format) != formats.end();
            entry.tab->setVisible(onClipboard);
            entry.current = false;
        }

        for (const Transfer::Format& format : formats)
        {
            const bool seen = std::ranges::any_of(m_formatTabs,
                [&format](const FormatTab& entry) {
                    return entry.format == format;
                });
            if (!seen)
                addTabFor(format);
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

        orderTabs(formats);

        // **The open tab can be the one that went.** Leaving it selected would leave its page
        // on screen reading a clipboard that has moved on, so the first tab still standing is
        // opened instead, and with none left the strip is cleared. It is also what opens the
        // first tab of all.
        const Control* open = m_box.pageControl().currentItem();
        const PreviewTab* preview = previewFor(open);
        const FormatTab* entry = entryFor(open);
        const bool stands = (open == &m_colorEditor && m_colorTab.visible())
            || (preview && preview->tab->visible())
            || (entry && entry->tab->visible());
        if (!stands)
            selectFirstVisible();

        showCurrentPage();
    }

    auto MainForm::Viewer::entryFor(const Control* page) -> FormatTab*
    {
        for (FormatTab& entry : m_formatTabs)
        {
            if (entry.view == page)
                return &entry;
        }

        return nullptr;
    }

    auto MainForm::Viewer::previewFor(const Control* page) -> PreviewTab*
    {
        for (PreviewTab& entry : m_previewTabs)
        {
            if (entry.page == page)
                return &entry;
        }

        return nullptr;
    }

    ReaderTab& MainForm::Viewer::addReaderTab(RichControl& page, const std::wstring_view caption)
    {
        return m_box.strip().add<ReaderTab>(
            Text{ caption },
            WordWrap::Yes,
            Padding{ k_tabPaddingX, k_tabPaddingY },
            MouseFocus::Keep,
            Page{ page }
        );
    }

    void MainForm::Viewer::addPreviewTab(RepresentationPage& page, const Transfer::StandardFormat kind,
        const std::wstring_view name)
    {
        ReaderTab& tab = addReaderTab(page, name);
        m_previewTabs.push_back(
            PreviewTab{ kind, name, &tab, &page, std::nullopt, false });
    }

    void MainForm::Viewer::addTabFor(const Transfer::Format& format)
    {
        FormatView& view = m_box.pageControl().add<FormatView>();
        // **Before the representations**, which is what opens one of them.
        view.setPreference(m_openRepresentation);
        view.setRepresentations(representationsOf(format), m_picks);
        ReaderTab& tab = addReaderTab(view, displayName(format));
        // The reader copies this name alone; the caption may also carry the synthesized note.
        tab.setFormatName(displayName(format));
        m_formatTabs.push_back(FormatTab{ format, &tab, &view, false });
    }

    void MainForm::Viewer::showColorPreview(Transfer::Offer* offer)
    {
        const auto showSource = [this](const Transfer::Format& source) {
            m_colorTab.setFormatName(source.name());
            m_colorTab.setCaption(L"Color preview", std::wstring{ k_previewNote } + source.name());
            m_colorTab.setVisible(true);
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
                    if (const std::optional<Color> color = parseColor(*text, m_colorEditor.spelling()))
                    {
                        m_colorEditor.setColor(*color);
                        showSource(*source);
                        return;
                    }
                }
            }
        }
        m_colorTab.setVisible(false);
    }

    // **What the clipboard is worth looking at**, asked of the offer rather than of its format
    // list: a kind is served by whichever spelling the platform ranks first, and the tab says
    // which that was. A kind this clipboard cannot serve takes its tab down, and with every
    // preview down the divider goes with them.
    void MainForm::Viewer::showPreviews(const Transfer::Offer* offer)
    {
        bool anyShown = m_colorTab.visible();
        for (PreviewTab& entry : m_previewTabs)
        {
            entry.source = offer ? previewSourceOf(*offer, entry.kind) : std::nullopt;
            entry.current = false;
            entry.tab->setVisible(entry.source.has_value());
            if (!entry.source)
                continue;

            anyShown = true;
            const std::wstring note = std::wstring{ k_previewNote } + entry.source->name;
            entry.tab->setFormatName(entry.source->name);
            entry.tab->setCaption(entry.name, note);
        }

        m_divider->setVisible(anyShown);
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
    void MainForm::Viewer::orderTabs(const Transfer::FormatList& formats)
    {
        const auto placeOf = [&formats](const FormatTab& entry) {
            const Transfer::FormatList::const_iterator found
                = std::ranges::find(formats, entry.format);
            return found - formats.begin();
        };

        std::ranges::stable_sort(m_formatTabs, std::ranges::less{}, placeOf);

        // The color tab, the other previews and their divider precede the format tabs.
        std::size_t place = m_previewTabs.size() + 2;
        for (const FormatTab& entry : m_formatTabs)
        {
            m_box.strip().moveControl(*entry.tab, place);
            ++place;
        }
    }

    // Open the first available preview, then the first native format.
    void MainForm::Viewer::selectFirstVisible()
    {
        if (m_colorTab.visible())
        {
            m_colorTab.select();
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
        m_box.strip().setCurrentItem(nullptr);
    }

    void MainForm::Viewer::showCurrentPage()
    {
        const Control* open = m_box.pageControl().currentItem();
        PreviewTab* preview = previewFor(open);
        FormatTab* entry = entryFor(open);
        if (!preview && !entry)
            return;

        // **A format opens on the presentation being browsed in** rather than on the one it was
        // last left showing, which may have been picked before the presentation moved on.
        if (entry)
            entry->view->openPreferred();

        if (preview && (preview->current || !preview->source))
            return;
        if (entry && entry->current)
            return;

        // **Asked for again rather than kept.** An offer belongs to Transfer and is freed the
        // moment anything else reads a clipboard that has moved on - the paste action polls
        // for its state far more often than this page is opened.
        Transfer::Offer* offer = m_box.formContext().clipboard().offer();
        if (!offer)
            return;

        if (preview)
        {
            preview->page->show(*offer, preview->source->read);
            preview->current = true;
            return;
        }

        entry->view->show(*offer, entry->format);
        entry->current = true;
    }

    Dom::Dt::Section rootConfigBlueprint()
    {
        return {
            Dom::Dt::Value{ k_colorFormatKey, k_defaultColorFormat },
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
            .legacyThemeFileDefaults = &ClaFiApps::starterTheme(),
            .usePublisherThemes = true
        };
    }

    ClipboardTabs::ClipboardTabs(const CreateParams& params)
        :
        TabbedBox{ params, TabsOrientation::VerticalLeft, StripPadding{ 8.0f, 12.0f } },
        m_sidebarSplitter{ createSplitter(PanelSlot::Left) }
    {
        constexpr float k_minSidebarWidth = 112.0f;
        constexpr float k_minPageWidth = 200.0f;
        strip().setMinSize(MinSize{ k_minSidebarWidth, 0.0f });
        pageControl().setMinSize(MinSize{ k_minPageWidth, 0.0f });

        Dom::DomNodeBase& sidebarWidth = settingNode(appContext(), k_sidebarWidthKey, k_defaultSidebarWidth);
        const float width = sidebarWidth.get<float>();
        setBarExtent(PanelSlot::Left, std::isfinite(width) && width > 0.0f ? width : k_defaultSidebarWidth);
        onBarResize([&sidebarWidth](BarResizeEvent& event) {
            if (event.slot == PanelSlot::Left)
            {
                sidebarWidth.set(event.extent);
            }
        });
    }

    void ClipboardTabs::adjustChildPaint(AdjustPaintEvent& event)
    {
        if (&event.control() != &m_sidebarSplitter)
        {
            TabbedBox::adjustChildPaint(event);
        }
    }

    MainForm::MainForm(const CreateParams& params, PickLists picks)
        :
        WithBody{
            params,
            HostProps{
                UiElement::Dialog,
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
        body().pageControl().setStyle(UiElement::Page);
        setCurrentItem(body().pageControl());

        m_viewer = std::make_unique<Viewer>(body(), std::move(picks));
        m_clipboardChanged = formContext().clipboard().events()
            .connect<Transfer::ClipboardChangeEvent>([this](Transfer::ClipboardChangeEvent&) {
                m_viewer->refresh();
            });
    }

    MainForm::~MainForm() = default;
}
