module SeeDocs_App.Ui.SidebarTree;

import SeeDocs_App.Ui.Icons;
import SeeDocs_App.Pages;
import SeeDocs_App.Project;
import SeeDocs_App.SidebarEdits;
import SeeDocs_App.Surface;

import ClaFi.Browser.Actions;

import ClaFi.Controls.Tree;
import ClaFi.Controls.Base.ExpanderBase;

import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.StyleSheet;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace SeeDocs_App::Ui
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;

    namespace
    {
        // What follows the item's path and its slash in a key; nothing where the key is not
        // the item's.
        [[nodiscard]] std::optional<std::wstring_view> underItem(const std::wstring_view key,
            const std::wstring_view item)
        {
            if (!hasFolderPrefix(key, item))
            {
                return std::nullopt;
            }
            return key.substr(item.size() + 1);
        }

        void drawOptionsMark(DrawIconEvent& event)
        {
            drawRowIcon(event, RowIcon::Options);
        }

        void drawSidebarMark(DrawIconEvent& event)
        {
            drawRowIcon(event, RowIcon::Sidebar);
        }
    }

    namespace Actions
    {
        Action ProjectOptions{ Text{ L"Project options" },
            Action::OnDrawIcon{ drawOptionsMark } };
        Action EditSidebar{ Text{ L"Edit sidebar" }, Action::OnDrawIcon{ drawSidebarMark } };
    }

    // TreePickEvent

    TreePickEvent::TreePickEvent(const ProjectId pickedProject, const RowKind pickedKind,
        const std::wstring_view pickedItem, const std::wstring_view pickedFolder,
        const ContentsModule* pickedModule, const Type* pickedType,
        const TabDestination tabDestination)
        :
        ::ClaFi::Event{},
        project{ pickedProject },
        kind{ pickedKind },
        item{ pickedItem },
        folder{ pickedFolder },
        module{ pickedModule },
        type{ pickedType },
        destination{ tabDestination }
    {
    }

    // TreeToggleEvent

    TreeToggleEvent::TreeToggleEvent(const ProjectId toggledProject)
        :
        ::ClaFi::Event{},
        project{ toggledProject }
    {
    }

    // TreeEditSidebarEvent

    TreeEditSidebarEvent::TreeEditSidebarEvent(const ProjectId editedProject, IndexPath rowItem)
        :
        ::ClaFi::Event{},
        project{ editedProject },
        item{ std::move(rowItem) }
    {
    }

    // TreeProjectOptionsEvent

    TreeProjectOptionsEvent::TreeProjectOptionsEvent(const ProjectId optionsProject)
        :
        ::ClaFi::Event{},
        project{ optionsProject }
    {
    }

    // SidebarTree

    // **A row is picked by a click, not by becoming current**: the arrow keys walk the rows without
    // opening a page for each one passed, and Enter opens the row they stop on.
    void SidebarTree::addProject(const ProjectId id, const std::wstring_view name,
        const SidebarItems& sidebar, const ContentsTree& contents, const StyleSheet& styles)
    {
        std::unique_ptr<ProjectRows> made = std::make_unique<ProjectRows>();
        ProjectRows& rows = *made;
        rows.id = id;
        rows.sidebar = &sidebar;
        rows.contents = &contents;
        rows.styles = &styles;
        rows.items = flattenItems(sidebar);
        if (!m_projects.empty())
            rows.dividerAbove = &addDivider(Thickness::Heavy);
        rows.node = &addNode(projectText(styles, name));
        rows.node->header().setExpanded(false);
        rows.node->header().onClick([this, id](ClickEvent&) {
            pickHome(id, TabDestination::Current);
        });
        m_projects.push_back(std::move(made));
        connectNode(rows, *rows.node, {});
    }

    // **The rows standing were made over the sidebar and the contents before**, which the project
    // has let go of by now, so they are taken down by what was made and not by what those say.
    void SidebarTree::rebuildProject(const ProjectId id, const SidebarItems& sidebar,
        const ContentsTree& contents, const SidebarExpansionState& open)
    {
        ProjectRows* rows = findProjectRows(id);
        if (!rows)
            return;
        clearRows(*rows);
        rows->sidebar = &sidebar;
        rows->contents = &contents;
        rows->items = flattenItems(sidebar);
        restoreExpansionState(id, open);
    }

    void SidebarTree::renameProject(const ProjectId id, const std::wstring_view name)
    {
        if (ProjectRows* rows = findProjectRows(id))
        {
            ExpanderHeader& header = rows->node->header();
            header.setDisplayText(projectText(*rows->styles, name), InvalidationScope::Layout);
        }
    }

    // The current row is let go before the node goes, so it never names a dead row. The line
    // over the node goes with it, and the project that is first afterwards loses its own.
    void SidebarTree::removeProject(const ProjectId id)
    {
        const Projects::iterator found = std::ranges::find_if(m_projects,
            [id](const std::unique_ptr<ProjectRows>& rows) {
                return rows->id == id;
            });
        if (found == m_projects.end())
            return;
        if ((*found)->node->containsRow(currentItem()))
            setCurrentItem(nullptr);
        if ((*found)->dividerAbove)
            (*found)->dividerAbove->deleteSelf();
        (*found)->node->deleteSelf();
        m_projects.erase(found);
        if (!m_projects.empty() && m_projects.front()->dividerAbove)
        {
            m_projects.front()->dividerAbove->deleteSelf();
            m_projects.front()->dividerAbove = nullptr;
        }
    }

    // The heavy line stands over every node but the first, so the lines follow the nodes about.
    void SidebarTree::orderProjects(const std::span<const ProjectId> ids)
    {
        reorderProjects(m_projects, ids, [](const std::unique_ptr<ProjectRows>& rows) {
            return rows->id;
        });
        std::size_t place = 0ull;
        for (std::size_t i = 0ull; i != m_projects.size(); ++i)
        {
            ProjectRows& rows = *m_projects[i];
            if (i == 0ull && rows.dividerAbove)
            {
                rows.dividerAbove->deleteSelf();
                rows.dividerAbove = nullptr;
            }
            if (i != 0ull)
            {
                if (rows.dividerAbove)
                    moveControl(*rows.dividerAbove, place);
                else
                {
                    rows.dividerAbove = &addDivider(Thickness::Heavy);
                    const ControlSpan children = controls();
                    if (moveToPosition(children.end() - 1, children.begin() + place))
                        invalidateFormAlign();
                }
                ++place;
            }
            moveControl(*rows.node, place++);
        }
    }

    // Make the row before revealing it. A divider has no row, so show its category.
    void SidebarTree::selectPageRow(const ProjectId id, const std::wstring_view item,
        const std::wstring_view folder, const ContentsModule* module, const Type* type)
    {
        ProjectRows* rows = findProjectRows(id);
        if (!rows)
        {
            selectProjectHomeRow(id);
            return;
        }
        const std::optional<std::size_t> apis = apiItemIndexForPath(*rows, item);
        const std::optional<std::size_t> contents = apis.has_value()
            ? rows->contents->findRowIndex(folder, module, type)
            : std::nullopt;
        if (contents.has_value())
        {
            ensureContentsRow(*rows, *apis, *contents);
            const ContentsRowControls& made = rows->items[*apis].contentsRows[*contents];
            revealAndSelectRow(rowControl(made), made.node);
            return;
        }
        const std::optional<std::size_t> index = pageItemIndexForPath(*rows, item);
        if (!index.has_value())
        {
            selectProjectHomeRow(id);
            return;
        }
        const ItemRows& itemRows = rows->items[*index];
        ensureItemRow(*rows, *index);
        if (Control* row = rowControl(itemRows))
            revealAndSelectRow(*row, itemRows.node);
        else if (itemRows.parent.has_value())
        {
            const ItemRows& parent = rows->items[*itemRows.parent];
            revealAndSelectRow(*rowControl(parent), parent.node);
        }
        else
            selectProjectHomeRow(id);
    }

    void SidebarTree::selectProjectHomeRow(const ProjectId id)
    {
        if (ProjectRows* rows = findProjectRows(id))
            revealAndSelectRow(rows->node->header(), rows->node);
        else
            setCurrentItem(nullptr);
    }

    SidebarExpansionState SidebarTree::expansionState(const ProjectId id) const
    {
        SidebarExpansionState open;
        const ProjectRows* rows = findProjectRows(id);
        if (!rows)
            return open;
        open.projectExpanded = rows->node->header().expanded();
        const ContentsRows& contents = rows->contents->rows();
        for (const ItemRows& item : rows->items)
        {
            if (item.node)
            {
                if (!item.node->header().expanded())
                    continue;
                open.expandedItemPaths.push_back(item.path);
            }
            for (std::size_t i = 0; i != item.contentsRows.size(); ++i)
            {
                TreeNode* node = item.contentsRows[i].node;
                if (!node || !node->header().expanded())
                    continue;
                if (contents[i].kind == ContentsRowKind::Folder)
                    open.expandedFolderPaths.push_back(joinFolder(item.path, contents[i].folder));
                else
                {
                    open.expandedModulePaths.push_back(joinFolder(item.path,
                        moduleLink(contents[i].folder, contents[i].module->name)));
                }
            }
        }
        return open;
    }

    // A node open under a closed one is made and opened all the same, so the tree stands as it
    // was left when the closed one opens again.
    void SidebarTree::restoreExpansionState(const ProjectId id, const SidebarExpansionState& open)
    {
        ProjectRows* rows = findProjectRows(id);
        if (!rows)
            return;
        const ScopedPushPop<bool> restoring{ m_restoringExpansion, true };
        for (const std::wstring& path : open.expandedItemPaths)
        {
            const std::optional<std::size_t> index = pageItemIndexForPath(*rows, path);
            if (!index.has_value())
                continue;
            ensureItemRow(*rows, *index);
            if (TreeNode* node = rows->items[*index].node)
                node->header().setExpanded(true);
        }
        const auto openContents = [this, rows](const std::wstring& key, const bool isFolder) {
            for (std::size_t i = 0; i != rows->items.size(); ++i)
            {
                const ItemRows& item = rows->items[i];
                if (item.item->kind != SidebarKind::AllTheApis)
                    continue;
                const std::optional<std::wstring_view> rest = underItem(key, item.path);
                if (!rest.has_value())
                    continue;
                const std::optional<std::size_t> contents = isFolder
                    ? rows->contents->findFolderRowIndex(*rest)
                    : rows->contents->findModuleRowIndex(*rest);
                if (!contents.has_value())
                    return;
                ensureContentsRow(*rows, i, *contents);
                if (TreeNode* node = rows->items[i].contentsRows[*contents].node)
                    node->header().setExpanded(true);
                return;
            }
        };
        for (const std::wstring& key : open.expandedFolderPaths)
            openContents(key, true);
        for (const std::wstring& key : open.expandedModulePaths)
            openContents(key, false);
        if (open.projectExpanded)
            populateProjectChildren(*rows);
        rows->node->header().setExpanded(open.projectExpanded);
    }

    // A command taken from the menu runs before the menu returns, so the row is held for as long
    // as anything can ask about it.
    void SidebarTree::nestedContextPopup(ContextPopupEvent& event)
    {
        m_contextMenuRow = findEnclosingMenuRow(*event.control);
        TreeView::nestedContextPopup(event);
        m_contextMenuRow.reset();
    }

    void SidebarTree::adjustContextPopup(AdjustContextPopupEvent& event)
    {
        if (m_contextMenuRow.has_value())
        {
            const ActionList leading = { &Browser::Actions::OpenInNewTab, nullptr };
            const ActionList trailing = {
                nullptr,
                &Actions::ProjectOptions,
                &Actions::EditSidebar
            };
            event.actions.insert(event.actions.begin(), leading.begin(), leading.end());
            event.actions.insert(event.actions.end(), trailing.begin(), trailing.end());
        }
        TreeView::adjustContextPopup(event);
    }

    // Claimed only while a menu is up on a row, so the click always finds the row held, and
    // anywhere else the browser answers the command for its page.
    void SidebarTree::connectActions()
    {
        const auto query = [this](GetActionStateEvent& event) {
            if (m_contextMenuRow)
            {
                event.claim({});
            }
        };
        bindAction(*this, Actions::ProjectOptions, query, [this] {
            if (m_contextMenuRow)
            {
                emitEvent<TreeProjectOptionsEvent>(m_contextMenuRow->rows->id);
            }
        });
        bindAction(*this, Actions::EditSidebar, query, [this] {
            if (m_contextMenuRow)
            {
                editSidebar(*m_contextMenuRow);
            }
        });
        bindAction(*this, Browser::Actions::OpenInNewTab, query, [this] {
            if (!m_contextMenuRow)
            {
                return;
            }
            const MenuRow& row = *m_contextMenuRow;
            switch (row.kind)
            {
                case RowKind::Home:
                    pickHome(row.rows->id, TabDestination::Background);
                    break;
                case RowKind::Item:
                    pickItem(*row.rows, row.item, TabDestination::Background);
                    break;
                case RowKind::Contents:
                    pickContents(*row.rows, row.item, row.contents, TabDestination::Background);
                    break;
            }
        });
    }

    SidebarTree::ProjectRows* SidebarTree::findProjectRows(const ProjectId id) const
    {
        for (const std::unique_ptr<ProjectRows>& rows : m_projects)
        {
            if (rows->id == id)
                return rows.get();
        }
        return nullptr;
    }

    SidebarTree::SidebarItemRows SidebarTree::flattenItems(const SidebarItems& sidebar)
    {
        SidebarItemRows result;
        const auto add = [&result](const auto& self, const SidebarItems& items,
            const std::optional<std::size_t> parent, const std::wstring_view path) -> void {
            for (const SidebarItem& item : items)
            {
                const std::size_t index = result.size();
                // Held here, since the rows added under it move the vector's strings.
                const std::wstring itemPath = joinFolder(path, item.name);
                result.push_back({
                    .item = &item,
                    .path = itemPath,
                    .parent = parent
                });
                if (item.kind == SidebarKind::Category)
                    self(self, item.items, index, itemPath);
            }
        };
        add(add, sidebar, std::nullopt, {});
        return result;
    }

    std::optional<std::size_t> SidebarTree::pageItemIndexForPath(const ProjectRows& rows,
        const std::wstring_view path)
    {
        if (path.empty())
            return std::nullopt;
        for (std::size_t i = 0; i != rows.items.size(); ++i)
        {
            if (rows.items[i].path == path && hasOwnPage(*rows.items[i].item))
                return i;
        }
        return std::nullopt;
    }

    std::wstring_view SidebarTree::apiRootPath(const ProjectRows& rows, const std::size_t item)
    {
        const ItemRows& itemRows = rows.items[item];
        if (itemRows.item->subgroup)
            return itemRows.path;
        if (itemRows.parent.has_value())
            return rows.items[*itemRows.parent].path;
        return {};
    }

    std::optional<std::size_t> SidebarTree::apiItemIndexForPath(const ProjectRows& rows,
        const std::wstring_view path)
    {
        for (std::size_t i = 0; i != rows.items.size(); ++i)
        {
            if (rows.items[i].item->kind == SidebarKind::AllTheApis
                && apiRootPath(rows, i) == path)
            {
                return i;
            }
        }
        return std::nullopt;
    }

    // The items stand in reading order, so an item's place in its list is how many stand in it
    // ahead of the item.
    IndexPath SidebarTree::indexPathOf(const ProjectRows& rows, const std::size_t item)
    {
        IndexPath path;
        for (std::optional<std::size_t> at = item; at.has_value();
            at = rows.items[*at].parent)
        {
            std::size_t place = 0;
            for (std::size_t i = 0; i != *at; ++i)
            {
                if (rows.items[i].parent == rows.items[*at].parent)
                    ++place;
            }
            path.insert(path.begin(), place);
        }
        return path;
    }

    void SidebarTree::populateProjectChildren(ProjectRows& rows)
    {
        if (rows.childrenPopulated)
            return;
        rows.childrenPopulated = true;
        for (std::size_t i = 0; i != rows.items.size(); ++i)
        {
            if (!rows.items[i].parent.has_value())
                makeItemRow(rows, i, *rows.node);
        }
    }

    void SidebarTree::populateItemChildren(ProjectRows& rows, const std::size_t item)
    {
        ItemRows& itemRows = rows.items[item];
        if (itemRows.childrenPopulated || !itemRows.node)
            return;
        if (itemRows.item->kind == SidebarKind::Category)
        {
            itemRows.childrenPopulated = true;
            for (std::size_t i = 0; i != rows.items.size(); ++i)
            {
                if (rows.items[i].parent == item)
                    makeItemRow(rows, i, *itemRows.node);
            }
            return;
        }
        populateTopLevelApiRows(rows, item, *itemRows.node);
    }

    void SidebarTree::populateTopLevelApiRows(ProjectRows& rows, const std::size_t item,
        TreeNode& holder)
    {
        ItemRows& itemRows = rows.items[item];
        itemRows.childrenPopulated = true;
        itemRows.contentsRows.assign(rows.contents->rows().size(), ContentsRowControls{});
        for (const std::size_t index : rows.contents->rootRowIndexes())
            makeContentsRow(rows, item, index, holder);
    }

    void SidebarTree::populateContentsChildren(ProjectRows& rows, const std::size_t item,
        const std::size_t contents)
    {
        ContentsRowControls& made = rows.items[item].contentsRows[contents];
        if (made.childrenPopulated || !made.node)
            return;
        made.childrenPopulated = true;
        for (const std::size_t child : rows.contents->rows()[contents].children)
            makeContentsRow(rows, item, child, *made.node);
    }

    // A node is made closed: its rows are made as it opens. A divider is a line, which no pick
    // lands on. An All the APIs item without a subgroup makes the folders and the root's modules
    // in its place at once, as the rows of its holder.
    void SidebarTree::makeItemRow(ProjectRows& rows, const std::size_t item, TreeNode& holder)
    {
        ItemRows& itemRows = rows.items[item];
        const SidebarItem& sidebarItem = *itemRows.item;
        ProjectRows* holderRows = &rows;
        const auto picked = [this, holderRows, item](ClickEvent&) {
            pickItem(*holderRows, item, TabDestination::Current);
        };
        switch (sidebarItem.kind)
        {
            case SidebarKind::Divider:
                itemRows.divider = &holder.addDivider();
                return;
            case SidebarKind::Content:
                itemRows.row = &holder.addItem(itemText(*rows.styles, sidebarItem));
                itemRows.row->onClick(picked);
                return;
            case SidebarKind::AllTheApis:
                if (sidebarItem.subgroup)
                    break;
                populateTopLevelApiRows(rows, item, holder);
                return;
            case SidebarKind::Category:
                break;
        }
        HeaderText header{ *rows.styles };
        header << itemText(*rows.styles, sidebarItem);
        itemRows.node = &holder.addNode(std::move(header));
        itemRows.node->header().setExpanded(false);
        itemRows.node->header().onClick(picked);
        connectNode(rows, *itemRows.node, { .item = item });
    }

    void SidebarTree::makeContentsRow(ProjectRows& rows, const std::size_t item,
        const std::size_t contents, TreeNode& holder)
    {
        const ContentsRow& row = rows.contents->rows()[contents];
        ContentsRowControls& made = rows.items[item].contentsRows[contents];
        const StyleSheet& styles = *rows.styles;
        if (row.kind == ContentsRowKind::Folder)
        {
            made.node = &holder.addNode(folderText(styles, row.folder));
        }
        else if (row.kind == ContentsRowKind::Type)
        {
            made.item = &holder.addItem(typeRowText(styles, *row.type));
        }
        else if (row.children.empty())
        {
            made.item = &holder.addItem(Text{
                styles,
                rowIcon(RowIcon::Module),
                Space{ k_iconGap },
                row.module->shownName
            });
        }
        else
        {
            made.node = &holder.addNode(HeaderText{
                styles,
                rowIcon(RowIcon::Module),
                Space{ k_iconGap },
                row.module->shownName
            });
        }

        ProjectRows* holderRows = &rows;
        const auto picked = [this, holderRows, item, contents](ClickEvent&) {
            pickContents(*holderRows, item, contents, TabDestination::Current);
        };
        if (made.item)
        {
            made.item->onClick(picked);
            return;
        }
        made.node->header().setExpanded(false);
        made.node->header().onClick(picked);
        connectNode(rows, *made.node, { .item = item, .contents = contents });
    }

    void SidebarTree::ensureItemRow(ProjectRows& rows, const std::size_t item)
    {
        const ItemRows& itemRows = rows.items[item];
        if (itemRows.node || itemRows.row || itemRows.divider || itemRows.childrenPopulated)
            return;
        if (!itemRows.parent.has_value())
        {
            populateProjectChildren(rows);
            return;
        }
        ensureItemRow(rows, *itemRows.parent);
        populateItemChildren(rows, *itemRows.parent);
    }

    void SidebarTree::ensureContentsRow(ProjectRows& rows, const std::size_t item,
        const std::size_t contents)
    {
        ensureItemRow(rows, item);
        populateItemChildren(rows, item);
        const ContentsRowControls& made = rows.items[item].contentsRows[contents];
        if (made.node || made.item)
            return;
        const std::optional<std::size_t> parent = rows.contents->rows()[contents].parent;
        if (!parent.has_value())
            return;
        ensureContentsRow(rows, item, *parent);
        populateContentsChildren(rows, item, *parent);
    }

    void SidebarTree::clearRows(ProjectRows& rows)
    {
        const Control* current = currentItem();
        if (current && rows.node->rows().containsNested(current))
            setCurrentItem(nullptr);
        rows.node->rows().clearControls();
        rows.childrenPopulated = false;
        rows.items.clear();
    }

    // Connect after the initial collapse. User actions and page selection can then
    // expand a node and raise a toggle event.
    void SidebarTree::connectNode(ProjectRows& rows, TreeNode& node, const NodeFetchTarget fetch)
    {
        ProjectRows* holder = &rows;
        node.onFetchRows([this, holder, fetch](FetchRowsEvent&) {
            if (fetch.contents.has_value())
                populateContentsChildren(*holder, *fetch.item, *fetch.contents);
            else if (fetch.item.has_value())
                populateItemChildren(*holder, *fetch.item);
            else
                populateProjectChildren(*holder);
        });
        node.header().onToggleExpanded([this, holder](ToggleExpandedEvent&) {
            if (!m_restoringExpansion)
                emitEvent<TreeToggleEvent>(holder->id);
        });
    }

    void SidebarTree::pickItem(const ProjectRows& rows, const std::size_t item,
        const TabDestination destination)
    {
        emitEvent<TreePickEvent>(rows.id, RowKind::Item, rows.items[item].path,
            std::wstring_view{}, nullptr, nullptr, destination);
    }

    void SidebarTree::pickContents(const ProjectRows& rows, const std::size_t item,
        const std::size_t contents, const TabDestination destination)
    {
        const ContentsRow& row = rows.contents->rows()[contents];
        emitEvent<TreePickEvent>(rows.id, RowKind::Contents, apiRootPath(rows, item),
            row.folder, row.module, row.type, destination);
    }

    void SidebarTree::pickHome(const ProjectId id, const TabDestination destination)
    {
        emitEvent<TreePickEvent>(id, RowKind::Home, std::wstring_view{}, std::wstring_view{},
            nullptr, nullptr, destination);
    }

    void SidebarTree::editSidebar(const MenuRow& row)
    {
        IndexPath item;
        if (row.kind != RowKind::Home)
            item = indexPathOf(*row.rows, row.item);
        emitEvent<TreeEditSidebarEvent>(row.rows->id, std::move(item));
    }

    // A node's header holds its mark and its text but none of the rows under it, so one row at
    // most holds the control.
    std::optional<SidebarTree::MenuRow> SidebarTree::findEnclosingMenuRow(const Control& control) const
    {
        std::optional<MenuRow> result;
        const auto* row = findAncestor(&control, [&](const Control& part) {
            result = menuRowForControl(part);
            return result.has_value();
        });
        return row ? result : std::nullopt;
    }

    std::optional<SidebarTree::MenuRow> SidebarTree::menuRowForControl(const Control& control) const
    {
        for (const std::unique_ptr<ProjectRows>& rows : m_projects)
        {
            if (&rows->node->header() == &control)
                return MenuRow{ .rows = rows.get(), .kind = RowKind::Home };
            for (std::size_t i = 0; i != rows->items.size(); ++i)
            {
                const ItemRows& item = rows->items[i];
                const Control* row = rowControl(item);
                if (row == &control)
                    return MenuRow{ .rows = rows.get(), .kind = RowKind::Item, .item = i };
                for (std::size_t j = 0; j != item.contentsRows.size(); ++j)
                {
                    const ContentsRowControls& made = item.contentsRows[j];
                    if ((made.item || made.node) && &rowControl(made) == &control)
                    {
                        return MenuRow{
                            .rows = rows.get(),
                            .kind = RowKind::Contents,
                            .item = i,
                            .contents = j
                        };
                    }
                }
            }
        }
        return std::nullopt;
    }

    void SidebarTree::revealAndSelectRow(Control& row, TreeNode* node)
    {
        row.reveal(*this);
        const bool showNode = node && node->header().expanded();
        setCurrentItem(row, showNode ? ScrollIntoView::No : ScrollIntoView::Yes);
        if (showNode)
            node->scrollIntoViewOnAlign();
    }

    // The row an item is picked by: a page's is its row, a node's is its header; a divider has
    // none.
    Control* SidebarTree::rowControl(const ItemRows& item)
    {
        if (item.row)
            return item.row;
        if (item.node)
            return &item.node->header();
        return nullptr;
    }

    // The row a made row is picked by: an item's is the item, a node's is its header.
    Control& SidebarTree::rowControl(const ContentsRowControls& made)
    {
        if (made.item)
            return *made.item;
        return made.node->header();
    }

    HeaderText SidebarTree::projectText(const StyleSheet& styles, const std::wstring_view name)
    {
        return HeaderText{ styles, rowIcon(RowIcon::Project), Space{ k_iconGap }, name };
    }

    HeaderText SidebarTree::folderText(const StyleSheet& styles, const std::wstring_view folder)
    {
        return HeaderText{
            styles,
            rowIcon(RowIcon::Folder),
            Space{ k_iconGap },
            folderNameOf(folder)
        };
    }

    // A row leads with the mark of its kind and ends with its kind word.
    Text SidebarTree::typeRowText(const StyleSheet& styles, const Type& type)
    {
        Text text{ styles, rowIcon(rowIconOf(type)), Space{ k_iconGap }, type.name };
        writeRowKind(text, type);
        return text;
    }

    Text SidebarTree::itemText(const StyleSheet& styles, const SidebarItem& item)
    {
        Text text{ styles };
        if (const std::optional<RowIcon> icon = rowIconOf(item.kind))
            text << rowIcon(*icon) << Space{ k_iconGap };
        text << item.name;
        return text;
    }
}
