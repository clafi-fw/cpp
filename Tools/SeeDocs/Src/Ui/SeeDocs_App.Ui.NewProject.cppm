export module SeeDocs_App.Ui.NewProject;

import SeeDocs_App.Ui.FolderBox;

import ClaFi.Controls.Base.PanelBase;
import ClaFi.Controls.Button;
import ClaFi.Controls.DialogTitle;
import ClaFi.Controls.Label;
import ClaFi.Controls.Panel;
import ClaFi.Controls.Stack;
import ClaFi.Controls.TextBox;

import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

// **A new project is a name and a place**: the folder the project is kept in is the place with the
// name under it, made when the user creates it, and the project reads no sources until its
// options page is given some. See README
namespace SeeDocs_App::Ui
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;

    // Creates a project and returns an error message on failure or an empty string on success.
    export using ProjectCreationHandler = std::function<std::wstring(
        const std::filesystem::path& folder, std::wstring_view name)>;

    using NewProjectForm = Form<PanelBase>;

    // Previews the project folder and shows validation or creation errors below it.
    export class NewProjectDialog : public NewProjectForm
    {
    public:
        NewProjectDialog(FormBase& owner, const std::filesystem::path& location,
            std::wstring_view name, ProjectCreationHandler);
    public:
        [[nodiscard]] std::wstring_view diagnosticText() const override
        {
            return L"NewProjectDialog";
        }
        // The normalized folder path entered by the user, before adding the project name.
        [[nodiscard]] std::filesystem::path parentFolder() const;
    protected:
        void nestedKeyDown(KeyDownEvent&) override;   // Return in a box creates
    private:
        // A question's caption and its answer, one group of the column.
        [[nodiscard]] static StackPanel& addGroup(StackPanel& column);
        [[nodiscard]] std::wstring trimmedProjectName() const;
        void browseForParentFolder();
        void updateFolderPreview();
        void tryCreateProject();
        // Returns an empty string if the name and folder are valid.
        [[nodiscard]] std::wstring projectValidationError(std::wstring_view name,
            const std::filesystem::path& folder) const;
        void showCreationError(std::wstring_view reason);
    private:
        static constexpr float k_contentPadding = 12.0f;
        static constexpr float k_rowSpacing = 6.0f;      // between a caption and its answer
        static constexpr float k_groupSpacing = 16.0f;   // between one question and the next
        static constexpr float k_cellSpacing = 8.0f;
        static constexpr float k_columnWidth = 460.0f;
    private:
        ProjectCreationHandler m_createProjectHandler;
        DialogTitle& m_title;
        Panel& m_content;
        StackPanel& m_column;
        StackPanel& m_nameGroup;
        Label& m_nameCaption;
        TextBox& m_projectNameInput;
        StackPanel& m_locationGroup;
        Label& m_locationCaption;
        Panel& m_locationRow;     // the field, and Browse at its end
        FolderSuggestionProvider m_folderSuggestions{};
        TextBox& m_parentFolderInput;
        StackPanel& m_folderGroup;   // the folder, and a reason it cannot be made there
        Label& m_folderCaption;
        Label& m_projectFolderPreview;
        Label& m_errorLabel;
        StackPanel& m_dialogButtons;
        Button& m_createButton;   // Disabled when the project name is blank.
    };
}
