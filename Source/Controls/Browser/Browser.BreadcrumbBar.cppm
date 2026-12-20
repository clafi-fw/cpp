module;
#include "../Y-Core/System/EventBindings.h"
export module ClaFi.Browser.BreadcrumbBar;

import ClaFi.Browser.PageData;

import ClaFi.Controls.Base.ButtonBase;
import ClaFi.Controls.Base.DropdownControlBase;
import ClaFi.Controls.InPlaceEdit;
import ClaFi.Controls.Menu;
import ClaFi.Controls.Stack;

import ClaFi.Icons.Chevron;

import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.Foundation;
import ClaFi.Core.Foundation.Fit;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.InkWell;

import ClaFi.StdLib;

namespace ClaFi::Browser
{
    using namespace Controls;

    export class BreadcrumbBar;

    // Requests navigation to the page selected from a breadcrumb. See Browser
    export class NavigateToPageEvent : public Event
    {
    public:
        NavigateToPageEvent(PageData& pageData, Control& initiator)
            :
            pageData{ pageData },
            initiator{ initiator }
        {
        }
        PageData& pageData;
        Control& initiator;
    };

    // Requests child pages before the menu opens. See Browser
    export class RequestChildPagesEvent : public Event
    {
    public:
        explicit RequestChildPagesEvent(PageData& pageData) : pageData{ pageData } {}
        PageData& pageData;
    };

    // Requests the size and view mode of the root icon. See Browser
    export class GetRootCrumbIconEvent : public Event
    {
    public:
        explicit GetRootCrumbIconEvent(PageData& pageData) : pageData{ pageData } {}
        PageData& pageData;
        IconSize size{ 0.0f };
        ButtonViewMode viewMode{ ButtonViewMode::LeftIcon };
    };

    /// @brief Paints a page's icon - in a crumb's own slot, or beside a line of a crumb's list.
    export class DrawPageIconEvent : public DrawIconEvent
    {
    public:
        DrawPageIconEvent(DrawIconEvent& event, PageData& pageData)
            :
            DrawIconEvent{ event },
            pageData{ pageData }
        {
        }
        PageData& pageData;
    };

    // Whether this page's name is the user's to change. See Browser
    export class CanRenamePageEvent : public Event
    {
    public:
        explicit CanRenamePageEvent(PageData& pageData) : pageData{ pageData } {}
        PageData& pageData;
        bool canRename{ false };
    };

    // The name typed over a crumb, on its way to whatever the page stands for. See Browser
    export class RenamePageEvent : public Event
    {
    public:
        RenamePageEvent(PageData& pageData, AcceptEditEvent& accept)
            :
            pageData{ pageData },
            accept{ accept }
        {
        }
        PageData& pageData;
        AcceptEditEvent& accept;
    };

    // BreadcrumbItem

    /// @brief One page of the path: the title it is known by, and the pages under it behind a
    /// chevron.
    // A dropdown control: the mark, the strip it rides on, the way that strip is squared against
    // the crumb's outline, and F4 and Alt+Down all belong to the base. The in-place editor over
    // the crumb's own title, and the gestures that open one, come from the mixin. What is left
    // here is the page a crumb names.
    using BreadcrumbItemBase = WithInPlaceEdit<DropdownControlBase>;
    class BreadcrumbItem : public BreadcrumbItemBase, public IFittable
    {
        friend BreadcrumbBar;
    public:
        explicit BreadcrumbItem(const CreateParams&);
    public:
        std::wstring_view diagnosticText() const override { return L"BreadcrumbItem"; }
        // The last breadcrumb has no next page. The others mark it in their menus.
        void bindPage(PageData* page, const PageData* nextPageOnPath);
        [[nodiscard]] FitData fitData() const override;
        // Off the crumb alone - the bar's width is its slot's, whatever its crumbs come to.
        void takeOffWidth(float value) override;
    protected:
        void adjustMainText(AdjustTextEvent&) const override;
        void getEditorText(Text&) const override;
        [[nodiscard]] EditorMode editorMode() const override;
        [[nodiscard]] FloatPoint editorMaxTextSize(const FloatRect&) const override;
        [[nodiscard]] bool clickOpensEditor() const override;
        void drawIcon(DrawIconEvent&) override;
        void showDropdown(Control& initiator) override;
        void adjustPaint(AdjustPaintEvent&) override;
        void getControlState(GetStateEvent&) const override;
        void click(ClickEvent&) override;
        // The mark sits on a crumb's face rather than in a field, so it carries the normal text
        // color rather than the muted one a combo box uses.
        [[nodiscard]] Ink dropdownMarkInk() const override { return InkWell::textInk(); }
        // A crumb's mark points the way the path runs while its list is shut, and turns a quarter
        // clockwise to point into that list once it is down.
        [[nodiscard]] DropdownMarkTurn dropdownMarkTurn() const override
        {
            return { ChevronTurn::Right, ChevronTurn::Down };
        }
    private:
        // Whether this crumb names the page the browser is showing, which is the crumb the path
        // does not go on from.
        [[nodiscard]] bool isCurrentPage() const { return !m_nextPageOnPath; }
        void updateIconLayout();
        void updateDropdownVisibility();
        PageData* m_page{};
        // Set by the bar as it walks from the current page up to the root.
        const PageData* m_nextPageOnPath{};
    };

    // BreadcrumbBar

    // The visible crumb and the page it currently displays. See Browser
    export struct CrumbHit
    {
        Control* control{};
        const PageData* page{};
    };

    // The path to the current page and menus for each step. See Browser
    export class BreadcrumbBar : public StackPanel, private IFittableList
    {
        friend BreadcrumbItem;
    public:
        explicit BreadcrumbBar(const CreateParams&);
    public:
        // Requests navigation to the page selected from a breadcrumb. See Browser
        DECLARE_EVENT(NavigateToPageEvent, OnNavigateToPage, onNavigateToPage)
        // Requests child pages before the menu opens. See Browser
        DECLARE_EVENT(RequestChildPagesEvent, OnRequestChildPages, onRequestChildPages)
        // Requests the size and view mode of the root icon. See Browser
        DECLARE_EVENT(GetRootCrumbIconEvent, OnGetRootCrumbIcon, onGetRootCrumbIcon)
        // Paints a page's icon - in a crumb's own slot, or beside a line of a crumb's list.
        DECLARE_EVENT(DrawPageIconEvent, OnDrawPageIcon, onDrawPageIcon)
        // Whether this page's name is the user's to change. See Browser
        DECLARE_EVENT(CanRenamePageEvent, OnCanRenamePage, onCanRenamePage)
        // The name typed over a crumb, on its way to whatever the page stands for. See Browser
        DECLARE_EVENT(RenamePageEvent, OnRenamePage, onRenamePage)
    public:
        std::wstring_view diagnosticText() const override { return L"BreadcrumbBar"; }
        // Reuses existing breadcrumbs. A null page clears the bar.
        void setPagePath(PageData* page);
        // Resolves a hit on any part of a visible crumb. See Browser
        [[nodiscard]] CrumbHit crumbAt(Control* hit) const;
    protected:
        // The room a long path is short of comes off the widest crumbs. See Browser#breadcrumbbar
        void alignContent(AlignEvent&, ScaledPosition, ScaledSize&) override;
        // Every crumb, though a press moves no focus onto one - see StackBase::isPickable.
        bool defaultCanFocusItem(Control&) override;
    private:
        void requestNavigation(PageData&, Control& initiator);
        void requestChildPages(PageData&);
        void requestRootCrumbIcon(GetRootCrumbIconEvent&);
        void drawPageIcon(PageData&, DrawIconEvent&);
        // Const because a crumb asks it while answering editorMode(), which is const. Raising an
        // event is a const operation - the answer is the handler's, and none of it is the bar's
        // own state.
        [[nodiscard]] bool canRenamePage(PageData&) const;
        void renamePage(PageData&, AcceptEditEvent&);
        [[nodiscard]] FitData fitData() const override { return { scaledWidth() }; }
        void traverseFittables(const FittableFunc) override;
    };


    //-----------------------------------------------------------------------------


    // BreadcrumbItem

    BreadcrumbItem::BreadcrumbItem(const CreateParams& params)
        :
        BreadcrumbItemBase{
            params,
            // The base sits on ButtonBase so that a combo box can share it without being handed a
            // button's metrics, so a crumb asks for a tool button's here.
            NavigationReach::Yes,
            MouseFocus::Keep, // a press leaves the focus on the page, as a tool button's does
            ClickTarget::Self,
            // **The filled surface is what says which page the browser is showing**, and that is
            // the crumb's own answer to getControlState - so the selected state has to reach the
            // surface. A button keeps it off by default, which is right where an indicator or
            // a dot says the same thing, and a crumb has neither.
            ShowSelectionOnSurface::Yes,
            Elements::ToolButton,
            Padding{ 4.0f },
            // **A crumb may be narrowed to nothing.** A path longer than the bar takes the room it
            // is short of off its widest crumbs, down to this floor - see
            // BreadcrumbBar::alignContent. Only the width is freed: the height stays the one
            // every button on the bar stands at.
            MinSize{ 0.0f, params.styleMetrics(params.indices().button).minSize.y },
            // One line, cut short where the bar narrows it.
            WordWrap::No
        }
    {
        // **The page is read as the sink runs**, and that is sound because a crumb is given a
        // different page only by a rebuild of the bar, which every ending of an editor happens
        // before: an ending the user drove offers the text from inside the press, and the press
        // is what goes on to move the browser.
        onAcceptEdit([this](AcceptEditEvent& event){
            if (!m_page)
                return;
            parentAs<BreadcrumbBar>().renamePage(*m_page, event);
        });
    }

    void BreadcrumbItem::bindPage(PageData* page, const PageData* nextPageOnPath)
    {
        m_page = page;
        m_nextPageOnPath = nextPageOnPath;
        updateIconLayout();
        updateDropdownVisibility();
        invalidateState();
    }

    FitData BreadcrumbItem::fitData() const
    {
        return {
            .width = scaledWidth(),
            .minWidth = composedMinSize().x,
        };
    }

    void BreadcrumbItem::takeOffWidth(const float value)
    {
        setScaledWidth(scaledWidth() - value);
    }

    void BreadcrumbItem::adjustMainText(AdjustTextEvent& event) const
    {
        // Where the mark goes, and whether it goes here or on the strip, is the base's business.
        if (m_page)
            m_page->writeText(event.text);
    }

    void BreadcrumbItem::getEditorText(Text& text) const
    {
        // The page's own title, which is the run of glyphs the editor is placed over. A crumb
        // keeps no text of its own - it writes its caption out of the page every time it is
        // asked to draw - so the base would open the editor empty.
        if (m_page)
            m_page->writeText(text);
    }

    EditorMode BreadcrumbItem::editorMode() const
    {
        // **Only the crumb naming the page the browser is showing.** The bar is an address, and the
        // page at the end of it is the one the user is in; the crumbs before it name pages that
        // are only on the way there, and a name is changed where the thing it names is open.
        //
        // **Asked as the gesture is answered**, never kept. What a browser will let be renamed
        // moves under a bar that is standing still - a file appears, goes, or is renamed - and
        // nothing rebuilds the crumbs to tell them so. An answer settled when the crumb was given
        // its page would be the answer to a question about a state that has since changed.
        if (!isCurrentPage() || !m_page || !parentAs<BreadcrumbBar>().canRenamePage(*m_page))
            return EditorMode::None;
        return BreadcrumbItemBase::editorMode();
    }

    FloatPoint BreadcrumbItem::editorMaxTextSize(const FloatRect&) const
    {
        // **A crumb is one line as wide as its own title**, and a path longer than the bar narrows
        // it further, so a name being typed outgrows it almost at once. No ceiling on either axis:
        // the editor grows to the right over the crumbs after this one, and the monitor is the
        // only bound left - which is what lets a name be read whole while it is typed. The crumb's
        // own rect is still the floor, so what it was showing stays covered.
        return {};
    }

    bool BreadcrumbItem::clickOpensEditor() const
    {
        // **The first press on the crumb's face opens the editor.** The base's rule keeps a press
        // that **picks** a control from also editing it, and there is nothing to pick here: the
        // only crumb with an editor is the one naming the page already on screen, so that press has
        // no other meaning. A press on the strip never reaches this - the base stops the click
        // there and drops the list instead.
        //
        // The pointer test goes with the rule. A crumb's face **is** its title: the icon slot is
        // the root crumb's alone, and editorMode is what settles which crumb this applies to.
        return true;
    }

    void BreadcrumbItem::drawIcon(DrawIconEvent& event)
    {
        BreadcrumbItemBase::drawIcon(event);
        if (m_page)
            parentAs<BreadcrumbBar>().drawPageIcon(*m_page, event);
    }

    void BreadcrumbItem::showDropdown(Control& initiator)
    {
        if (!m_page)
            return;

        BreadcrumbBar& bar = parentAs<BreadcrumbBar>();
        bar.requestChildPages(*m_page);
        // Loading the children can change whether the page needs a menu.
        updateDropdownVisibility();

        Menu menu{ initiator };
        // A page with nothing under it right now is still a list - the strip said so - and the
        // list says what it holds rather than declining to open.
        menu.setPlaceholderText(Text{ L"No items" });
        const auto addPageToMenu = [&bar, &menu](PageData* target) -> MenuItem& {
            return menu.add(
                target->displayTitle(),
                MenuItem::OnDrawIcon{ [&bar, target](DrawIconEvent& event) {
                    bar.drawPageIcon(*target, event);
                } },
                MenuItem::OnClick{ [&bar, target](const ClickEvent& event) {
                    bar.requestNavigation(*target, *event.control);
                } }
            );
        };
        // When the middle of the path is folded, keep each hidden ancestor reachable from
        // the root. The first step is already in the root's own list.
        if (!m_page->parent)
        {
            bool hasHiddenAncestors = false;
            for (BreadcrumbItem& crumb : bar.controlsAs<BreadcrumbItem>())
            {
                if (!crumb.visible() && crumb.m_page && crumb.m_page != m_nextPageOnPath)
                {
                    addPageToMenu(crumb.m_page);
                    hasHiddenAncestors = true;
                }
            }
            if (hasHiddenAncestors)
            {
                menu.addSeparator();
            }
        }
        for (const PageDataPtr& child : m_page->children)
        {
            PageData* target = child.get();
            MenuItem& menuItem = addPageToMenu(target);
            if (target == m_nextPageOnPath)
                menu.markCurrent(menuItem);
        }
        // The list hangs from the mark that drops it, starting where the mark does.
        menu.executeUnder(*secondaryPart());
    }

    void BreadcrumbItem::adjustPaint(AdjustPaintEvent& event)
    {
        BreadcrumbItemBase::adjustPaint(event);
        // A tool button's colors: a crumb's fill arrives with the pointer.
        event.setColorRules(event.indices().toolButton);
    }

    void BreadcrumbItem::getControlState(GetStateEvent& event) const
    {
        BreadcrumbItemBase::getControlState(event);
        if (&event.control != this)
            return;

        // A crumb answers for its own selected look, and the walk ends here. On this bar the
        // filled surface means the page the browser is showing, which is the last crumb of the
        // path. Left to the walk it would be the bar's current item - whichever crumb was last
        // reached - and where the keyboard is standing is what the focus ring already says.
        event.state.selected = isCurrentPage();
        event.stopPropagation();
    }

    // A click on the crumb's own face is the page the crumb names. A click on the strip is a
    // nested one, and the base runs the dropdown from it.
    void BreadcrumbItem::click(ClickEvent& event)
    {
        BreadcrumbItemBase::click(event);
        if (!m_page)
            return;

        // **The last crumb names the page the browser is already showing**, so there is nowhere for
        // a press on it to go. What that press means instead is an edit of the title, which the
        // base call above has already answered - see clickOpensEditor.
        if (isCurrentPage())
            return;

        parentAs<BreadcrumbBar>().requestNavigation(*m_page, *this);
    }

    void BreadcrumbItem::updateIconLayout()
    {
        // **The root crumb is the only one that carries a picture.** It stands for the whole tree
        // rather than for a step through it, and a row of icons along a line of names reads as a
        // toolbar instead of as one address. The root is the crumb whose page has no parent,
        // which is where the bar starts every path it lays out.
        //
        // A crumb's list is the other way round - there a picture is what tells one line from the
        // next - so showDropdown asks per page.
        IconSize size = IconSize{ 0.0f };
        ButtonViewMode viewMode = ButtonViewMode::LeftIcon;
        if (m_page && !m_page->parent)
        {
            GetRootCrumbIconEvent icon{ *m_page };
            parentAs<BreadcrumbBar>().requestRootCrumbIcon(icon);
            size = icon.size;
            viewMode = icon.viewMode;
        }
        applyOptionalIconLayout(viewMode, size);
    }

    void BreadcrumbItem::updateDropdownVisibility()
    {
        // The strip is what says there is a list under this crumb, so a page with nothing under it
        // has none - and the mark, the two keys and the room all go with it, being the strip's.
        secondaryPart()->setVisible(m_page && m_page->hasChildMenu());
    }

    // BreadcrumbBar

    BreadcrumbBar::BreadcrumbBar(const CreateParams& params)
        :
        StackPanel{ params, Elements::Page, FocusPolicy::Own }
    {
        setPadding(8.0f, 2.0f);
        setOrientation(Orientation::Horizontal);
    }

    void BreadcrumbBar::setPagePath(PageData* page)
    {
        const std::size_t crumbCount = page ? page->depth() + 1ull : 0ull;

        reserve(std::max(controls().size(), crumbCount));

        while (controls().size() > crumbCount)
            controls().back()->deleteSelf();

        while (controls().size() < crumbCount)
            add<BreadcrumbItem>();

        // Walk from the current page to the root. Each menu marks the child on this path.
        const PageData* nextPageOnPath = nullptr;
        for (ControlSpan::reverse_iterator it = controls().rbegin(); it != controls().rend(); ++it)
        {
            BreadcrumbItem& item = static_cast<BreadcrumbItem&>(**it);
            item.bindPage(page, nextPageOnPath);
            nextPageOnPath = page;
            page = page->parent;
        }
    }

    void BreadcrumbBar::alignContent(AlignEvent& event, ScaledPosition position,
        ScaledSize& contentDimensions)
    {
        // Reserve room for the root and the end of the path. Base the cutoff on the slot,
        // since a hidden crumb has no measured width on the next pass.
        const float room = contentDimensions.x - event.scale(44.0f);
        const std::size_t tail = static_cast<std::size_t>(std::max(1.0f, room / event.scale(70.0f)));
        for (std::size_t i = 1; i < controls().size(); ++i)
        {
            controls()[i]->setVisible(controls().size() - i <= tail);
        }

        // Read off the crumbs as they stand, which is what alignSingleRow places: their titles'
        // widths after a measure, or what an earlier align in the same pass left them.
        float taken = 0.0f;
        bool first = true;
        for (const ControlPtr& control : controls())
        {
            if (!control->visible())
                continue;
            if (!first)
                taken += event.scaledSpacingX();
            first = false;
            taken += control->scaledWidth();
        }
        const float shortfall = taken - contentDimensions.x;
        if (shortfall > 0.0f)
            shrinkBy(shortfall);
        StackPanel::alignContent(event, position, contentDimensions);
    }

    // **The crumbs stay the bar's items**, so the keys come back to the one they last stood on.
    // StackBase's own answer takes only an item a press focuses, and a crumb's press leaves the
    // focus where it was.
    bool BreadcrumbBar::defaultCanFocusItem(Control& item)
    {
        return item.parent() == this;
    }

    void BreadcrumbBar::requestNavigation(PageData& pageData, Control& initiator)
    {
        emitEvent<NavigateToPageEvent>(pageData, initiator);
    }

    void BreadcrumbBar::requestChildPages(PageData& pageData)
    {
        emitEvent<RequestChildPagesEvent>(pageData);
    }

    void BreadcrumbBar::requestRootCrumbIcon(GetRootCrumbIconEvent& event)
    {
        emitEvent(event);
    }

    void BreadcrumbBar::drawPageIcon(PageData& pageData, DrawIconEvent& iconEvent)
    {
        emitEvent<DrawPageIconEvent>(iconEvent, pageData);
    }

    bool BreadcrumbBar::canRenamePage(PageData& pageData) const
    {
        CanRenamePageEvent event{ pageData };
        emitEvent(event);
        return event.canRename;
    }

    void BreadcrumbBar::renamePage(PageData& pageData, AcceptEditEvent& acceptEvent)
    {
        emitEvent<RenamePageEvent>(pageData, acceptEvent);
    }

    void BreadcrumbBar::traverseFittables(const FittableFunc visit)
    {
        for (BreadcrumbItem& crumb : controlsAs<BreadcrumbItem>())
        {
            if (crumb.visible())
                visit(crumb);
        }
    }
}
