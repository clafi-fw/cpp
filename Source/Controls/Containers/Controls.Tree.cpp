module ClaFi.Controls.Tree;

import ClaFi.Controls.Menu;
import ClaFi.Controls.TextItems;
import ClaFi.Controls.Button;
import ClaFi.Controls.Divider;
import ClaFi.Controls.Expander;
import ClaFi.Controls.Base.ExpanderBase;
import ClaFi.Controls.Stack;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.Scaler;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    // TreeItem

    ScaledSize TreeItem::calculateContent(AlignEvent& event)
    {
        ScaledSize result = ToolButton::calculateContent(event);
        result.x += TreeRows::textLead(event.scaler(), m_level);
        return result;
    }

    // The text is measured in the width the lead leaves, the box it is painted in; measured in
    // the whole width, a wrapping text that fits that and not the box comes out a line short.
    void TreeItem::alignContent(AlignEvent& event, ScaledPosition position,
        ScaledSize& contentSize)
    {
        const float lead = TreeRows::textLead(event.scaler(), m_level);
        contentSize.x = std::max(0.0f, contentSize.x - lead);
        position.x += lead;
        ToolButton::alignContent(event, position, contentSize);
        contentSize.x += lead;
    }

    // A row stating a format of its own is measured whole: m_rowTextHeight is that of body text.
    ScaledSize TreeItem::measureText(AlignEvent& event, ScaledSize maxDimensions,
        const Text& text)
    {
        if (m_tree.m_rowTextHeight.has_value() && !textFormat())
            return { 0.0f, *m_tree.m_rowTextHeight };
        return ToolButton::measureText(event, maxDimensions, text);
    }

    FloatRect TreeItem::iconRect(const PaintEvent& event) const
    {
        FloatRect result = ToolButton::iconRect(event);
        result.offset(TreeRows::textLead(event.scaler(), m_level), 0.0f);
        return result;
    }

    void TreeItem::adjustTextRect(AdjustTextRectEvent& event) const
    {
        event.textBounds.left += TreeRows::textLead(event.scaler(), m_level);
        ToolButton::adjustTextRect(event);
    }

    // TreeDivider

    // Counted in the width as a row's lead is, so the line never ends before it starts.
    ScaledSize TreeDivider::calculateContent(AlignEvent& event)
    {
        ScaledSize result = Divider::calculateContent(event);
        result.x += event.scale(lead());
        return result;
    }

    // The lead is on the left alone: the line starts where the rows of its level do.
    void TreeDivider::paintSurface(PaintEvent& event)
    {
        event.defaultPaintSurface(leadingInset());
    }

    void TreeDivider::paintFrame(PaintEvent& event)
    {
        event.defaultPaintFrame(leadingInset());
    }

    float TreeDivider::lead() const
    {
        return TreeRows::indent(m_level);
    }

    FloatInset TreeDivider::leadingInset() const
    {
        const Padding room = padding();
        return {
            .left = room.x + lead(),
            .top = room.y,
            .right = room.x,
            .bottom = room.y
        };
    }

    // TreeNodeHeader

    // A tree node builds its header and holds it, so the parent is that node.
    ScaledSize TreeNodeHeader::measureText(AlignEvent& event, ScaledSize maxDimensions,
        const Text& text)
    {
        const TreeView& tree = static_cast<const TreeNode*>(parent())->m_tree;
        if (tree.m_rowTextHeight.has_value() && !textFormat())
            return { 0.0f, *tree.m_rowTextHeight };
        return ExpanderHeader::measureText(event, maxDimensions, text);
    }

    // TreeNode

    // **Left from a row inside the node goes to its header.** The header opens on Right and closes
    // on Left by itself, and leaves Left on a closed node to the node holding this one, so a run
    // of presses climbs the tree a level at a time.
    void TreeNode::nestedKeyDown(KeyDownEvent& event)
    {
        ExpanderHeader& strip = header();
        if (event.key == Keys::Left && event.modifiers.empty() && !strip.isFocused())
        {
            setFocusByKey(strip, event.modifiers);
            strip.scrollIntoView();
            event.handled = true;
            return;
        }
        Expander::nestedKeyDown(event);
    }

    // The header leaves Right on an open node to the tree, and the rows are where it goes - the way
    // Left from a row comes back to the header. A shut node's rows are hidden and hold no stop.
    Control* TreeNode::navigationNeighbor(const Control& child, const NavigationStep& step)
    {
        const bool intoRows = &child == &header() && step.direction == NavigationDirection::Right;
        if (intoRows && m_rows.holdsNavigationStop())
            return &m_rows;
        return Expander::navigationNeighbor(child, step);
    }

    void TreeNode::layOutHeader(const ControlMetrics& buttonMetrics)
    {
        ExpanderHeader& strip = header();
        strip.setPadding(TreeRows::Inset, buttonMetrics.padding.y);
        strip.setSpacing(TreeRows::Gap);
        strip.setMinSize(0.0f, buttonMetrics.minSize.y);
        strip.setLead(TreeRows::indent(m_level));
        strip.setWordWrap(WordWrap::No);
        ExpanderButton& mark = strip.button();
        mark.setIconSize(IconSize{ TreeRows::MarkSize });
        // No padding across, so the mark never makes the row taller than its text does.
        mark.setPadding(TreeRows::MarkPadding, 0.0f);
        mark.setMinSize(0.0f);
    }

    // Tree

    // By index: a node opening may fetch nodes, and they join the end of the list.
    void TreeView::expandAll()
    {
        for (std::size_t i = 0; i != m_nodes.size(); ++i)
            m_nodes[i]->header().setExpanded(true);
        showCurrentRow();
    }

    void TreeView::collapseAll()
    {
        for (TreeNode* node : m_nodes)
            node->header().setExpanded(false);
        showCurrentRow();
    }

    // By index, as expandAll: the current row's own node may fetch nodes as it opens.
    void TreeView::collapseOthers()
    {
        for (std::size_t i = 0; i != m_nodes.size(); ++i)
        {
            TreeNode& node = *m_nodes[i];
            node.header().setExpanded(holdsCurrentRow(node));
        }
        showCurrentRow();
    }

    float TreeView::dropLineInset(const Control& row) const
    {
        return row.scaledPadding().x + TreeRows::textLead(scaler(), rowLevel(row));
    }

    Control* TreeView::groupEndDropTarget(Control& row, const std::span<Control* const> items)
    {
        Control* item = &row;
        const auto branch = std::ranges::find(m_nodes, row.parent());
        if (branch != m_nodes.end() && &(*branch)->header() == &row)
        {
            TreeNode& node = **branch;
            if (node.header().expanded() && std::ranges::any_of(node.rows().controls(),
                [](const ControlPtr& child) { return child->visible(); }))
            {
                return nullptr;
            }
            item = &node;
        }
        if (nextVisibleSiblingOf(*item))
        {
            return nullptr;
        }
        // At the foot of a branch the following outer row owns the gap from either side.
        while (item->parent() && item->parent()->isHostedAsBody())
        {
            const auto owner = std::ranges::find(m_nodes, item->parent()->parent());
            if (owner == m_nodes.end())
            {
                break;
            }
            if (std::ranges::find(items, &(*owner)->header()) != items.end())
            {
                return nullptr;
            }
            item = *owner;
            if (Control* next = nextVisibleSiblingOf(*item))
            {
                const auto node = std::ranges::find(m_nodes, next);
                return node == m_nodes.end() ? next : &(*node)->header();
            }
        }
        return &row;
    }

    void TreeView::expandDropTarget(Control& row)
    {
        for (TreeNode* node : m_nodes)
        {
            if (&node->header() == &row)
            {
                node->header().setExpanded(true);
                return;
            }
        }
    }

    // **Every row is one line**, and where the tree's width is given no row's width is read, so
    // one line's height is measured for all of them. A tree scrolled across is as wide as its
    // widest row. See Controls#tree
    void TreeView::calculateChildren(FormBase& form)
    {
        m_rowTextHeight.reset();
        if (isWidthGivenFromOutside() && !isScrolledByParent(ScrollAxis::Horizontal))
        {
            const Text sample{ k_lineHeightSample };
            m_rowTextHeight = textEngine().measureText(form.context(), sample,
                { k_maxFloat, k_maxFloat }, false, false).y;
        }
        TreeViewBase::calculateChildren(form);
    }

    // A node's mark opens the node rather than standing as a row, so it is no item.
    bool TreeView::defaultCanFocusItem(Control& value)
    {
        return TreeViewBase::defaultCanFocusItem(value) && isRow(value);
    }

    // The application has first refusal, and a handler that stops the event has replaced the
    // menu outright; one on AdjustContextPopupEvent adjusts the tree's commands instead, and a
    // tree with no node has none of its own. Stopped here before a menu runs, so nothing above
    // raises a second menu behind this one. The menu stands on the row it was asked for - the one
    // under the pointer, or the current row from the keyboard - rather than on the tree, whose
    // bounds run past the window the moment it scrolls.
    void TreeView::nestedContextPopup(ContextPopupEvent& event)
    {
        TreeViewBase::nestedContextPopup(event);
        if (event.propagationStopped())
            return;
        ActionList items;
        if (!m_nodes.empty())
            items = { &m_expandAll, &m_collapseAll, &m_collapseOthers };
        AdjustContextPopupEvent adjustEvent{ *event.control, event.form, items, event.mousePos };
        adjustContextPopup(adjustEvent);
        if (adjustEvent.propagationStopped() || items.empty())
            return;
        event.stopPropagation();
        Menu menu{ *event.control };
        menu.addActions(items);
        menu.execute();
    }

    void TreeView::nestedControlDeleted(Control* item)
    {
        TreeViewBase::nestedControlDeleted(item);
        std::erase_if(m_nodes, [item](const TreeNode* node) {
            return node == item;
        });
    }

    StackViewBase::DropMarkers TreeView::dropMarkers(const Control& target, const DropZone zone) const
    {
        if (zone != DropZone::Inside)
        {
            return {
                .frameRow = &dropParentRow(target, zone),
                .slotRow = &target,
                .lineInset = dropLineInset(target)
            };
        }
        // A node's bounds end after its visible descendants, even when the last child is a branch.
        const auto branch = std::ranges::find(m_nodes, target.parent());
        return {
            .frameRow = &target,
            .slotRow = branch == m_nodes.end() ? &target : *branch,
            .lineInset = target.scaledPadding().x + TreeRows::textLead(scaler(), rowLevel(target) + 1)
        };
    }

    void TreeView::writeDefaultDropHint(Text& text, const Control& source, const Control& target,
        const DropZone zone) const
    {
        const std::wstring sourceName = rowName(source);
        const std::wstring parentName = rowName(dropParentRow(target, zone));
        text << L"Move " << ColoredText{ InkColor::Spot, sourceName }
            << L" to " << ColoredText{ InkColor::Spot, parentName };
    }

    const Control& TreeView::dropParentRow(const Control& target, const DropZone zone) const
    {
        if (zone == DropZone::Inside)
        {
            return target;
        }
        for (const Control* part = target.parent(); part && part != this; part = part->parent())
        {
            if (part->isHostedAsBody())
            {
                const auto owner = std::ranges::find(m_nodes, part->parent());
                if (owner != m_nodes.end())
                {
                    return (*owner)->header();
                }
            }
        }
        return *this;
    }

    std::size_t TreeView::rowLevel(const Control& row) const
    {
        std::size_t level = 0;
        for (const Control* part = row.parent(); part && part != this; part = part->parent())
        {
            if (part->isHostedAsBody())
            {
                ++level;
            }
        }
        return level;
    }

    std::wstring TreeView::rowName(const Control& row) const
    {
        if (&row == this)
        {
            return L"Root";
        }
        Text buffer;
        AdjustChildTextEvent event{ formContext(), row, buffer, EventPhase::Paint };
        adjustChildText(event);
        std::wstring name = typedForm(event.result());
        if (name.empty())
        {
            return L"item";
        }
        return name;
    }

    // Claiming says this tree is what the command acts on; what it claims says whether there is
    // anything left for it to move.
    void TreeView::connectActions()
    {
        onGetActionState([this](GetActionStateEvent& event) {
            if (&event.action == &m_expandAll)
                event.claim({ .enabled = hasNode(false) });
            else if (&event.action == &m_collapseAll)
                event.claim({ .enabled = hasNode(true) });
            else if (&event.action == &m_collapseOthers)
                event.claim({});
        });
        onActionClick([this](ActionClickEvent& event) {
            if (&event.action == &m_expandAll)
                expandAll();
            else if (&event.action == &m_collapseAll)
                collapseAll();
            else if (&event.action == &m_collapseOthers)
                collapseOthers();
        });
    }

    // A node's header stands in the node, outside its rows, and the node stands in the rows of
    // another or in the tree. What stands inside the header - its mark - has the header for a
    // parent, and a header is in no rows, which is what keeps it out.
    bool TreeView::isRow(const Control& control) const
    {
        const Control* parent = control.parent();
        if (!parent)
            return false;
        if (parent == this)
            return true;
        if (parent->isHostedAsBody())
            return isRow(*parent->parent());
        const Control* nodeParent = parent->parent();
        const bool nodeInRows = nodeParent && (nodeParent == this || nodeParent->isHostedAsBody());
        return nodeInRows && !control.isHostedAsBody() && isRow(*parent);
    }

    Control* TreeView::currentRow()
    {
        Control* item = containerCurrentItem(CheckSelf::Yes);
        return item && containsNested(item, CheckSelf::No) ? item : nullptr;
    }

    bool TreeView::holdsCurrentRow(const TreeNode& node)
    {
        const Control* row = currentRow();
        if (!row)
            return false;
        return row == &node.header() || node.rows().containsNested(row);
    }

    bool TreeView::hasNode(const bool expanded) const
    {
        return std::ranges::any_of(m_nodes, [expanded](const TreeNode* node) {
            return node->header().expanded() == expanded;
        });
    }

    void TreeView::showCurrentRow()
    {
        if (Control* row = currentRow())
            row->scrollIntoViewOnAlign();
    }

}
