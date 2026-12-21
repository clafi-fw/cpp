export module Themes_App.DesignPage;

import ClaFiApps.ArticleTheme;

import Themes_App.ElementPage;
import Themes_App.PreviewPage;
import Themes_App.RuleSlider;

import ClaFi.Controls.Base.StackBase;
import ClaFi.Controls.InPlaceEdit;
import ClaFi.Controls.Label;
import ClaFi.Controls.PageControl;
import ClaFi.Controls.Panel;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.Stack;
import ClaFi.Controls.Tree;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.AppTheme_Styles;
import ClaFi.Core.AppTheme_Theme;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Timer;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace Themes_App
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;

    export using OnGetElementRuleBase =
        std::function<RuleBase(std::wstring_view style, const ColorRule&, RuleChannel)>;

    export struct DesignPlace
    {
        std::wstring page{};
        RuleSelection selection{};
    };

    export class DesignPage : public Panel
    {
    public:
        template<typename... Args>
        explicit DesignPage(const CreateParams&, Args&&...);
    public:
        [[nodiscard]] std::wstring_view currentPageAnchor() const;
        [[nodiscard]] NodePreview previewForCurrentEntry() const;
        void selectPageByAnchor(std::wstring_view anchor);
        void showPlace(const DesignPlace&);
        template<typename F>
        EventConnection onPagePick(F&& callback);
        [[nodiscard]] StackPanel& paletteView() { return m_paletteView; }
        void bind(AppTheme&, const OnGetElementRuleBase&, const OnRulesChanged&,
            const OnFollowElementLink&);
        void rebuildRules();
    protected:
        void visibilityChanged() override;
    private:
        struct TreeEntry
        {
            std::wstring anchor{};
            std::wstring name{};
            RichControl* row{};
            Control* page{};
            TreeNode* node{};
            ElementPage* elementPage{};
        };

        struct ElementLink
        {
            std::wstring name{};
            std::wstring baseStyle{};
        };

        using StylesByBase = std::map<std::wstring_view, std::vector<const ControlStyle*>>;
        using ShownElements = std::set<std::wstring_view>;
    private:
        void buildTree();
        void buildElementsPage();
        [[nodiscard]] bool isRequiredElement(std::wstring_view name) const;
        void rebuildTree(std::wstring anchor, TakeFocus takeFocus = TakeFocus::No);
        void addElementRow(const ControlStyle&, TreeNode& parent, const StylesByBase&,
            ShownElements&, const std::set<std::wstring>& collapsed);
        void addEntry(TreeEntry);
        void bindElementPage(const TreeEntry&);
        void rebuildDerivedStylePages(std::wstring_view style);
        [[nodiscard]] StyleNames styleNamesInTreeOrder() const;
        [[nodiscard]] const TreeEntry* currentTreeEntry() const;
        [[nodiscard]] const TreeEntry* findTreeEntryForControl(const Control*) const;
        void showCurrentEntryPage();
        void queueStyleCreation(std::wstring_view baseStyle);
        void createPendingStyle();
        void prepareStyleRename(std::wstring_view name, AcceptEditEvent&);
        void renamePendingStyle();
        void queueStyleDeletion(std::wstring_view name);
        void deletePendingStyle();
        void checkStyleDrop(CanDropItemsEvent& event) const;
        void queueStyleDrop(const ItemsDropEvent& event);
        [[nodiscard]] bool acceptsStyleDrop(std::wstring_view source, const TreeEntry& target,
            DropZone zone) const;
        [[nodiscard]] bool canMoveStyle(std::wstring_view name, std::wstring_view baseStyle) const;
        void movePendingStyle();
        void notifyStyleTreeChanged(const Text&);
    private:
        static constexpr std::wstring_view k_rootStyle = L"AnyElement";
        static constexpr std::size_t k_rootIndex = 1ull;

        std::vector<TreeEntry> m_treeEntries{};
        std::vector<ElementLink> m_styleInheritanceSnapshot{};
        AppTheme* m_theme{};
        RequiredElements m_requiredElements{};
        OnGetElementRuleBase m_ruleBaseProvider{};
        OnRulesChanged m_onRulesChanged{};
        OnFollowElementLink m_onFollowElementLink{};
        const ThemeStyles& m_defaultStyles{ ClaFiApps::articleTheme().styles };

        std::wstring m_newStyleBase{};
        std::wstring m_styleToRename{};
        std::wstring m_pendingStyleName{};
        std::wstring m_styleToDelete{};
        std::wstring m_styleToMove{};
        std::wstring m_dropTargetAnchor{};
        DropZone m_pendingDropZone{};
        bool m_rebuildingTree{};
        UiTimer m_styleCreationTimer{};
        UiTimer m_styleRenameTimer{};
        UiTimer m_styleDeletionTimer{};
        UiTimer m_styleMoveTimer{};

        ScrollBox& m_treeScrollBox{
            createLeftBar<ScrollBox>(ScrollBars::Vertical, Elements::Section)
        };
        TreeView& m_tree{ m_treeScrollBox.createBody<TreeView>(
            Padding{ 4.0f }, ItemDragMode::ZoneDrop
        ) };
        PageControl& m_pages{ createBody<PageControl>() };
        Panel& m_palettePage{ m_pages.add<Panel>() };
        Label& m_paletteTitle{ m_palettePage.createTopBar<Panel>(
            Padding{ 12.0f, 8.0f }
        ).createBody<Label>(
            VerticalTextAnchor::Center
        ) };
        StackPanel& m_paletteView{ m_palettePage.createBody<ScrollBox>(
            ScrollBars::Vertical
        ).createBody<StackPanel>(
            Orientation::Vertical,
            Padding{ 12.0f },
            Spacing{ 8.0f }
        ) };
        Panel& m_elementsPage{ m_pages.add<Panel>() };
    };

    template<typename... Args>
    DesignPage::DesignPage(const CreateParams& params, Args&&... args)
        :
        Panel{ params, std::forward<Args>(args)... }
    {
        m_tree.onCanDragItem([this](CanDragItemEvent& event) {
            const TreeEntry* entry = findTreeEntryForControl(&event.item);
            event.canDrag = entry && entry->elementPage && entry->name != k_rootStyle;
        });
        m_tree.connectEvent(this, &DesignPage::checkStyleDrop);
        m_tree.connectEvent(this, &DesignPage::queueStyleDrop);
        buildTree();
        m_styleCreationTimer.onTick(this, &DesignPage::createPendingStyle);
        m_styleRenameTimer.onTick(this, &DesignPage::renamePendingStyle);
        m_styleDeletionTimer.onTick(this, &DesignPage::deletePendingStyle);
        m_styleMoveTimer.onTick(this, &DesignPage::movePendingStyle);
        setCurrentItem(m_pages);
    }

    template<typename F>
    EventConnection DesignPage::onPagePick(F&& callback)
    {
        return m_tree.onCurrentItemChange(
            [this, callback = std::forward<F>(callback)](CurrentItemChangeEvent& event) mutable {
                if (!m_rebuildingTree)
                    callback(event);
            });
    }
}
