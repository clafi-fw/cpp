module SeeDocs_App.Ui.NewProject;

import SeeDocs_App.Ui.FolderBox;
import SeeDocs_App.Project;
import SeeDocs_App.Surface;

import ClaFi.Controls.Base.PanelBase;
import ClaFi.Controls.Button;
import ClaFi.Controls.DialogTitle;
import ClaFi.Controls.InPlaceEdit;
import ClaFi.Controls.Label;
import ClaFi.Controls.Panel;
import ClaFi.Controls.Stack;
import ClaFi.Controls.TextBox;

import ClaFi.Icons.MessageIcons;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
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
        constexpr std::wstring_view k_pickTitle = L"Where to store the project";
        constexpr std::wstring_view k_title = L"New project";
        constexpr std::wstring_view k_titleSeparator = L" - ";

        // The box one line is typed into, in the field that gives it a surface of its own.
        template<typename Box>
        [[nodiscard]] Box& addBox(Panel& field)
        {
            return field.createBody<Box>(
                Padding{ 0.0f },
                VerticalTextAnchor::Center
            );
        }
    }

    // NewProjectDialog

    // **The shell is a window's**, framed as the window it stands over is, and the middle and the
    // answers are a message box's. The title is dragged to move it; its one button closes it, the
    // window being whatever its rows come out as and never a size the user picks.
    NewProjectDialog::NewProjectDialog(FormBase& owner, const std::filesystem::path& location,
        const std::wstring_view name, ProjectCreationHandler createProject)
        :
        NewProjectForm{
            owner.appContext(),
            WindowRole::Dialog,
            owner,
            Elements::ToolBar,
            // In the primary window's frame.
            DialogFrame{},
            ClickTarget::Self,
            MouseFocus::Keep,
            Border{ Thickness::Thin },
            Padding{ 0.0f },
            Spacing{ 0.0f }
        },
        m_createProjectHandler{ std::move(createProject) },
        m_title{ createTopBar<DialogTitle>(TitleButtons::Close, Text{ k_title }) },
        m_content{ createBody<Panel>(
            Elements::Page,
            Radius{ 0.0f },
            Padding{ k_contentPadding }
        ) },
        m_column{ m_content.createBody<StackPanel>(
            Orientation::Vertical,
            Spacing{ k_groupSpacing },
            MinSize{ k_columnWidth, 0.0f }
        ) },
        m_nameGroup{ addGroup(m_column) },
        m_nameCaption{ m_nameGroup.add<Label>(Text{ L"Project name" }) },
        m_projectNamePanel{ m_nameGroup.add<Panel>() },
        m_projectNameInput{ addBox<SingleLinePrompt>(m_projectNamePanel) },
        m_locationGroup{ addGroup(m_column) },
        m_locationCaption{ m_locationGroup.add<Label>(Text{ L"Where to store the project?" }) },
        m_locationRow{ m_locationGroup.add<Panel>(Spacing{ k_cellSpacing }) },
        m_parentFolderPanel{ m_locationRow.createBody<Panel>() },
        // Lists from a root only: the project's place is a path from one.
        m_parentFolderInput{ addBox<FolderBox>(m_parentFolderPanel) },
        m_folderGroup{ addGroup(m_column) },
        m_folderCaption{ m_folderGroup.add<Label>(
            Text{ L"The project files will be created in" }
        ) },
        m_projectFolderPreview{ m_folderGroup.add<LabelWithTextLayout>(WordWrap::Yes,
            MaxSize{ k_columnWidth, k_maxFloat }) },
        m_errorLabel{ m_folderGroup.add<Label>(WordWrap::Yes,
            MaxSize{ k_columnWidth, k_maxFloat }) },
        m_dialogButtons{ createBottomBar<DialogAnswerBar>().buttons() },
        m_createButton{ m_dialogButtons.add<Button>(
            L"Create",
            VerticalTextAnchor::Center,
            HorizontalTextAnchor::Center,
            Control::enabledWhen([this]() {
                return !trimmedProjectName().empty();
            }),
            makeOnEvent<ClickEvent>(this, &NewProjectDialog::tryCreateProject)
        ) }
    {
        setAutoFit(AutoFit::Yes);
        std::wstring windowTitle{ k_title };
        windowTitle.append(k_titleSeparator);
        windowTitle.append(appContext().appName().plainText());
        setWindowTitle(windowTitle);
        styleInputField(m_projectNamePanel);
        styleInputField(m_parentFolderPanel);
        m_locationRow.createRightBar<Button>(
            L"Browse",
            EndIcon::OpensWindow,
            VerticalAlign::Center,
            TooltipText{ L"Pick the folder in the desktop's own dialog" },
            makeOnEvent<ClickEvent>(this, &NewProjectDialog::browseForParentFolder)
        );
        m_dialogButtons.add<Button>(
            L"Cancel",
            VerticalTextAnchor::Center,
            HorizontalTextAnchor::Center,
            Button::OnClick{ [](ClickEvent& event) {
                event.closeForm();
            } }
        );
        m_projectNameInput.text() = Text{ name };
        m_parentFolderInput.text() = Text{ location.wstring() };
        m_projectNameInput.onTextEdit([this](TextEditEvent&) {
            updateFolderPreview();
            m_createButton.invalidateState();
        });
        m_parentFolderInput.onTextEdit(this, &NewProjectDialog::updateFolderPreview);
        m_errorLabel.hide();
        updateFolderPreview();
        // The name is what is typed first, so the dialog opens on it, and a name offered arrives
        // selected so that typing replaces it.
        m_projectNameInput.makeCurrentItem();
        m_projectNameInput.selectAll();
    }

    // A separator ending the folder is looked past, so that the folder and the name join once.
    std::filesystem::path NewProjectDialog::parentFolder() const
    {
        const std::filesystem::path typed{
            std::wstring{ trimmed(m_parentFolderInput.text().plainText()) }
        };
        return withoutTrailingSeparator(typed.lexically_normal());
    }

    // Return creates from either box; on an answer it runs that answer, as a click would.
    void NewProjectDialog::nestedKeyDown(KeyDownEvent& event)
    {
        if (consumePromptReturn(event, { &m_projectNameInput, &m_parentFolderInput }))
        {
            tryCreateProject();
            return;
        }
        NewProjectForm::nestedKeyDown(event);
    }

    StackPanel& NewProjectDialog::addGroup(StackPanel& column)
    {
        return column.add<StackPanel>(Orientation::Vertical, Spacing{ k_rowSpacing }, Padding{ 0.0f });
    }

    std::wstring NewProjectDialog::trimmedProjectName() const
    {
        return std::wstring{ trimmed(m_projectNameInput.text().plainText()) };
    }

    // Start the folder picker at the entered folder or its nearest existing ancestor.
    void NewProjectDialog::browseForParentFolder()
    {
        const std::optional<std::filesystem::path> picked = pickFolder(
            *this, k_pickTitle, parentFolder());
        if (!picked)
            return;
        m_parentFolderInput.text() = Text{ picked->wstring() };
        updateFolderPreview();
    }

    // Show the parent folder alone until the user enters a project name.
    void NewProjectDialog::updateFolderPreview()
    {
        const std::wstring name = trimmedProjectName();
        const std::filesystem::path place = parentFolder();
        const std::filesystem::path folder = name.empty() ? place : place / name;
        m_projectFolderPreview.setDisplayText(Text{ appContext().fileLink(folder) },
            TextRefresh::Layout);
        m_errorLabel.hide();
    }

    // Ignore Return on a blank name, as the Create button is disabled.
    void NewProjectDialog::tryCreateProject()
    {
        const std::wstring name = trimmedProjectName();
        if (name.empty())
            return;
        const std::filesystem::path folder = parentFolder() / name;
        std::wstring errorMessage = projectValidationError(name, folder);
        if (errorMessage.empty())
            errorMessage = m_createProjectHandler(folder, name);
        if (!errorMessage.empty())
        {
            showCreationError(errorMessage);
            return;
        }
        close();
    }

    // **An empty folder takes a project**, one standing there before it included; a folder holding
    // anything else is somebody's, and is left to them.
    std::wstring NewProjectDialog::projectValidationError(const std::wstring_view name,
        const std::filesystem::path& folder) const
    {
        if (std::wstring reason = ClaFi::portableFilenameError(name); !reason.empty())
        {
            return reason;
        }
        const std::filesystem::path place = parentFolder();
        if (place.empty() || !place.is_absolute())
            return L"Say where to store the project: a folder on this computer.";
        std::error_code error;
        const auto status = std::filesystem::status(folder, error);
        if (status.type() == std::filesystem::file_type::not_found
            && (!error || error == std::errc::no_such_file_or_directory))
            return {};
        if (error)
            return operationError(L"Could not inspect the project folder.", error);
        if (!std::filesystem::is_directory(status))
            return L"A file of that name stands there already.";
        if (std::filesystem::is_regular_file(folder / k_projectFileName, error))
            return L"A project is stored there already. The Open page opens it.";
        if (error && error != std::errc::no_such_file_or_directory)
            return operationError(L"Could not inspect the project file.", error);
        const bool empty = std::filesystem::is_empty(folder, error);
        if (error)
            return operationError(L"Could not read the project folder.", error);
        if (!empty)
            return L"That folder already contains files. Choose another name or location.";
        return {};
    }

    void NewProjectDialog::showCreationError(const std::wstring_view reason)
    {
        m_errorLabel.setDisplayText(Text{ ColoredText{
            InkWell::redInk(InkGrade::Strong),
            Icons::messageText(MessageIcon::Error, reason)
        } }, TextRefresh::Layout);
        m_errorLabel.show();
    }
}
