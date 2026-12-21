module;
#include "../Y-Core/System/EventBindings.h"
export module SeeDocs_App.Ui.SidebarEditor;

import SeeDocs_App.Ui.Icons;
import SeeDocs_App.Project;
import SeeDocs_App.SidebarEdits;

import ClaFi.Controls.CheckBox;
import ClaFi.Controls.InPlaceEdit;
import ClaFi.Controls.Panel;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.SplitButton;
import ClaFi.Controls.Stack;
import ClaFi.Controls.Tree;
import ClaFi.Controls.Base.StackBase;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Timer;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace SeeDocs_App::Ui
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;

    // **A project's sidebar as its editor**: the items as a tree under the project's own node,
    // which always stands; Add, dropping the kinds, and Delete over the selected item, in the bar
    // the editor is given; the selected item's kind picked at the right; a name typed where it
    // stands; whether an All the APIs item puts the folders in a subgroup; and the items under one
    // node carried into another order. Every edit says what the sidebar is to be, and the editor
    // shows the items as they read once it is written. See the README beside the project.
    export class SidebarEditor : public Panel
    {
    public:
        template<typename... Args>
        explicit SidebarEditor(const CreateParams&, std::wstring_view projectName,
            const SidebarItems&, Args&&...);
    public:
        DECLARE_EVENT(SidebarEditEvent, OnSidebarEdit, onEdit)
    public:
        // Puts Add and Delete into the bar, which the editor reads the selected item for.
        void addCommands(StackPanel& bar);
        // Rebuilds the rows after the current event handler returns.
        void scheduleRowRebuild();
        // Selects the row at the path or its nearest existing ancestor.
        void selectPathOrAncestor(IndexPath);
    private:
        class AddButton;
        // A row of the editor's tree, and the item it stands for. Its controls carry it as their
        // tag.
        struct Row
        {
            IndexPath path{};
            TreeNode* categoryNode{ nullptr };
            TreeItem* leafItem{ nullptr };   // Page, All the APIs item or divider.
        };
        using Rows = std::vector<Row>;
    private:
        // Adds the project's own node to the tree: its mark, its name, and the carry for its rows.
        [[nodiscard]] TreeNode& addProjectRoot(std::wstring_view projectName);
        // Adds the kind set's caption and the set under it, set in from the caption.
        [[nodiscard]] StackPanel& addKindRadioGroup();
        void bindDeleteAction(Control&);
        void buildKindControls();
        void addKindRadioButton(SidebarKind, std::wstring_view caption);
        void addSubgroupOption();   // under the kinds, for an All the APIs item
        // Makes the rows under the node for the items, each knowing where it stands.
        void buildRows(const SidebarItems&, TreeNode& holder, const IndexPath& under);
        void attachRowTags();   // after all row addresses are stable
        void rebuildRows();   // over the items as they now read, the selection kept
        // The row the control stands for - a node, its header, or an item's row; null for the
        // project's own node, or none.
        [[nodiscard]] static const Row* rowFromControlTag(const Control*);
        [[nodiscard]] const Row* selectedRow() const;
        [[nodiscard]] const Row* findRowByPath(const IndexPath&) const;
        [[nodiscard]] const SidebarItem* selectedItem() const;
        void addItem(SidebarKind);   // under the selected category, else after the selected item
        void deleteSelectedItem(Control* presenter);
        // Whether the selected item may be of the kind.
        [[nodiscard]] bool canChangeKindTo(SidebarKind) const;
        void setSelectedItemKind(SidebarKind);
        void setSelectedItemSubgroup(bool);
        // Reject an invalid name and show the reason in the editor.
        void acceptItemRename(const IndexPath&, AcceptEditEvent&);
        // The items under one node were carried into another order.
        void applySidebarRowOrder(const IndexPath& parentPath, StackPanel& rows);
        // Sends the edited items to the owner and schedules a rebuild if requested.
        void submitSidebarEdit(SidebarItems, bool rebuild,
            std::optional<IndexPath> renamedAt = std::nullopt);
        void refreshSelectionState();
    private:
        static constexpr float k_treeWidth = 340.0f;    // the bar the tree stands in
        static constexpr float k_treePadding = 4.0f;
        static constexpr float k_kindsPadding = 12.0f;  // between the tree and the kind set
        static constexpr float k_choiceIndent = 20.0f;  // the kinds in from their caption
        static constexpr float k_optionGap = 8.0f;      // between the kinds and the option
        static constexpr std::wstring_view k_kindCaption = L"Kind";
        static constexpr std::wstring_view k_subgroupCaption = L"In a subgroup";

        const SidebarItems& m_sidebarItems;   // the project's, read whenever the rows are built
        Rows m_rows{};
        std::optional<IndexPath> m_pendingSelectionPath{};
        bool m_renameNewItemAfterRebuild{ false };
        UiTimer m_rebuildTimer{};
        ScrollBox& m_treeScrollBox{ createLeftBar<ScrollBox>(
            PreferredSize{ k_treeWidth, 0.0f },
            ScrollBars::Vertical,
            Elements::Section
        ) };
        TreeView& m_tree{ m_treeScrollBox.createBody<TreeView>(Padding{ k_treePadding }) };
        TreeNode& m_projectRoot;
        StackPanel& m_kindSection{ createBody<StackPanel>(
            Orientation::Vertical,
            Padding{ k_kindsPadding, 0.0f }
        ) };
        StackPanel& m_kindRadioGroup{ addKindRadioGroup() };
        StackPanel* m_subgroupOption{ nullptr };   // shown for an All the APIs item
    };


    //-------------------------------------------------------------------------


    template<typename... Args>
    SidebarEditor::SidebarEditor(const CreateParams& params, const std::wstring_view projectName,
        const SidebarItems& items, Args&&... args)
        :
        Panel{
            params,
            Padding{ 0.0f },
            std::forward<Args>(args)...
        },
        m_sidebarItems{ items },
        m_projectRoot{ addProjectRoot(projectName) }
    {
        bindDeleteAction(m_tree);
        buildKindControls();
        m_rebuildTimer.onTick(this, &SidebarEditor::rebuildRows);
        m_tree.onCurrentItemChange(this, &SidebarEditor::refreshSelectionState);
        m_projectRoot.rows().onItemReorder([this](ItemReorderEvent&) {
            applySidebarRowOrder({}, m_projectRoot.rows());
        });
        rebuildRows();
    }
}
