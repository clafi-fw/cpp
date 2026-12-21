module SeeDocs_App.Ui.OpenPage;

import SeeDocs_App.Ui.Workspace;
import SeeDocs_App.Ui.Browser;
import SeeDocs_App.Ui.Icons;

import ClaFi.App.Settings;

import ClaFi.Controls.Button;
import ClaFi.Controls.Label;
import ClaFi.Controls.Stack;

import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.Core.Context.AppContext;
import ClaFi.StdLib;

namespace SeeDocs_App::Ui
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;

    namespace
    {
        // **The widest a path may make the page.** The menu is measured from its pages, so a long
        // path left to itself would widen the whole backstage; past this it is trimmed, and the
        // tooltip over it shows the rest.
        constexpr float k_pathWidth = 440.0f;
        constexpr float k_iconGap = 5.0f;   // between a row's icon and its text
        constexpr float k_nameGap = 12.0f;  // between a row's name and its folder

        // The button that opens a project in a new tab, under a line saying none is open while
        // none is. A new one is made by the menu's own command, and an open project's options
        // stand on its page, under its node in the tree.
        void addProjectGroup(AppMenuPage& page, Workspace& workspace)
        {
            StackPanel& group = page.addGroup(L"Project");
            if (!workspace.hasOpenProjects())
                group.add<Label>(Text{ L"No project is open" }, TextFormat{ InkGrade::Muted });
            // **The menu closes before the dialog opens**: the menu is a popup, and a popup goes
            // down when a dialog takes the focus - see Platform::pickFolder.
            group.add<Button>(
                L"Browse",
                EndIcon::OpensWindow,
                HorizontalAlign::Left,
                TooltipText{ L"Open a project's folder" },
                Button::OnClick{ [&workspace](ClickEvent& event) {
                    event.closeForm();
                    workspace.browseForProject();
                } }
            );
        }

        void addRecentGroup(AppMenuPage& page, Workspace& workspace)
        {
            const RecentProjects recent = workspace.recentProjects();
            if (recent.empty())
                return;
            StackPanel& group = page.addGroup(L"Recent");
            for (const RecentProject& project : recent)
            {
                const std::filesystem::path& folder = project.folder;
                Text row{ rowIcon(RowIcon::Folder), Space{ k_iconGap }, project.name };
                row << Space{ k_nameGap } << ColoredText{ InkGrade::Muted, folder.wstring() };
                TooltipText location;
                location << page.appContext().fileLink(folder);
                group.add<ToolButton>(
                    row,
                    std::move(location),
                    HorizontalTextAnchor::Left,
                    WordWrap::No,
                    MaxSize{ k_pathWidth, k_maxFloat },
                    ToolButton::OnClick{ [&workspace, folder](ClickEvent& event) {
                        event.closeForm();
                        workspace.openFolder(folder);
                    } }
                );
            }
        }
    }

    void buildOpenPage(AppMenuPage& page, Workspace& workspace)
    {
        addProjectGroup(page, workspace);
        addRecentGroup(page, workspace);
    }
}
