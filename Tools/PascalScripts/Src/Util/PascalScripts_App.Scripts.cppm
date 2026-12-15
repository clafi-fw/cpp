export module PascalScripts_App.Scripts;

import PascalScripts_App.Language;

import ClaFi.Documents.Folder;

import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.DomEngine;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace PascalScripts_App
{
    using namespace ::ClaFi;

    export [[nodiscard]] std::optional<std::wstring> readScriptText(const std::filesystem::path&);
    export [[nodiscard]] std::optional<std::wstring> readScriptText(const std::filesystem::path&,
        std::error_code&);

    export struct ScriptTitleEntry
    {
        std::wstring_view name;
        std::wstring_view value;
        TextRange line;
    };

    export [[nodiscard]] std::wstring_view trimTitleValue(std::wstring_view);
    // The entries refer to the supplied script, including the line ending in each line range.
    export [[nodiscard]] std::vector<ScriptTitleEntry> scriptTitleEntries(
        std::wstring_view script, std::wstring_view prefix);

    // The folder the scripts stand in. A script is a text file, and the tab keeps it as text.
    export class ScriptsFolder : public Documents::DocumentsFolder
    {
    public:
        // Of the kind the language states, offering its templates. The language outlives the
        // folder: the kind views its strings.
        ScriptsFolder(const std::filesystem::path& directory, const Language&);
    public:
        // What a script is - the templates the folder offers and the names a page completes to.
        [[nodiscard]] const Language& language() const { return m_language; }
        [[nodiscard]] std::span<const Documents::StorageDefault> defaultStorages() const override { return m_language.defaultStorages(); }
        [[nodiscard]] Documents::DocumentDescriptionReader descriptionReader() const override;
        [[nodiscard]] bool readDocument(const std::filesystem::path&,
            Dom::DomNodeBase& into) const override;
        [[nodiscard]] bool writeDocument(const Dom::DomNodeBase&,
            const std::filesystem::path&) const override;
        [[nodiscard]] bool writeDocument(const Dom::DomNodeBase&,
            const std::filesystem::path&, std::error_code&) const override;
        [[nodiscard]] bool isEdited(const std::filesystem::path&) const override;
        void drawIcon(std::wstring_view fileName, DrawIconEvent&) override;
    private:
        const Language& m_language;
    };
}
