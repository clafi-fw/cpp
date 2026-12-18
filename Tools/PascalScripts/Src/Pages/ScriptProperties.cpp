module PascalScripts_App.ScriptsBrowser;

import PascalScripts_App.Language;
import PascalScripts_App.ScriptPage;
import PascalScripts_App.Scripts;

import ClaFi.Browser.Control;
import ClaFi.Documents.Browser;
import ClaFi.Documents.Folder;
import ClaFi.Documents.Page;

import ClaFi.Controls.Base.Container;
import ClaFi.Controls.Base.PanelBase;
import ClaFi.Controls.Base.StackBase;
import ClaFi.Controls.ComboBox;
import ClaFi.Controls.InPlaceEdit;
import ClaFi.Controls.Label;
import ClaFi.Controls.PageControl;
import ClaFi.Controls.Panel;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.Stack;
import ClaFi.Controls.TabbedBox;
import ClaFi.Controls.TabStrip;
import ClaFi.Controls.TextItems;
import ClaFi.Controls.TextBox;

import ClaFi.Icons.MessageIcons;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.DomEngine;
import ClaFi.Core.Dom_StdSerializers;
import ClaFi.Core.Foundation;
import ClaFi.Core.Syntax.Completion;
import ClaFi.Core.Syntax.Languages;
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
        using BrowserTabs = ContainerBase::ControlsAs<Browser::BrowserTab>;

        [[nodiscard]] bool sameName(const std::wstring_view left, const std::wstring_view right)
        {
            return Syntax::completionNamesEqual(Syntax::Languages::Pascal, left, right);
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

        [[nodiscard]] DropdownValues titleValues(const std::wstring_view value)
        {
            DropdownValues values{};
            for (const std::wstring& item : CsvParser::parse<std::wstring>(std::wstring{ value }))
            {
                const std::wstring_view name = Syntax::trimTitleValue(item);
                if (!name.empty() && std::ranges::none_of(values, [name](const std::wstring& other) {
                    return sameName(name, other);
                }))
                {
                    values.emplace_back(name);
                }
            }
            return values;
        }

        [[nodiscard]] std::wstring formatTitleValues(const DropdownValues& values)
        {
            CsvBuilder csv{};
            for (std::size_t i = 0; i < values.size(); ++i)
            {
                csv << (i == 0 ? values[i] : L" " + values[i]);
            }
            return csv.str();
        }

        [[nodiscard]] std::optional<std::wstring> readFile(const std::filesystem::path& file,
            Control& owner)
        {
            std::error_code error;
            std::optional<std::wstring> script = readScriptText(file, error);
            if (!script)
            {
                ContextMessage::show(owner, Text{ Icons::messageText(MessageIcon::Error, L"Could not read "),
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
                return Syntax::trimTitleValue(field.box.text().plainText()) != field.original.value_or(L"");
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
            const ReadOnly access = readOnly ? ReadOnly::Yes : ReadOnly::No;
            if (key.list || !key.values.empty())
            {
                EditableDropdownOptions options{};
                options.readOnly = access;
                options.help = help;
                options.equal = [](const std::wstring_view left, const std::wstring_view right) {
                    return sameName(Syntax::trimTitleValue(left), Syntax::trimTitleValue(right));
                };
                if (key.list)
                {
                    options.list = DropdownListFormat{ titleValues, formatTitleValues };
                }
                else
                {
                    options.items.emplace_back(PlaceHolderText{ L"Not set" },
                        TooltipText{ L"Remove this property from the title block" });
                }
                for (const Syntax::CompletionEntry& choice : key.values)
                {
                    options.items.emplace_back(Text{ choice.name }, TooltipText{ choice.hint });
                }
                EditableDropdown& picker = row.createBody<EditableDropdown>(std::move(options));
                m_entries.push_back({ key, picker.box() });
                return;
            }
            PromptBox& box = row.createBody<ScrollBox>(
                Elements::Section, Border{ Thickness::Thin }, ScrollBars::None
            ).createBody<SingleLinePrompt>(Padding{ 6.0f, 4.0f }, access, help);
            m_entries.push_back({ key, box });
        }

        void ScriptPropertiesPanel::readLines()
        {
            const std::wstring_view source = m_script;
            for (const Syntax::TitleEntry& entry : Syntax::titleEntries(Syntax::Languages::Pascal, source, m_block.prefix))
            {
                const std::wstring_view name = source.substr(entry.key.start, entry.key.length);
                for (TitleField& field : m_entries)
                {
                    if (sameName(name, field.key.entry.name))
                    {
                        if (!field.original)
                        {
                            field.original = source.substr(entry.value.start, entry.value.length);
                            field.box.text() = Text{ *field.original };
                        }
                        m_lines.push_back({ field, entry.line, entry.value });
                        break;
                    }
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
                if (!SingleLinePrompt::accepts(value))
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
                const std::wstring_view value = Syntax::trimTitleValue(line.field.box.text().plainText());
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
                const std::wstring_view value = Syntax::trimTitleValue(field.box.text().plainText());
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
                Text message = Icons::messageText(MessageIcon::Error, L"Could not save ");
                message << file << L".";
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
