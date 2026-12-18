export module ClaFi.Controls.Menu;

import ClaFi.Controls.Base.ButtonBase;
import ClaFi.Controls.Base.PanelBase;
import ClaFi.Controls.Stack;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.Divider;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Foundation;

import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;

import ClaFi.Core.System.Events;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.Timer;
import ClaFi.Core.System.UiTypes;

import ClaFi.Core.System.Utils;
import ClaFi.StdLib;
import ClaFi.Controls.Button;
import ClaFi.Core.Context.DrawIconEvent;

namespace ClaFi::Controls
{
    namespace
    {
        // How much of the screen a menu may take, top to bottom. Past this it scrolls. A share
        // rather than a number, because the same list is a short menu on one screen and the whole
        // of another.
        // TODO: nothing reads this. The screen is not known until the menu is placed, so where
        // does the share become a maximum - FormBase::monitorHeightShare, asked by the placement?
        constexpr float k_monitorHeightShare = 0.8f;

        // How far a line may run before it turns. This one is **not** a share of anything: it is
        // how far the eye carries along a line, the same distance on a small screen and on a large
        // one - the message box states its own reading width for the same reason.
        constexpr float k_maxItemWidth = 360.0f;

        // The gap between two columns of lines, beyond the padding each line carries of its own.
        constexpr float k_columnGap = 16.0f;
    }

    // A menu button that closes the menu unless a handler stops the click.
    export class MenuItemBase: public Button
    {
    public:
        template<typename ...Args>
        explicit MenuItemBase(const CreateParams&, Args&&...);
    protected:
        void click(ClickEvent&) override;
    };

    // One line of a menu.
    export class MenuItem : public MenuItemBase
    {
        friend class Menu;
    public:
        template<typename ...Args>
        explicit MenuItem(const CreateParams&, Args&&...);
    public:
        std::wstring_view diagnosticText() const override { return L"MenuItem"; }
    protected:
        FloatRect iconRect(const PaintEvent&) const override;
        void adjustText(AdjustTextEvent&) const override;
        void adjustTextRect(AdjustTextRectEvent&) const override;
        void paintOwnText(PaintEvent&) override;
        DrawTextResult drawText(PaintEvent&, const FloatRect& textBounds, const Text&) override;
        ScaledSize measureText(AlignEvent&, ScaledSize maxDimensions, const Text&) override;
        void calculateChildren(FormBase&) override;
        ScaledSize contentAroundText(AlignEvent&, ScaledSize captionSize) const override;
        void alignContent(AlignEvent&, ScaledPosition, ScaledSize&) override;
    private:
        struct Columns
        {
            float padding{};
            float spacing{};
            float indicatorWidth{};
            float iconWidth{};
            float trailingWidth{};

            [[nodiscard]] float widthWithSpacing(float width) const;
            [[nodiscard]] float captionInset(float rowPadding) const;
        };

        struct GetMenuItemEvent : Event
        {
            MenuItem* item{};
        };
    private:
        void measureTrailingContent(const FormContext&);
        [[nodiscard]] const Columns* leadingColumns() const;
        [[nodiscard]] float trailingColumnInset(float rowPadding) const;
    private:
        const Columns* m_menuColumns{};
        Text m_shortcutText;
        ScaledSize m_shortcutSize{};
        float m_trailingWidth{};
    };

    // A menu item in TopIcon mode on the top bar.
    export class MenuCommand : public MenuItemBase
    {
    public:
        template<typename ...Args>
        explicit MenuCommand(const CreateParams&, Args&&...);
    public:
        std::wstring_view diagnosticText() const override { return L"MenuCommand"; }
    };

    export using BaseMenuForm = Form<ScrollBoxWith<StackPanel>>;

    export class Menu;

    // What makes the list a group line opens, handed the list to add to. See Controls
    export using MenuListBuilder = std::function<void(Menu& list)>;

    // A menu item that opens a submenu beside the current menu. See Controls
    export class MenuGroupItem : public MenuItem
    {
        friend class Menu;
    public:
        // The line of a command holding commands, whose list holds the command's items.
        template<typename... Args>
        MenuGroupItem(const CreateParams&, Menu&, Action&, Args&&...);
        // A line built from what it is given, whose list the builder makes.
        template<typename... Args>
        MenuGroupItem(const CreateParams&, Menu&, MenuListBuilder, Args&&...);
    public:
        std::wstring_view diagnosticText() const override { return L"MenuGroupItem"; }
    protected:
        void click(ClickEvent&) override;
        void nestedKeyDown(KeyDownEvent&) override;   // Right opens the list
    private:
        void buildList(Menu& list) const { m_buildList(list); }
    private:
        Menu& m_menu;
        MenuListBuilder m_buildList;
    };

    // How the menu shows the selected choice when it opens.
    export enum class MenuSelection { Surface, FocusedIndicator };

    // When a built-in context menu stops the original popup event.
    export enum class ContextPropagation { Continue, StopOnMenu, StopAlways };

    // Whether to open a menu when adjustment removes all its commands.
    export enum class EmptyContextMenu { Skip, Open };

    export struct ContextMenuOptions
    {
        ContextPropagation propagation{ ContextPropagation::Continue };
        EmptyContextMenu whenEmpty{ EmptyContextMenu::Skip };
        ActionList commandBar{};
    };

    // A popup list of commands, owned by the control it was opened from. See Controls
    export class Menu : public BaseMenuForm
    {
        friend class MenuGroupItem;
    public:
        explicit Menu(Control& owner);
    public:
        // Open on this control, keeping its own selection state.
        void openOn(Control&);
        // Mark this line selected and open on it.
        void markCurrent(MenuItem&, MenuSelection selection = MenuSelection::Surface);
        static void executeContext(Control& owner, ContextPopupEvent&, ActionList&,
            const std::function<void(AdjustContextPopupEvent&)>& adjust,
            const ContextMenuOptions& options = {});
        static void executeContext(Control& owner, ContextPopupEvent&, const ActionList&,
            const ContextMenuOptions& options = {});
        // Every command as a line, a null as a separator, and one holding commands as a line
        // with its list beside it.
        void addActions(const ActionList&);
        void addSeparator();
        MenuCommand& addToCommandBar(Action&);
        /// Whether the strip already shows this command.
        [[nodiscard]] bool onCommandBar(const Action&) const;
        [[nodiscard]] bool empty() const { return !m_itemCount && m_commandBarActions.empty(); }
        void setPlaceHolderText(const Text&);
        int execute();
        /// Drops the menu under a control the way a dropdown list falls, and runs it. This is for
        /// a menu that belongs to a control's outline rather than to the point that was clicked.
        /// BottomLeft hangs it from the control's left end, BottomRight from its right end.
        /// Answers once it has closed, and a menu with nothing to show does not open.
        int executeUnder(const Control&, FormPlacement placement = FormPlacement::BottomLeft);
        /// Stands the menu beside a line of another menu, as the list of the command the line
        /// holds, and runs it. Left closes it; a command run in it closes the menu it stands beside.
        int executeBeside(const Control& line);
        // A caller's control ran its command: this menu closes, and every menu it stands beside.
        void closeOnCommand(ClickEvent&);
    protected:
        void calculateChildren(FormBase&) override;
        void nestedKeyDown(KeyDownEvent&) override;
    private:
        // Nothing in it, and no placeholder to stand in for the nothing.
        [[nodiscard]] bool nothingToShow() const { return empty() && body().placeholderText().empty(); }
    public:
        // A line of the caller's own, built from what it is given, that closes the menu behind
        // its click.
        template<typename... Args>
        MenuItem& add(Args&&...);
        // A line that opens the command's list beside it. See Controls
        MenuGroupItem& addGroup(Action&);
        // A line built from what it is given, opening the list the builder makes. See Controls
        template<typename... Args>
        MenuGroupItem& addGroup(MenuListBuilder, Args&&...);
        // A control of the caller's own, standing in the menu as a line does. See Controls
        template<typename ControlType, typename... Args>
        ControlType& addControl(Args&&...);
        // A column of lines beside the ones added before, built by the builder. See Controls
        void addColumn(MenuListBuilder);
        // Every line reads its state again, the columns' lines included. See Controls
        void invalidateLineStates();
    private:
        // One place for what every line shares: the separator waiting on it, the count that says
        // the menu has something in it, and the rest the pointer is timed on.
        template<typename Item, typename... Args>
        Item& place(Args&&...);
        // Opens the group's list beside it and runs it, then the list of whichever other group
        // the pointer settled on while that one was up, until none did. A command run in any of
        // them closes this menu too.
        void openGroup(MenuGroupItem&);
        // The pointer has rested on a line: a group's list opens, and another line's closes the
        // list up beside the group it left.
        void hoverSettled();
        [[nodiscard]] MenuGroupItem* groupOf(const Control&) const;
        // The lines standing in the panel, which share the menu's columns.
        static void collectLines(StackPanel&, std::vector<MenuItem*>&);
    private:
        // How long the pointer rests on a line before the list under it opens, or the list up
        // beside another line closes: long enough to cross a line on the way somewhere else. A
        // member, since place is a template the importers instantiate.
        static constexpr MilliSeconds k_listDelay{ 300u };

        // The strip is built when something is put in it. A menu with no commands in the strip
        // has no top bar at all, and measures exactly as it did before there was one.
        StackPanel* m_commandBar{ nullptr };
        // Held by address, which is how an action is recognized everywhere else.
        std::vector<const Action*> m_commandBarActions;
        std::vector<MenuGroupItem*> m_groups;
        // The panel standing the menu's columns side by side, made by the first addColumn.
        StackPanel* m_columnsPanel{ nullptr };
        // The columns the menu placed lines in, whose lines share its columns.
        std::vector<StackPanel*> m_lineColumns;
        // The column the lines being added stand in; empty outside addColumn.
        StackPanel* m_placingColumn{ nullptr };
        MenuItem::Columns m_columns{};
        std::size_t m_itemCount{ 0 };
        // A separator waits for an item to follow it, so one asked for at the end never lands.
        bool m_separatorPending{ false };
        bool m_isList{ false };       // stands beside a line of another menu
        bool m_commandRan{ false };   // a command was run from a line, or from a list under one
        MenuGroupItem* m_pendingGroup{ nullptr };   // whose list opens once the one up has closed
        UiTimer m_hoverTimer{};
    };


    //-----------------------------------------------------------------------------


    namespace
    {
        // The menu closes behind whichever of its controls ran the command. closeForm stops the
        // event, so closing ahead of the command would swallow the handler the control is there
        // for.
        void closeBehindCommand(ClickEvent& event)
        {
            if (!event.propagationStopped())
                event.closeForm();
        }
    }


    //-----------------------------------------------------------------------------


    // Menu

    Menu::Menu(Control& owner)
        :
        BaseMenuForm{
            // Takes the pointer, never the **activation** - which leaves the form that opened it
            // captioned and active behind it. The **focus** does move here, so that the arrows read
            // the items the way they read any other list. What the menu is about stays behind:
            // an item's action finds its subject through FormBase::popupTarget, and the owner
            // stays on the focus path, so it keeps its caret, and its selected look comes from
            // Control::isDroppedDown.
            owner.appContext(), WindowRole::Menu, &owner,
            HostProps{
                Elements::Menu,
                // A list longer than the screen has to be reachable, and a menu is the one
                // window that cannot be resized to reach it - so it scrolls. The bar is there
                // only when there is something under the edge to reach: Auto answers against the
                // ceiling that pass has, which is the window once there is one - and the window
                // is short of the list only when neither side of the owner held it. A menu of
                // four commands shows no bar at all.
                ScrollBars::Auto,
                Padding{ 4.0f },
                // Clicked and hovered, never focused. The lines carry the focus, and the frame is
                // the focus scope they stand in, so Home, End and the page keys reach them.
                ClickTarget::Self,
                MouseFocus::Keep,
                FocusScope::Yes,
            },
            BodyProps{
                Orientation::Vertical,
            }
        }
    {
        // The window is whatever the items came out as. A menu is never laid out into a size it
        // was given: it has no size until it has been filled.
        setAutoFit(AutoFit::Yes);
        m_hoverTimer.onTick([this](TimerEvent&) {
            hoverSettled();
        });
    }

    void Menu::addActions(const ActionList& actions)
    {
        for (Action* action : actions)
        {
            if (!action)
                addSeparator();
            else if (action->opensList())
                addGroup(*action);
            else if (!onCommandBar(*action))
                add(*action);
        }
    }

    MenuGroupItem& Menu::addGroup(Action& action)
    {
        MenuGroupItem& item = place<MenuGroupItem>(*this, action);
        m_groups.push_back(&item);
        return item;
    }

    void Menu::addSeparator()
    {
        // Held rather than added. A separator is a rule between two groups of commands, so one
        // with nothing before it, nothing after it, or another separator beside it is not one.
        // The strip counts as what is before: it stands above the list, so the rule under it is
        // a rule between two groups exactly as one inside the list is.
        m_separatorPending = m_itemCount != 0 || !m_commandBarActions.empty();
    }

    MenuCommand& Menu::addToCommandBar(Action& action)
    {
        if (!m_commandBar)
            m_commandBar = &createTopBar<StackPanel>(Orientation::Horizontal);
        m_commandBarActions.push_back(&action);
        // The rule under the strip. Held like any other, so it lands only once the list has
        // something under it and never on a menu that is strip alone.
        addSeparator();
        return m_commandBar->add<MenuCommand>(action);
    }

    bool Menu::onCommandBar(const Action& action) const
    {
        return std::ranges::find(m_commandBarActions, &action) != m_commandBarActions.end();
    }

    void Menu::setPlaceHolderText(const Text& value)
    {
        body().setPlaceHolderText(value);
    }

    int Menu::execute()
    {
        if (nothingToShow())
            return 0;
        // The pointer decides where a menu the **mouse** raised lands, and the rect below is not
        // read at all - see FormBase::initPlacement. This is the other case: raised from the
        // keyboard there is no pointer, and the menu drops under the part of its owner the
        // commands are about, which for a text box is the caret rather than the whole box.
        // The owner is tested rather than assumed: the constructor takes one, but FormBase
        // accepts a popup with no target at all, and a menu built over a control that went away
        // while it was being filled is that.
        if (const Control* owner = popupTarget())
            setPlacement(FormPlacement::ContextMenu, owner->contextMenuAnchor());
        else
            setPlacement(FormPlacement::ContextMenu);
        return BaseMenuForm::execute();
    }

    int Menu::executeUnder(const Control& control, const FormPlacement placement)
    {
        if (nothingToShow())
            return 0;
        placeUnder(control, { .placement = placement });
        return BaseMenuForm::execute();
    }

    int Menu::executeBeside(const Control& line)
    {
        if (nothingToShow())
            return 0;
        m_isList = true;
        setPlacement(FormPlacement::Right, line.boundsInForm());
        return BaseMenuForm::execute();
    }

    void Menu::closeOnCommand(ClickEvent& event)
    {
        m_commandRan = true;
        close();
        event.stopPropagation();
    }

    // **Left moves inside the list first**, among controls of the caller's that stand side by
    // side, and closes it where the focus has nowhere to go that way.
    void Menu::nestedKeyDown(KeyDownEvent& event)
    {
        if (m_isList && event.key == Keys::Left && event.modifiers.empty())
        {
            const Control* focusedItem = Input::focusDelegate();
            FocusNavigator focusNavigator{ *this };
            focusNavigator.formKeyDown(event);
            if (Input::focusDelegate() == focusedItem)
                close();
            event.handled = true;
            return;
        }
        BaseMenuForm::nestedKeyDown(event);
    }

    void Menu::hoverSettled()
    {
        Control* hovered = Input::hoveredControl();
        if (!hovered || &hovered->form() != this)
            return;
        MenuGroupItem* group = groupOf(*hovered);
        if (const FormBase* list = activePopup())
        {
            const Control* target = list->popupTarget();
            // Only openGroup can consume a pending group after its list closes.
            if (!target || !groupOf(*target) || target == group)
            {
                return;
            }
            // Closed here and opened by openGroup, whose loop this close returns into.
            m_pendingGroup = group;
            closeActivePopup();
            return;
        }
        if (group)
            openGroup(*group);
    }

    MenuGroupItem* Menu::groupOf(const Control& control) const
    {
        for (MenuGroupItem* group : m_groups)
        {
            if (group == &control)
                return group;
        }
        return nullptr;
    }

    template<typename ...Args>
    MenuItem& Menu::add(Args&&... args)
    {
        MenuItem& item = place<MenuItem>(std::forward<Args>(args)...);
        // Read once the handlers have run: a click they stopped keeps the menu up, and runs no
        // command - see closeBehindCommand.
        item.onClick([this](ClickEvent& event) {
            if (!event.propagationStopped())
                m_commandRan = true;
        });
        return item;
    }

    template<typename... Args>
    MenuGroupItem& Menu::addGroup(MenuListBuilder buildList, Args&&... args)
    {
        MenuGroupItem& item = place<MenuGroupItem>(*this, std::move(buildList),
            std::forward<Args>(args)...);
        m_groups.push_back(&item);
        return item;
    }

    template<typename ControlType, typename... Args>
    ControlType& Menu::addControl(Args&&... args)
    {
        return place<ControlType>(std::forward<Args>(args)...);
    }

    // **The first column opens the row the columns stand in**, and that row stands as a line does:
    // the separator waiting on it lands above it, and the menu counts it among what it has to show.
    // Every column after the first stands beside the ones already in the row.
    void Menu::addColumn(MenuListBuilder buildColumn)
    {
        if (!m_columnsPanel)
        {
            m_columnsPanel = &place<StackPanel>(
                Orientation::Horizontal,
                Spacing{ k_columnGap },
                HorizontalAlign::Left,
                VerticalAlign::Top
            );
        }
        m_placingColumn = &m_columnsPanel->add<StackPanel>(
            Orientation::Vertical,
            VerticalAlign::Top
        );
        m_lineColumns.push_back(m_placingColumn);
        buildColumn(*this);
        m_placingColumn = nullptr;
    }

    template<typename Item, typename... Args>
    Item& Menu::place(Args&&... args)
    {
        StackPanel& panel = m_placingColumn ? *m_placingColumn : body();
        if (m_separatorPending)
        {
            panel.add<Controls::Divider>(Padding{ 0.0f, 4.0f });
            m_separatorPending = false;
        }
        ++m_itemCount;
        Item& item = panel.add<Item>(std::forward<Args>(args)...);
        item.onHoverEnter([this](HoverEnterEvent&) {
            m_hoverTimer.start(k_listDelay);
        });
        return item;
    }

    //-----------------------------------------------------------------------------


    // MenuItem

    template <typename ... Args>
    MenuItemBase::MenuItemBase(const CreateParams& params, Args&&... args)
        :
        Button{
            params,
            Elements::ToolButton,
            std::forward<Args>(args)...
        }
    {
        
    }

    template<typename ...Args>
    MenuItem::MenuItem(const CreateParams& params, Args&& ...args)
        :
        MenuItemBase{
            params,
            ButtonViewMode::LeftIcon,
            HorizontalTextAnchor::Left,
            HorizontalAlign::Fill,
            MaxSize{ k_maxItemWidth, k_maxFloat },
            PresenterRole::Line,
            // A selected command's line, and a group's while its list is up, wear the selection.
            ShowSelectionOnSurface::Yes,
            std::forward<Args>(args)...
        }
    {
        connectEvent<GetMenuItemEvent>([this](GetMenuItemEvent& event) {
            event.item = this;
        });
    }

    void MenuItemBase::click(ClickEvent& clickEvent)
    {
        Button::click(clickEvent);
        closeBehindCommand(clickEvent);
    }

    //-----------------------------------------------------------------------------


    // MenuGroupItem

    template<typename... Args>
    MenuGroupItem::MenuGroupItem(const CreateParams& params, Menu& menu, Action& action,
        Args&&... args)
        :
        MenuItem{
            params,
            EndIcon::OpensList,
            // Shown the command and left to open it: the action connects no click of its own.
            PresenterRole::Opener,
            action,
            std::forward<Args>(args)...
        },
        m_menu{ menu },
        m_buildList{ [&action](Menu& list) {
            list.addActions(action.items());
        } }
    {
    }

    template<typename... Args>
    MenuGroupItem::MenuGroupItem(const CreateParams& params, Menu& menu,
        MenuListBuilder buildList, Args&&... args)
        :
        MenuItem{
            params,
            EndIcon::OpensList,
            std::forward<Args>(args)...
        },
        m_menu{ menu },
        m_buildList{ std::move(buildList) }
    {
    }

    // The list opens, and the menu stays: nothing closes behind this press.
    void MenuGroupItem::click(ClickEvent& event)
    {
        Button::click(event);
        m_menu.openGroup(*this);
    }

    void MenuGroupItem::nestedKeyDown(KeyDownEvent& event)
    {
        if (event.key == Keys::Right && event.modifiers.empty())
        {
            m_menu.openGroup(*this);
            event.handled = true;
            return;
        }
        MenuItem::nestedKeyDown(event);
    }


    //-----------------------------------------------------------------------------


    // MenuCommand

    template<typename ...Args>
    MenuCommand::MenuCommand(const CreateParams& params, Args&& ...args)
        :
        MenuItemBase{
            params,
            // The icon over the name rather than beside it, which is what stands a row of
            // commands in the width one of them would take as a line.
            ButtonViewMode::TopCenterIcon,
            // The name sits under the middle of its own icon. TopCenterIcon centers the picture
            // and this centers the word: an item's Left anchor is for a column of lines sharing
            // one left edge, which a strip is not.
            HorizontalTextAnchor::Center,
            // Larger than the 16 an item's line carries: up here the picture is read first and
            // the word under it settles which command it is.
            IconSize{ 24.0f },
            // A floor rather than a fixed size, so a long name widens its own button while the
            // short ones still stand as targets the same size as the rest of the strip.
            MinSize{ 56.0f },
            // One line at its own width, which is what lets a long name widen the button.
            WordWrap::No,
            std::forward<Args>(args)...
        }
    {
    }

}
