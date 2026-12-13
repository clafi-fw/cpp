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
import ClaFi.Controls.CheckBox;
import ClaFi.Controls.InPlaceEdit;
import ClaFi.Controls.Label;
import ClaFi.Controls.PageControl;
import ClaFi.Controls.Panel;
import ClaFi.Controls.RadioButton;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.Stack;
import ClaFi.Controls.TabbedBox;
import ClaFi.Controls.TabStrip;
import ClaFi.Controls.TextBox;

import ClaFi.Icons.OpenChevron;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.DomEngine;
import ClaFi.Core.Dom_StdSerializers;
import ClaFi.Core.Foundation;
import ClaFi.Core.Syntax.Completion;
import ClaFi.Core.Syntax.Languages;
import ClaFi.Core.Syntax.Lexer;
import ClaFi.Core.Syntax.Types;
import ClaFi.Core.System.Csv;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Props;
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
            [[nodiscard]] bool hasUnsavedEdits() const override;
            [[nodiscard]] bool writeProperties(const DocumentPropertiesTarget&,
                Control& acceptButton) override;
        private:
            void addField(const Syntax::TitleKey& key, bool readOnly);
            void readLines();
            void readLine(std::wstring_view line, TextRange range);
            [[nodiscard]] std::size_t headerLength() const;
            [[nodiscard]] std::optional<std::wstring> editedHeader() const;
            void updateEditor(ScriptEditor&, PromptBox& box);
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
            std::wstring m_liveHeader{};
            PromptBox* m_lastBox{};
            std::size_t m_lastDepth{};
        };

        class TitleInput : public PromptBox
        {
        public:
            TitleInput(const CreateParams&, bool readOnly, const TooltipText& help);
        protected:
            void charPress(CharPressEvent&) override;
            [[nodiscard]] bool acceptPaste(const Text&) override;
        };

        class TitlePicker : public Panel
        {
        public:
            TitlePicker(const CreateParams&, const Syntax::TitleKey& key, bool readOnly,
                const TooltipText& help);
        public:
            [[nodiscard]] PromptBox& box() { return m_box; }
        protected:
            void nestedKeyDown(KeyDownEvent&) override;
        private:
            void showDropdown();
        private:
            const Syntax::TitleKey& m_key;
            PromptBox& m_box;
            ToolButton& m_button;
        };

        class TitleOptions : public StackPanel
        {
        public:
            TitleOptions(const CreateParams&, PromptBox& box, const Syntax::TitleKey& key);
        private:
            void addOption(const std::wstring& name, std::wstring_view hint);
            [[nodiscard]] bool contains(std::wstring_view name) const;
            void toggle(const std::wstring& name);
            void setValue(std::wstring_view value);
        private:
            PromptBox& m_box;
            bool m_list;
            std::vector<std::wstring> m_values{};
        };

        TitleInput::TitleInput(const CreateParams& params, const bool readOnly,
            const TooltipText& help)
            :
            PromptBox{
                params, Padding{ 6.0f, 4.0f }, WordWrap::No,
                readOnly ? ReadOnly::Yes : ReadOnly::No, help
            }
        {
        }

        void TitleInput::charPress(CharPressEvent& event)
        {
            if (event.character() != Keys::Return)
            {
                PromptBox::charPress(event);
            }
        }

        bool TitleInput::acceptPaste(const Text& value)
        {
            if (value.plainText().find_first_of(L"\r\n\0", 0, 3) == std::wstring::npos)
            {
                return true;
            }
            setRefusal(L"Enter the value on one line.");
            showRefusal();
            return false;
        }

        TitlePicker::TitlePicker(const CreateParams& params, const Syntax::TitleKey& key,
            const bool readOnly, const TooltipText& help)
            :
            Panel{ params, Elements::Section, Border{ Thickness::Thin }, Spacing{ 0.0f } },
            m_key{ key },
            m_box{ createBody<ScrollBox>(ScrollBars::None).createBody<TitleInput>(readOnly, help) },
            m_button{ createRightBar<ToolButton>(
                FixedSize{ 22.0f }, VerticalAlign::Center,
                ButtonViewMode::IconOnly, IconSize{ 10.0f },
                NavigationReach::No, MouseFocus::Keep,
                ButtonBase::OnDrawIcon{ Icons::OpenChevron::drawDown },
                TooltipText{ L"Show available values" }
            ) }
        {
            m_button.onClick([this](ClickEvent&) {
                showDropdown();
            });
        }

        void TitlePicker::nestedKeyDown(KeyDownEvent& event)
        {
            if (event.key == Keys::F4 || (event.key == Keys::Down && event.modifiers.alt))
            {
                event.handled = true;
                showDropdown();
                return;
            }
            Panel::nestedKeyDown(event);
        }

        void TitlePicker::showDropdown()
        {
            using List = ScrollBoxWith<TitleOptions>;
            Form<List> popup = form().createPopup<List>(
                &m_button,
                HostProps{
                    Elements::Dropdown, ScrollBars::Auto, MaxSize{ 420.0f, 320.0f },
                    ClickTarget::Self, MouseFocus::Keep
                },
                BodyProps{ m_box, m_key }
            );
            popup.setDropdownClearance(1.0f);
            popup.setPlacement(FormPlacement::BottomLeft, boundsInForm());
            popup.setMinWidth(scaledWidth() / form().scaler().factor());
            popup.execute();
        }

        TitleOptions::TitleOptions(const CreateParams& params, PromptBox& box,
            const Syntax::TitleKey& key)
            :
            StackPanel{
                params, Orientation::Vertical, FocusScope::Yes, NavigationReach::Yes,
                MouseFocus::Self, Padding{ 4.0f }, VerticalAlign::Top
            },
            m_box{ box },
            m_list{ key.list }
        {
            params.form.setAutoFit(AutoFit::Yes);
            const std::wstring value{ trimmed(box.text().plainText()) };
            if (m_list)
            {
                for (const std::wstring& item : CsvParser::parse<std::wstring>(value))
                {
                    const std::wstring_view name = trimmed(item);
                    if (!name.empty() && !contains(name))
                    {
                        m_values.emplace_back(name);
                    }
                }
            }
            else
            {
                m_values.push_back(value);
                addOption({}, L"Remove this property from the title block");
            }
            for (const Syntax::CompletionEntry& choice : key.values)
            {
                addOption(choice.name, choice.hint);
            }
            // Keep values from the script available even when the language does not list them.
            for (const std::wstring& name : m_values)
            {
                if (!name.empty() && std::ranges::none_of(key.values,
                    [&name](const Syntax::CompletionEntry& choice) {
                        return sameName(name, choice.name);
                    }))
                {
                    addOption(name, {});
                }
            }
            if (controls().empty())
            {
                add<Label>(L"Not set", Padding{ 6.0f, 4.0f });
            }
        }

        void TitleOptions::addOption(const std::wstring& name, const std::wstring_view hint)
        {
            ButtonBase& option = m_list
                ? static_cast<ButtonBase&>(add<CheckBox>())
                : static_cast<ButtonBase&>(add<RadioButton>());
            option.text() = Text{ name.empty() ? L"Not set" : name };
            option.tooltipText() = TooltipText{ hint };
            option.onGetState([this, name](GetStateEvent& event) {
                event.state.selected = contains(name);
                event.state.enabled = m_box.readOnly() == ReadOnly::No;
                event.stopPropagation();
            });
            option.onClick([this, name, &option](ClickEvent& event) {
                if (m_list)
                {
                    toggle(name);
                    option.invalidateState();
                }
                else
                {
                    if (!contains(name))
                    {
                        setValue(name);
                    }
                    event.closeForm();
                }
            });
            if (!m_list && contains(name))
            {
                option.makeCurrentItem();
            }
        }

        bool TitleOptions::contains(const std::wstring_view name) const
        {
            return std::ranges::any_of(m_values, [name](const std::wstring& value) {
                return sameName(value, name);
            });
        }

        void TitleOptions::toggle(const std::wstring& name)
        {
            if (!std::erase_if(m_values, [&name](const std::wstring& value) {
                return sameName(value, name);
            }))
            {
                m_values.push_back(name);
            }
            CsvBuilder csv;
            for (std::size_t i = 0; i < m_values.size(); ++i)
            {
                csv << (i == 0 ? m_values[i] : L" " + m_values[i]);
            }
            setValue(csv.str());
        }

        void TitleOptions::setValue(const std::wstring_view value)
        {
            m_box.selectAll();
            m_box.replaceSelectedText(value);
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
            m_scroll{ pageControl().add<ScrollBox>(ScrollBars::Vertical) },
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
            if (readOnly)
            {
                return true;
            }
            if (target.page)
            {
                ScriptEditor& editor = static_cast<ScriptPage&>(*target.page).editor();
                m_liveHeader = m_script.substr(0, headerLength());
                for (const TitleField& field : m_entries)
                {
                    field.box.onTextEdit([this, &editor, &field](TextEditEvent&) {
                        updateEditor(editor, field.box);
                    });
                }
            }
            else
            {
                for (const TitleField& field : m_entries)
                {
                    field.box.onTextEdit([this](TextEditEvent&) {
                        propertiesChanged();
                    });
                }
            }
            return true;
        }

        bool ScriptPropertiesPanel::hasUnsavedEdits() const
        {
            return std::ranges::any_of(m_entries, [](const TitleField& field) {
                return trimmed(field.box.text().plainText()) != field.original.value_or(L"");
            });
        }

        bool ScriptPropertiesPanel::writeProperties(const DocumentPropertiesTarget& target,
            Control& acceptButton)
        {
            const std::optional<std::wstring> header = editedHeader();
            if (!header)
            {
                return false;
            }
            const std::size_t length = headerLength();
            if (std::wstring_view{ m_script }.substr(0, length) == *header)
            {
                return true;
            }
            return saveFile(target, acceptButton, length, *header);
        }

        void ScriptPropertiesPanel::updateEditor(ScriptEditor& editor, PromptBox& box)
        {
            std::optional<std::wstring> header = editedHeader();
            if (!header || *header == m_liveHeader)
            {
                return;
            }
            if (!editor.text().plainText().starts_with(m_liveHeader))
            {
                box.setRefusal(L"The title block changed. Reopen Properties to edit it.");
                box.showRefusal();
                return;
            }
            // A typing run in the field is one undo step in the script as well.
            const bool continueEdit = m_lastBox == &box && m_lastDepth == box.undoDepth();
            editor.replaceTitleBlock(m_liveHeader.size(), *header, continueEdit);
            m_liveHeader = std::move(*header);
            m_lastBox = &box;
            m_lastDepth = box.undoDepth();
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
            if (key.list || !key.values.empty())
            {
                TitlePicker& picker = row.createBody<TitlePicker>(key, readOnly, help);
                m_entries.push_back({ key, picker.box() });
                return;
            }
            PromptBox& box = row.createBody<ScrollBox>(
                Elements::Section, Border{ Thickness::Thin }, ScrollBars::None
            ).createBody<TitleInput>(readOnly, help);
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

        std::size_t ScriptPropertiesPanel::headerLength() const
        {
            return m_lines.empty() ? 0 : m_lines.back().line.end();
        }

        std::optional<std::wstring> ScriptPropertiesPanel::editedHeader() const
        {
            for (const TitleField& field : m_entries)
            {
                const std::wstring_view value = field.box.text().plainText();
                if (value.find_first_of(L"\r\n\0", 0, 3) != value.npos)
                {
                    m_tab.select();
                    field.box.setRefusal(L"Enter the value on one line.");
                    field.box.showRefusal();
                    return std::nullopt;
                }
            }
            // The ranges refer to the original script, even after several live edits.
            std::wstring header = m_script.substr(0, headerLength());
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
