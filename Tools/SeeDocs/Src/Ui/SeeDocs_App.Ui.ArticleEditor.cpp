module SeeDocs_App.Ui.ArticleEditor;

import SeeDocs_App.Ui.FileWriter;
import SeeDocs_App.Articles;

import ClaFi.Controls.Button;
import ClaFi.Controls.ComboBox;
import ClaFi.Controls.HistoryButton;
import ClaFi.Controls.Label;
import ClaFi.Controls.Panel;
import ClaFi.Controls.Stack;
import ClaFi.Controls.TextBox;
import ClaFi.Controls.TextItems;
import ClaFi.StdActions;
import ClaFi.Icons.MessageIcons;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.Foundation.EditHistory;
import ClaFi.Core.System.Events;
import ClaFi.Core.TextEngine.StyleSheet;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.InkWell;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace SeeDocs_App::Ui
{
    using namespace ClaFi;
    using namespace ClaFi::Controls;

    namespace
    {
        constexpr Shortcut k_boldShortcut{ L'B', { .ctrl = true } };
        constexpr Shortcut k_italicShortcut{ L'I', { .ctrl = true } };

        using FileBytes = std::optional<std::string>;

        [[nodiscard]] FileBytes bytesOf(const std::filesystem::path& file)
        {
            std::string bytes;
            const std::error_code error = readFileBytes(file, bytes);
            if (error == std::errc::no_such_file_or_directory)
            {
                return std::nullopt;
            }
            if (error)
            {
                throw std::system_error{ error };
            }
            return bytes;
        }

        class ArticleStylePicker : public ComboBox
        {
        public:
            ArticleStylePicker(const CreateParams&, TextItems& styleChoices, ArticleEditor&);
            std::wstring_view diagnosticText() const override { return L"ArticleStylePicker"; }
        protected:
            void showDropdown(Control& initiator) override;
        private:
            void collectStyles();
            void syncSelectionToEditorStyle();
        private:
            TextItems& m_styleChoices;
            ArticleEditor& m_editor;
            ScopedEventConnection m_caretMoveConnection{};
            bool m_stylePicked{ false };
        };

        ArticleStylePicker::ArticleStylePicker(const CreateParams& params, TextItems& styleChoices,
            ArticleEditor& editor)
            :
            ComboBox{ params, styleChoices, MouseFocus::Keep, PlaceholderText{ L"Style" },
                TooltipText{ L"Choose a text style" } },
            m_styleChoices{ styleChoices },
            m_editor{ editor }
        {
            collectStyles();
            onAdjustItemText([this](AdjustItemTextEvent& event) {
                const std::wstring& name = event.item().text().plainText();
                if (!name.empty())
                    event.text() = Text{ m_editor.text().styles(), StyledText{ name, name } };
            });
            onItemPreview([this](ComboBox::ItemPreviewEvent& event) {
                if (event.itemIndex() == selectedItemIndex())
                    m_editor.clearStylePreview();
                else
                    m_editor.previewStyle(event.item().text().plainText());
            });
            onPick([this](ComboBoxPickEvent&) {
                m_stylePicked = true;
            });
            m_caretMoveConnection = editor.onCaretMove([this](CaretMoveEvent&) {
                if (!isDropdownOpen())
                    syncSelectionToEditorStyle();
            });
        }

        void ArticleStylePicker::collectStyles()
        {
            m_styleChoices.clear();
            const StyleSheet& styles = m_editor.text().styles();
            for (const StyleSheet* sheet = &styles; sheet; sheet = sheet->parent())
            {
                for (const TextStyle* style : sheet->namedStyles())
                {
                    if (style == styles.find(style->name))
                        m_styleChoices.emplace_back(Text{ style->name });
                }
            }
            syncSelectionToEditorStyle();
        }

        void ArticleStylePicker::syncSelectionToEditorStyle()
        {
            const std::wstring name = m_editor.currentStyleName();
            // A mixed selection has no current style. Its placeholder gives the hover preview
            // an item to return to when the pointer leaves the list.
            const bool hasPlaceholder = !m_styleChoices.empty() &&
                m_styleChoices.front().text().empty();
            if (name.empty() != hasPlaceholder)
            {
                if (name.empty())
                    m_styleChoices.emplace(m_styleChoices.begin(),
                        PlaceholderText{ L"Mixed styles" });
                else
                    m_styleChoices.erase(m_styleChoices.begin());
                invalidateFormAlign();
            }
            for (std::size_t i = 0; i < m_styleChoices.size(); ++i)
            {
                if (m_styleChoices[i].text().plainText() == name)
                {
                    setSelectedItemIndex(i);
                    return;
                }
            }
            // Pasting rich text can introduce a named style while the picker is closed.
            m_styleChoices.emplace_back(Text{ name });
            setSelectedItemIndex(m_styleChoices.size() - 1);
            invalidateFormAlign();
        }

        void ArticleStylePicker::showDropdown(Control& initiator)
        {
            collectStyles();
            m_stylePicked = false;
            ComboBox::showDropdown(initiator);
            m_editor.clearStylePreview();
            if (m_stylePicked && !selectedItem()->text().empty())
                m_editor.applyStyle(selectedItem()->text().plainText());
        }

        class ArticlePage : public StackPanel
        {
        public:
            ArticlePage(const CreateParams&, Panel& header, const std::filesystem::path&,
                const StyleSheet&);
        protected:
            void focusChanged() override;
        private:
            void bindSaveAction(Control&);
            void save();
            void exportHtml();
            void showFileStatus(std::wstring_view operation, const std::filesystem::path&,
                std::wstring_view reason);
        private:
            std::filesystem::path m_file;
            FileBytes m_baselineFileBytes{};
            TextItems m_styleChoices{};
            ArticleEditor* m_editor{};
            LabelWithTextLayout* m_statusLabel{};
            bool m_hasUnsavedEdits{ false };
        };

        ArticlePage::ArticlePage(const CreateParams& params, Panel& header,
            const std::filesystem::path& file, const StyleSheet& styles)
            :
            StackPanel{ params, Orientation::Vertical, Padding{ 0.0f }, Spacing{ 8.0f } },
            m_file{ file }
        {
            try
            {
                m_baselineFileBytes = bytesOf(file);
                const std::optional<Text> article = Articles::readProse(file, styles);
                m_editor = &add<ArticleEditor>(article ? *article : Text{ styles });
            }
            catch (const std::system_error& error)
            {
                header.hide();
                showFileStatus(L"Could not open ", file, errorDescription(error.code()));
                return;
            }
            catch (const std::exception& error)
            {
                header.hide();
                showFileStatus(L"Could not open ", file, fromUtf8(error.what()));
                return;
            }
            m_editor->onTextEdit([this](TextEditEvent&) {
                m_hasUnsavedEdits = true;
            });
            StackPanel& toolbar = header.createBody<StackPanel>(
                Orientation::Horizontal, Padding{ 0.0f }, Spacing{ 4.0f });
            toolbar.add<ToolButton>(Text{ BoldText{ L"B" } }, TooltipText{ L"Toggle bold" },
                Button::OnGetShortcut{ reportShortcut(k_boldShortcut) },
                makeOnEvent<ClickEvent>(m_editor, &ArticleEditor::toggleBold));
            toolbar.add<ToolButton>(Text{ ItalicText{ L"I" } }, TooltipText{ L"Toggle italic" },
                Button::OnGetShortcut{ reportShortcut(k_italicShortcut) },
                makeOnEvent<ClickEvent>(m_editor, &ArticleEditor::toggleItalic));
            toolbar.add<ArticleStylePicker>(m_styleChoices, *m_editor);
            for (const HistoryDirection direction : { HistoryDirection::Undo, HistoryDirection::Redo })
            {
                toolbar.add<HistoryButton>(direction, ButtonLayout::IconOnly, IconSize{ 18.0f },
                    NavigationReach::No, MouseFocus::Keep);
            }
            // The toolbar belongs to this article even while another field has keyboard focus.
            StdActions::bindHistoryActions(toolbar, [this] { return m_editor; }, m_editor);
            StackPanel& files = header.createRightBar<StackPanel>(
                Orientation::Horizontal, Padding{ 0.0f }, Spacing{ 4.0f });
            bindSaveAction(*this);
            bindSaveAction(header);
            files.add<ToolButton>(StdActions::save, L"Save article");
            files.add<ToolButton>(L"Export HTML", EndIcon::OpensWindow,
            makeOnEvent<ClickEvent>(this, &ArticlePage::exportHtml));
        }

        void ArticlePage::focusChanged()
        {
            StackPanel::focusChanged();
            if (!isFocused() && m_hasUnsavedEdits)
                save();
        }

        // The header and the editor live in separate branches of the page.
        void ArticlePage::bindSaveAction(Control& target)
        {
            bindAction(target, StdActions::save, [] { return true; }, [this] { save(); });
        }

        void ArticlePage::save()
        {
            FileBytes written;
            const std::wstring reason = FileWriter::writeNow(m_file, [&](const auto& temporary) {
                if (bytesOf(m_file) != m_baselineFileBytes)
                {
                    throw std::runtime_error{ "The article changed on disk. Reopen the page to edit the saved version." };
                }
                Articles::writeOrThrow(m_editor->text(), temporary);
                written = bytesOf(temporary);
                return written.has_value();
            });
            if (!reason.empty())
            {
                showFileStatus(L"Could not save ", m_file, reason);
                return;
            }
            m_hasUnsavedEdits = false;
            m_baselineFileBytes = std::move(written);
            showFileStatus(L"Saved ", m_file, {});
        }

        void ArticlePage::exportHtml()
        {
            const std::wstring name = m_file.stem().wstring() + L".html";
            const std::optional<std::filesystem::path> path =
                Platform::pickSaveFile(&form(), L"Export HTML", name);
            if (!path)
            {
                return;
            }
            std::wstring extension = path->extension().wstring();
            foldCase(extension);
            if (extension != L".html" && extension != L".htm")
            {
                showFileStatus(L"Could not export to ", *path, L"Choose an .html or .htm file.");
                return;
            }
            const std::string html = Articles::proseHtml(m_editor->text(), m_file.stem().wstring());
            const std::wstring reason = FileWriter::writeNow(*path, [&](const auto& temporary) {
                writeFileBytesOrThrow(temporary, html, std::ios::binary | std::ios::out);
                return true;
            });
            showFileStatus(reason.empty() ? L"Exported to " : L"Could not export to ",
                *path, reason);
        }

        void ArticlePage::showFileStatus(const std::wstring_view operation,
            const std::filesystem::path& file, const std::wstring_view reason)
        {
            if (!m_statusLabel)
            {
                m_statusLabel = &add<LabelWithTextLayout>(WordWrap::Yes);
            }
            const Text link = appContext().fileLink(file);
            m_statusLabel->text() = reason.empty()
                ? Text{ operation, link }
                : Icons::fileErrorText(operation, link, {}, MessageIcon::Error, reason);
            invalidateFormAlign();
        }
    }

    ArticleEditor::ArticleEditor(const CreateParams& params, const Text& article)
        :
        TextBox{ params, WordWrap::Yes, MinSize{ 0.0f, 240.0f }, Padding{ 4.0f },
            PlaceholderText{ L"Write your article" } }
    {
        text() = article;
    }

    TextRange ArticleEditor::styleQueryRange() const
    {
        const TextRange range = selection();
        return range.length ? range : text().formattingRangeAt(range.start);
    }

    template<typename Value>
    void ArticleEditor::toggleStyleField(std::optional<Value> TextStyle::* field,
        const Value enabled, const Value normal, const std::wstring_view stepName)
    {
        const TextRange range = styleQueryRange();
        const TextLayer& typing = typingStyle();
        const TextStyle* base = text().styles().find(typing.style);
        const Value* pending = typing.fields.stated(field);
        if (!pending && base)
            pending = base->stated(field);
        bool active = false;
        if (pending)
            active = *pending == enabled;
        else
        {
            const TextStyle& body = text().styles().body();
            const Value* fallback = body.stated(field);
            active = range.length || (fallback && *fallback == enabled);
            text().forEachRun(range, [&](const TextRunView& run) {
                const Value* value = run.style.stated(field);
                if (!value)
                    value = fallback;
                active = active && value && *value == enabled;
            });
        }
        TextLayer change;
        change.fields.*field = active ? normal : enabled;
        applyFormatting(change, Text{ stepName });
    }

    void ArticleEditor::toggleBold()
    {
        toggleStyleField(&TextStyle::fontWeight, FontWeight::Bold, FontWeight::Normal,
            L"Toggle bold");
    }

    void ArticleEditor::toggleItalic()
    {
        toggleStyleField(&TextStyle::fontStyle, FontStyle::Italic, FontStyle::Normal,
            L"Toggle italic");
    }

    std::wstring ArticleEditor::currentStyleName() const
    {
        if (!typingStyle().style.empty())
        {
            return typingStyle().style;
        }
        const TextRange range = styleQueryRange();
        if (!range.length)
            return std::wstring{ TextStyles::Body };
        std::wstring_view name;
        bool mixed = false;
        text().forEachRun(range, [&](const TextRunView& run) {
            if (mixed)
            {
                return;
            }
            const std::wstring_view style = run.style.base && !run.style.base->name.empty()
                ? std::wstring_view{ run.style.base->name } : TextStyles::Body;
            mixed = !name.empty() && name != style;
            name = style;
        });
        return mixed ? std::wstring{} : std::wstring{ name };
    }

    void ArticleEditor::previewStyle(const std::wstring_view name)
    {
        const TextRange range = selection();
        m_stylePreviewText.emplace(text());
        if (range.length)
        {
            m_stylePreviewText->formatRange(range, TextLayer{ .style = std::wstring{ name } });
        }
        else
        {
            // The style's name samples the next words at a bare caret.
            const TextLayer typing = text().formattedLayer(typingStyle(),
                TextLayer{ .style = std::wstring{ name } });
            const Text sample{ text().styles(), ScopedText<const std::wstring_view&>{ typing, name } };
            m_stylePreviewText->replaceText(range, sample);
        }
        invalidateFormAlign();
    }

    void ArticleEditor::clearStylePreview()
    {
        if (!m_stylePreviewText)
            return;
        m_stylePreviewText.reset();
        invalidateFormAlign();
    }

    void ArticleEditor::adjustText(AdjustTextEvent& event) const
    {
        if (m_stylePreviewText)
            event.contribute(*m_stylePreviewText);
        else
            TextBox::adjustText(event);
    }

    void ArticleEditor::applyStyle(const std::wstring_view name)
    {
        if (text().styles().find(name) && currentStyleName() != name)
        {
            const Text stepName{ L"Apply style ", ColoredText{ InkWell::accentInk(), name } };
            applyFormatting(TextLayer{ .style = std::wstring{ name } }, stepName);
        }
    }

    void ArticleEditor::applyFormatting(const TextLayer& change, const Text& stepName)
    {
        trySetFocus();
        formatSelection(change, stepName);
    }

    void ArticleEditor::editModeKeyDown(KeyDownEvent& event)
    {
        if (k_boldShortcut.matches(event))
            toggleBold();
        else if (k_italicShortcut.matches(event))
            toggleItalic();
        else
        {
            TextBox::editModeKeyDown(event);
            return;
        }
        event.handled = true;
    }

    void ArticleEditor::textEdited()
    {
        clearStylePreview();
        TextBox::textEdited();
    }

    StackPanel& addArticleEditor(SingleSelectionStackView& parent, Panel& header,
        const std::filesystem::path& file, const StyleSheet& styles)
    {
        return parent.add<ArticlePage>(header, file, styles);
    }
}
