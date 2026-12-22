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
            TextBox& inputField;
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
            void addTitleField(const Syntax::TitleKey& key, bool readOnly);
            void loadTitleFields();
            [[nodiscard]] std::size_t originalTitleBlockLength() const;
            [[nodiscard]] std::optional<std::wstring> buildEditedTitleBlock() const;
            void applyTitleBlockToEditor(ScriptEditor&, TextBox& box);
            [[nodiscard]] bool saveEditedTitleBlock(const DocumentPropertiesTarget&,
                Control& acceptButton, std::size_t length, std::wstring_view editedTitleBlock);
        private:
            const Syntax::TitleBlock& m_titleBlockDefinition;
            BrowserTabs m_tabs;
            const PageTab<ScrollBox> m_titleBlockTab;
            StackPanel& m_fieldsPanel;
            std::wstring m_originalScript{};
            std::vector<TitleField> m_titleFields{};
            std::vector<TitleLine> m_originalTitleLines{};
            std::wstring m_editorTitleBlock{};
            TextBox* m_lastEditedField{};
            std::size_t m_lastFieldUndoDepth{};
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
                m_originalScript =
                    static_cast<ScriptPage&>(*target.page).editor().text().plainText();
            }
            else
            {
                std::optional<std::wstring> script = readFile(target.file, owner);
                if (!script)
                {
                    return false;
                }
                m_originalScript = std::move(*script);
            }
            const bool readOnly = !target.storage.canWriteFile(target.file);
            for (const Syntax::TitleKey& key : m_titleBlockDefinition.keys)
            {
                addTitleField(key, readOnly);
            }
            loadTitleFields();
            if (readOnly)
            {
                return true;
            }
            if (target.page)
            {
                ScriptEditor& editor = static_cast<ScriptPage&>(*target.page).editor();
                m_editorTitleBlock = m_originalScript.substr(0, originalTitleBlockLength());
                for (const TitleField& field : m_titleFields)
                {
                    field.inputField.onTextEdit([this, &editor, &field](TextEditEvent&) {
                        applyTitleBlockToEditor(editor, field.inputField);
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
            const std::optional<std::wstring> editedTitleBlock = buildEditedTitleBlock();
            if (!editedTitleBlock)
            {
                return false;
            }
            const std::size_t length = originalTitleBlockLength();
            if (std::wstring_view{ m_originalScript }.substr(0, length) == *editedTitleBlock)
            {
                return true;
            }
            return saveEditedTitleBlock(target, acceptButton, length, *editedTitleBlock);
        }

        void ScriptPropertiesPanel::applyTitleBlockToEditor(ScriptEditor& editor, TextBox& box)
        {
            std::optional<std::wstring> editedTitleBlock = buildEditedTitleBlock();
            if (!editedTitleBlock || *editedTitleBlock == m_editorTitleBlock)
            {
                return;
            }
            if (!editor.text().plainText().starts_with(m_editorTitleBlock))
            {
                box.setErrorMessage(L"The title block changed. Reopen Properties to edit it.");
                box.showErrorMessage();
                return;
            }
            // A typing run in the field is one undo step in the script as well.
            const bool continueEdit = m_lastEditedField == &box
                && m_lastFieldUndoDepth == box.undoDepth();
            editor.replaceTitleBlock(m_editorTitleBlock.size(), *editedTitleBlock, continueEdit);
            m_editorTitleBlock = std::move(*editedTitleBlock);
            m_lastEditedField = &box;
            m_lastFieldUndoDepth = box.undoDepth();
        }

        void ScriptPropertiesPanel::addTitleField(const Syntax::TitleKey& key, const bool readOnly)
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
            TextBox& box = row.createBody<ScrollBox>(
                Elements::Section, Border{ Thickness::Thin }, ScrollBars::None
            ).createBody<TextBox>(
                AllowLineBreaks::No, WordWrap::No, EnterBehavior::Submit,
                Padding{ 6.0f, 4.0f }, access, help
            );
            m_titleFields.push_back({ key, box });
        }

        void ScriptPropertiesPanel::loadTitleFields()
        {
            const std::wstring_view source = m_originalScript;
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
                m_originalTitleLines.push_back({ field, entry.line, entry.value });
            }
        }

        std::size_t ScriptPropertiesPanel::originalTitleBlockLength() const
        {
            return m_originalTitleLines.empty() ? 0 : m_originalTitleLines.back().lineRange.end();
        }

        std::optional<std::wstring> ScriptPropertiesPanel::buildEditedTitleBlock() const
        {
            for (const TitleField& field : m_titleFields)
            {
                const std::wstring_view value = field.inputField.text().plainText();
                if (!TextBox::isValidSingleLine(value))
                {
                    m_titleBlockTab.tab.select();
                    field.inputField.showSingleLineError();
                    return std::nullopt;
                }
            }
            // The ranges refer to the original script, even after several live edits.
            std::wstring editedTitleBlock = m_originalScript.substr(0, originalTitleBlockLength());
            for (const TitleLine& line : std::views::reverse(m_originalTitleLines))
            {
                const std::wstring_view value = Syntax::trimTitleValue(
                    line.field.inputField.text().plainText());
                if (value == *line.field.originalValue)
                {
                    continue;
                }
                if (value.empty())
                {
                    editedTitleBlock.erase(line.lineRange.start, line.lineRange.length);
                }
                else
                {
                    editedTitleBlock.replace(line.valueRange.start, line.valueRange.length, value);
                }
            }
            for (const TitleField& field : m_titleFields)
            {
                const std::wstring_view value = Syntax::trimTitleValue(
                    field.inputField.text().plainText());
                if (!field.originalValue && !value.empty())
                {
                    if (!editedTitleBlock.empty() && editedTitleBlock.back() != L'\n')
                    {
                        editedTitleBlock += L'\n';
                    }
                    editedTitleBlock += std::format(L"{}{} = {}\n", m_titleBlockDefinition.prefix,
                        field.key.entry.name, value);
                }
            }
            return editedTitleBlock;
        }

        bool ScriptPropertiesPanel::saveEditedTitleBlock(const DocumentPropertiesTarget& target,
            Control& acceptButton, const std::size_t length,
            const std::wstring_view editedTitleBlock)
        {
            std::optional<std::wstring> scriptOnDisk = readFile(target.file, acceptButton);
            if (!scriptOnDisk)
            {
                return false;
            }
            if (*scriptOnDisk != m_originalScript)
            {
                target.reportConflict(acceptButton);
                return false;
            }
            scriptOnDisk->replace(0, length, editedTitleBlock);
            const Dom::Value<std::wstring> node{ nullptr, std::move(*scriptOnDisk) };
            return target.save(acceptButton, node, m_tabs, [&](Documents::DocumentPage& document) {
                auto& page = static_cast<ScriptPage&>(document);
                if (page.editor().text().plainText() == m_originalScript)
                    page.editor().replaceTitleBlock(length, editedTitleBlock);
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
