export module SeeDocs_App.Ui.ExternalEditors;

import SeeDocs_App.Surface;

import ClaFi.App.Notices;
import ClaFi.App.Settings;

import ClaFi.Core.Context.AppContext;
import ClaFi.Core.DomEngine_Dt;
import ClaFi.Core.System.CommandRun;
import ClaFi.Core.System.Events;

import ClaFi.StdLib;

namespace SeeDocs_App::Ui
{
    // What the config keeps the external editors' command lines under, one per language.
    export [[nodiscard]] ClaFi::Dom::Dt::Section createExternalEditorsSchema();
    // Fills the Settings page's External editors group: a command line each for C++ and Delphi.
    export void buildExternalEditors(ClaFi::AppMenuPage&);
    // The command line Settings holds for the language's sources.
    export [[nodiscard]] std::wstring editorCommand(ClaFi::AppContext&, SourceLanguage);
    // What the Settings page calls the language: C++ or Delphi.
    export [[nodiscard]] std::wstring_view editorLanguageName(SourceLanguage);
    // Connects a handler raised when the language's command line changes.
    export [[nodiscard]] ClaFi::EventConnection onEditorCommandChange(ClaFi::AppContext&,
        SourceLanguage, std::function<void()> callback);
    // What the button that runs the command line for a source says.
    export constexpr std::wstring_view k_openInEditorCaption = L"Open in editor";
    export [[nodiscard]] std::wstring editorSettingsLink(SourceLanguage);

    // Opens source files using the editor configured for each language. See README
    export class ExternalEditorLauncher
    {
    public:
        explicit ExternalEditorLauncher(ClaFi::AppContext&);
        ExternalEditorLauncher(const ExternalEditorLauncher&) = delete;
        ExternalEditorLauncher& operator=(const ExternalEditorLauncher&) = delete;
        ~ExternalEditorLauncher();
    public:
        // Runs the language's command line, {file} and {line} filled in; nothing where none is set.
        void open(SourceLanguage, const std::filesystem::path& file, std::size_t line);
    private:
        // The latest command and any launch error for one language.
        struct EditorLaunchState
        {
            std::unique_ptr<ClaFi::CommandRun> commandRun{};
            std::wstring editorProgram{}; // Program name shown in launch errors.
            std::filesystem::path sourceFile{};
            ClaFi::NoticeHandle launchErrorNotice{};
            ClaFi::ScopedEventConnection commandChangeConnection{};
        };
    private:
        [[nodiscard]] EditorLaunchState& launchStateFor(SourceLanguage);
        // Reports errors that prevented the editor from starting.
        void handleCommandCompletion(SourceLanguage, const ClaFi::CommandRun&);
    private:
        ClaFi::AppContext& m_context;
        EditorLaunchState m_cppLaunchState{};
        EditorLaunchState m_delphiLaunchState{};
    };
}
