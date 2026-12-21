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

        [[nodiscard]] bool pascalNamesEqual(const std::wstring_view left, const std::wstring_view right)
        {
            return Syntax::completionNamesEqual(Syntax::Languages::Pascal, left, right);
        }

        struct TitleField
        {
            const Syntax::TitleKey& key;
            SingleLinePrompt& inputField;
            std::optional<std::wstring_view> originalValue{};
        };

        struct TitleLine
        {
            TitleField& field;
            TextRange lineRange;
            TextRange valueRange;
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
            void readTitleLines();
            [[nodiscard]] std::size_t originalHeaderLength() const;
            [[nodiscard]] std::optional<std::wstring> buildEditedHeader() const;
            void updateEditor(ScriptEditor&, PromptBox& box);
            [[nodiscard]] bool saveFile(const DocumentPropertiesTarget&, Control& acceptButton,
                std::size_t length, std::wstring_view header);
        private:
            const Syntax::TitleBlock& m_titleBlockDefinition;
            BrowserTabs m_tabs;
            const PageTab<ScrollBox> m_titleBlockTab;
            StackPanel& m_fieldsPanel;
            std::wstring m_script{};
            std::vector<TitleField> m_titleFields{};
            std::vector<TitleLine> m_titleLines{};
            std::wstring m_liveHeader{};
            PromptBox* m_lastEditedField{};
            std::size_t m_lastUndoDepth{};
        };

        [[nodiscard]] DropdownValues parseTitleValues(const std::wstring_view value)
        {
            DropdownValues values{};
            for (const std::wstring& item : CsvParser::parse<std::wstring>(value))
            {
                const std::wstring_view name = Syntax::trimTitleValue(item);
                if (!name.empty() && std::ranges::none_of(values, [name](const std::wstring& other) {
                    return pascalNamesEqual(name, other);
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
                ContextMessage::show(owner, Icons::fileErrorText(L"Could not read ",
                    owner.appContext().fileLink(file), error));
            }
            return script;
        }

        ScriptPropertiesPanel::ScriptPropertiesPanel(const CreateParams& params,
            const Syntax::TitleBlock& block, BrowserTabs tabs)
            :
            DocumentPropertiesPanel{ params },
            m_titleBlockDefinition{ block },
            m_tabs{ std::move(tabs) },
            m_titleBlockTab{ addPage<ScrollBox>(BodyProps{ ScrollBars::Vertical }, L"Title block") },
            m_fieldsPanel{ m_titleBlockTab.page.createBody<StackPanel>(
                Orientation::Vertical, VerticalAlign::Top, Padding{ 12.0f }, Spacing{ 8.0f }
            ) }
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
            for (const Syntax::TitleKey& key : m_titleBlockDefinition.keys)
            {
                addField(key, readOnly);
            }
            readTitleLines();
            if (readOnly)
            {
                return true;
            }
            if (target.page)
            {
                ScriptEditor& editor = static_cast<ScriptPage&>(*target.page).editor();
                m_liveHeader = m_script.substr(0, originalHeaderLength());
                for (const TitleField& field : m_titleFields)
                {
                    field.inputField.onTextEdit([this, &editor, &field](TextEditEvent&) {
                        updateEditor(editor, field.inputField);
                    });
                }
            }
            else
            {
                for (const TitleField& field : m_titleFields)
                {
                    field.inputField.onTextEdit(this, &ScriptPropertiesPanel::propertiesChanged);
                }
            }
            return true;
        }

        bool ScriptPropertiesPanel::hasUnsavedEdits() const
        {
            return std::ranges::any_of(m_titleFields, [](const TitleField& field) {
                return Syntax::trimTitleValue(field.inputField.text().plainText())
                    != field.originalValue.value_or(L"");
            });
        }

        bool ScriptPropertiesPanel::writeProperties(const DocumentPropertiesTarget& target,
            Control& acceptButton)
        {
            const std::optional<std::wstring> header = buildEditedHeader();
            if (!header)
            {
                return false;
            }
            const std::size_t length = originalHeaderLength();
            if (std::wstring_view{ m_script }.substr(0, length) == *header)
            {
                return true;
            }
            return saveFile(target, acceptButton, length, *header);
        }

        void ScriptPropertiesPanel::updateEditor(ScriptEditor& editor, PromptBox& box)
        {
            std::optional<std::wstring> header = buildEditedHeader();
            if (!header || *header == m_liveHeader)
            {
                return;
            }
            if (!editor.text().plainText().starts_with(m_liveHeader))
            {
                box.setErrorMessage(L"The title block changed. Reopen Properties to edit it.");
                box.showErrorMessage();
                return;
            }
            // A typing run in the field is one undo step in the script as well.
            const bool continueEdit = m_lastEditedField == &box
                && m_lastUndoDepth == box.undoDepth();
            editor.replaceTitleBlock(m_liveHeader.size(), *header, continueEdit);
            m_liveHeader = std::move(*header);
            m_lastEditedField = &box;
            m_lastUndoDepth = box.undoDepth();
        }

        void ScriptPropertiesPanel::addField(const Syntax::TitleKey& key, const bool readOnly)
        {
            constexpr float k_captionWidth = 112.0f;
            Panel& row = m_fieldsPanel.add<Panel>(Spacing{ 8.0f });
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
                FixedWidth{ k_captionWidth },
                VerticalTextAnchor::Center
            );
            const ReadOnly access = readOnly ? ReadOnly::Yes : ReadOnly::No;
            if (key.allowsMultipleValues || !key.values.empty())
            {
                EditableDropdownOptions options{};
                options.readOnly = access;
                options.fieldTooltip = help;
                options.valuesEqual = [](const std::wstring_view left, const std::wstring_view right) {
                    return pascalNamesEqual(Syntax::trimTitleValue(left),
                        Syntax::trimTitleValue(right));
                };
                if (key.allowsMultipleValues)
                {
                    options.multiValueFormat = DropdownMultiValueFormat{
                        parseTitleValues, formatTitleValues };
                }
                else
                {
                    options.items.emplace_back(PlaceholderText{ L"Not set" },
                        TooltipText{ L"Remove this property from the title block" });
                }
                for (const Syntax::CompletionEntry& choice : key.values)
                {
                    options.items.emplace_back(Text{ choice.name }, TooltipText{ choice.hint });
                }
                EditableDropdown& picker = row.createBody<EditableDropdown>(std::move(options));
                m_titleFields.push_back({ key, picker.inputField() });
                return;
            }
            SingleLinePrompt& box = row.createBody<ScrollBox>(
                Elements::Section, Border{ Thickness::Thin }, ScrollBars::None
            ).createBody<SingleLinePrompt>(Padding{ 6.0f, 4.0f }, access, help);
            m_titleFields.push_back({ key, box });
        }

        void ScriptPropertiesPanel::readTitleLines()
        {
            const std::wstring_view source = m_script;
            for (const Syntax::TitleEntry& entry : Syntax::titleEntries(Syntax::Languages::Pascal,
                source, m_titleBlockDefinition.prefix))
            {
                const Syntax::TitleKey* key = Syntax::titleKeyNamed(Syntax::Languages::Pascal,
                    m_titleBlockDefinition, entry.key.viewOf(source));
                if (!key)
                    continue;
                // The fields were added in declaration order.
                TitleField& field = m_titleFields[
                    static_cast<std::size_t>(key - m_titleBlockDefinition.keys.data())];
                if (!field.originalValue)
                {
                    field.originalValue = entry.value.viewOf(source);
                    field.inputField.text() = Text{ *field.originalValue };
                }
                m_titleLines.push_back({ field, entry.line, entry.value });
            }
        }

        std::size_t ScriptPropertiesPanel::originalHeaderLength() const
        {
            return m_titleLines.empty() ? 0 : m_titleLines.back().lineRange.end();
        }

        std::optional<std::wstring> ScriptPropertiesPanel::buildEditedHeader() const
        {
            for (const TitleField& field : m_titleFields)
            {
                const std::wstring_view value = field.inputField.text().plainText();
                if (!SingleLinePrompt::isValidSingleLine(value))
                {
                    m_titleBlockTab.tab.select();
                    field.inputField.showSingleLineError();
                    return std::nullopt;
                }
            }
            // The ranges refer to the original script, even after several live edits.
            std::wstring header = m_script.substr(0, originalHeaderLength());
            for (const TitleLine& line : std::views::reverse(m_titleLines))
            {
                const std::wstring_view value = Syntax::trimTitleValue(
                    line.field.inputField.text().plainText());
                if (value == *line.field.originalValue)
                {
                    continue;
                }
                if (value.empty())
                {
                    header.erase(line.lineRange.start, line.lineRange.length);
                }
                else
                {
                    header.replace(line.valueRange.start, line.valueRange.length, value);
                }
            }
            for (const TitleField& field : m_titleFields)
            {
                const std::wstring_view value = Syntax::trimTitleValue(
                    field.inputField.text().plainText());
                if (!field.originalValue && !value.empty())
                {
                    if (!header.empty() && header.back() != L'\n')
                    {
                        header += L'\n';
                    }
                    header += std::format(L"{}{} = {}\n", m_titleBlockDefinition.prefix,
                        field.key.entry.name, value);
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
            if (*current != m_script)
            {
                target.reportConflict(acceptButton);
                return false;
            }
            current->replace(0, length, header);
            const Dom::Value<std::wstring> node{ nullptr, std::move(*current) };
            return target.save(acceptButton, node, m_tabs, [&](Documents::DocumentPage& document) {
                auto& page = static_cast<ScriptPage&>(document);
                if (page.editor().text().plainText() == m_script)
                    page.editor().replaceTitleBlock(length, header);
            });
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
