module;
#include "../Y-Core/System/EventBindings.h"
export module SeeDocs_App.Ui.PageView;

import ClaFi.Browser.Control;
import SeeDocs_App.Ui.Editing;
import SeeDocs_App.Ui.Icons;
import SeeDocs_App.Pages;
import SeeDocs_App.Surface;

import ClaFi.Controls.Button;
import ClaFi.Controls.Expander;
import ClaFi.Controls.Grids;
import ClaFi.Controls.Panel;
import ClaFi.Controls.ScrollBar;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.Stack;
import ClaFi.Controls.TextBox;
import ClaFi.Controls.Tree;
import ClaFi.Controls.Base.SliderBase;
import ClaFi.Controls.Base.StackBase;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Searcher;
import ClaFi.Core.TextEngine.StyleSheet;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.Scaler;
import ClaFi.Core.System.Timer;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace SeeDocs_App::Ui
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;

    // What a link to an anchor of the page opens with, ahead of the anchor's name.
    export constexpr std::wstring_view k_anchorPrefix = L"#";

    // A link on the page was clicked. The surface has an Event of its own.
    export class PageLinkEvent : public ::ClaFi::Event
    {
    public:
        PageLinkEvent(std::wstring target, Control& source);
    public:
        const std::wstring target;   // what the link was written with, or # and an anchor
        Control& source;   // what the link was followed from, which a menu of its pages stands on
    };

    // A link's tooltip asks which type the link names. The surface has an Event of its own.
    export class PageLinkTypeEvent : public ::ClaFi::Event
    {
    public:
        explicit PageLinkTypeEvent(std::wstring target);
    public:
        const std::wstring target;   // what the link was written with
        const Type* type{ nullptr };   // the answer; null where it names none, or several
    };

    // A command's button on the page was clicked. The surface has an Event of its own.
    export class PageCommandEvent : public ::ClaFi::Event
    {
    public:
        PageCommandEvent(std::wstring target, InputStamp);
    public:
        const std::wstring target;   // what the command is about, as the page was given it
        const InputStamp stamp;   // the press that clicked the button
    };

    // Reports the first link in each table row, in the new row order.
    export class TableRowReorderEvent : public ::ClaFi::Event
    {
    public:
        explicit TableRowReorderEvent(std::vector<std::wstring> rowTargets);
    public:
        const std::vector<std::wstring> rowTargets;   // the rows' first links, as the rows stand
    };

    // A fact's Open in editor button was clicked. The surface has an Event of its own.
    export class PageSourceEvent : public ::ClaFi::Event
    {
    public:
        explicit PageSourceEvent(const SourcePlace&);
    public:
        const SourcePlace source;   // the file and line the fact names
    };

    // The page's selection moved. The surface has an Event of its own.
    export class PageAnchorEvent : public ::ClaFi::Event
    {
    public:
        explicit PageAnchorEvent(std::wstring anchor);
    public:
        const std::wstring anchor;   // what a url names the selected item by; empty for none
    };

    constexpr float k_pagePadding = 24.0f;   // at the sides of a page's parts
    constexpr float k_headPadding = 12.0f;   // above and below the title, and over the body
    constexpr float k_basesIndent = 24.0f;   // of what stands under the title

    // The bar a page's title stands in, which stays while the page scrolls: the mark of what
    // the page is, large, then the title with its scope before it and its badges after it, and the
    // page's commands at the title's right end; the title's lines under it, and the commands that
    // stand in a row under the title. Every page of the browser wears one, whatever it is made of.
    export class PageHead : public StackPanel
    {
    public:
        template<typename... Args>
        explicit PageHead(const CreateParams&, Args&&...);
    public:
        [[nodiscard]] TextBox& titleBox() const { return m_titleBox; }
        // Both command bars start hidden.
        [[nodiscard]] StackPanel& commandBar() const { return m_commandBar; }
        [[nodiscard]] StackPanel& titleCommandBar() const { return m_titleCommandBar; }
        void write(const Page&, const StyleSheet&);
        void write(std::optional<RowIcon>, std::wstring_view title);
        void clear();
    private:
        static void writeIcon(Text&, std::optional<RowIcon>);
    private:
        static constexpr float k_iconGap = 8.0f;      // between the icon and the title
        static constexpr float k_commandGap = 10.0f;    // before and between the buttons
        static constexpr float k_titleCommandsGap = 4.0f;   // above and below the title's row

        Panel& m_titleLine{ add<Panel>(
            Padding{ 0.0f },
            Spacing{ k_commandGap }
        ) };
        TextBox& m_titleBox{ m_titleLine.createBody<TextBox>(ReadOnly::Yes, Padding{ 0.0f }) };
        StackPanel& m_commandBar{ m_titleLine.createRightBar<StackPanel>(
            Orientation::Horizontal,
            Padding{ 0.0f },
            Spacing{ k_commandGap },
            VerticalAlign::Center
        ) };
        StackPanel& m_titleCommandBar{ add<StackPanel>(
            Orientation::Horizontal,
            Padding{ 0.0f, k_titleCommandsGap },
            Spacing{ k_commandGap }
        ) };
    };

    // A page as controls: its head, with the page's commands as buttons at its right end, and
    // under it, scrolling, its lead, its facts and an expander per section holding the section's
    // prose, tree or grid - or a method page's declarations under their access labels, as code.
    // Its hints and footnotes are edited where they stand. Every item the page selects has an
    // anchor a url names it by, and the page says which is selected. See the README beside the
    // project.
    export class PageView : public Panel
    {
    public:
        // The searcher is the window's: every page shown bands its words.
        template<typename... Args>
        explicit PageView(const CreateParams&, Browser::BrowserPage&, const Searcher&, Args&&...);
    public:
        DECLARE_EVENT(PageLinkEvent, OnPageLink, onPageLink)
        DECLARE_EVENT(PageLinkTypeEvent, OnPageLinkType, onPageLinkType)
        DECLARE_EVENT(PageCommandEvent, OnPageCommand, onPageCommand)
        DECLARE_EVENT(TableRowReorderEvent, OnTableRowReorder, onTableRowReorder)
        DECLARE_EVENT(PageSourceEvent, OnPageSource, onPageSource)
        DECLARE_EVENT(PageAnchorEvent, OnPageAnchor, onPageAnchor)
    public:
        // What the page writes edited words back through. A page with none shows them only.
        void setPageWriter(IPageWriter&);
        // Builds the page's controls, their words set in the sheet's styles; the page is kept for
        // as long as they stand, and the sheet outlives them.
        void show(Page, const StyleSheet&);
        void showArticle(const std::filesystem::path& file, const StyleSheet&);
        // Takes the page built again over the surface as it now reads. Where it has the shape of
        // the page shown - the same sections, rows and footnotes - its words go into the controls
        // standing, which keep their place; false where it has not, and nothing changes.
        [[nodiscard]] bool refresh(Page);
        // Shows SeeDocs' own words in place of a page.
        void showText(const Text&);
        Control& showAnchor(std::wstring_view anchor, bool scrollToAnchor);
        [[nodiscard]] Control& viewport() { return m_pageScrollBox; }
        [[nodiscard]] Control* anchorControl() const;
        // The anchor of the footnote that section's words stand in; empty where none on the page.
        [[nodiscard]] std::wstring anchorOf(const Reference&) const;
        // Focuses the current match's control, where it takes the focus; false where none does.
        bool focusCurrentMatch() const;
        // Focuses the current match's control, else the row the anchor selected, else the first.
        void focusContent();
        [[nodiscard]] SearchResult& pageMatches() { return m_pageMatches; }
        // Both values are set only while the link menu is open.
        [[nodiscard]] std::wstring_view linkMenuTarget() const { return m_linkMenuTarget; }
        [[nodiscard]] Control* linkMenuOwner() const { return m_linkMenuOwner; }
    private:
        // A footnote standing on the page: its slot, the words it shows, the anchor a link reaches
        // it by - none for the type's own note - and the row it belongs to where it is a member's.
        struct PageFootnote
        {
            FootnoteSlot* slot{ nullptr };
            const Excerpt* excerpt{ nullptr };
            std::wstring anchor{};
            const TableRow* row{ nullptr };
        };
        // An item an anchor names, the grid it is a row of where it is one, and the branch it
        // stands for where it is a tree's row - built as its node opens, the control null before.
        struct AnchorTarget
        {
            Control* control{ nullptr };
            Grids::GridBase* grid{ nullptr };
            Grids::Row* row{ nullptr };
            const TypeTreeNode* branch{ nullptr };
        };
        // A branch of one of the page's trees: its anchor, the branch over it, and once its node
        // has opened its row - the item, or the node whose header is the row.
        struct BranchRow
        {
            std::wstring anchor;
            const TypeTreeNode* parent{ nullptr };
            Control* control{ nullptr };
            Controls::TreeNode* node{ nullptr };
        };
        // Writes one box's words out of the page again.
        using Render = std::function<void()>;
        using PageFootnotes = std::vector<PageFootnote>;
        using TargetsByAnchor = std::map<std::wstring, AnchorTarget, std::less<>>;
        using AnchorsByControl = std::unordered_map<const Control*, std::wstring>;
        using BranchRows = std::unordered_map<const TypeTreeNode*, BranchRow>;
    private:
        void clear();
        void addHead();
        void addBaseClassTree();
        void addLeadHint();
        void addFacts();
        [[nodiscard]] Expander& addSection(const Section&);
        void addProse(Expander&, const Section&);
        void addTree(Expander&, const TypeTreeNodes&, bool nodesOpen);
        void addTable(StackPanel& body, const Table&);   // the grid, and the footnotes under it
        void addSignatures(const Section&);
        // A button per command in the bar, the bar shown where there are any.
        void addCommands(StackPanel& bar, const Commands&);
        // Under the tree or a node of it: a branch with nothing under it is an item, any other
        // a node whose rows are built as it opens; a click on either opens the type it names.
        template<typename Holder>
        void addTreeRows(Holder&, const TypeTreeNodes&, bool nodesOpen);
        // A box the page walks as one of its items, at a list item's padding and radius.
        template<typename BoxClass, typename Holder, typename... Args>
        BoxClass& addItemBox(Holder&, Args&&...);
        // Anchors every branch of a tree ahead of its rows, in the tree's order, so a row built
        // as its node opens is named the same whatever opened first.
        void anchorBranches(const TypeTreeNodes&, const TypeTreeNode* parent);
        // The branch's row stands: the item, or the node and its header.
        void rowBuilt(const TypeTreeNode&, Control& row, Controls::TreeNode*);
        // The branch's row, the nodes over it opened in turn until it stands; null where none can.
        Control* buildBranchRow(const TypeTreeNode&);
        [[nodiscard]] Text treeRowText(const TypeTreeNode&) const;
        [[nodiscard]] HeaderText treeHeaderText(const TypeTreeNode&) const;
        // The column at the end holding the rows' buttons; null where no row has a command. The
        // owner is the enclosing group's, for a group that names none of its own.
        void addTableRows(Grids::GridBase&, const Table&, const TableGroup&,
            std::wstring_view owner, StackPanel& notes, TagValue hintColumn,
            Grids::Column* commandColumn, PageFootnotes&);
        // Gives an item of the page the anchor a url names it by: the name, the name under its
        // owner where the page has the name already, and the name numbered after that. See README
        void anchorItem(std::wstring name, std::wstring_view owner, Control& item);
        void anchorRow(std::wstring name, std::wstring_view owner, Grids::GridBase&, Grids::Row&);
        void registerAnchor(std::wstring name, std::wstring_view owner, AnchorTarget);
        [[nodiscard]] std::wstring uniqueAnchorName(std::wstring name,
            std::wstring_view owner) const;
        // The anchored control the selected item is or stands in; null for none. A button in a
        // row's command column is the row's.
        [[nodiscard]] const Control* selectedAnchorControl() const;
        // Raises PageAnchorEvent with the selected item's anchor, empty for none.
        void emitAnchorChange();
        // The button's icon, caption and tooltip are written out of the command; its click follows
        // the command's link where it has one, and raises the command otherwise.
        void configureCommandButton(Button& button, const Command& command);
        // Reports the links in the current table row order.
        void reportTableRowOrder(Grids::Grid& grid);
        // The button opens the fact's source, grayed with a tooltip while no editor is set for it.
        void connectSource(Button&, const Fact&);
        void connectFolder(Button&, const Fact&);   // its click opens the fact's folder
        void connectFullValue(Grids::Row&, const Fact&);   // the whole path in hint and editor
        // The row's hint cell opens on the comment's words and writes them back.
        void connectHintCell(Grids::Row&, const TableRow&, TagValue hintColumn);
        // The row's menu edits its footnote, or adds one where it has none.
        void connectRowMenu(Grids::Row&, const TableRow&, const TableGroup&, StackPanel& notes);
        // The box takes edits where the page has a writer and the hint a comment to write into.
        void connectHintBox(HintBox&, const std::optional<CommentSite>&);
        FootnoteSlot& addFootnoteSlot(StackPanel& holder, PageFootnote, Padding);
        void editFootnote(const PageFootnote&) const;
        void addFootnote(const TableRow&, const TableGroup&, StackPanel& notes);
        [[nodiscard]] const PageFootnote* footnoteOf(const TableRow&) const;
        // The anchor of the footnote showing the section in full; empty where none has one.
        [[nodiscard]] std::wstring shownAnchorOf(const Reference&) const;
        [[nodiscard]] bool canAddFootnote(const TableRow&) const;
        // Wait until the current event has returned before changing the page.
        void deferAction(std::function<void()> action);
        void render();
        void connectLinks(Grids::Grid&);
        void connectLinks(TextBox&);
        void connectLinks(ExpanderHeader&);
        // Writes the declaration a link's type shows in a tooltip; false for a link naming none.
        bool writePreview(Text&, std::wstring_view link) const;
        void connectHead();
        void requestLinkNavigation(std::wstring target, Control& source) const;
        void requestPageCommand(std::wstring target, InputStamp) const;
        // Runs the menu for a link - Open and Open in new tab - on the control it was asked on.
        void showLinkMenu(Control& owner, std::wstring_view target, ContextPopupEvent&);
        [[nodiscard]] static bool hasFootnotes(const Table&);
        [[nodiscard]] static bool hasFootnotes(const TableGroup&);
        [[nodiscard]] static bool hasCommands(const Table&);
        [[nodiscard]] static bool hasCommands(const TableGroup&);
        // Whether a row of the group has a hint the writer writes.
        [[nodiscard]] bool writesHints(const TableGroup&) const;
        [[nodiscard]] bool canWriteHint(const std::optional<CommentSite>&) const;
        [[nodiscard]] static std::wstring footnoteAnchor(std::size_t index);
        // A group's label, led by the mark of the page it opens where it opens one.
        static void writeLabel(Text&, const TableGroup&);
        // The parent a row's hint runs over empty cells in; no column where it stands in its own.
        [[nodiscard]] static TagValue hintSpanColumn(const TableRow&, bool takesEmptyCells);
        [[nodiscard]] static TagValue acrossColumn(std::size_t from);   // over it and those after
        [[nodiscard]] static bool isAcrossColumn(TagValue);
    private:
        // The look of every section's expander at the root of a page.
        static constexpr ExpanderViewMode k_expanderViewMode = ExpanderViewMode::Ellipsis;
        static constexpr float k_sectionSpacing = 18.0f;  // between the parts down the page
        static constexpr float k_headerSpacing = 6.0f;    // between a section's header and body
        static constexpr float k_prosePadding = 12.0f;
        static constexpr float k_footnotePadding = 3.0f;   // above and below a member's footnote
        static constexpr float k_footnoteGap = 6.0f;       // between a table's footnotes
        static constexpr float k_signatureGap = 12.0f;     // between declarations
        static constexpr float k_leadGap = 6.0f;           // between a declaration's parts
        static constexpr float k_signatureIndent = 18.0f;  // of the declarations under their label
        static constexpr float k_treePadding = 4.0f;
        static constexpr float k_kindGap = 12.0f;   // the least room before a row's kind word
        static constexpr float k_iconGap = 5.0f;    // between a tree row's icon and its text
        static constexpr wchar_t k_cellIconGap = L'\u00A0';   // no-break: an icon keeps to its name
        static constexpr TagValue k_factLabel = 0;
        static constexpr TagValue k_factValue = 1;
        static constexpr TagValue k_factButton = 2;
        static constexpr TagValue k_factAcross = 3;   // the value and the button's column as one
        static constexpr TagValue k_markColumn = std::numeric_limits<TagValue>::max();
        static constexpr TagValue k_groupColumn = k_markColumn - 1;
        static constexpr TagValue k_noColumn = k_markColumn - 2;
        static constexpr TagValue k_markParentColumn = k_markColumn - 3;
        static constexpr TagValue k_commandColumn = k_markColumn - 4;
        // The parents a hint runs over cells in are tagged this plus the column each starts at.
        static constexpr TagValue k_acrossColumn = std::numeric_limits<TagValue>::max() / 2;
        static constexpr std::wstring_view k_mark = L"*";
        static constexpr std::wstring_view k_openFolder = L"Open folder";
        static constexpr std::wstring_view k_leadAnchor = L"lead";
        static constexpr std::wstring_view k_signatureAnchor = L"declaration";   // unlabelled
        static constexpr std::wstring_view k_ownerJoin = L"::";   // between an owner and a name
        static constexpr wchar_t k_ordinalMark = L'.';   // before the number of a repeated name

        Browser::BrowserPage& m_browserPage;
        Page m_page{};
        const StyleSheet* m_styles{ &StyleSheet::application() };   // what the page is set in
        IPageWriter* m_pageWriter{ nullptr };
        std::vector<Control*> m_pageControls{};   // what the page built, under the head and in it
        std::vector<Render> m_renderCallbacks{};   // every box the page writes its words into
        PageFootnotes m_footnotes{};
        TargetsByAnchor m_targetsByAnchor{};
        AnchorsByControl m_anchorsByControl{};
        BranchRows m_branchRows{};
        Grids::Row* m_firstRow{ nullptr };          // the first row a table of the page holds
        Grids::Row* m_anchoredRow{ nullptr };       // the row the anchor shown selected
        // The anchor the page stands at - the one shown, or the selected item's since - which is
        // what the tab's url names, and what the position is measured from.
        std::wstring m_shownAnchor{};
        // A footnote not written yet, by the row it is for, while its editor stands.
        std::map<const TableRow*, FootnoteSlot*> m_draftSlotsByRow{};
        std::size_t m_footnoteCount{ 0 };   // numbered through the page, so an anchor names one
        
        std::wstring m_linkMenuTarget{};
        Control* m_linkMenuOwner{ nullptr };
        
        std::function<void()> m_pendingAction{};
        UiTimer m_actionTimer{};

        std::vector<ScopedEventConnection> m_editorCommandConnections{};

        StackPanel& m_headerStack{
            createTopBar<StackPanel>(Orientation::Vertical, Padding{ 0.0f }, Spacing{ 0.0f })
        };
        PageHead& m_pageHead{ m_headerStack.add<PageHead>() };

        ScrollBoxWith<SingleSelectionStackView>& m_pageScrollBox{
            createBody<ScrollBoxWith<SingleSelectionStackView>>(
                HostProps{
                    ScrollBars::Vertical
                },
                BodyProps{
                    Orientation::Vertical,
                    FocusScope::Yes, // the page holds the one selected item
                    Padding{ k_pagePadding, k_headPadding },
                    Spacing{ k_sectionSpacing }
                }
            )
        };
        SearchResult m_pageMatches;
    };


    //-------------------------------------------------------------------------


    // PageHead

    template<typename... Args>
    PageHead::PageHead(const CreateParams& params, Args&&... args)
        :
        StackPanel{
            params,
            Orientation::Vertical,
            Padding{ k_pagePadding, k_headPadding },
            std::forward<Args>(args)...
        }
    {
        m_commandBar.hide();
        m_titleCommandBar.hide();
    }

    // PageView

    template<typename... Args>
    PageView::PageView(const CreateParams& params, Browser::BrowserPage& owner, const Searcher& searcher, Args&&... args)
        :
        Panel{ params, Elements::Page, std::forward<Args>(args)... },
        m_browserPage{ owner },
        m_pageMatches{ searcher, *this }
    {
        Actions::registerAll();
        // A show enters the page in its body, past the title and the commands in the head.
        setCurrentItem(m_pageScrollBox);
        connectHead();
        m_actionTimer.onTick([this](TimerEvent&) {
            const std::function<void()> action = std::exchange(m_pendingAction, {});
            if (action)
                action();
        });
        m_pageScrollBox.body().onCurrentItemChange(this, &PageView::emitAnchorChange);
    }

    template<typename Holder>
    void PageView::addTreeRows(Holder& holder, const TypeTreeNodes& branches, const bool nodesOpen)
    {
        for (const TypeTreeNode& branch : branches)
        {
            const Type* type = branch.type;
            if (branch.children.empty())
            {
                TreeItem& item = holder.addItem(treeRowText(branch));
                item.onClick([this, type, &item](ClickEvent&) {
                    if (type)
                        requestLinkNavigation(typeLink(*type), item);
                });
                rowBuilt(branch, item, nullptr);
                continue;
            }
            Controls::TreeNode& node = holder.addNode(treeHeaderText(branch));
            Control& header = node.header();
            header.onClick([this, type, &header](ClickEvent&) {
                if (type)
                    requestLinkNavigation(typeLink(*type), header);
            });
            rowBuilt(branch, node.header(), &node);
            if (nodesOpen)
            {
                addTreeRows(node, branch.children, true);
                continue;
            }
            node.header().setExpanded(false);
            node.onFetchRows([this, &branch](FetchRowsEvent& event) {
                addTreeRows(event.node, branch.children, false);
            });
        }
    }

    template<typename BoxClass, typename Holder, typename... Args>
    BoxClass& PageView::addItemBox(Holder& holder, Args&&... args)
    {
        const ControlMetrics& itemMetrics = styleMetrics(indices().listItem);
        return holder.template add<BoxClass>(
            Radius{ itemMetrics.radius },
            itemMetrics.padding,
            std::forward<Args>(args)...
        );
    }
}
