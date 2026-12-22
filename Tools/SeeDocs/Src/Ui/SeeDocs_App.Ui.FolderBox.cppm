export module SeeDocs_App.Ui.FolderBox;

import ClaFi.Controls.TextBox;
import ClaFi.Core.TextEngine.Text;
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

    // Suggests matching subfolders and appends a separator to the chosen path. See README
    export class FolderSuggestionProvider : public EditSuggestionProvider
    {
    public:
        // Where a path typed relative starts from; with none, only a path from a root lists.
        void setBaseFolder(std::filesystem::path);
        [[nodiscard]] EditSuggestions suggest(const Text&, SuggestionRequest) override;
        [[nodiscard]] std::optional<std::wstring> replacementText(std::size_t itemIndex) override;
    private:
        std::filesystem::path m_baseFolder{};
        std::wstring m_typedPath{};
        FolderNames m_matchingFolderNames{};
    };
}
