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
        constexpr std::wstring_view k_commandPlaceHolder = L"A command line with {file} and {line}";
        constexpr std::wstring_view k_filePlaceHolder = L"{file}";
        constexpr std::wstring_view k_linePlaceHolder = L"{line}";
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
        struct Suggestion
        {
            std::wstring_view name;
            std::wstring_view command;
            std::wstring_view note{};   // the tooltip beside its line, where it has one to give
        };

        using Suggestions = std::span<const Suggestion>;

        // Each editor once, as the lists suggest it.
        namespace Editors
        {
            constexpr Suggestion VsCode{ L"Visual Studio Code", LR"(code --goto "{file}:{line}")" };
            constexpr Suggestion VisualStudio{
                L"Visual Studio",
                LR"(devenv /edit "{file}" /command "Edit.GoTo {line}")",
                L"A running Visual Studio opens the file alone; one started here goes to the line"
            };
            constexpr Suggestion Clion64{ L"CLion", LR"(clion64 --line {line} "{file}")" };
            constexpr Suggestion Clion{ L"CLion", LR"(clion --line {line} "{file}")" };
            constexpr Suggestion NotepadPlusPlus{ L"Notepad++", LR"(notepad++ -n{line} "{file}")" };
            constexpr Suggestion SublimeText{ L"Sublime Text", LR"(subl "{file}:{line}")" };
            constexpr Suggestion Cursor{ L"Cursor", LR"(cursor --goto "{file}:{line}")" };
            constexpr Suggestion QtCreator{
                L"Qt Creator",
                LR"(qtcreator -client "{file}:{line}")"
            };
            constexpr Suggestion Zed{ L"Zed", LR"(zed "{file}:{line}")" };
            constexpr Suggestion Kate{ L"Kate", LR"(kate --line {line} "{file}")" };
            constexpr Suggestion Geany{ L"Geany", LR"(geany +{line} "{file}")" };
            constexpr Suggestion Gedit{ L"gedit", LR"(gedit +{line} "{file}")" };
            constexpr Suggestion Emacs{ L"Emacs", LR"(emacs +{line} "{file}")" };
            constexpr Suggestion Gvim{ L"gVim", LR"(gvim +{line} "{file}")" };
            constexpr Suggestion DefaultApp{
                L"Default app",
                LR"("{file}")",
                L"Opens the file with the app set for its type, as Explorer does"
            };
            constexpr Suggestion Lazarus{ L"Lazarus", LR"(lazarus "{file}")" };
            constexpr Suggestion LazarusIde{ L"Lazarus", LR"(lazarus-ide "{file}")" };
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
        class CommandBox : public TextBox
        {
        public:
            CommandBox(const CreateParams&, std::wstring_view key, Suggestions, TooltipText);
        public:
            // Every suggestion under the field, the one the box holds current.
            void dropSuggestions() { list(Listing::Every); }
        protected:
            void charPress(CharPressEvent&) override;     // one line: Return types nothing
            void textEdited() override;
            void focusChanged() override;                 // leaving takes the list down
            void nestedKeyDown(KeyDownEvent&) override;   // the list's keys before the box's
        private:
            // What a drop lists.
            enum class Listing
            {
                Narrowed,   // the suggestions the text starts, none for an empty box
                Every
            };
        private:
            void list(Listing);
            void take(std::size_t line);   // the suggestion on that line, in place of the text
        private:
            std::wstring m_key;                    // under the editors' section
            Suggestions m_suggestions;
            std::vector<std::size_t> m_listed{};   // the suggestions listed, a line each
            DropList m_list;
        };

        // The mark at a field's end that drops its box's suggestions, and takes them down again.
        class DropButton : public ToolButton
        {
        public:
            DropButton(const CreateParams&, CommandBox&);
        public:
            // The box: a press with its list up takes it down. See Control-Foundation#popup-owner
            [[nodiscard]] Control& popupOwner() override { return m_box; }
        protected:
            void drawIcon(DrawIconEvent&) override;   // the mark a combo box's strip wears
        private:
            CommandBox& m_box;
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

        void replaceEvery(std::wstring& text, const std::wstring_view what,
            const std::wstring_view replacement)
        {
            std::size_t at = text.find(what);
            while (at != std::wstring::npos)
            {
                text.replace(at, what.size(), replacement);
                at = text.find(what, at + replacement.size());
            }
        }

        // The program a command line starts, as a shell reads its first word: up to the closing
        // quote where it opens with one, else up to the first space.
        [[nodiscard]] std::wstring programOf(const std::wstring_view commandLine)
        {
            const std::size_t start = commandLine.find_first_not_of(L" \t");
            if (start == std::wstring_view::npos)
                return {};
            if (commandLine[start] == L'"')
            {
                const std::size_t close = commandLine.find(L'"', start + 1);
                return std::wstring{ commandLine.substr(start + 1, close - start - 1) };
            }
            const std::size_t end = commandLine.find_first_of(L" \t", start);
            return std::wstring{ commandLine.substr(start, end - start) };
        }

        [[nodiscard]] constexpr Suggestions onThisDesktop(const Suggestions windows,
            const Suggestions others)
        {
            return k_onWindows ? windows : others;
        }

        // What is typed starts the command or a word of the name, case aside.
        [[nodiscard]] bool startsSuggestion(const Suggestion& suggestion,
            const std::wstring_view typed)
        {
            if (startsWithFolded(suggestion.command, typed))
                return true;
            std::wstring_view name = suggestion.name;
            while (!startsWithFolded(name, typed))
            {
                const std::size_t space = name.find(L' ');
                if (space == std::wstring_view::npos)
                    return false;
                name.remove_prefix(space + 1);
            }
            return true;
        }

        // The name, the command muted in a column of its own, and a mark where no line is reached.
        [[nodiscard]] DropListLine lineOf(const Suggestion& suggestion)
        {
            DropListLine line;
            line.text << suggestion.name << TabTo{ k_commandColumn };
            line.text << ColoredText{ InkGrade::Muted, suggestion.command };
            const bool reachesLine =
                suggestion.command.find(k_linePlaceHolder) != std::wstring_view::npos;
            if (!reachesLine)
            {
                line.text << FlexSpace{ k_noLineGap };
                line.text << ColoredText{ InkGrade::Muted, L"no line" };
            }
            if (!suggestion.note.empty())
                line.tooltip = Text{ suggestion.note };
            else if (!reachesLine)
                line.tooltip = Text{ k_noLineTooltip };
            return line;
        }

        // A row: what the language is called, then its command line in a project options field.
        CommandBox& addEditorRow(StackPanel& group, const std::wstring_view caption,
            const std::wstring_view key, const Suggestions suggestions, TooltipText tooltip)
        {
            StackPanel& row = group.add<StackPanel>(Orientation::Horizontal, Spacing{ k_captionSpacing });
            row.add<Label>(
                Text{ caption },
                TextFormat{ InkGrade::Strong },
                MinSize{ k_captionWidth, 0.0f },
                MaxSize{ k_captionWidth, k_maxFloat },
                WordWrap::No,
                VerticalTextAnchor::Center
            );
            Panel& field = row.add<Panel>(
                Elements::Section,
                Radius{ row.styleMetrics(row.indices().button).radius },
                row.styleMetrics(row.indices().button).padding,
                Spacing{ k_dropGap },
                MinSize{ k_fieldWidth, 0.0f },
                MaxSize{ k_fieldWidth, k_maxFloat }
            );
            field.setBorder(row.styleMetrics(row.indices().button).border);
            CommandBox& box = field.createBody<CommandBox>(key, suggestions, std::move(tooltip));
            field.createRightBar<DropButton>(box);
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
        CommandBox& cpp = addEditorRow(group, L"C++:", EditorKey::Cpp,
            onThisDesktop(WindowsSuggestions::Cpp, LinuxSuggestions::Cpp),
            TooltipText{ L"Open a C++ source at a line - {file} and {line} are filled in" });
        CommandBox& delphi = addEditorRow(group, L"Delphi:", EditorKey::Delphi,
            onThisDesktop(WindowsSuggestions::Delphi, LinuxSuggestions::Delphi),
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
        return commandNode(context, language).connectEvent(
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

    // EditorRuns

    EditorRuns::EditorRuns(AppContext& context)
        :
        m_context{ context }
    {
        for (const SourceLanguage language : { SourceLanguage::Cpp, SourceLanguage::Pascal })
        {
            runOf(language).edited = onEditorCommandChange(m_context, language, [this, language]() {
                runOf(language).notice.withdraw();
            });
        }
    }

    EditorRuns::~EditorRuns() = default;

    // **The command line is the user's own** and runs as a terminal would run it, so a path is
    // quoted where the line quotes {file}, and nowhere else. The run before goes with what it
    // answered - a run is the newest attempt, and its notice speaks for it alone.
    void EditorRuns::open(const SourceLanguage language, const std::filesystem::path& file,
        const std::size_t line)
    {
        std::wstring command = editorCommand(m_context, language);
        if (command.empty())
            return;
        replaceEvery(command, k_filePlaceHolder, file.wstring());
        replaceEvery(command, k_linePlaceHolder, std::to_wstring(line));
        Run& run = runOf(language);
        run.notice.withdraw();
        run.program = programOf(command);
        run.file = file;
        run.command = std::make_unique<CommandRun>(command);
        run.command->onDone([this, language](CommandRunEvent& event) {
            answered(language, event.sender());
        });
    }

    EditorRuns::Run& EditorRuns::runOf(const SourceLanguage language)
    {
        return language == SourceLanguage::Pascal ? m_delphi : m_cpp;
    }

    // **Headed with the button and the file**, since the answer may come long after the click. The
    // program is in the spot ink, and Settings is the answer: the command line is where every one
    // of these is put right. **A program that ran is left alone, whatever it exits with.** An exit
    // code says nothing about the file: devenv hands it to a Visual Studio already up, which opens
    // it at the line, and exits with -1.
    void EditorRuns::answered(const SourceLanguage language, const CommandRun& command)
    {
        Run& run = runOf(language);
        const std::wstring_view languageName = editorLanguageName(language);
        Text message{ L"Could not open ", m_context.fileLink(run.file), L" in the editor. " };
        const std::filesystem::path program{ run.program };
        const Text label = program.has_parent_path() ? m_context.fileLink(program) : Text{ run.program };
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
        run.notice = notices().post(Notice{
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

    // CommandBox

    namespace
    {
        // Set as the project options' fields are. The list is walked as a folder box's is:
        // nothing is current until Down, and Up from the first line goes back to the box.
        CommandBox::CommandBox(const CreateParams& params, const std::wstring_view key,
            const Suggestions suggestions, TooltipText tooltip)
            :
            TextBox{
                params,
                WordWrap::No,
                Padding{ 0.0f },
                VerticalTextAnchor::Center,
                PlaceHolderText{ k_commandPlaceHolder },
                std::move(tooltip)
            },
            m_key{ key },
            m_suggestions{ suggestions },
            m_list{
                *this,
                [this](const DropListPick& picked) {
                    take(picked.line);
                },
                DropListOptions{ .upFromFirst = UpFromFirst::Leaves }
            }
        {
            text() = Text{ commandNode(appContext(), m_key).get<std::wstring>() };
        }

        void CommandBox::charPress(CharPressEvent& event)
        {
            if (event.character() == Keys::Return)
                return;
            TextBox::charPress(event);
        }

        // **Typing at the end narrows the list**, as an address bar does. An edit further in
        // corrects what stands, and a list dropped over the box would be in its way.
        void CommandBox::textEdited()
        {
            TextBox::textEdited();
            commandNode(appContext(), m_key).set(text().plainText());
            const TextRange selected = selection();
            const bool atEnd = selected.length == 0
                && selected.start == text().plainText().size();
            if (atEnd)
                list(Listing::Narrowed);
            else
                m_list.hide();
        }

        void CommandBox::focusChanged()
        {
            TextBox::focusChanged();
            if (!isFocused())
                m_list.hide();
        }

        void CommandBox::nestedKeyDown(KeyDownEvent& event)
        {
            switch (event.key)
            {
                case Keys::Return:
                {
                    if (m_list.pickCurrent(event.modifiers, event.stamp))
                    {
                        event.handled = true;
                        return;
                    }
                    m_list.hide();
                    break;
                }
                case Keys::Escape:
                {
                    if (m_list.shown())
                    {
                        event.handled = true;
                        m_list.hide();
                        return;
                    }
                    break;
                }
                case Keys::Up:
                case Keys::Down:
                {
                    const ScrollDirection direction = event.key == Keys::Up
                        ? ScrollDirection::ToBegin
                        : ScrollDirection::ToEnd;
                    if (m_list.moveCurrent(direction))
                    {
                        event.handled = true;
                        return;
                    }
                    // Down drops every suggestion, Alt held or not.
                    if (event.key == Keys::Down)
                    {
                        list(Listing::Every);
                        event.handled = true;
                        return;
                    }
                    break;
                }
                case Keys::Prior:
                case Keys::Next:
                {
                    const ScrollDirection direction = event.key == Keys::Prior
                        ? ScrollDirection::ToBegin
                        : ScrollDirection::ToEnd;
                    if (m_list.moveCurrentByPage(direction))
                    {
                        event.handled = true;
                        return;
                    }
                    break;
                }
                // **Down before the focus moves on**: a list going down hands the focus back to the
                // box, which would take back the step Tab is about to make.
                case Keys::Tab:
                {
                    m_list.hide();
                    break;
                }
                default:
                    break;
            }
            TextBox::nestedKeyDown(event);
        }

        // **A whole command is not narrowed**: the text standing as a suggestion's command lists
        // nothing, which is also what keeps a pick from dropping the list again. The list stands
        // off the field the box fills.
        void CommandBox::list(const Listing listing)
        {
            const std::wstring& typed = text().plainText();
            m_listed.clear();
            std::optional<std::size_t> current;
            for (std::size_t i = 0; i < m_suggestions.size(); ++i)
            {
                const Suggestion& suggestion = m_suggestions[i];
                const bool whole = suggestion.command == typed;
                if (listing == Listing::Narrowed
                    && (typed.empty() || whole || !startsSuggestion(suggestion, typed)))
                    continue;
                if (whole)
                    current = m_listed.size();
                m_listed.push_back(i);
            }
            if (m_listed.empty())
            {
                m_list.hide();
                return;
            }
            DropListLines lines;
            for (const std::size_t index : m_listed)
                lines.push_back(lineOf(m_suggestions[index]));
            m_list.show(std::move(lines), current, FormPlacement::BottomLeft, *parent());
        }

        // An edit as typing is, so Ctrl+Z takes it back and the config is written.
        void CommandBox::take(const std::size_t line)
        {
            if (line >= m_listed.size())
                return;
            selectAll();
            replaceSelectedText(m_suggestions[m_listed[line]].command);
        }
    }

    // DropButton

    namespace
    {
        // **As tall as the box**, filling the line it ends without making the field taller - the
        // least height is the mark's. It takes no focus: a click hands the focus to the box,
        // whose keys walk the list.
        DropButton::DropButton(const CreateParams& params, CommandBox& box)
            :
            ToolButton{
                params,
                L"Popular editors",
                ButtonViewMode::IconOnly,
                IconSize{ k_dropMarkBox },
                Padding{ 0.0f },
                MinSize{ k_dropWidth, 0.0f },
                NavigationReach::No,
                MouseFocus::Keep,
                Button::OnClick{ [&box](ClickEvent&) {
                    box.setFocus();
                    box.dropSuggestions();
                } }
            },
            m_box{ box }
        {
        }

        // In the ink a combo box's mark wears at rest, so the two read as one kind of control.
        void DropButton::drawIcon(DrawIconEvent& event)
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
