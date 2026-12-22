module SeeDocs_App.Ui.ExternalEditors;

import SeeDocs_App.Surface;

import ClaFi.App.Notices;
import ClaFi.App.Settings;

import ClaFi.Controls.Button;
import ClaFi.Controls.DropList;
import ClaFi.Controls.Label;
import ClaFi.Controls.Panel;
import ClaFi.Controls.Stack;
import ClaFi.Controls.TextBox;
import ClaFi.Controls.TextItems;

import ClaFi.Icons.Chevron;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.DomEngine;
import ClaFi.Core.DomEngine_Document;
import ClaFi.Core.DomEngine_Dt;
// The std::wstring serializer, which is what makes the config's nodes readable as strings.
import ClaFi.Core.Dom_StdSerializers;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.CommandRun;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.InkWell;
import ClaFi.Core.System.UiTypes;
import ClaFi.Controls.InPlaceEdit;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace SeeDocs_App::Ui
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;

    namespace
    {
        constexpr std::wstring_view k_editorsNodeName = L"ExternalEditors";
        // What each language's command line is kept under, in the editors' section.
        namespace EditorKey
        {
            constexpr std::wstring_view Cpp = L"Cpp";
            constexpr std::wstring_view Delphi = L"Delphi";
        }
        constexpr std::wstring_view k_cppEditorAnchor{ L"external-editor-cpp" };
        constexpr std::wstring_view k_delphiEditorAnchor{ L"external-editor-delphi" };
        constexpr std::wstring_view k_commandHint = L"A command line with {file} and {line}";
        constexpr std::wstring_view k_filePlaceholder = L"{file}";
        constexpr std::wstring_view k_linePlaceholder = L"{line}";
        // The captions' shared width, so the fields line up as the Settings page's rows do.
        constexpr float k_captionWidth = 64.0f;
        constexpr float k_captionSpacing = 3.0f;
        // As wide as the Settings page's theme list may grow, so the group widens nothing.
        constexpr float k_fieldWidth = 360.0f;
        constexpr float k_dropGap = 4.0f;       // between a box and its drop button
        constexpr float k_dropWidth = 24.0f;
        constexpr float k_dropMarkBox = 12.0f;  // the box a combo box's mark is drawn in
        constexpr float k_commandColumn = 130.0f;   // where a listed command starts
        constexpr float k_noLineGap = 16.0f;        // the least room before the no line mark
        constexpr std::wstring_view k_noLineTooltip =
            L"Open the file without going to the line - the editor has no switch for one";

        // An editor a box suggests: what it is called, and the command that opens a source in it.
        struct EditorCommandSuggestion
        {
            std::wstring_view editorName;
            std::wstring_view commandTemplate;
            std::wstring_view tooltipText{};   // the tooltip beside its line, where it has one to give
        };

        using EditorCommandSuggestions = std::span<const EditorCommandSuggestion>;

        // Each editor once, as the lists suggest it.
        namespace Editors
        {
            constexpr EditorCommandSuggestion VsCode{
                L"Visual Studio Code", LR"(code --goto "{file}:{line}")" };
            constexpr EditorCommandSuggestion VisualStudio{
                L"Visual Studio",
                LR"(devenv /edit "{file}" /command "Edit.GoTo {line}")",
                L"A running Visual Studio opens the file alone; one started here goes to the line"
            };
            constexpr EditorCommandSuggestion Clion64{ L"CLion", LR"(clion64 --line {line} "{file}")" };
            constexpr EditorCommandSuggestion Clion{ L"CLion", LR"(clion --line {line} "{file}")" };
            constexpr EditorCommandSuggestion NotepadPlusPlus{
                L"Notepad++", LR"(notepad++ -n{line} "{file}")" };
            constexpr EditorCommandSuggestion SublimeText{
                L"Sublime Text", LR"(subl "{file}:{line}")" };
            constexpr EditorCommandSuggestion Cursor{ L"Cursor", LR"(cursor --goto "{file}:{line}")" };
            constexpr EditorCommandSuggestion QtCreator{
                L"Qt Creator",
                LR"(qtcreator -client "{file}:{line}")"
            };
            constexpr EditorCommandSuggestion Zed{ L"Zed", LR"(zed "{file}:{line}")" };
            constexpr EditorCommandSuggestion Kate{ L"Kate", LR"(kate --line {line} "{file}")" };
            constexpr EditorCommandSuggestion Geany{ L"Geany", LR"(geany +{line} "{file}")" };
            constexpr EditorCommandSuggestion Gedit{ L"gedit", LR"(gedit +{line} "{file}")" };
            constexpr EditorCommandSuggestion Emacs{ L"Emacs", LR"(emacs +{line} "{file}")" };
            constexpr EditorCommandSuggestion Gvim{ L"gVim", LR"(gvim +{line} "{file}")" };
            constexpr EditorCommandSuggestion DefaultApp{
                L"Default app",
                LR"("{file}")",
                L"Opens the file with the app set for its type, as Explorer does"
            };
            constexpr EditorCommandSuggestion Lazarus{ L"Lazarus", LR"(lazarus "{file}")" };
            constexpr EditorCommandSuggestion LazarusIde{ L"Lazarus", LR"(lazarus-ide "{file}")" };
        }

        // What each language suggests on Windows, the most used first.
        namespace WindowsSuggestions
        {
            constexpr std::array Cpp{
                Editors::VsCode,
                Editors::VisualStudio,
                Editors::Clion64,
                Editors::NotepadPlusPlus,
                Editors::SublimeText,
                Editors::Cursor,
                Editors::QtCreator,
                Editors::Zed,
                Editors::Gvim
            };
            constexpr std::array Delphi{
                Editors::DefaultApp,
                Editors::VsCode,
                Editors::Lazarus,
                Editors::NotepadPlusPlus,
                Editors::SublimeText
            };
        }

        // What each language suggests on Linux, the most used first.
        namespace LinuxSuggestions
        {
            constexpr std::array Cpp{
                Editors::VsCode,
                Editors::Clion,
                Editors::QtCreator,
                Editors::Kate,
                Editors::SublimeText,
                Editors::Cursor,
                Editors::Zed,
                Editors::Geany,
                Editors::Gedit,
                Editors::Emacs,
                Editors::Gvim
            };
            constexpr std::array Delphi{
                Editors::LazarusIde,
                Editors::VsCode,
                Editors::Kate,
                Editors::SublimeText,
                Editors::Geany
            };
        }

        // Windows is the desktop whose paths part with a backslash.
        constexpr bool k_onWindows = std::filesystem::path::preferred_separator == L'\\';

        // A language's command line, written to the config as typed, with editors to suggest.
        class EditorCommandBox : public TextBox, private EditSuggestionProvider
        {
        public:
            EditorCommandBox(const CreateParams&, std::wstring_view key,
                EditorCommandSuggestions, TooltipText);
        protected:
            void textEdited() override;
        private:
            [[nodiscard]] EditSuggestions suggest(const Text&, SuggestionRequest) override;
            [[nodiscard]] std::optional<std::wstring> replacementText(std::size_t itemIndex) override;
        private:
            std::wstring m_commandSettingKey;   // under the editors' section
            EditorCommandSuggestions m_suggestions;
            std::vector<std::size_t> m_visibleSuggestionIndices{};   // one per visible row
        };

        // The mark at a field's end that drops its box's suggestions, and takes them down again.
        class EditorSuggestionsButton : public ToolButton
        {
        public:
            EditorSuggestionsButton(const CreateParams&, EditorCommandBox&);
        public:
            // The box: a press with its list up takes it down. See Control-Foundation#popup-owner
            [[nodiscard]] Control& popupOwner() override { return m_commandBox; }
        protected:
            void drawIcon(DrawIconEvent&) override;   // the mark a combo box's strip wears
        private:
            EditorCommandBox& m_commandBox;
        };

        [[nodiscard]] Dom::DomNodeBase& commandNode(AppContext& context,
            const std::wstring_view key)
        {
            return context.config() / k_editorsNodeName / key;
        }

        [[nodiscard]] Dom::DomNodeBase& commandNode(AppContext& context,
            const SourceLanguage language)
        {
            const std::wstring_view key = language == SourceLanguage::Pascal
                ? EditorKey::Delphi
                : EditorKey::Cpp;
            return commandNode(context, key);
        }

        void replaceEvery(std::wstring& text, const std::wstring_view searchText,
            const std::wstring_view replacement)
        {
            std::size_t at = text.find(searchText);
            while (at != std::wstring::npos)
            {
                text.replace(at, searchText.size(), replacement);
                at = text.find(searchText, at + replacement.size());
            }
        }

        [[nodiscard]] constexpr EditorCommandSuggestions platformSuggestions(
            const EditorCommandSuggestions windowsSuggestions,
            const EditorCommandSuggestions linuxSuggestions)
        {
            return k_onWindows ? windowsSuggestions : linuxSuggestions;
        }

        // What is typed starts the command or a word of the name, case aside.
        [[nodiscard]] bool matchesSuggestionPrefix(const EditorCommandSuggestion& suggestion,
            const std::wstring_view typed)
        {
            if (startsWithIgnoringCase(suggestion.commandTemplate, typed))
                return true;
            std::wstring_view name = suggestion.editorName;
            while (!startsWithIgnoringCase(name, typed))
            {
                const std::size_t space = name.find(L' ');
                if (space == std::wstring_view::npos)
                    return false;
                name.remove_prefix(space + 1);
            }
            return true;
        }

        // The name, the command muted in a column of its own, and a mark where no line is reached.
        [[nodiscard]] DropListItem commandSuggestionItem(const EditorCommandSuggestion& suggestion)
        {
            DropListItem item;
            item.text << suggestion.editorName << TabTo{ k_commandColumn };
            item.text << ColoredText{ InkGrade::Muted, suggestion.commandTemplate };
            const bool hasLinePlaceholder =
                suggestion.commandTemplate.find(k_linePlaceholder) != std::wstring_view::npos;
            if (!hasLinePlaceholder)
            {
                item.text << FlexSpace{ k_noLineGap };
                item.text << ColoredText{ InkGrade::Muted, L"no line" };
            }
            if (!suggestion.tooltipText.empty())
                item.tooltip = Text{ suggestion.tooltipText };
            else if (!hasLinePlaceholder)
                item.tooltip = Text{ k_noLineTooltip };
            return item;
        }

        // A row: what the language is called, then its command line in a project options field.
        EditorCommandBox& addEditorRow(StackPanel& group, const std::wstring_view caption,
            const std::wstring_view key, const EditorCommandSuggestions suggestions,
            TooltipText tooltip)
        {
            StackPanel& row = group.add<StackPanel>(Orientation::Horizontal, Spacing{ k_captionSpacing });
            row.add<Label>(
                Text{ caption },
                TextFormat{ InkGrade::Strong },
                FixedWidth{ k_captionWidth },
                WordWrap::No,
                VerticalTextAnchor::Center
            );
            Panel& field = row.add<Panel>(
                Spacing{ k_dropGap },
                FixedWidth{ k_fieldWidth }
            );
            styleInputField(field);
            EditorCommandBox& box = field.createBody<EditorCommandBox>(key, suggestions,
                std::move(tooltip));
            field.createRightBar<EditorSuggestionsButton>(box);
            return box;
        }
    }

    Dom::Dt::Section createExternalEditorsSchema()
    {
        return Dom::Dt::Section{
            k_editorsNodeName,
            Dom::Dt::Value{ EditorKey::Cpp, std::wstring{} },
            Dom::Dt::Value{ EditorKey::Delphi, std::wstring{} }
        };
    }

    void buildExternalEditors(AppMenuPage& page)
    {
        StackPanel& group = page.addGroup(L"External editors");
        EditorCommandBox& cpp = addEditorRow(group, L"C++:", EditorKey::Cpp,
            platformSuggestions(WindowsSuggestions::Cpp, LinuxSuggestions::Cpp),
            TooltipText{ L"Open a C++ source at a line - {file} and {line} are filled in" });
        EditorCommandBox& delphi = addEditorRow(group, L"Delphi:", EditorKey::Delphi,
            platformSuggestions(WindowsSuggestions::Delphi, LinuxSuggestions::Delphi),
            TooltipText{ L"Open a Delphi source at a line - {file} and {line} are filled in" });
        page.anchorOption(k_cppEditorAnchor, cpp);
        page.anchorOption(k_delphiEditorAnchor, delphi);
    }

    std::wstring editorCommand(AppContext& context, const SourceLanguage language)
    {
        return commandNode(context, language).get<std::wstring>();
    }

    std::wstring_view editorLanguageName(const SourceLanguage language)
    {
        return language == SourceLanguage::Pascal ? L"Delphi" : L"C++";
    }

    EventConnection onEditorCommandChange(AppContext& context, const SourceLanguage language,
        std::function<void()> callback)
    {
        return commandNode(context, language).onChange(
            [callback = std::move(callback)](Dom::ChangeEvent&) {
                callback();
            });
    }

    std::wstring editorSettingsLink(const SourceLanguage language)
    {
        std::wstring link{ L"seedocs://settings#" };
        link += language == SourceLanguage::Pascal ? k_delphiEditorAnchor : k_cppEditorAnchor;
        return link;
    }

    // ExternalEditorLauncher

    ExternalEditorLauncher::ExternalEditorLauncher(AppContext& context)
        :
        m_context{ context }
    {
        for (const SourceLanguage language : { SourceLanguage::Cpp, SourceLanguage::Pascal })
        {
            launchStateFor(language).commandChangeConnection = onEditorCommandChange(
                m_context, language,
                [this, language]() {
                    launchStateFor(language).launchErrorNotice.withdraw();
                });
        }
    }

    ExternalEditorLauncher::~ExternalEditorLauncher() = default;

    // **The command line is the user's own** and runs as a terminal would run it, so a path is
    // quoted where the line quotes {file}, and nowhere else. The run before goes with what it
    // answered - a run is the newest attempt, and its notice speaks for it alone.
    void ExternalEditorLauncher::open(const SourceLanguage language,
        const std::filesystem::path& file, const std::size_t line)
    {
        std::wstring command = editorCommand(m_context, language);
        if (command.empty())
            return;
        replaceEvery(command, k_filePlaceholder, file.wstring());
        replaceEvery(command, k_linePlaceholder, std::to_wstring(line));
        EditorLaunchState& launch = launchStateFor(language);
        launch.launchErrorNotice.withdraw();
        launch.editorProgram = splitCommandLine(command).program;
        launch.sourceFile = file;
        launch.commandRun = std::make_unique<CommandRun>(command);
        launch.commandRun->onDone([this, language](CommandRunEvent& event) {
            handleCommandCompletion(language, event.sender());
        });
    }

    ExternalEditorLauncher::EditorLaunchState& ExternalEditorLauncher::launchStateFor(
        const SourceLanguage language)
    {
        return language == SourceLanguage::Pascal ? m_delphiLaunchState : m_cppLaunchState;
    }

    // **Headed with the button and the file**, since the answer may come long after the click. The
    // program is in the spot ink, and Settings is the answer: the command line is where every one
    // of these is put right. **A program that ran is left alone, whatever it exits with.** An exit
    // code says nothing about the file: devenv hands it to a Visual Studio already up, which opens
    // it at the line, and exits with -1.
    void ExternalEditorLauncher::handleCommandCompletion(const SourceLanguage language,
        const CommandRun& command)
    {
        EditorLaunchState& launch = launchStateFor(language);
        const std::wstring_view languageName = editorLanguageName(language);
        Text message{
            L"Could not open ", m_context.fileLink(launch.sourceFile), L" in the editor. " };
        const std::filesystem::path program{ launch.editorProgram };
        const Text label = program.has_parent_path()
            ? m_context.fileLink(program) : Text{ launch.editorProgram };
        switch (command.outcome())
        {
            case CommandOutcome::NotFound:
                message << label
                    << L" was not found. Write its full path in the " << languageName
                    << L" editor's command line, or put its folder on the PATH.";
                break;
            case CommandOutcome::NotRunnable:
                message << label
                    << L" was found, and the system would not run it.";
                break;
            case CommandOutcome::NotStarted:
                message << L"The shell that runs the " << languageName
                    << L" editor's command line could not be started.";
                break;
            case CommandOutcome::Running:
            case CommandOutcome::Ended:
            case CommandOutcome::Failed:
                return;
        }
        if (command.error())
            message << k_endLine << errorDescription(command.error());
        else if (command.exitCode())
            message << k_endLine << L"Shell exit code " << std::to_wstring(command.exitCode()) << L".";
        launch.launchErrorNotice = notices().post(Notice{
            .icon = MessageIcon::Error,
            .title = std::wstring{ k_openInEditorCaption },
            .message = std::move(message),
            .answers = {
                NoticeAnswer{
                    .caption = L"Settings",
                    .run = [language](ClickEvent& event) {
                        event.appContext().openLink(
                            editorSettingsLink(language), &event.form, event.stamp);
                    }
                }
            }
        });
    }

    // EditorCommandBox

    namespace
    {
        // Set as the project options' fields are. The list is walked as a folder box's is:
        // nothing is current until Down, and Up from the first line goes back to the box.
        EditorCommandBox::EditorCommandBox(const CreateParams& params, const std::wstring_view key,
            const EditorCommandSuggestions suggestions, TooltipText tooltip)
            :
            TextBox{
                params,
                AllowLineBreaks::No,
                WordWrap::No,
                EnterBehavior::Submit,
                Padding{ 0.0f },
                VerticalTextAnchor::Center,
                PlaceholderText{ k_commandHint },
                std::move(tooltip)
            },
            m_commandSettingKey{ key },
            m_suggestions{ suggestions }
        {
            text() = Text{ commandNode(appContext(), m_commandSettingKey).get<std::wstring>() };
            setSuggestionProvider(this, { .anchor = parent(), .consumeDownWhenEmpty = true });
        }

        void EditorCommandBox::textEdited()
        {
            commandNode(appContext(), m_commandSettingKey).set(text().plainText());
            TextBox::textEdited();
        }

        EditSuggestions EditorCommandBox::suggest(const Text& text, const SuggestionRequest request)
        {
            const std::wstring_view typed = text.plainText();
            EditSuggestions matches;
            m_visibleSuggestionIndices.clear();
            for (std::size_t i = 0; i < m_suggestions.size(); ++i)
            {
                const EditorCommandSuggestion& suggestion = m_suggestions[i];
                const bool isExactCommand = suggestion.commandTemplate == typed;
                if (request == SuggestionRequest::Typed
                    && (typed.empty() || isExactCommand
                        || !matchesSuggestionPrefix(suggestion, typed)))
                    continue;
                if (isExactCommand)
                    matches.highlightedIndex = m_visibleSuggestionIndices.size();
                m_visibleSuggestionIndices.push_back(i);
                matches.items.push_back(commandSuggestionItem(suggestion));
            }
            return matches;
        }

        std::optional<std::wstring> EditorCommandBox::replacementText(
            const std::size_t itemIndex)
        {
            if (itemIndex >= m_visibleSuggestionIndices.size())
                return std::nullopt;
            return std::wstring{ m_suggestions[m_visibleSuggestionIndices[itemIndex]].commandTemplate };
        }
    }

    // EditorSuggestionsButton

    namespace
    {
        // **As tall as the box**, filling the line it ends without making the field taller - the
        // least height is the mark's. It takes no focus: a click hands the focus to the box,
        // whose keys walk the list.
        EditorSuggestionsButton::EditorSuggestionsButton(const CreateParams& params,
            EditorCommandBox& box)
            :
            ToolButton{
                params,
                L"Popular editors",
                ButtonLayout::IconOnly,
                IconSize{ k_dropMarkBox },
                Padding{ 0.0f },
                MinSize{ k_dropWidth, 0.0f },
                NavigationReach::No,
                Button::OnClick{ [&box](ClickEvent&) {
                    box.setFocus();
                    box.showAllSuggestions();
                } }
            },
            m_commandBox{ box }
        {
        }

        // In the ink a combo box's mark wears at rest, so the two read as one kind of control.
        void EditorSuggestionsButton::drawIcon(DrawIconEvent& event)
        {
            ToolButton::drawIcon(event);
            ChevronPainter::draw(
                event.canvas(),
                event.iconCenter(),
                event.textRgb(InkGrade::Muted),
                0.0f,
                event.scaleFactor()
            );
        }
    }
}
