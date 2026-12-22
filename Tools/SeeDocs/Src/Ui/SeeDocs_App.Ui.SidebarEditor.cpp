module SeeDocs_App.Ui.SidebarEditor;

import SeeDocs_App.Ui.Icons;
import SeeDocs_App.Project;
import SeeDocs_App.SidebarEdits;
import SeeDocs_App.Ui.SidebarRows;
import SeeDocs_App.Surface;

import ClaFi.Controls.Button;
import ClaFi.Controls.CheckBox;
import ClaFi.Controls.InPlaceEdit;
import ClaFi.Controls.Label;
import ClaFi.Controls.Menu;
import ClaFi.Controls.MessageDialog;
import ClaFi.Controls.Panel;
import ClaFi.Controls.RadioButton;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.SplitButton;
import ClaFi.Controls.Stack;
import ClaFi.Controls.Tree;
import ClaFi.Controls.Base.ExpanderBase;
import ClaFi.StdActions;

import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Timer;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace SeeDocs_App::Ui
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;

    namespace
    {
        constexpr std::wstring_view k_addCaption = L"Add";
        constexpr std::wstring_view k_addTooltip = L"Add an item under the selected category, "
            L"or after the selected item";
        constexpr std::wstring_view k_deleteTooltip = L"Take the selected item out, with "
            L"everything under it";
        constexpr std::wstring_view k_deleteTitle = L"Delete category";
    }

    // Add: a press anywhere on it drops the kinds.
    class SidebarEditor::AddButton : public SplitButton
    {
    public:
        template<typename... Args>
        explicit AddButton(const CreateParams&, SidebarEditor&, Args&&...);
    protected:
        [[nodiscard]] bool openDropdownOnPrimaryClick() const override { return true; }
        void dropdown(DropdownEvent&) override;
    private:
        SidebarEditor& m_editor;
    };

    // AddButton

    // A button's metrics and look, as Delete beside it has them, over the tool button's a split
    // button takes.
    template<typename... Args>
    SidebarEditor::AddButton::AddButton(const CreateParams& params, SidebarEditor& editor,
        Args&&... args)
        :
        SplitButton{
            params,
            Elements::Button,
            std::forward<Args>(args)...
        },
        m_editor{ editor }
    {
    }

    // A line per kind, its mark ahead of its caption; the one picked is added.
    void SidebarEditor::AddButton::dropdown(DropdownEvent&)
    {
        Menu menu{ *this };
        for (const SidebarKind kind : k_sidebarKinds)
        {
            const std::optional<RowIcon> icon = rowIconOf(kind);
            menu.add(
                Text{ kindCaption(kind) },
                MenuItem::OnDrawIcon{ [icon](DrawIconEvent& paint) {
                    if (icon.has_value())
                        drawRowIcon(paint, *icon);
                } },
                MenuItem::OnClick{ [this, kind](ClickEvent&) {
                    m_editor.addItem(kind);
                } }
            );
        }
        menu.executeUnder(*this);
    }

    // SidebarEditor

    TreeNode& SidebarEditor::addProjectRoot(const std::wstring_view projectName)
    {
        return m_tree.addNode(
            ItemDragMode::ReorderSiblings,
            HeaderText{ rowIcon(RowIcon::Project), Space{ k_rowIconGap }, projectName }
        );
    }

    StackPanel& SidebarEditor::addKindRadioGroup()
    {
        m_kindSection.add<Label>(Text{ k_kindCaption });
        return m_kindSection.add<StackPanel>(Orientation::Vertical, Padding{ k_choiceIndent, 0.0f });
    }

    void SidebarEditor::addCommands(StackPanel& bar)
    {
        bar.add<AddButton>(
            *this,
            k_addCaption,
            TooltipText{ k_addTooltip }
        );
        Button& remove = bar.add<Button>(StdActions::del, TooltipText{ k_deleteTooltip });
        bindDeleteAction(remove);
        bar.show();
    }

    // **The rows stand until whatever asked has unwound**: a carry is still unwinding on the row
    // it moved, and a click on a row's menu line on the menu. A tick comes after both.
    void SidebarEditor::scheduleRowRebuild()
    {
        m_rebuildTimer.post();
    }

    void SidebarEditor::selectPathOrAncestor(IndexPath path)
    {
        const Row* found = nullptr;
        while (!path.empty() && !found)
        {
            found = findRowByPath(path);
            if (!found)
                path.pop_back();
        }
        Control& current = found
            ? (found->categoryNode
                ? static_cast<Control&>(found->categoryNode->header())
                : *found->leafItem)
            : m_projectRoot.header();
        m_tree.setCurrentItem(current);
        refreshSelectionState();
    }

    // The title bar is outside the tree. Its button acts on the tree even with focus elsewhere.
    void SidebarEditor::bindDeleteAction(Control& target)
    {
        bindAction(target, StdActions::del, [this] { return selectedItem() != nullptr; },
            [this](ActionClickEvent& event) { deleteSelectedItem(event.presenter); });
    }

    void SidebarEditor::buildKindControls()
    {
        for (const SidebarKind kind : k_sidebarKinds)
            addKindRadioButton(kind, kindCaption(kind));
        addSubgroupOption();
        m_kindSection.hide();
    }

    void SidebarEditor::addKindRadioButton(const SidebarKind kind, const std::wstring_view caption)
    {
        m_kindRadioGroup.add<RadioButton>(
            caption,
            leftAlignedChoicePadding(m_kindRadioGroup),
            HorizontalAlign::Left
        ).bindChoice([this, kind]() {
            const SidebarItem* item = selectedItem();
            return item && item->kind == kind;
        }, [this, kind]() {
            setSelectedItemKind(kind);
        }, RepeatChoice::Skip, [this, kind]() {
            return selectedItem() && canChangeKindTo(kind);
        });
    }

    // Set in as the kinds are, its box under their marks.
    void SidebarEditor::addSubgroupOption()
    {
        m_subgroupOption = &m_kindSection.add<StackPanel>(
            Orientation::Vertical,
            Padding{ k_choiceIndent, k_optionGap }
        );
        m_subgroupOption->add<CheckBox>(
            k_subgroupCaption,
            leftAlignedChoicePadding(m_kindSection),
            HorizontalAlign::Left
        ).bindChoice([this]() {
            const SidebarItem* item = selectedItem();
            return item && item->subgroup;
        }, [this]() {
            if (const SidebarItem* item = selectedItem())
                setSelectedItemSubgroup(!item->subgroup);
        }, { .refresh = ChoiceRefresh::Self });
    }

    // A category's node takes the carry, and its header the name; a divider is a row with no
    // name to type.
    void SidebarEditor::buildRows(const SidebarItems& items, TreeNode& holder,
        const IndexPath& under)
    {
        for (std::size_t i = 0; i != items.size(); ++i)
        {
            const SidebarItem& item = items[i];
            IndexPath path = under;
            path.push_back(i);
            Row row{ .path = path };
            const std::optional<RowIcon> mark = rowIconOf(item.kind);
            switch (item.kind)
            {
                case SidebarKind::Category:
                {
                    TreeNode& node = holder.addNode(
                        std::type_identity<SidebarNodeHeader>{},
                        ItemDragMode::ReorderSiblings,
                        HeaderText{ item.name }
                    );
                    SidebarNodeHeader& header = static_cast<SidebarNodeHeader&>(node.header());
                    header.setMark(*mark);
                    header.onAcceptEdit([this, path](AcceptEditEvent& event) {
                        acceptItemRename(path, event);
                    });
                    node.rows().onItemReorder([this, path, &node](ItemReorderEvent&) {
                        applySidebarRowOrder(path, node.rows());
                    });
                    row.categoryNode = &node;
                    buildRows(item.items, node, path);
                    break;
                }
                case SidebarKind::Divider:
                {
                    row.leafItem = &holder.addItem(std::type_identity<SidebarDividerRow>{});
                    break;
                }
                case SidebarKind::AllTheApis:
                case SidebarKind::Content:
                {
                    SidebarItemRow& made = holder.addItem(std::type_identity<SidebarItemRow>{},
                        Text{ item.name });
                    made.setMark(*mark);
                    made.onAcceptEdit([this, path](AcceptEditEvent& event) {
                        acceptItemRename(path, event);
                    });
                    row.leafItem = &made;
                    break;
                }
            }
            m_rows.push_back(std::move(row));
        }
    }

    // The current row is let go before the rows go, so it never names a dead one. The row asked
    // for is selected afterwards, else the one that was, else the project's node; every node
    // stands open, the sidebar being small.
    void SidebarEditor::rebuildRows()
    {
        IndexPath wanted = m_pendingSelectionPath.value_or(IndexPath{});
        if (!m_pendingSelectionPath.has_value())
        {
            if (const Row* selected = selectedRow())
                wanted = selected->path;
        }
        m_pendingSelectionPath.reset();
        m_tree.setCurrentItem(nullptr);
        m_projectRoot.rows().clearControls();
        m_rows.clear();
        buildRows(m_sidebarItems, m_projectRoot, {});
        attachRowTags();
        m_tree.expandAll();

        selectPathOrAncestor(std::move(wanted));
        const Row* found = selectedRow();
        const SidebarItem* item = found ? itemAt(m_sidebarItems, found->path) : nullptr;
        if (std::exchange(m_renameNewItemAfterRebuild, false) && item)
        {
            if (found->categoryNode)
                static_cast<SidebarNodeHeader&>(found->categoryNode->header()).openEditor();
            else if (item->kind != SidebarKind::Divider)
                static_cast<SidebarItemRow&>(*found->leafItem).openEditor();
        }
    }

    // **The rows are tagged once they all stand**: a row is where its vector put it, and the
    // vector settles only then. A node and its header carry the row alike, the header being
    // what the tree makes current and the node what its rows stack carries.
    void SidebarEditor::attachRowTags()
    {
        for (Row& row : m_rows)
        {
            const Tag tag{ &row };
            if (row.categoryNode)
            {
                row.categoryNode->setTag(tag);
                row.categoryNode->header().setTag(tag);
            }
            else
            {
                row.leafItem->setTag(tag);
            }
        }
    }

    const SidebarEditor::Row* SidebarEditor::rowFromControlTag(const Control* control)
    {
        return control ? control->tag<const Row*>() : nullptr;
    }

    const SidebarEditor::Row* SidebarEditor::selectedRow() const
    {
        return rowFromControlTag(m_tree.currentItem());
    }

    const SidebarEditor::Row* SidebarEditor::findRowByPath(const IndexPath& path) const
    {
        for (const Row& row : m_rows)
        {
            if (row.path == path)
                return &row;
        }
        return nullptr;
    }

    const SidebarItem* SidebarEditor::selectedItem() const
    {
        const Row* row = selectedRow();
        return row ? itemAt(m_sidebarItems, row->path) : nullptr;
    }

    // The new item is named by its kind and, a divider aside, opens for its name at once.
    void SidebarEditor::addItem(const SidebarKind kind)
    {
        SidebarItems items = m_sidebarItems;
        const Row* selected = selectedRow();
        const IndexPath at = insertionPath(items, selected ? &selected->path : nullptr);
        SeeDocs_App::addItem(items, at, kind);
        m_pendingSelectionPath = at;
        m_renameNewItemAfterRebuild = kind != SidebarKind::Divider;
        submitSidebarEdit(std::move(items), true);
    }

    void SidebarEditor::deleteSelectedItem(Control* presenter)
    {
        const Row* selected = selectedRow();
        const SidebarItem* item = selected ? itemAt(m_sidebarItems, selected->path) : nullptr;
        if (!item)
            return;
        const IndexPath path = selected->path;
        if (!item->items.empty())
        {
            Text message;
            message << L"The category " << item->name << L" holds "
                << std::to_wstring(item->items.size())
                << (item->items.size() == 1ull ? L" item" : L" items")
                << L". Delete it with everything under it?";
            Control& owner = presenter ? *presenter : *m_tree.currentItem();
            MessageDialog dialog{ owner, k_deleteTitle, message, MessageIcon::Question };
            if (dialog.executeYesNo() != DialogAnswer::Yes)
                return;
        }
        SidebarItems items = m_sidebarItems;
        m_pendingSelectionPath = deleteItem(items, path);
        submitSidebarEdit(std::move(items), true);
    }

    bool SidebarEditor::canChangeKindTo(const SidebarKind kind) const
    {
        const SidebarItem* item = selectedItem();
        return item && SeeDocs_App::canChangeKindTo(*item, kind);
    }

    void SidebarEditor::setSelectedItemKind(const SidebarKind kind)
    {
        const Row* selected = selectedRow();
        if (!selected || !itemAt(m_sidebarItems, selected->path))
            return;
        SidebarItems items = m_sidebarItems;
        SeeDocs_App::setKind(items, selected->path, kind);
        m_pendingSelectionPath = selected->path;
        submitSidebarEdit(std::move(items), true);
    }

    // The rows stand as they are: only the folders move, in the trees and on the pages.
    void SidebarEditor::setSelectedItemSubgroup(const bool subgroup)
    {
        const Row* selected = selectedRow();
        if (!selected)
            return;
        SidebarItems items = m_sidebarItems;
        SidebarItem* item = itemAt(items, selected->path);
        if (!item || item->subgroup == subgroup)
            return;
        item->subgroup = subgroup;
        submitSidebarEdit(std::move(items), false);
    }

    // The row keeps its place, so its words are put right where it stands and no row is built
    // again under the editor.
    void SidebarEditor::acceptItemRename(const IndexPath& path, AcceptEditEvent& event)
    {
        const std::wstring name{ trimmed(event.text.plainText()) };
        if (!itemAt(m_sidebarItems, path))
            return;
        SidebarItems items = m_sidebarItems;
        SidebarItems& list = listAt(items, path);
        SidebarItem& item = list[path.back()];
        const std::wstring refusal = sidebarItemNameError(name, list, &item);
        if (!refusal.empty())
        {
            event.refuse(refusal);
            return;
        }
        if (name == item.name)
            return;
        item.name = name;
        if (const Row* row = findRowByPath(path))
        {
            if (row->categoryNode)
            {
                ExpanderHeader& header = row->categoryNode->header();
                header.setDisplayText(HeaderText{ name }, InvalidationScope::Layout);
            }
            else
            {
                row->leafItem->setDisplayText(Text{ name }, InvalidationScope::Layout);
            }
        }
        submitSidebarEdit(std::move(items), false, path);
    }

    // The rows stand in the order carried, so the items are put in the order the rows name, and
    // the selection follows its item to where it stands now.
    void SidebarEditor::applySidebarRowOrder(const IndexPath& parentPath, StackPanel& rows)
    {
        std::vector<std::size_t> originalIndices;   // the items' old indexes, in the rows' order
        for (const ControlPtr& child : rows.controls())
        {
            const Row* row = rowFromControlTag(child.get());
            if (row && row->path.size() == parentPath.size() + 1ull)
                originalIndices.push_back(row->path.back());
        }
        SidebarItems items = m_sidebarItems;
        if (!reorder(items, parentPath, originalIndices))
            return;
        if (const Row* selected = selectedRow())
            m_pendingSelectionPath = pathAfterReorder(selected->path, parentPath, originalIndices);
        submitSidebarEdit(std::move(items), true);
    }

    void SidebarEditor::submitSidebarEdit(SidebarItems items, const bool rebuild,
        std::optional<IndexPath> renamedAt)
    {
        emitEvent<SidebarEditEvent>(std::move(items), std::move(renamedAt));
        if (rebuild)
            scheduleRowRebuild();
    }

    // The kind set shows for an item, and Delete reads the selection again.
    void SidebarEditor::refreshSelectionState()
    {
        const SidebarItem* item = selectedItem();
        m_kindSection.setVisible(item != nullptr);
        m_subgroupOption->setVisible(item && item->kind == SidebarKind::AllTheApis);
        m_kindRadioGroup.invalidateChildrenStates();
        m_subgroupOption->invalidateChildrenStates();
        StdActions::del.invalidateState();
    }
}
