module Themes_App.DesignPage;

import Themes_App.ApplyToControl;
import Themes_App.Consts;
import Themes_App.ElementPage;
import Themes_App.Elements;
import Themes_App.PageKinds;
import Themes_App.PreviewPage;
import Themes_App.RuleSlider;

import ClaFi.Controls.Button;
import ClaFi.Controls.CodeBlock;
import ClaFi.Controls.DoDont;
import ClaFi.Controls.Grids;
import ClaFi.Controls.InPlaceEdit;
import ClaFi.Controls.Label;
import ClaFi.Controls.PageControl;
import ClaFi.Controls.Panel;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.Stack;
import ClaFi.Controls.Tree;

import ClaFi.Icons.PlusMark;
import ClaFi.Icons.RowIcons;

import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Styles;
import ClaFi.Core.AppTheme_Theme;
import ClaFi.Core.Foundation;
import ClaFi.Core.Foundation.EditHistory;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.InkWell;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace Themes_App
{
    namespace RowIcons = ::ClaFi::Icons::RowIcons;

    namespace
    {
        constexpr std::wstring_view k_elementsAnchor{ L"Elements" };
        constexpr std::array k_selectedTextOutputs{ PaintChannel::Surface, PaintChannel::Text };
        constexpr std::array k_foundTextOutputs{ PaintChannel::Surface };

        struct StylePreview
        {
            ElementId element{};
            PreviewPage page{};
        };

        constexpr StylePreview k_stylePreviews[]{
            { Elements::Dialog, PreviewPage::Windows },
            { Elements::DialogTitle, PreviewPage::Windows },
            { Elements::Menu, PreviewPage::Windows },
            { Elements::Tooltip, PreviewPage::Windows },
            { Elements::Dropdown, PreviewPage::Windows },
            { Elements::Page, PreviewPage::Surfaces },
            { Elements::Section, PreviewPage::Surfaces },
            { Elements::SectionHeader, PreviewPage::Surfaces },
            { Elements::Expander, PreviewPage::Surfaces },
            { Elements::Divider, PreviewPage::Surfaces },
            { Elements::ToolBar, PreviewPage::Surfaces },
            { Elements::Field, PreviewPage::Inputs },
            { Elements::Button, PreviewPage::Inputs },
            { Elements::ToolButton, PreviewPage::Inputs },
            { Elements::TextBox, PreviewPage::Inputs },
            { Elements::Slider, PreviewPage::Inputs },
            { Elements::SelectionIndicator, PreviewPage::Selection },
            { Elements::HoverIndicator, PreviewPage::Selection },
            { Elements::ListItem, PreviewPage::Selection },
            { Elements::SelectedText, PreviewPage::Selection },
            { Elements::FoundText, PreviewPage::Selection },
            { Elements::Tab, PreviewPage::Tabs },
            { Elements::ScrollBar, PreviewPage::Scrolling },
            { Elements::ScrollButton, PreviewPage::Scrolling },
            { Elements::ScrollThumb, PreviewPage::Scrolling },
            { Elements::InfoCallout, PreviewPage::Callouts },
            { Elements::QuestionCallout, PreviewPage::Callouts },
            { Elements::WarningCallout, PreviewPage::Callouts },
            { Elements::ErrorCallout, PreviewPage::Callouts },
            { Elements::OkCallout, PreviewPage::Callouts },
            { ArticleElements::Do, PreviewPage::DoDont },
            { ArticleElements::Dont, PreviewPage::DoDont },
            { ArticleElements::CodeBlock, PreviewPage::CodeBlock },
            { Grids::Elements::Grid, PreviewPage::Grid },
            { Grids::Elements::GridHeader, PreviewPage::Grid },
            { Grids::Elements::GridRow, PreviewPage::Grid },
            { Grids::Elements::GridCell, PreviewPage::Grid },
            { k_testee, PreviewPage::TestSubjects },
            { k_bestee, PreviewPage::TestSubjects }
        };

        struct BasePreview
        {
            std::wstring_view name{};
            PreviewPage page{};
        };

        constexpr BasePreview k_basePreviews[]{
            { BaseElements::AnyWindow, PreviewPage::Windows },
            { BaseElements::AnyButton, PreviewPage::Inputs },
            { BaseElements::AnyIndicator, PreviewPage::Selection },
            { BaseElements::AnyCallout, PreviewPage::Callouts },
            { BaseElements::DoDont, PreviewPage::DoDont }
        };

        template<typename Row>
        class EditableElementRow : public WithInPlaceEdit<Row>
        {
        public:
            using WithInPlaceEdit<Row>::WithInPlaceEdit;
        public:
            void setStyleName(std::wstring_view name) { m_styleName = name; }
        protected:
            void getEditorText(Text&) const override;
        private:
            std::wstring m_styleName{};
        };

        template<typename Row>
        void EditableElementRow<Row>::getEditorText(Text& text) const
        {
            text << m_styleName;
        }

        using ElementItem = EditableElementRow<TreeItem>;
        using ElementHeader = EditableElementRow<TreeNodeHeader>;

        [[nodiscard]] Text rowText(const PageKind kind, const std::wstring_view name)
        {
            return Text{
                pageIcon(kind, RowIcons::Size),
                Space{ RowIcons::Gap },
                name
            };
        }

        [[nodiscard]] PaintChannels outputsOf(const ElementId element)
        {
            if (element == Elements::SelectedText)
            {
                return k_selectedTextOutputs;
            }
            if (element == Elements::FoundText)
            {
                return k_foundTextOutputs;
            }
            return {};
        }
    }

    std::wstring_view DesignPage::currentPageAnchor() const
    {
        if (const TreeEntry* entry = currentTreeEntry())
            return entry->anchor;
        return {};
    }

    NodePreview DesignPage::previewForCurrentEntry() const
    {
        const TreeEntry* entry = currentTreeEntry();
        if (!entry || !entry->elementPage)
            return {};

        const auto preview = std::ranges::find(k_stylePreviews, ElementId{ entry->name },
            &StylePreview::element);
        if (preview != std::end(k_stylePreviews))
        {
            return { .page = preview->page, .showSizesNote = true };
        }
        const auto baseStyle = std::ranges::find(k_basePreviews, entry->name, &BasePreview::name);
        if (baseStyle != std::end(k_basePreviews))
        {
            return { .page = baseStyle->page, .showSizesNote = true };
        }
        return { .page = PreviewPage::StyleStates, .styleName = entry->name };
    }

    void DesignPage::selectPageByAnchor(const std::wstring_view anchor)
    {
        auto found = std::ranges::find(m_treeEntries, anchor, &TreeEntry::anchor);
        if (found == m_treeEntries.end() && !anchor.empty() && !anchor.starts_with(k_stylePrefix))
            found = std::ranges::find(m_treeEntries, styleAnchor(anchor), &TreeEntry::anchor);
        if (found == m_treeEntries.end())
            found = m_treeEntries.begin() + (anchor.empty() ? 0ull : k_rootIndex);

        found->row->reveal(m_tree);
        if (m_tree.currentItem() != found->row)
            m_tree.setCurrentItem(found->row);
        showCurrentEntryPage();
    }

    void DesignPage::showPlace(const DesignPlace& place)
    {
        const TreeEntry* before = currentTreeEntry();
        selectPageByAnchor(place.page);
        const TreeEntry* entry = currentTreeEntry();
        if (!entry)
            return;
        const TakeFocus takeFocus = visible() ? TakeFocus::Yes : TakeFocus::No;
        if (entry != before && takeFocus == TakeFocus::Yes)
            entry->row->setFocus();
        if (entry->elementPage)
            entry->elementPage->select(place.selection, takeFocus);
    }

    void DesignPage::bind(AppTheme& theme, const OnGetElementRuleBase& ruleBase,
        const OnRulesChanged& onRulesChanged, const OnFollowElementLink& onFollowElementLink)
    {
        m_styleMoveTimer.stop();
        m_theme = &theme;
        m_requiredElements = theme.properties.requiredElements;
        m_ruleBaseProvider = ruleBase;
        m_onRulesChanged = onRulesChanged;
        m_onFollowElementLink = onFollowElementLink;
        rebuildTree(std::wstring{ currentPageAnchor() });
    }

    void DesignPage::rebuildRules()
    {
        const bool sameTree = std::ranges::equal(m_styleInheritanceSnapshot, m_theme->styles.list,
            [](const ElementLink& link, const ControlStyle& style) {
                return link.name == style.name && link.baseStyle == style.baseStyle;
            });
        const RequiredElements& required = m_theme->properties.requiredElements;
        if (!sameTree || required != m_requiredElements)
        {
            m_requiredElements = required;
            rebuildTree(std::wstring{ currentPageAnchor() });
            return;
        }
        for (const TreeEntry& entry : m_treeEntries)
        {
            if (entry.elementPage)
                entry.elementPage->rebuild();
        }
    }

    void DesignPage::visibilityChanged()
    {
        if (visible() && m_tree.currentItem())
            m_tree.currentItem()->scrollIntoViewOnAlign();
    }

    void DesignPage::buildTree()
    {
        constexpr float k_minTreeWidth = 128.0f;
        constexpr float k_minPageWidth = 160.0f;
        m_treeScrollBox.setMinSize(MinSize{ k_minTreeWidth, 0.0f });
        m_pages.setMinSize(MinSize{ k_minPageWidth, 0.0f });
        createSplitter(PanelSlot::Left);

        constexpr std::wstring_view k_paletteTitle{ L"Palette" };
        writePageTitle(m_paletteTitle.text(), PageKind::Palette, k_paletteTitle);

        TreeItem& palette = m_tree.addItem(rowText(PageKind::Palette, k_paletteTitle));
        addEntry({
            .anchor = std::wstring{ k_paletteToken },
            .row = &palette,
            .page = &m_palettePage
        });

        HeaderText rootText{};
        rootText << rowText(PageKind::Folder, k_elementsAnchor);
        TreeNode& root = m_tree.addNode(std::move(rootText));
        addEntry({
            .anchor = std::wstring{ k_elementsAnchor },
            .row = &root.header(),
            .page = &m_elementsPage,
            .node = &root
        });

        buildElementsPage();
        selectPageByAnchor(k_paletteToken);
    }

    void DesignPage::buildElementsPage()
    {
        StackPanel& header = m_elementsPage.createTopBar<StackPanel>(
            Orientation::Vertical, Padding{ 12.0f, 8.0f }, Spacing{ 8.0f }
        );
        Panel& titleBar = header.add<Panel>();
        Label& title = titleBar.createBody<Label>(VerticalTextAnchor::Center);
        writePageTitle(title.text(), PageKind::Folder, k_elementsAnchor);
        ToolButton& addButton = titleBar.createRightBar<ToolButton>(
            IconSize{ 18.0f },
            ButtonLayout::IconOnly,
            OnDrawIcon{ Icons::PlusMark::draw },
            L"Add root element"
        );
        addButton.onClick([this](ClickEvent&) {
            queueStyleCreation({});
        });

        header.add<Label>(
            WordWrap::Yes,
            Text{ L"Drag an element onto a tree row to set its base, or between rows to reorder it." }
        );
    }

    bool DesignPage::isRequiredElement(const std::wstring_view name) const
    {
        return std::ranges::find(m_requiredElements, name) != m_requiredElements.end();
    }

    void DesignPage::rebuildTree(std::wstring anchor, const TakeFocus takeFocus)
    {
        {
            const ScopedPushPop<bool> rebuilding{ m_rebuildingTree, true };
            if (const TreeEntry* entry = currentTreeEntry(); entry && entry->elementPage)
            {
                m_tree.setCurrentItem(nullptr);
                m_pages.setCurrentItem(m_elementsPage);
            }

            std::set<std::wstring> collapsed{};
            for (const TreeEntry& entry : m_treeEntries | std::views::drop(k_rootIndex + 1ull))
            {
                if (entry.node && !entry.node->header().expanded())
                {
                    collapsed.insert(entry.name);
                }
                entry.page->deleteSelf();
            }
            TreeNode& root = *m_treeEntries[k_rootIndex].node;
            root.rows().clearControls();
            m_treeEntries.resize(k_rootIndex + 1ull);

            m_styleInheritanceSnapshot.clear();
            StylesByBase children{};
            ShownElements names{};
            for (const ControlStyle& style : m_theme->styles.list)
            {
                m_styleInheritanceSnapshot.push_back({
                    .name = style.name, .baseStyle = style.baseStyle });
                if (!style.name.empty())
                {
                    names.insert(style.name);
                }
            }
            for (const ControlStyle& style : m_theme->styles.list)
            {
                if (style.name.empty())
                {
                    continue;
                }
                const std::wstring_view parent = names.contains(style.baseStyle)
                    ? style.baseStyle : std::wstring_view{};
                children[parent].push_back(&style);
            }

            ShownElements shown{};
            for (const ControlStyle* style : children[{}])
            {
                addElementRow(*style, root, children, shown, collapsed);
            }
            // A cycle in a loaded file has no root. Show it once, starting at its first element.
            for (const ControlStyle& style : m_theme->styles.list)
            {
                if (!style.name.empty())
                {
                    addElementRow(style, root, children, shown, collapsed);
                }
            }

            for (const TreeEntry& entry : m_treeEntries | std::views::drop(k_rootIndex + 1ull))
            {
                bindElementPage(entry);
            }
        }
        selectPageByAnchor(anchor);
        if (takeFocus == TakeFocus::Yes)
        {
            m_tree.currentItem()->setFocus();
        }
        form().invalidateAlign();
    }

    void DesignPage::addElementRow(const ControlStyle& style, TreeNode& parent,
        const StylesByBase& children, ShownElements& shown, const std::set<std::wstring>& collapsed)
    {
        if (!shown.insert(style.name).second)
            return;

        const auto descendants = children.find(style.name);
        const bool hasChildren = descendants != children.end()
            && !std::ranges::all_of(descendants->second, [&shown](const ControlStyle* child) {
                return shown.contains(child->name);
            });
        RichControl* row = nullptr;
        TreeNode* node = nullptr;
        const auto rename = [this, name = style.name](AcceptEditEvent& event) {
            prepareStyleRename(name, event);
        };
        const auto finishRename = [this](EditFinishedEvent& event) {
            if (event.result == EditResult::Accepted && !m_styleToRename.empty())
            {
                // Rebuilding the tree removes the row that sent this event.
                m_styleRenameTimer.post();
            }
        };
        if (hasChildren)
        {
            HeaderText headerText{};
            headerText << rowText(PageKind::Style, style.name);
            node = &parent.addNode(std::type_identity<ElementHeader>{}, std::move(headerText));
            auto& header = static_cast<ElementHeader&>(node->header());
            header.setStyleName(style.name);
            if (!isRequiredElement(style.name))
            {
                header.onAcceptEdit(rename);
                header.onEditFinished(finishRename);
            }
            row = &header;
        }
        else
        {
            ElementItem& item = parent.addItem(std::type_identity<ElementItem>{},
                rowText(PageKind::Style, style.name));
            item.setStyleName(style.name);
            if (!isRequiredElement(style.name))
            {
                item.onAcceptEdit(rename);
                item.onEditFinished(finishRename);
            }
            row = &item;
        }

        ElementPage& page = m_pages.add<ElementPage>(style.name);
        addEntry({
            .anchor = styleAnchor(style.name),
            .name = style.name,
            .row = row,
            .page = &page,
            .node = node,
            .elementPage = &page
        });
        if (node)
        {
            for (const ControlStyle* child : descendants->second)
                addElementRow(*child, *node, children, shown, collapsed);
            if (collapsed.contains(style.name))
                node->header().setExpanded(false);
        }
    }

    void DesignPage::addEntry(TreeEntry entry)
    {
        m_treeEntries.push_back(std::move(entry));
    }

    void DesignPage::bindElementPage(const TreeEntry& entry)
    {
        const std::wstring& name = entry.name;
        OnElementCommand remove{};
        if (!isRequiredElement(name))
        {
            remove = [this, name]() {
                queueStyleDeletion(name);
            };
        }
        entry.elementPage->bind(PageBinding{
            .styles = &m_theme->styles,
            .style = name,
            .defaults = m_defaultStyles.find(name),
            .allowedOutputChannels = outputsOf(ElementId{ name }),
            .colors = &m_theme->colors,
            .ruleBaseProvider = [this, name](const ColorRule& rule, const RuleChannel channel) {
                return m_ruleBaseProvider(name, rule, channel);
            },
            .styleNamesProvider = [this]() {
                return styleNamesInTreeOrder();
            },
            .onRulesChanged = [this, name](const EditPhase phase, const Text& stepName,
                const RuleSelection& at) {
                if (phase == EditPhase::Settled)
                    rebuildDerivedStylePages(name);
                if (m_onRulesChanged)
                    m_onRulesChanged(phase, stepName, at);
            },
            .onAddChild = [this, name]() {
                queueStyleCreation(name);
            },
            .onDeleteStyle = std::move(remove),
            .onFollowElementLink = m_onFollowElementLink
        });
    }

    void DesignPage::rebuildDerivedStylePages(const std::wstring_view style)
    {
        for (const TreeEntry& entry : m_treeEntries)
        {
            if (!entry.elementPage)
                continue;
            const StyleChain chain = m_theme->styles.inheritanceChain(entry.name);
            const bool inheritsStyle = std::ranges::any_of(chain | std::views::drop(1),
                [style](const ControlStyle* baseStyle) {
                    return baseStyle->name == style;
                });
            if (inheritsStyle)
            {
                const RuleSelection selection = entry.elementPage->selection();
                entry.elementPage->rebuild();
                entry.elementPage->select(selection, TakeFocus::No);
            }
        }
    }

    StyleNames DesignPage::styleNamesInTreeOrder() const
    {
        StyleNames names{};
        for (const TreeEntry& entry : m_treeEntries)
        {
            if (entry.elementPage)
                names.push_back({ .token = entry.name, .displayName = entry.name });
        }
        return names;
    }

    const DesignPage::TreeEntry* DesignPage::currentTreeEntry() const
    {
        const auto found = std::ranges::find(m_treeEntries, m_tree.currentItem(), &TreeEntry::row);
        return found == m_treeEntries.end() ? nullptr : &*found;
    }

    const DesignPage::TreeEntry* DesignPage::findTreeEntryForControl(const Control* control) const
    {
        auto entry = m_treeEntries.end();
        const auto* row = m_tree.findAncestor(control, [&](const Control& part) {
            entry = std::ranges::find(m_treeEntries, &part, &TreeEntry::row);
            return entry != m_treeEntries.end();
        });
        return row ? &*entry : nullptr;
    }

    void DesignPage::showCurrentEntryPage()
    {
        if (const TreeEntry* entry = currentTreeEntry())
            m_pages.setCurrentItem(entry->page);
    }

    void DesignPage::queueStyleCreation(const std::wstring_view baseStyle)
    {
        m_newStyleBase = baseStyle;
        m_styleCreationTimer.post();
    }

    void DesignPage::createPendingStyle()
    {
        std::wstring baseStyle = std::exchange(m_newStyleBase, {});
        if (!baseStyle.empty() && !m_theme->styles.find(baseStyle))
            return;

        const std::wstring name = newElementName(m_theme->styles);
        m_theme->styles.add(ControlStyle{ .name = name, .baseStyle = std::move(baseStyle) });
        rebuildTree(styleAnchor(name), TakeFocus::Yes);
        notifyStyleTreeChanged(Text{ L"Add element ", ColoredText{ InkWell::accentInk(), name } });
        if (const TreeEntry* entry = currentTreeEntry())
        {
            if (entry->node)
                static_cast<ElementHeader*>(entry->row)->openEditor();
            else if (entry->elementPage)
                static_cast<ElementItem*>(entry->row)->openEditor();
        }
    }

    void DesignPage::prepareStyleRename(const std::wstring_view name, AcceptEditEvent& event)
    {
        std::wstring_view typed = event.text.plainText();
        trim(typed);
        if (typed == name)
            return;
        if (typed.empty())
        {
            event.refuse(L"An element needs a name.");
            return;
        }
        if (m_theme->styles.find(typed))
        {
            event.refuse(L"The theme already has an element with that name.");
            return;
        }
        m_styleToRename = name;
        m_pendingStyleName = typed;
    }

    void DesignPage::renamePendingStyle()
    {
        const std::wstring before = std::exchange(m_styleToRename, {});
        const std::wstring after = std::exchange(m_pendingStyleName, {});
        if (isRequiredElement(before) || !m_theme->styles.find(before)
            || m_theme->styles.find(after))
        {
            return;
        }
        for (ControlStyle& style : m_theme->styles.list)
        {
            if (style.name == before)
                style.name = after;
            if (style.baseStyle == before)
                style.baseStyle = after;
            if (style.backgroundStyle == before)
                style.backgroundStyle = after;
        }
        rebuildTree(styleAnchor(after), TakeFocus::Yes);
        notifyStyleTreeChanged(Text{
            L"Rename element ", ColoredText{ InkWell::accentInk(), before },
            L" to ", ColoredText{ InkWell::accentInk(), after }
        });
    }

    void DesignPage::queueStyleDeletion(const std::wstring_view name)
    {
        m_styleToDelete = name;
        m_styleDeletionTimer.post();
    }

    void DesignPage::deletePendingStyle()
    {
        const std::wstring name = std::exchange(m_styleToDelete, {});
        const ControlStyle* deleted = m_theme->styles.find(name);
        if (!deleted || isRequiredElement(name))
        {
            return;
        }

        const std::wstring parent = canMoveStyle(name, deleted->baseStyle)
            ? deleted->baseStyle : std::wstring{};
        for (ControlStyle& style : m_theme->styles.list)
        {
            if (style.baseStyle == name)
                style.baseStyle = parent;
            if (style.backgroundStyle == name)
                style.backgroundStyle.clear();
        }
        m_theme->styles.remove(name);
        rebuildTree(parent.empty() ? std::wstring{ k_elementsAnchor } : styleAnchor(parent), TakeFocus::Yes);
        notifyStyleTreeChanged(Text{
            L"Delete element ", ColoredText{ InkWell::accentInk(), name } });
    }

    void DesignPage::checkStyleDrop(CanDropItemsEvent& event) const
    {
        const TreeEntry* source = findTreeEntryForControl(event.items.front());
        const TreeEntry* target = findTreeEntryForControl(&event.target);
        event.allowed = source && target && acceptsStyleDrop(source->name, *target, event.zone);
    }

    void DesignPage::queueStyleDrop(const ItemsDropEvent& event)
    {
        const TreeEntry* source = findTreeEntryForControl(event.items.front());
        const TreeEntry* target = findTreeEntryForControl(&event.target);
        if (source && target)
        {
            m_styleToMove = source->name;
            m_dropTargetAnchor = target->anchor;
            m_pendingDropZone = event.zone;
            m_styleMoveTimer.post();
        }
    }

    bool DesignPage::acceptsStyleDrop(const std::wstring_view source, const TreeEntry& target,
        const DropZone zone) const
    {
        if (source == k_rootStyle || !m_theme->styles.find(source))
        {
            return false;
        }
        if (!target.elementPage)
        {
            return target.anchor == k_elementsAnchor && zone == DropZone::Inside
                && !m_theme->styles.find(k_rootStyle);
        }
        const ControlStyle* style = m_theme->styles.find(target.name);
        if (!style || !canMoveStyle(source, target.name))
        {
            return false;
        }
        if (zone == DropZone::Inside)
        {
            return true;
        }
        return target.name != k_rootStyle
            && (m_theme->styles.find(style->baseStyle) || !m_theme->styles.find(k_rootStyle));
    }

    bool DesignPage::canMoveStyle(const std::wstring_view name,
        const std::wstring_view baseStyle) const
    {
        if (baseStyle.empty())
            return true;
        if (!m_theme->styles.find(baseStyle))
            return false;
        const StyleChain chain = m_theme->styles.inheritanceChain(baseStyle);
        return std::ranges::none_of(chain, [name](const ControlStyle* style) {
            return style->name == name;
        });
    }

    void DesignPage::movePendingStyle()
    {
        const std::wstring name = std::exchange(m_styleToMove, {});
        const std::wstring anchor = std::exchange(m_dropTargetAnchor, {});
        const auto target = std::ranges::find(m_treeEntries, anchor, &TreeEntry::anchor);
        if (target == m_treeEntries.end() || !acceptsStyleDrop(name, *target, m_pendingDropZone))
        {
            return;
        }
        ControlStyleList& styles = m_theme->styles.list;
        const auto source = std::ranges::find(styles, name, &ControlStyle::name);
        const auto neighbor = std::ranges::find(styles, target->name, &ControlStyle::name);
        const bool inside = m_pendingDropZone == DropZone::Inside;
        const std::wstring baseStyle = inside ? target->name : neighbor->baseStyle;
        auto position = inside ? styles.end()
            : neighbor + (m_pendingDropZone == DropZone::After ? 1 : 0);
        if (source->baseStyle == baseStyle)
        {
            const auto first = source < position ? source + 1 : position;
            const auto last = source < position ? position : source;
            if (std::none_of(first, last, [&baseStyle](const ControlStyle& sibling) {
                return sibling.baseStyle == baseStyle;
            }))
            {
                return;
            }
        }
        source->baseStyle = baseStyle;
        moveBefore(source, position);
        Text stepName{ L"Move element ", ColoredText{ InkWell::accentInk(), name } };
        if (target->name.empty())
        {
            stepName << L" to the root";
        }
        else
        {
            const std::wstring_view relation = inside ? L" under "
                : m_pendingDropZone == DropZone::Before ? L" before " : L" after ";
            stepName << relation << ColoredText{ InkWell::accentInk(), target->name };
        }
        rebuildTree(styleAnchor(name), TakeFocus::Yes);
        notifyStyleTreeChanged(stepName);
    }

    void DesignPage::notifyStyleTreeChanged(const Text& stepName)
    {
        if (m_onRulesChanged)
            m_onRulesChanged(EditPhase::Settled, stepName, RuleSelection{});
    }
}
