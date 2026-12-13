module PascalScripts_App.ScriptsBrowser;

import PascalScripts_App.Language;
import PascalScripts_App.ScriptPage;
import PascalScripts_App.Scripts;

import ClaFi.Browser.Control;
import ClaFi.Documents.Browser;
import ClaFi.Documents.Folder;
import ClaFi.Documents.Page;

import ClaFi.Controls.Base.ButtonBase;
import ClaFi.Controls.Base.Container;
import ClaFi.Controls.Base.PanelBase;
import ClaFi.Controls.Base.StackBase;
import ClaFi.Controls.Button;
import ClaFi.Controls.InPlaceEdit;
import ClaFi.Controls.Label;
import ClaFi.Controls.Menu;
import ClaFi.Controls.PageControl;
import ClaFi.Controls.Panel;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.Stack;
import ClaFi.Controls.TabbedBox;
import ClaFi.Controls.TabStrip;
import ClaFi.Controls.TextBox;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.DomEngine;
import ClaFi.Core.Dom_StdSerializers;
import ClaFi.Core.Foundation;
import ClaFi.Core.Syntax.Completion;
import ClaFi.Core.Syntax.Languages;
import ClaFi.Core.Syntax.Lexer;
import ClaFi.Core.Syntax.Types;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.StdLib;

namespace PascalScripts_App
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;
    using Documents::DocumentPropertiesTarget;

    namespace
    {
        constexpr std::wstring_view k_blanks = L" \t\u00A0";
        using BrowserTabs = ContainerBase::ControlsAs<Browser::BrowserTab>;

        [[nodiscard]] std::wstring_view trimmed(const std::wstring_view text)
        {
            const std::size_t start = text.find_first_not_of(k_blanks);
            if (start == text.npos)
            {
                return text.substr(text.size());
            }
            return text.substr(start, text.find_last_not_of(k_blanks) + 1 - start);
        }

        [[nodiscard]] bool sameName(const std::wstring_view left, const std::wstring_view right)
        {
            return Syntax::completionNamesEqual(Syntax::Languages::Pascal, left, right);
        }

        [[nodiscard]] bool commentsOnly(const std::wstring_view line, const Syntax::Tokens& tokens)
        {
            std::size_t pos = 0;
            for (const Syntax::Token& token : tokens)
            {
                if (token.kind != Syntax::TokenKind::Comment
                    || line.find_first_not_of(k_blanks, pos) < token.range.start)
                {
                    return false;
                }
                pos = token.range.end();
            }
            return line.find_first_not_of(k_blanks, pos) == line.npos;
        }

        struct TitleField
        {
            const Syntax::TitleKey& key;
            PromptBox& box;
            std::optional<std::wstring_view> original{};
        };

        struct TitleLine
        {
            TitleField& field;
            TextRange line;
            TextRange value;
        };

        class ScriptPropertiesPanel : public Documents::DocumentPropertiesPanel
        {
        public:
            ScriptPropertiesPanel(const CreateParams&, const Syntax::TitleBlock& block,
                BrowserTabs tabs);
        public:
            [[nodiscard]] bool readProperties(const DocumentPropertiesTarget&,
                Control& owner) override;
            [[nodiscard]] bool writeProperties(const DocumentPropertiesTarget&,
                Control& acceptButton) override;
        private:
            void addField(const Syntax::TitleKey& key, bool readOnly);
            void readLines();
            void readLine(std::wstring_view line, TextRange range);
            [[nodiscard]] std::wstring editedHeader(std::size_t length) const;
            [[nodiscard]] bool saveFile(const DocumentPropertiesTarget&, Control& acceptButton,
                std::size_t length, std::wstring_view header);
        private:
            const Syntax::TitleBlock& m_block;
            BrowserTabs m_tabs;
            ScrollBox& m_scroll;
            StackPanel& m_fields;
            Tab& m_tab;
            std::wstring m_script{};
            std::vector<TitleField> m_entries{};
            std::vector<TitleLine> m_lines{};
        };

        [[nodiscard]] std::wstring toggleValue(const std::wstring_view text,
            const std::wstring_view choice)
        {
            std::wstring result;
            bool found = false;
            for (const auto part : std::views::split(text, L','))
            {
                const std::wstring_view value = trimmed({ part.begin(), part.end() });
                if (sameName(value, choice))
                {
                    found = true;
                }
                else if (!value.empty())
                {
                    if (!result.empty())
                    {
                        result += L", ";
                    }
                    result += value;
                }
            }
            if (!found)
            {
                if (!result.empty())
                {
                    result += L", ";
                }
                result += choice;
            }
            return result;
        }

        void chooseValue(Control& button, PromptBox& box, const Syntax::TitleKey& key)
        {
            const std::wstring_view text = box.text().plainText();
            Menu menu{ button };
            for (const Syntax::CompletionEntry& choice : key.values)
            {
                const auto matches = [&choice](const auto part) {
                    return sameName(trimmed({ part.begin(), part.end() }), choice.name);
                };
                const bool selected = key.list
                    ? std::ranges::any_of(std::views::split(text, L','), matches)
                    : sameName(trimmed(text), choice.name);
                menu.add(
                    Text{ choice.name },
                    TooltipText{ choice.hint },
                    MenuItem::OnGetState{ [selected](GetStateEvent& event) {
                        event.state.selected = selected;
                    } },
                    MenuItem::OnClick{ [&box, &key, &choice, text](ClickEvent&) {
                        const std::wstring result = key.list
                            ? toggleValue(text, choice.name) : choice.name;
                        box.selectAll();
                        box.replaceSelectedText(result);
                    } }
                );
            }
            menu.executeUnder(button);
        }

        [[nodiscard]] std::optional<std::wstring> readFile(const std::filesystem::path& file,
            Control& owner)
        {
            std::error_code error;
            std::optional<std::wstring> script = readScriptText(file, error);
            if (!script)
            {
                ContextMessage::show(owner, Text{ L"Could not read ",
                    owner.appContext().fileLink(file), L". ", errorDescription(error) });
            }
            return script;
        }

        ScriptPropertiesPanel::ScriptPropertiesPanel(const CreateParams& params,
            const Syntax::TitleBlock& block, BrowserTabs tabs)
            :
            DocumentPropertiesPanel{ params },
            m_block{ block },
            m_tabs{ std::move(tabs) },
            m_scroll{ pageControl().add<ScrollBox>(
                ScrollBars::Vertical, MaxSize{ k_maxFloat, 400.0f }
            ) },
            m_fields{ m_scroll.createBody<StackPanel>(
                Orientation::Vertical, VerticalAlign::Top, Padding{ 12.0f }, Spacing{ 8.0f }
            ) },
            m_tab{ strip().addTab(L"Title block", Page{ m_scroll }) }
        {
        }

        bool ScriptPropertiesPanel::readProperties(const DocumentPropertiesTarget& target,
            Control& owner)
        {
            if (target.page)
            {
                m_script = static_cast<ScriptPage&>(*target.page).editor().text().plainText();
            }
            else
            {
                std::optional<std::wstring> script = readFile(target.file, owner);
                if (!script)
                {
                    return false;
                }
                m_script = std::move(*script);
            }
            const bool readOnly = !target.storage.canWriteFile(target.file);
            for (const Syntax::TitleKey& key : m_block.keys)
            {
                addField(key, readOnly);
            }
            readLines();
            return true;
        }

        bool ScriptPropertiesPanel::writeProperties(const DocumentPropertiesTarget& target,
            Control& acceptButton)
        {
            for (const TitleField& field : m_entries)
            {
                const std::wstring_view value = field.box.text().plainText();
                if (value.find_first_of(L"\r\n") != value.npos || value.find(L'\0') != value.npos)
                {
                    m_tab.select();
                    field.box.setRefusal(L"Enter the value on one line.");
                    field.box.showRefusal();
                    return false;
                }
            }
            const std::size_t length = m_lines.empty() ? 0 : m_lines.back().line.end();
            const std::wstring header = editedHeader(length);
            if (std::wstring_view{ m_script }.substr(0, length) == header)
            {
                return true;
            }
            if (target.page)
            {
                static_cast<ScriptPage&>(*target.page).editor().replaceTitleBlock(length, header);
                return true;
            }

            return saveFile(target, acceptButton, length, header);
        }

        void ScriptPropertiesPanel::addField(const Syntax::TitleKey& key, const bool readOnly)
        {
            constexpr float k_captionWidth = 112.0f;
            Panel& row = m_fields.add<Panel>(Spacing{ 8.0f });
            TooltipText help{ key.entry.signature };
            if (!key.entry.hint.empty())
            {
                if (!key.entry.signature.empty())
                {
                    help << L"\n";
                }
                help << key.entry.hint;
            }
            row.createLeftBar<Label>(
                Text{ key.entry.name },
                help,
                MinSize{ k_captionWidth, 0.0f },
                MaxSize{ k_captionWidth, k_maxFloat },
                VerticalTextAnchor::Center
            );
            PromptBox& box = row.createBody<PromptBox>(
                Elements::Section, Border{ Thickness::Thin }, Padding{ 6.0f, 4.0f },
                MinSize{ 280.0f, 0.0f }, MaxSize{ 360.0f, k_maxFloat },
                WordWrap::Yes, readOnly ? ReadOnly::Yes : ReadOnly::No, help
            );
            if (!readOnly && !key.values.empty())
            {
                row.createRightBar<ToolButton>(
                    Text{ L"…" },
                    TooltipText{ key.list ? L"Add or remove a value" : L"Choose a value" },
                    ToolButton::OnClick{ [&box, &key](ClickEvent& event) {
                        chooseValue(*event.control, box, key);
                    } }
                );
            }
            m_entries.push_back({ key, box });
        }

        void ScriptPropertiesPanel::readLines()
        {
            const std::wstring_view script = m_script;
            Syntax::LineState state{};
            Syntax::StateStrings strings;
            Syntax::Tokens tokens;
            std::size_t pos = 0;
            while (pos < script.size())
            {
                const std::size_t end = script.find(L'\n', pos);
                const std::wstring_view line = script.substr(pos, end - pos);
                const std::size_t next = end == script.npos ? script.size() : end + 1;
                const bool inComment = state.mode != 0;
                tokens.clear();
                state = Syntax::lexLine(Syntax::Languages::Pascal, line, state, strings, &tokens);
                if (!commentsOnly(line, tokens))
                {
                    break;
                }
                if (!inComment && line.starts_with(m_block.prefix))
                {
                    readLine(line, { pos, next - pos });
                }
                pos = next;
            }
        }

        void ScriptPropertiesPanel::readLine(const std::wstring_view line, const TextRange range)
        {
            const std::size_t start = m_block.prefix.size();
            const std::size_t equals = line.find(L'=', start);
            if (equals == line.npos)
            {
                return;
            }
            const std::wstring_view name = trimmed(line.substr(start, equals - start));
            for (TitleField& field : m_entries)
            {
                if (sameName(name, field.key.entry.name))
                {
                    const std::wstring_view value = trimmed(line.substr(equals + 1));
                    if (!field.original)
                    {
                        field.original = value;
                        field.box.text() = Text{ value };
                    }
                    const std::size_t offset = value.data() - m_script.data();
                    m_lines.push_back({ field, range, { offset, value.size() } });
                    return;
                }
            }
        }

        std::wstring ScriptPropertiesPanel::editedHeader(const std::size_t length) const
        {
            // Change only the values. The spelling, spacing and intervening comments stay put.
            std::wstring header = m_script.substr(0, length);
            for (const TitleLine& line : std::views::reverse(m_lines))
            {
                const std::wstring_view value = trimmed(line.field.box.text().plainText());
                if (value == *line.field.original)
                {
                    continue;
                }
                if (value.empty())
                {
                    header.erase(line.line.start, line.line.length);
                }
                else
                {
                    header.replace(line.value.start, line.value.length, value);
                }
            }
            for (const TitleField& field : m_entries)
            {
                const std::wstring_view value = trimmed(field.box.text().plainText());
                if (!field.original && !value.empty())
                {
                    if (!header.empty() && header.back() != L'\n')
                    {
                        header += L'\n';
                    }
                    header += std::format(L"{}{} = {}\n", m_block.prefix, field.key.entry.name,
                        value);
                }
            }
            return header;
        }

        bool ScriptPropertiesPanel::saveFile(const DocumentPropertiesTarget& target,
            Control& acceptButton, const std::size_t length, const std::wstring_view header)
        {
            std::optional<std::wstring> current = readFile(target.file, acceptButton);
            if (!current)
            {
                return false;
            }
            const Text file = acceptButton.appContext().fileLink(target.file);
            if (*current != m_script)
            {
                ContextMessage::show(acceptButton, Text{ file,
                    L" changed while Properties was open. Reopen Properties to edit it." });
                return false;
            }
            current->replace(0, length, header);
            const Dom::Value<std::wstring> node{ nullptr, std::move(*current) };
            std::error_code error;
            if (!target.storage.saveDocument(node, target.file, error))
            {
                Text message{ L"Could not save ", file, L"." };
                if (error)
                {
                    message << L" " << errorDescription(error);
                }
                ContextMessage::show(acceptButton, std::move(message));
                return false;
            }

            // A tab still showing the saved script follows the file. Leave unsaved edits alone.
            for (Browser::BrowserTab& tab : m_tabs)
            {
                if (tab.page() && tab.page()->tag().value == Documents::k_documentPageTag)
                {
                    auto& page = static_cast<ScriptPage&>(*tab.page());
                    if (page.documentFile() == target.file
                        && page.editor().text().plainText() == m_script)
                    {
                        page.editor().replaceTitleBlock(length, header);
                    }
                }
            }
            return true;
        }
    }

    Documents::DocumentPropertiesPanel& ScriptsBrowser::createDocumentPropertiesPanel(Panel& parent)
    {
        const ScriptsFolder& scripts = static_cast<const ScriptsFolder&>(folder());
        const Syntax::TitleBlock& block = scripts.language().titleBlock();
        if (block.prefix.empty() || block.keys.empty())
        {
            return Base::createDocumentPropertiesPanel(parent);
        }
        return parent.createBody<ScriptPropertiesPanel>(block, tabs());
    }
}
