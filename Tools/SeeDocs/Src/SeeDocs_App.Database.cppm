export module SeeDocs_App.Database;

import SeeDocs_App.Surface;

import ClaFi.Core.DomEngine_Dt;
import ClaFi.Core.DomEngine;

import ClaFi.StdLib;

// **The surface as a document.** One file, in the framework's own format, read by the designer and
// the documentation generator. An entry states only what it has: a key at its default is left
// out, and the layout puts it back on reading.
namespace SeeDocs_App
{
    using namespace ClaFi;

    export namespace ScanKeys
    {
        constexpr std::wstring_view ReadAs = L"ReadAs";
        constexpr std::wstring_view Hints = L"Hints";
        constexpr std::wstring_view SeeLinks = L"SeeLinks";
    }

    export struct ScanSettings
    {
        ScanMode mode;
        HintRules hints;
    };

    export [[nodiscard]] Dom::Dt::Section scanSettingsLayout();
    export [[nodiscard]] ScanSettings readScanSettings(const Dom::Section& root);

    // The layout a reader applies to open the database. See the README beside the project.
    export [[nodiscard]] Dom::Dt::Section databaseLayout();

    // The surface as the document the file holds - built once, saved, and read back without it.
    export class Database
    {
    public:
        // Builds the document; the steps, where a list is handed in, time it, a save and a read.
        explicit Database(const Surface&, ScanSteps* steps = nullptr);
        ~Database();
        // Writes the document and checks that the file closes successfully.
        [[nodiscard]] bool save(const std::filesystem::path&) const;
        void saveOrThrow(const std::filesystem::path&) const;
        [[nodiscard]] Surface surface() const;   // what a reader of the saved file is given
    private:
        ScanSteps* m_steps;
        std::unique_ptr<Dom::Section> m_root;
    };

    // Writes the surface to the file as its database; false where the file could not be written.
    export bool writeDatabase(const Surface&, const std::filesystem::path&,
        ScanSteps* steps = nullptr);
    // Reads the file back into a surface, through the layout that wrote it. Nothing where the
    // file cannot be read. The steps, where a list is handed in, time the load and the read.
    export [[nodiscard]] std::optional<Surface> readDatabase(const std::filesystem::path&,
        ScanSteps* steps = nullptr);

    // Names stored under Kind, Form, Access, ReadAs and Hints.
    export [[nodiscard]] std::wstring_view typeKindName(TypeKind);
    export [[nodiscard]] std::wstring_view functionKindName(FunctionKind);
    export [[nodiscard]] std::wstring_view propertyFormName(PropertyForm);
    export [[nodiscard]] std::wstring_view accessName(Access);
    export [[nodiscard]] std::wstring_view scanModeName(ScanMode);
    export [[nodiscard]] std::wstring_view hintFormatName(HintFormat);
    // Each parser returns an empty optional for an unrecognized name.
    export [[nodiscard]] std::optional<TypeKind> parseTypeKind(std::wstring_view word);
    export [[nodiscard]] std::optional<FunctionKind> parseFunctionKind(std::wstring_view word);
    export [[nodiscard]] std::optional<PropertyForm> parsePropertyForm(std::wstring_view word);
    export [[nodiscard]] std::optional<Access> parseAccess(std::wstring_view word);
    export [[nodiscard]] std::optional<ScanMode> parseScanMode(std::wstring_view word);
    export [[nodiscard]] std::optional<HintFormat> parseHintFormat(std::wstring_view word);
}
