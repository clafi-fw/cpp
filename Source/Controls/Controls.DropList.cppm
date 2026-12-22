export module ClaFi.Controls.DropList;

import ClaFi.Controls.Button;
import ClaFi.Controls.Divider;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.Stack;

import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::Controls
{
    // The text and optional tooltip for one item. See Controls#droplistitem
    export struct DropListItem
    {
        Text text;
        Text tooltip;
        bool dividerBelow{ false };   // Ignored on the last item.
    };

    export using DropListItems = std::vector<DropListItem>;

    // Identifies the item chosen by a click or Enter and the input that triggered the pick.
    export struct DropListPick
    {
        std::size_t itemIndex{ 0 };
        KeyModifiers modifiers{};
        InputStamp stamp{};
    };

    export using DropListPickHandler = std::function<void(const DropListPick&)>;

    // What the Up key does when the first item is highlighted.
    export enum class UpFromFirst
    {
        KeepHighlight,
        ClearHighlight
    };

    // Who closes the list when a row is picked. See Controls#droplist-pick
    export enum class DropListDismissal
    {
        OnPick,
        ByOwner
    };

    // Placement, sizing and keyboard behavior of a drop list. See Controls#droplistoptions
    export struct DropListOptions
    {
        float maxVisibleRows{ 12.0f };   // Zero removes the row limit.
        float minWidth{ 0.0f };          // The list is also at least as wide as its anchor.
        float clearance{ 2.0f };         // Gap between the anchor and the list.
        KeyModifiers keepOpenModifiers{};   // Hold all specified modifiers to keep the list open.
        UpFromFirst upFromFirst{ UpFromFirst::KeepHighlight };
        DropListDismissal dismissal{ DropListDismissal::OnPick };
        bool shouldPickOnTab{ false };
        bool shouldNavigateWithModifiers{ true };   // Up, Down, Page Up and Page Down
    };

    export class DropList;

    // A row displays the item at its index while focus stays on the target.
    class DropListRow : public ToolButton
    {
    public:
        DropListRow(const CreateParams&, DropList&, std::size_t itemIndex);
    protected:
        void adjustText(AdjustTextEvent&) const override;
        // The item's tooltip appears beside its row. See Controls#droplistitem
        void nestedAdjustTooltip(AdjustTooltipEvent&) override;
        void click(ClickEvent&) override;
    private:
        [[nodiscard]] std::size_t itemIndex() const;
    private:
        DropList& m_list;
    };

    // Manages the rows, dividers and keyboard highlight.
    class DropListStack : public StackPanel
    {
    public:
        DropListStack(const CreateParams&, DropList&);
        // Reuses the existing rows and hides any beyond the end of the item list.
        void refreshRows(std::optional<std::size_t> highlightedIndex);
        void highlightItem(std::optional<std::size_t> itemIndex);
        [[nodiscard]] std::optional<std::size_t> highlightedIndex() const;
        void moveHighlight(ScrollDirection);         // a row on, to the ends - see UpFromFirst
        void moveHighlightByPage(ScrollDirection);   // as many rows as the view holds
        // Shows the highlighted row's tooltip or hides it when no row is highlighted.
        void updateHighlightedRowTooltip();
    protected:
        // Uses the measured row height to apply maxVisibleRows. See Controls#droplistoptions
        ScaledSize calculateContent(AlignEvent&) override;
        // Only a shown row can be current, even though it never takes keyboard focus.
        bool defaultCanFocusItem(Control&) override;
        // The current row reads selected - the base says so only for a focus scope.
        void getControlState(GetStateEvent&) const override;
    private:
        [[nodiscard]] std::optional<std::size_t> rowIndex(const Control*) const;
        [[nodiscard]] Control* nextRow(const Control* from, bool forward);
        void setHighlightedRow(Control*);
        // Shows or hides the divider under the row at that place, made the first time it is shown.
        void showDivider(std::size_t itemIndex, bool shown);
        // Combined divider height within the row limit, in design units.
        [[nodiscard]] float totalVisibleDividerHeight(const AlignEvent&) const;
    private:
        static constexpr float k_dividerPadding = 4.0f;   // above and below a divider's line

        DropList& m_list;
        std::vector<DropListRow*> m_rows{};   // a row per place, in order
        std::vector<Divider*> m_dividers{};   // under the row at the same place; null until shown
    };

    // The list as it is dropped: a box that scrolls, holding the rows.
    using DropListBox = ScrollBoxWith<DropListStack>;

    // The list's window, which goes along with the anchor control where one is stated.
    class DropListForm : public Form<DropListBox>
    {
    public:
        using Form<DropListBox>::Form;
    public:
        void setAnchorControl(const Control* anchor) { m_anchorControl = anchor; }
        void setDismissal(DropListDismissal dismissal) { m_dismissal = dismissal; }
    protected:
        [[nodiscard]] const Control* placementTarget() const override;
        [[nodiscard]] bool keepsPopupOpenForClick(const Control&) const override;
    private:
        const Control* m_anchorControl{ nullptr };   // Null uses the focus target.
        DropListDismissal m_dismissal{ DropListDismissal::OnPick };
    };

    // A list dropped under a control that keeps the focus. See Controls#droplist
    export class DropList
    {
        friend DropListStack;
    public:
        // The target is the control the focus stays in.
        DropList(Control& target, DropListPickHandler, DropListOptions = {});
        DropList(const DropList&) = delete;
        DropList& operator=(const DropList&) = delete;
    public:
        [[nodiscard]] const DropListOptions& options() const { return m_options; }
        [[nodiscard]] const DropListItems& items() const { return m_items; }
        [[nodiscard]] bool isOpen() const;
        // True when the open list appears above its anchor.
        [[nodiscard]] bool isAboveAnchor() const;
        // Called after each layout pass, which may move the list across its anchor.
        void setPlacementCallback(std::function<void()>);
        // Empty when the list is hidden or no item is highlighted.
        [[nodiscard]] std::optional<std::size_t> highlightedIndex();
        void highlightItem(std::size_t itemIndex);
        // Anchors the list to a control that contains the target.
        void show(DropListItems, std::optional<std::size_t> highlightedIndex, FormPlacement,
            const Control& anchor);
        // Anchors the list to a rectangle in the target's form.
        void show(DropListItems, std::optional<std::size_t> highlightedIndex, FormPlacement,
            const FloatRect& anchor);
        void hide();
        // Handles keys before the target does. See Controls#droplist-handlekeydown
        void handleKeyDown(KeyDownEvent&);
        // Returns false when the list is hidden.
        bool moveHighlight(ScrollDirection);
        bool moveHighlightByPage(ScrollDirection);
        // Returns false if there is no highlighted item to pick.
        bool pickHighlightedItem(KeyModifiers, InputStamp);
        // Reports the chosen item to the owner. See Controls#droplist-pick
        void pick(const DropListPick&);
    private:
        // What both overloads of show do, the list following the control given, else the target.
        void showAt(DropListItems, std::optional<std::size_t> highlightedIndex, FormPlacement,
            const FloatRect& anchor, const Control* anchorControl);
        void ensurePopupForm();
        // Returns true if the measured rows and dividers changed the height limit.
        bool updateHeightLimit(float rowHeight, float dividerHeight);
    private:
        static constexpr float k_padding = 4.0f;
        static constexpr float k_heightTolerance = 0.5f;  // a cap nearer than this stands

        Control& m_focusTarget;
        DropListPickHandler m_pickHandler;
        DropListOptions m_options;
        std::function<void()> m_placementCallback{};
        DropListItems m_items{};
        std::optional<DropListForm> m_popupForm{};
        ScopedEventConnection m_alignmentConnection{};
    };
}
