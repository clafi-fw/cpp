export module SeeDocs_App.Ui.FolderBox;

import ClaFi.Controls.DropList;
import ClaFi.Controls.InPlaceEdit;
import ClaFi.Core.Foundation;
import ClaFi.StdLib;

// **A folder typed into a box**, with the folders under what is typed listed under the box: a
// folder picked goes into the box, and the folders under it are listed in turn. See README
namespace SeeDocs_App::Ui
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;

    export [[nodiscard]] std::optional<std::filesystem::path> pickFolder(FormBase& owner,
        std::wstring_view title, std::filesystem::path candidate);

    using FolderNames = std::vector<std::wstring>;

    // The folders under what is typed, a line each; a folder picked is walked into. See README
    export class FolderSuggester : public Suggester
    {
    public:
        // Where a path typed relative starts from; with none, only a path from a root lists.
        void setBase(std::filesystem::path);
        [[nodiscard]] DropListLines suggest(std::wstring_view typed) override;
        [[nodiscard]] std::wstring pick(std::size_t line) override;
        [[nodiscard]] bool pickAccepts() const override { return false; }
    private:
        std::filesystem::path m_base{};
        std::wstring m_typed{};   // what the lines were listed for
        FolderNames m_names{};    // the folders listed, a line each
    };

    export class FolderBox : public SuggestionPrompt
    {
    public:
        using SuggestionPrompt::SuggestionPrompt;
    public:
        void setBaseFolder(std::filesystem::path base) { m_folders.setBase(std::move(base)); }
    protected:
        [[nodiscard]] PromptMatches suggestions(std::wstring_view, SuggestionRequest) override;
        [[nodiscard]] std::optional<std::wstring> suggestionValue(std::size_t line) override;
    private:
        FolderSuggester m_folders{};
    };
}
