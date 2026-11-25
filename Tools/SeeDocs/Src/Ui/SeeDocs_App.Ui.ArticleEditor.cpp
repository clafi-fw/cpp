module SeeDocs_App.Ui.ArticleEditor;

import SeeDocs_App.Ui.FileWriter;
import SeeDocs_App.Articles;
import SeeDocs_App.Surface;

import ClaFi.Controls.Button;
import ClaFi.Controls.Label;
import ClaFi.Controls.Stack;
import ClaFi.Controls.TextBox;
import ClaFi.Controls.Base.WithEditMode;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.History;
import ClaFi.Core.TextEngine.StyleSheet;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace SeeDocs_App::Ui
{
    using namespace ClaFi;
    using namespace ClaFi::Controls;

    namespace
    {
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

        template<typename Value>
        void toggleStyle(TextPieces& pieces, std::optional<Value> TextStyle::* field,
            const Value enabled, const Value normal)
        {
            const bool alreadySet = std::ranges::all_of(pieces, [&](const TextPiece& piece) {
                const Value* value = piece.style.stated(field);
                return piece.words.empty() || (value && *value == enabled);
            });
            for (TextPiece& piece : pieces)
            {
                if (!piece.words.empty())
                {
                    piece.style = {};
                    piece.style.*field = alreadySet ? normal : enabled;
                }
            }
        }

        class ProseBox : public TextBox
        {
        public:
            using TextBox::TextBox;
        public:
            std::function<void()> accept{};
            bool richText{ true };
        protected:
            void editModeEntered(EditModeEntry) override;
            void editModeLeft(bool accepted) override;
            void editModeKeyDown(KeyDownEvent&) override;
            void charPress(CharPressEvent&) override;
        private:
            Text m_original{};
        };

        void ProseBox::editModeEntered(const EditModeEntry entry)
        {
            TextBox::editModeEntered(entry);
            m_original = text();
        }

        void ProseBox::editModeLeft(const bool accepted)
        {
            TextBox::editModeLeft(accepted);
            if (accepted && accept && text() != m_original)
            {
                accept();
            }
            else if (!accepted && text() != m_original)
            {
                text() = m_original;
            }
        }

        void ProseBox::editModeKeyDown(KeyDownEvent& event)
        {
            if (!richText || !event.modifiers.ctrl || event.modifiers.alt || event.modifiers.shift
                || (event.key != L'B' && event.key != L'I') || selection().length == 0)
            {
                TextBox::editModeKeyDown(event);
                return;
            }
            const TextRange range = selection();
            const Text selected = text().selectedText(range);
            TextPieces pieces = selected.pieces();
            if (event.key == L'B')
            {
                toggleStyle(pieces, &TextStyle::fontWeight, FontWeight::Bold, FontWeight::Normal);
            }
            else
            {
                toggleStyle(pieces, &TextStyle::fontStyle, FontStyle::Italic, FontStyle::Normal);
            }
            // Replacing one run at a time keeps its link and other formatting on its own words.
            std::size_t start = range.start;
            EditKind kind = EditKind::Replace;
            for (const TextPiece& piece : pieces)
            {
                if (piece.words.empty())
                {
                    continue;
                }
                const Text formatted{ TextPieces{ piece }, selected.styles() };
                applyEdit({ start, piece.words.size() }, formatted, kind, {},
                    EditSelection{ .range = range });
                start += piece.words.size();
                kind = EditKind::Automatic;
            }
            event.handled = true;
        }

        void ProseBox::charPress(CharPressEvent& event)
        {
            if (event.character() != Keys::Return)
            {
                TextBox::charPress(event);
            }
        }

        class ArticleEditor : public StackPanel
        {
        public:
            ArticleEditor(const CreateParams&, const std::filesystem::path& file,
                const StyleSheet& styles);
        private:
            ProseBox& field(StackPanel& parent, std::wstring_view style,
                std::wstring_view placeholder, const Text& words);
            void addBlock(const Articles::Block&);
            void append(bool heading);
            [[nodiscard]] Articles::Article draft() const;
            void save();
            void exportHtml();
            void report(std::wstring_view operation, const std::filesystem::path& file,
                std::wstring_view reason);
        private:
            std::filesystem::path m_file;
            const StyleSheet& m_styles;
            FileBytes m_loadedBytes{};
            Articles::Article m_article{};
            ProseBox* m_title{};
            ProseBox* m_lead{};
            StackPanel* m_blocks{};
            std::vector<ProseBox*> m_fields{};
            LabelWithTextLayout* m_status{};
        };

        ArticleEditor::ArticleEditor(const CreateParams& params, const std::filesystem::path& file,
            const StyleSheet& styles)
            :
            StackPanel{ params, Orientation::Vertical, Padding{ 0.0f }, Spacing{ 8.0f } },
            m_file{ file },
            m_styles{ styles }
        {
            try
            {
                m_loadedBytes = bytesOf(file);
                const std::optional<Articles::Article> article = Articles::readProse(file, styles);
                m_article = article.value_or(Articles::Article{
                    .title = file.stem().wstring(), .lead = Text{ styles }
                });
            }
            catch (const std::system_error& error)
            {
                report(L"Could not open ", file, errorDescription(error.code()));
                return;
            }
            catch (const std::exception& error)
            {
                report(L"Could not open ", file, fromUtf8(error.what()));
                return;
            }
            m_title = &field(*this, TextStyles::Title, L"Article title", Text{ styles, m_article.title });
            m_title->richText = false;
            m_lead = &field(*this, TextStyles::SubTitle, L"Lead", m_article.lead);
            m_blocks = &add<StackPanel>(Orientation::Vertical, Padding{ 0.0f }, Spacing{ 8.0f });
            for (const Articles::Block& block : m_article.blocks)
            {
                addBlock(block);
            }
            StackPanel& bar = add<StackPanel>(Orientation::Horizontal, Spacing{ 8.0f });
            bar.add<Button>(L"Add paragraph", Button::OnClick{ [this](ClickEvent&) {
                append(false);
            } });
            bar.add<Button>(L"Add heading", Button::OnClick{ [this](ClickEvent&) {
                append(true);
            } });
            bar.add<Button>(L"Save article", Button::OnClick{ [this](ClickEvent&) {
                save();
            } });
            bar.add<Button>(L"Export HTML", EndIcon::OpensWindow, Button::OnClick{ [this](ClickEvent&) {
                exportHtml();
            } });
        }

        ProseBox& ArticleEditor::field(StackPanel& parent, const std::wstring_view style,
            const std::wstring_view placeholder, const Text& words)
        {
            ProseBox& box = parent.add<ProseBox>(TextFormat{ style }, PlaceHolderText{ placeholder },
                EditModeSwitching::Yes, Padding{ 4.0f });
            box.text() = words;
            box.accept = [this]() {
                save();
            };
            return box;
        }

        void ArticleEditor::addBlock(const Articles::Block& block)
        {
            if (const auto* paragraph = std::get_if<Articles::Paragraph>(&block))
            {
                m_fields.push_back(&field(*m_blocks, TextStyles::Body, L"Paragraph", paragraph->text));
                return;
            }
            const auto& heading = std::get<Articles::Heading>(block);
            constexpr std::array k_headingStyles{
                TextStyles::Heading, TextStyles::SubHeading, TextStyles::Section
            };
            const std::size_t level = std::clamp<std::size_t>(heading.level, 1, k_headingStyles.size());
            m_fields.push_back(&field(*m_blocks, k_headingStyles[level - 1], L"Heading", heading.text));
        }

        void ArticleEditor::append(const bool heading)
        {
            if (heading)
            {
                m_article.blocks.emplace_back(Articles::Heading{ .text = Text{ m_styles } });
            }
            else
            {
                m_article.blocks.emplace_back(Articles::Paragraph{ Text{ m_styles } });
            }
            addBlock(m_article.blocks.back());
            ProseBox& box = *m_fields.back();
            box.setFocus();
            box.setEditMode(EditMode::Yes);
            box.scrollIntoViewOnAlign();
            invalidateFormAlign();
        }

        Articles::Article ArticleEditor::draft() const
        {
            Articles::Article article = m_article;
            article.title = m_title->text().plainText();
            article.lead = m_lead->text();
            std::set<std::wstring> anchors;
            for (const Articles::Block& block : article.blocks)
            {
                if (const auto* heading = std::get_if<Articles::Heading>(&block))
                {
                    anchors.insert(heading->anchor);
                }
            }
            for (std::size_t i = 0; i < article.blocks.size(); ++i)
            {
                const Text& words = m_fields[i]->text();
                if (auto* paragraph = std::get_if<Articles::Paragraph>(&article.blocks[i]))
                {
                    paragraph->text = words;
                    continue;
                }
                auto& heading = std::get<Articles::Heading>(article.blocks[i]);
                heading.text = words;
                if (heading.anchor.empty() && !words.empty())
                {
                    std::wstring stem = slug(words.plainText());
                    if (stem.empty())
                    {
                        stem = L"heading";
                    }
                    heading.anchor = stem;
                    for (std::size_t suffix = 2; !anchors.insert(heading.anchor).second; ++suffix)
                    {
                        heading.anchor = stem + L"-" + std::to_wstring(suffix);
                    }
                }
            }
            return article;
        }

        void ArticleEditor::save()
        {
            Articles::Article article = draft();
            FileBytes written;
            const std::wstring reason = FileWriter::writeNow(m_file, [&](const auto& temporary) {
                if (bytesOf(m_file) != m_loadedBytes)
                {
                    throw std::runtime_error{ "The article changed on disk. Reopen the page to edit the saved version." };
                }
                Articles::writeOrThrow(article, temporary);
                written = bytesOf(temporary);
                return written.has_value();
            });
            if (!reason.empty())
            {
                report(L"Could not save ", m_file, reason);
                return;
            }
            m_article = std::move(article);
            m_loadedBytes = std::move(written);
            report(L"Saved ", m_file, {});
        }

        void ArticleEditor::exportHtml()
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
            const std::string html = Articles::proseHtml(draft(), m_file.stem().wstring());
            const std::wstring reason = FileWriter::writeNow(*path, [&](const auto& temporary) {
                writeFileBytesOrThrow(temporary, html, std::ios::binary | std::ios::out);
                return true;
            });
            report(reason.empty() ? L"Exported to " : L"Could not export to ", *path, reason);
        }

        void ArticleEditor::report(const std::wstring_view operation,
            const std::filesystem::path& file, const std::wstring_view reason)
        {
            if (!m_status)
            {
                m_status = &add<LabelWithTextLayout>(WordWrap::Yes);
            }
            m_status->text() = Text{ operation, appContext().fileLink(file) };
            if (!reason.empty())
            {
                m_status->text() << L". " << reason;
            }
            invalidateFormAlign();
        }
    }

    StackPanel& addArticleEditor(SingleSelectionStackView& parent, const std::filesystem::path& file,
        const StyleSheet& styles)
    {
        return parent.add<ArticleEditor>(file, styles);
    }
}
