export module PascalScripts_App.Language;

import ClaFi.Documents.Folder;

import ClaFi.Core.Syntax.Types;

import ClaFi.StdLib;

namespace PascalScripts_App
{
    using namespace ::ClaFi;

    // A script a new file starts as, offered under its name.
    export struct ScriptTemplate
    {
        std::wstring name;
        std::wstring defaultFileStem;   // empty to use the document kind's default
        std::wstring text;
    };

    export using ScriptTemplates = std::vector<ScriptTemplate>;

    // What a script is to the application - read from Language.cfg, and compiled in without one.
    export class Language
    {
    public:
        explicit Language(const std::filesystem::path& configFolder);
        Language(const Language&) = delete;
        Language& operator=(const Language&) = delete;
    public:
        [[nodiscard]] const Documents::DocumentKind& documentKind() const { return m_documentKind; }
        [[nodiscard]] std::wstring_view windowTitle() const { return m_windowTitle; }
        // How the file came about, for the Information page. Empty where the file states none.
        [[nodiscard]] const std::wstring& information() const { return m_information; }
        [[nodiscard]] const ScriptTemplates& templates() const { return m_templates; }
        [[nodiscard]] std::span<const Documents::StorageDefault> defaultStorages() const
        {
            return m_defaultStorages;
        }
        // The names the host offers, for a CodeEditor to complete. Empty without a file.
        [[nodiscard]] const Syntax::CompletionEntries& completionEntries() const
        {
            return m_completionEntries;
        }
        // The comment lines a script opens with, for a CodeEditor to complete. Empty without a file.
        [[nodiscard]] const Syntax::TitleBlock& titleBlock() const { return m_titleBlock; }
    private:
        [[nodiscard]] static std::filesystem::path findConfigFile(
            const std::filesystem::path& configFolder);
        void loadConfig();
    private:
        static constexpr std::wstring_view k_fileName{ L"Language.cfg" };
        std::filesystem::path m_configPath;   // empty when no Language.cfg was found
        std::wstring m_scriptExtension;   // owns the text viewed by m_documentKind.extension
        Documents::DocumentKind m_documentKind;
        std::wstring m_windowTitle{};
        std::wstring m_information{};
        std::vector<Documents::StorageDefault> m_defaultStorages{};
        ScriptTemplates m_templates{};
        Syntax::CompletionEntries m_completionEntries{};
        Syntax::TitleBlock m_titleBlock{};
    };
}
