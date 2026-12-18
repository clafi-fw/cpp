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
import ClaFi.Core.TextEngine.History;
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

        // Each replacement inherits its run's link, anchor and other formatting. The preview
        // applies these same replacements to its display copy.
        template<typename Replace>
        void formatRuns(const Text& article, const TextRange range, const TextLayer& change,
            Replace replace)
        {
            const Text selected = article.selectedText(range);
            std::size_t start = range.start;
            for (TextPiece& piece : selected.pieces())
            {
                if (piece.words.empty())
                    continue;
                piece.style = change.fields;
                piece.style.base = article.styles().find(change.style);
                const Text formatted{ TextPieces{ piece }, selected.styles() };
                replace(TextRange{ start, piece.words.size() }, formatted);
                start += piece.words.size();
            }
        }

        class ArticleStylePicker : public ComboBox
        {
        public:
            ArticleStylePicker(const CreateParams&, TextItems& choices, ArticleEditor&);
            std::wstring_view diagnosticText() const override { return L"ArticleStylePicker"; }
        protected:
            void showDropdown(Control& initiator) override;
        private:
            void collectStyles();
            void selectCurrentStyle();
        private:
            TextItems& m_choices;
            ArticleEditor& m_editor;
            ScopedEventConnection m_caretMoved{};
            bool m_picked{ false };
        };

        ArticleStylePicker::ArticleStylePicker(const CreateParams& params, TextItems& choices,
            ArticleEditor& editor)
            :
            ComboBox{ params, choices, MouseFocus::Keep, PlaceHolderText{ L"Style" },
                TooltipText{ L"Choose a text style" } },
            m_choices{ choices },
            m_editor{ editor }
        {
            collectStyles();
            onAdjustItemText([this](AdjustItemTextEvent& event) {
                const std::wstring& name = event.item().text().plainText();
                if (!name.empty())
                    event.text() = Text{ m_editor.text().styles(), StyledText{ name, name } };
            });
            onPreviewItem([this](PreviewItemEvent& event) {
                if (event.itemIndex() == itemIndex())
                    m_editor.clearStylePreview();
                else
                    m_editor.previewStyle(event.item().text().plainText());
            });
            onPick([this](ComboBoxPickEvent&) {
                m_picked = true;
            });
            m_caretMoved = editor.onCaretMove([this](CaretMoveEvent&) {
                if (!droppedDown())
                    selectCurrentStyle();
            });
        }

        void ArticleStylePicker::collectStyles()
        {
            m_choices.clear();
            const StyleSheet& styles = m_editor.text().styles();
            for (const StyleSheet* sheet = &styles; sheet; sheet = sheet->parent())
            {
                for (const TextStyle* style : sheet->styles())
                {
                    if (style == styles.find(style->name))
                        m_choices.emplace_back(Text{ style->name });
                }
            }
            selectCurrentStyle();
        }

        void ArticleStylePicker::selectCurrentStyle()
        {
            const std::wstring name = m_editor.currentStyle();
            // A mixed selection has no current style. Its placeholder gives the hover preview
            // an item to return to when the pointer leaves the list.
            const bool hasPlaceholder = !m_choices.empty() && m_choices.front().text().empty();
            if (name.empty() != hasPlaceholder)
            {
                if (name.empty())
                    m_choices.emplace(m_choices.begin(), PlaceHolderText{ L"Mixed styles" });
                else
                    m_choices.erase(m_choices.begin());
                invalidateFormAlign();
                invalidate();
            }
            for (std::size_t i = 0; i < m_choices.size(); ++i)
            {
                if (m_choices[i].text().plainText() == name)
                {
                    setItemIndex(i);
                    return;
                }
            }
            // Pasting rich text can introduce a named style while the picker is closed.
            m_choices.emplace_back(Text{ name });
            setItemIndex(m_choices.size() - 1);
            invalidateFormAlign();
        }

        void ArticleStylePicker::showDropdown(Control& initiator)
        {
            collectStyles();
            m_picked = false;
            ComboBox::showDropdown(initiator);
            m_editor.clearStylePreview();
            if (m_picked && !selectedItem()->text().empty())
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
            void connectSave(Control&);
            void save();
            void exportHtml();
            void report(std::wstring_view operation, const std::filesystem::path&,
                std::wstring_view reason);
        private:
            std::filesystem::path m_file;
            FileBytes m_loadedBytes{};
            TextItems m_styleChoices{};
            ArticleEditor* m_editor{};
            LabelWithTextLayout* m_status{};
            bool m_edited{ false };
        };

        ArticlePage::ArticlePage(const CreateParams& params, Panel& header,
            const std::filesystem::path& file, const StyleSheet& styles)
            :
            StackPanel{ params, Orientation::Vertical, Padding{ 0.0f }, Spacing{ 8.0f } },
            m_file{ file }
        {
            try
            {
                m_loadedBytes = bytesOf(file);
                const std::optional<Text> article = Articles::readProse(file, styles);
                m_editor = &add<ArticleEditor>(article ? *article : Text{ styles });
            }
            catch (const std::system_error& error)
            {
                header.setVisible(false);
                report(L"Could not open ", file, errorDescription(error.code()));
                return;
            }
            catch (const std::exception& error)
            {
                header.setVisible(false);
                report(L"Could not open ", file, fromUtf8(error.what()));
                return;
            }
            m_editor->onTextEdit([this](TextEditEvent&) {
                m_edited = true;
            });
            StackPanel& toolbar = header.createBody<StackPanel>(
                Orientation::Horizontal, Padding{ 0.0f }, Spacing{ 4.0f });
            toolbar.add<ToolButton>(Text{ BoldText{ L"B" } }, TooltipText{ L"Toggle bold" },
                Button::OnGetShortcut{ [](GetShortcutEvent& event) {
                    event.shortcut = k_boldShortcut;
                } },
                Button::OnClick{ [this](ClickEvent&) {
                    m_editor->toggleBold();
                } });
            toolbar.add<ToolButton>(Text{ ItalicText{ L"I" } }, TooltipText{ L"Toggle italic" },
                Button::OnGetShortcut{ [](GetShortcutEvent& event) {
                    event.shortcut = k_italicShortcut;
                } },
                Button::OnClick{ [this](ClickEvent&) {
                    m_editor->toggleItalic();
                } });
            toolbar.add<ArticleStylePicker>(m_styleChoices, *m_editor);
            for (const HistoryDirection direction : { HistoryDirection::Undo, HistoryDirection::Redo })
            {
                toolbar.add<HistoryButton>(direction, ButtonViewMode::IconOnly, IconSize{ 18.0f },
                    NavigationReach::No, MouseFocus::Keep);
            }
            // The toolbar belongs to this article even while another field has keyboard focus.
            toolbar.onGetActionState([this](GetActionStateEvent& event) {
                if (&event.action == &StdActions::undo || &event.action == &StdActions::redo)
                    m_editor->emitEvent(event);
            });
            toolbar.onActionClick([this](ActionClickEvent& event) {
                if (&event.action == &StdActions::undo || &event.action == &StdActions::redo)
                {
                    m_editor->trySetFocus();
                    m_editor->emitEvent(event);
                }
            });
            toolbar.connectEvent([this](GetEditHistoryEvent& event) {
                event.history = m_editor;
            });
            StackPanel& files = header.createRightBar<StackPanel>(
                Orientation::Horizontal, Padding{ 0.0f }, Spacing{ 4.0f });
            connectSave(*this);
            connectSave(header);
            files.add<ToolButton>(StdActions::save, L"Save article");
            files.add<ToolButton>(L"Export HTML", EndIcon::OpensWindow, Button::OnClick{ [this](ClickEvent&) {
                exportHtml();
            } });
        }

        void ArticlePage::focusChanged()
        {
            StackPanel::focusChanged();
            if (!isFocused() && m_edited)
                save();
        }

        // The header and the editor live in separate branches of the page.
        void ArticlePage::connectSave(Control& target)
        {
            target.onGetActionState([](GetActionStateEvent& event) {
                if (&event.action == &StdActions::save)
                    event.claim({});
            });
            target.onActionClick([this](ActionClickEvent& event) {
                if (&event.action == &StdActions::save)
                    save();
            });
        }

        void ArticlePage::save()
        {
            FileBytes written;
            const std::wstring reason = FileWriter::writeNow(m_file, [&](const auto& temporary) {
                if (bytesOf(m_file) != m_loadedBytes)
                {
                    throw std::runtime_error{ "The article changed on disk. Reopen the page to edit the saved version." };
                }
                Articles::writeOrThrow(m_editor->text(), temporary);
                written = bytesOf(temporary);
                return written.has_value();
            });
            if (!reason.empty())
            {
                report(L"Could not save ", m_file, reason);
                return;
            }
            m_edited = false;
            m_loadedBytes = std::move(written);
            report(L"Saved ", m_file, {});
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
                report(L"Could not export to ", *path, L"Choose an .html or .htm file.");
                return;
            }
            const std::string html = Articles::proseHtml(m_editor->text(), m_file.stem().wstring());
            const std::wstring reason = FileWriter::writeNow(*path, [&](const auto& temporary) {
                writeFileBytesOrThrow(temporary, html, std::ios::binary | std::ios::out);
                return true;
            });
            report(reason.empty() ? L"Exported to " : L"Could not export to ", *path, reason);
        }

        void ArticlePage::report(const std::wstring_view operation,
            const std::filesystem::path& file, const std::wstring_view reason)
        {
            if (!m_status)
            {
                m_status = &add<LabelWithTextLayout>(WordWrap::Yes);
            }
            const MessageIcon icon = reason.empty() ? MessageIcon::None : MessageIcon::Error;
            m_status->text() = Text{ Icons::messageText(icon, operation), appContext().fileLink(file) };
            if (!reason.empty())
            {
                m_status->text() << L". " << reason;
            }
            invalidateFormAlign();
        }
    }

    ArticleEditor::ArticleEditor(const CreateParams& params, const Text& article)
        :
        TextBox{ params, WordWrap::Yes, MinSize{ 0.0f, 240.0f }, Padding{ 4.0f },
            PlaceHolderText{ L"Write your article" } }
    {
        text() = article;
    }

    TextRange ArticleEditor::formatRange() const
    {
        TextRange range = selection();
        const std::wstring& words = text().plainText();
        if (!range.length && !words.empty())
        {
            // At a paragraph start, typing inherits from the character to the right.
            const bool next = range.start < words.size()
                && (range.start == 0 || words[range.start - 1] == k_endLine);
            range = { next ? range.start : range.start - 1, 1 };
        }
        return range;
    }

    template<typename Value>
    void ArticleEditor::toggle(std::optional<Value> TextStyle::* field, const Value enabled,
        const Value normal, const std::wstring_view what)
    {
        const TextRange range = formatRange();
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
            text().selectedText(range).forEachRun([&](const TextRunView& run) {
                const Value* value = run.style.stated(field);
                if (!value)
                    value = fallback;
                active = active && value && *value == enabled;
            });
        }
        TextLayer change;
        change.fields.*field = active ? normal : enabled;
        format(change, Text{ what });
    }

    void ArticleEditor::toggleBold()
    {
        toggle(&TextStyle::fontWeight, FontWeight::Bold, FontWeight::Normal, L"Toggle bold");
    }

    void ArticleEditor::toggleItalic()
    {
        toggle(&TextStyle::fontStyle, FontStyle::Italic, FontStyle::Normal, L"Toggle italic");
    }

    std::wstring ArticleEditor::currentStyle() const
    {
        if (!typingStyle().style.empty())
        {
            return typingStyle().style;
        }
        const TextRange range = formatRange();
        if (!range.length)
            return std::wstring{ TextStyles::Body };
        std::wstring_view name;
        bool mixed = false;
        text().forEachRun([&](const TextRunView& run) {
            if (mixed || run.range.end() <= range.start || run.range.start >= range.end())
                return;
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
        m_preview.emplace(text());
        if (range.length)
        {
            formatRuns(text(), range, TextLayer{ .style = std::wstring{ name } },
                [this](const TextRange run, const Text& formatted) {
                    m_preview->replaceText(run, formatted);
                });
        }
        else
        {
            // The style's name samples the next words at a bare caret.
            TextLayer typing = typingStyle();
            typing.style = name;
            const Text sample{ text().styles(), ScopedText<const std::wstring_view&>{ typing, name } };
            m_preview->replaceText(range, sample);
        }
        invalidateFormAlign();
        invalidate();
    }

    void ArticleEditor::clearStylePreview()
    {
        if (!m_preview)
            return;
        m_preview.reset();
        invalidateFormAlign();
        invalidate();
    }

    void ArticleEditor::adjustText(AdjustTextEvent& event) const
    {
        if (m_preview)
            event.contribute(*m_preview);
        else
            TextBox::adjustText(event);
    }

    void ArticleEditor::applyStyle(const std::wstring_view name)
    {
        if (text().styles().find(name) && currentStyle() != name)
        {
            const Text what{ L"Apply style ", ColoredText{ InkWell::accentInk(), name } };
            format(TextLayer{ .style = std::wstring{ name } }, what);
        }
    }

    void ArticleEditor::format(const TextLayer& change, const Text& what)
    {
        trySetFocus();
        const TextRange range = selection();
        if (!range.length)
        {
            TextLayer typing = typingStyle();
            if (!change.style.empty())
            {
                typing.style = change.style;
            }
            if (change.fields.fontWeight)
            {
                typing.fields.fontWeight = change.fields.fontWeight;
            }
            if (change.fields.fontStyle)
            {
                typing.fields.fontStyle = change.fields.fontStyle;
            }
            setTypingStyle(typing, what);
            return;
        }
        const EditSelection landing{ .range = range, .caretOnLeft = caretPos() == range.start };
        EditKind kind = EditKind::Replace;
        formatRuns(text(), range, change, [&](const TextRange run, const Text& formatted) {
            applyEdit(run, formatted, kind, what, landing);
            kind = EditKind::Automatic;
        });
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
