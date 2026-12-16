module;
#include "../Y-Core/System/EventBindings.h"
export module ClaFi.Browser.BreadCrumbBar;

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

    export class BreadCrumbBar;

    // A crumb was chosen; the browser is being asked to go to that page. See Browser
    export class SelectBrowserDataEvent : public Event
    {
    public:
        SelectBrowserDataEvent(PageData& pageData, Control& initiator)
            :
            pageData{ pageData },
            initiator{ initiator }
        {
        }
        PageData& pageData;
        Control& initiator;
    };

    // A crumb is about to drop its list, and asks what pages lie under this one. See Browser
    export class FetchSubItemsEvent : public Event
    {
    public:
        explicit FetchSubItemsEvent(PageData& pageData) : pageData{ pageData } {}
        PageData& pageData;
    };

    // What a page's icon is. See Browser
    export class GetPageIconSizeEvent : public Event
    {
    public:
        explicit GetPageIconSizeEvent(PageData& pageData) : pageData{ pageData } {}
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

    // BreadCrumbBarItem

    /// @brief One page of the path: the title it is known by, and the pages under it behind a
    /// chevron.
    // A dropdown control: the mark, the strip it rides on, the way that strip is squared against
    // the crumb's outline, and F4 and Alt+Down all belong to the base. The in-place editor over
    // the crumb's own title, and the gestures that open one, come from the mixin. What is left
    // here is the page a crumb names.
    using BreadCrumbBarItemBase = WithInPlaceEdit<DropdownControlBase>;
    class BreadCrumbBarItem : public BreadCrumbBarItemBase, public IFittable
    {
    public:
        explicit BreadCrumbBarItem(const CreateParams&);
    public:
        std::wstring_view diagnosticText() const override { return L"BreadCrumbBarItem"; }
        /// The page this crumb names, and the page the path goes on to from it - nothing for the
        /// crumb at the end of the path. Settles the crumb's title, its icon, whether it has a
        /// strip to drop a list from, its selected look, and which line of its list names the page
        /// the user is already inside.
        void setData(PageData*, const PageData* pathSubItem);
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
        [[nodiscard]] bool isCurrentPage() const { return !m_pathSubItem; }
        void updateIconMode();
        void updateDropdownMode();
        PageData* m_data{};
        // The page under this one that the path goes on to. Told by the bar rather than worked
        // out here: the bar lays the path out and knows which sub-item of a page it went through.
        const PageData* m_pathSubItem{};
    };

    // BreadCrumbBar

    // The path to the current page and menus for each step. See Browser
    export class BreadCrumbBar : public StackPanel, private IFittableList
    {
        friend BreadCrumbBarItem;
    public:
        explicit BreadCrumbBar(const CreateParams&);
    public:
        // A crumb was chosen; the browser is being asked to go to that page. See Browser
        DECLARE_EVENT(SelectBrowserDataEvent, OnSelectBrowserData, onSelectBrowserData)
        // A crumb is about to drop its list, and asks what pages lie under this one. See Browser
        DECLARE_EVENT(FetchSubItemsEvent, OnFetchSubItems, onFetchSubItems)
        // What a page's icon is. See Browser
        DECLARE_EVENT(GetPageIconSizeEvent, OnGetPageIconSize, onGetPageIconSize)
        // Paints a page's icon - in a crumb's own slot, or beside a line of a crumb's list.
        DECLARE_EVENT(DrawPageIconEvent, OnDrawPageIcon, onDrawPageIcon)
        // Whether this page's name is the user's to change. See Browser
        DECLARE_EVENT(CanRenamePageEvent, OnCanRenamePage, onCanRenamePage)
        // The name typed over a crumb, on its way to whatever the page stands for. See Browser
        DECLARE_EVENT(RenamePageEvent, OnRenamePage, onRenamePage)
    public:
        std::wstring_view diagnosticText() const override { return L"BreadCrumbBar"; }
        /// Lays the bar out as the path down to this page: the root first, the page itself last.
        /// A null page empties the bar. Crumbs already standing are reused, so the bar keeps the
        /// controls a path shares with the one before it.
        void createItems(PageData*);
    protected:
        // The room a long path is short of comes off the widest crumbs. See Browser#breadcrumbbar
        void alignContent(AlignEvent&, ScaledPosition, ScaledSize&) override;
        // Every crumb, though a press moves no focus onto one - see StackBase::isPickable.
        bool defaultCanFocusItem(Control&) override;
    private:
        void selectBrowserData(PageData&, Control& initiator);
        void fetchSubItems(PageData&);
        void getPageIcon(GetPageIconSizeEvent&);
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


    // BreadCrumbBarItem

    BreadCrumbBarItem::BreadCrumbBarItem(const CreateParams& params)
        :
        BreadCrumbBarItemBase{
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
            // BreadCrumbBar::alignContent. Only the width is freed: the height stays the one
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
            if (!m_data)
                return;
            parentAs<BreadCrumbBar>().renamePage(*m_data, event);
        });
    }

    void BreadCrumbBarItem::setData(PageData* value, const PageData* pathSubItem)
    {
        m_data = value;
        m_pathSubItem = pathSubItem;
        updateIconMode();
        updateDropdownMode();
        invalidateState();
    }

    FitData BreadCrumbBarItem::fitData() const
    {
        return {
            .width = scaledWidth(),
            .minWidth = composedMinSize().x,
        };
    }

    void BreadCrumbBarItem::takeOffWidth(const float value)
    {
        setScaledWidth(scaledWidth() - value);
    }

    void BreadCrumbBarItem::adjustMainText(AdjustTextEvent& event) const
    {
        // Where the mark goes, and whether it goes here or on the strip, is the base's business.
        if (m_data)
            m_data->writeText(event.text);
    }

    void BreadCrumbBarItem::getEditorText(Text& text) const
    {
        // The page's own title, which is the run of glyphs the editor is placed over. A crumb
        // keeps no text of its own - it writes its caption out of the page every time it is
        // asked to draw - so the base would open the editor empty.
        if (m_data)
            m_data->writeText(text);
    }

    EditorMode BreadCrumbBarItem::editorMode() const
    {
        // **Only the crumb naming the page the browser is showing.** The bar is an address, and the
        // page at the end of it is the one the user is in; the crumbs before it name pages that
        // are only on the way there, and a name is changed where the thing it names is open.
        //
        // **Asked as the gesture is answered**, never kept. What a browser will let be renamed
        // moves under a bar that is standing still - a file appears, goes, or is renamed - and
        // nothing rebuilds the crumbs to tell them so. An answer settled when the crumb was given
        // its page would be the answer to a question about a state that has since changed.
        if (!isCurrentPage() || !m_data || !parentAs<BreadCrumbBar>().canRenamePage(*m_data))
            return EditorMode::None;
        return BreadCrumbBarItemBase::editorMode();
    }

    FloatPoint BreadCrumbBarItem::editorMaxTextSize(const FloatRect&) const
    {
        // **A crumb is one line as wide as its own title**, and a path longer than the bar narrows
        // it further, so a name being typed outgrows it almost at once. No ceiling on either axis:
        // the editor grows to the right over the crumbs after this one, and the monitor is the
        // only bound left - which is what lets a name be read whole while it is typed. The crumb's
        // own rect is still the floor, so what it was showing stays covered.
        return {};
    }

    bool BreadCrumbBarItem::clickOpensEditor() const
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

    void BreadCrumbBarItem::drawIcon(DrawIconEvent& event)
    {
        BreadCrumbBarItemBase::drawIcon(event);
        if (m_data)
            parentAs<BreadCrumbBar>().drawPageIcon(*m_data, event);
    }

    void BreadCrumbBarItem::showDropdown(Control& initiator)
    {
        if (!m_data)
            return;

        BreadCrumbBar& bar = parentAs<BreadCrumbBar>();
        bar.fetchSubItems(*m_data);
        // The fetch is what settles the question the strip was standing on, so the strip is put
        // right by what it left behind.
        updateDropdownMode();

        Menu menu{ initiator };
        // A page with nothing under it right now is still a list - the strip said so - and the
        // list says what it holds rather than declining to open.
        menu.setPlaceHolderText(Text{ L"No items" });
        const auto addPage = [&bar, &menu](PageData* target) -> MenuItem& {
            return menu.add(
                target->displayTitle(),
                MenuItem::OnDrawIcon{ [&bar, target](DrawIconEvent& event) {
                    bar.drawPageIcon(*target, event);
                } },
                MenuItem::OnClick{ [&bar, target](const ClickEvent& event) {
                    bar.selectBrowserData(*target, *event.control);
                } }
            );
        };
        // When the middle of the path is folded, keep each hidden ancestor reachable from
        // the root. The first step is already in the root's own list.
        if (!m_data->parent)
        {
            bool added = false;
            for (const ControlPtr& control : bar.controls())
            {
                auto& crumb = static_cast<BreadCrumbBarItem&>(*control);
                if (!crumb.visible() && crumb.m_data && crumb.m_data != m_pathSubItem)
                {
                    addPage(crumb.m_data);
                    added = true;
                }
            }
            if (added)
            {
                menu.addSeparator();
            }
        }
        for (const PageDataPtr& subItem : m_data->items)
        {
            PageData* target = subItem.get();
            MenuItem& line = addPage(target);
            if (target != m_pathSubItem)
                continue;

            // **The page the user is already inside.** It is one of the pages under this crumb, so
            // it is one of the lines of the list, and it is marked rather than left out - a list
            // missing the line the path went through reads as a list of somewhere else.
            //
            // **Enabled, and entered on**: the list opens with the keys on this line, so the arrows
            // start from where the path is rather than from the top - a disabled line cannot be
            // stood on, and the keys would skip it. A press on it goes where the tab already is,
            // which the browser reads as staying - see BrowserControl::moveTab.
            line.setShowSelectionOnSurface(ShowSelectionOnSurface::Yes);
            line.onGetState([](GetStateEvent& event){
                event.state.selected = true;
            });
            // The list opens on it: a window is entered at its root's current item.
            line.makeCurrentItem();
            // **Into view once the list has its window.** The pass that measures what to ask for is
            // bounded by nothing, so nothing overruns in it and a scroll asked of it is spent on
            // nothing; the aligned event is raised by the pass that lays the list out into the
            // window it was given, and that is the one with a scroll range. Once: the scroll can
            // ask for a pass of its own.
            menu.onAligned([&line, scrolled = false](FormAlignedEvent&) mutable {
                if (scrolled)
                    return;
                scrolled = true;
                line.scrollIntoView();
            });
        }
        // The list hangs from the mark that drops it, starting where the mark does.
        menu.executeUnder(*secondaryPart());
    }

    void BreadCrumbBarItem::adjustPaint(AdjustPaintEvent& event)
    {
        BreadCrumbBarItemBase::adjustPaint(event);
        // A tool button's colors: a crumb's fill arrives with the pointer.
        event.setColorRules(event.indices().toolButton);
    }

    void BreadCrumbBarItem::getControlState(GetStateEvent& event) const
    {
        BreadCrumbBarItemBase::getControlState(event);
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
    void BreadCrumbBarItem::click(ClickEvent& event)
    {
        BreadCrumbBarItemBase::click(event);
        if (!m_data)
            return;

        // **The last crumb names the page the browser is already showing**, so there is nowhere for
        // a press on it to go. What that press means instead is an edit of the title, which the
        // base call above has already answered - see clickOpensEditor.
        if (isCurrentPage())
            return;

        parentAs<BreadCrumbBar>().selectBrowserData(*m_data, *this);
    }

    void BreadCrumbBarItem::updateIconMode()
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
        if (m_data && !m_data->parent)
        {
            GetPageIconSizeEvent icon{ *m_data };
            parentAs<BreadCrumbBar>().getPageIcon(icon);
            size = icon.size;
            viewMode = icon.viewMode;
        }
        const bool hasIcon = size.x > 0.0f && size.y > 0.0f;
        // A crumb with nothing to show keeps its title against its own left edge, rather than
        // holding a slot open beside it.
        setViewMode(hasIcon ? viewMode : ButtonViewMode::TextLabel);
        if (hasIcon)
            setIconSize(size);
    }

    void BreadCrumbBarItem::updateDropdownMode()
    {
        // The strip is what says there is a list under this crumb, so a page with nothing under it
        // has none - and the mark, the two keys and the room all go with it, being the strip's.
        secondaryPart()->setVisible(m_data && m_data->hasSubItems());
    }

    // BreadCrumbBar

    BreadCrumbBar::BreadCrumbBar(const CreateParams& params)
        :
        StackPanel{ params, Elements::Page, FocusScope::Yes, NavigationReach::Yes, MouseFocus::Self }
    {
        setPadding(8.0f, 2.0f);
        setOrientation(Orientation::Horizontal);
    }

    void BreadCrumbBar::createItems(PageData* pathItem)
    {
        const std::size_t elemCount = pathItem ? pathItem->level() + 1ull : 0ull;

        reserve(std::max(controls().size(), elemCount));

        while (controls().size() > elemCount)
            controls().back()->deleteSelf();

        while (controls().size() < elemCount)
            add<BreadCrumbBarItem>();

        // Filled from the last crumb backwards, because a page names its parent and not its
        // children. The first one the walk reaches is the end of the path, which is the page the
        // browser is showing, and each crumb after it is handed the page the path goes on to -
        // which is the page the crumb before it in the walk was given.
        const PageData* pathSubItem = nullptr;
        for (ControlSpan::reverse_iterator it = controls().rbegin(); it != controls().rend(); ++it)
        {
            BreadCrumbBarItem& item = static_cast<BreadCrumbBarItem&>(**it);
            item.setData(pathItem, pathSubItem);
            pathSubItem = pathItem;
            pathItem = pathItem->parent;
        }
    }

    void BreadCrumbBar::alignContent(AlignEvent& event, ScaledPosition position,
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
    bool BreadCrumbBar::defaultCanFocusItem(Control& item)
    {
        return item.parent() == this;
    }

    void BreadCrumbBar::selectBrowserData(PageData& value, Control& initiator)
    {
        SelectBrowserDataEvent event{ value, initiator };
        emitEvent(event);
    }

    void BreadCrumbBar::fetchSubItems(PageData& value)
    {
        FetchSubItemsEvent event{ value };
        emitEvent(event);
    }

    void BreadCrumbBar::getPageIcon(GetPageIconSizeEvent& event)
    {
        emitEvent(event);
    }

    void BreadCrumbBar::drawPageIcon(PageData& value, DrawIconEvent& iconEvent)
    {
        DrawPageIconEvent event{ iconEvent, value };
        emitEvent(event);
    }

    bool BreadCrumbBar::canRenamePage(PageData& value) const
    {
        CanRenamePageEvent event{ value };
        emitEvent(event);
        return event.canRename;
    }

    void BreadCrumbBar::renamePage(PageData& value, AcceptEditEvent& acceptEvent)
    {
        RenamePageEvent event{ value, acceptEvent };
        emitEvent(event);
    }

    void BreadCrumbBar::traverseFittables(const FittableFunc visit)
    {
        for (const ControlPtr& control : controls())
        {
            if (control->visible())
                visit(static_cast<BreadCrumbBarItem&>(*control));
        }
    }
}
