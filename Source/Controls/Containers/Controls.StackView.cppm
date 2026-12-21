module;
#include "../Y-Core/System/EventBindings.h"
export module ClaFi.Controls.StackView;

export import ClaFi.Controls.Stack;
import ClaFi.Controls.Base.StackBase;
import ClaFi.Core.Foundation;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    // Whether a view holds selected items on top of the current item. See Selection-Model
    export enum class SelectionMode
    {
        None,   // the current item is the only one marked
        Multi   // any number of items are held selected alongside the current item
    };

    export class StackView;

    export class ItemsViewSelection
    {
        friend StackView;
    public:
        using UnorderedSet = std::unordered_set<Control*>;
    public:
        ItemsViewSelection(StackView&);
        [[nodiscard]] bool empty() const { return m_set.empty(); }
        [[nodiscard]] Control* singleItem();
        [[nodiscard]] const Control* singleItem() const;
        [[nodiscard]] UnorderedSet::iterator begin() { return m_set.begin(); }
        [[nodiscard]] UnorderedSet::iterator end() { return m_set.end(); }
        [[nodiscard]] UnorderedSet::const_iterator begin() const { return m_set.begin(); }
        [[nodiscard]] UnorderedSet::const_iterator end() const { return m_set.end(); }
        [[nodiscard]] bool contains(const Control* value) const;
    private:
        void changed() const;
        bool tryAdd(Control&);
        bool tryRemove(Control&);
        bool tryClear();
    private:
        StackView& m_owner;
        UnorderedSet m_set{};
    };

    // May this item join the selection? See Selection-Model
    export struct CanSelectItemEvent : public Event
    {
        CanSelectItemEvent(const StackView&, const Control&, bool canSelect);
        const StackView& itemsView;   // the view asking
        const Control& item;    // the item the answer is about
        bool canSelect;         // the answer, as the view itself gave it before any handler saw it
    };

    // A Stack that traps child focus and holds several items selected. See Selection-Model
    export class StackView : public StackViewBase
    {
        friend ItemsViewSelection;
    public:
        using StackViewBase::recordCurrentItem;

        // Identifies the view. See Selection-Model#stackview-selectionchangeevent
        struct SelectionChangeEvent : public Event
        {
            explicit SelectionChangeEvent(StackView& control);
            StackView& control;
        };
    public:
        template <typename... Args>
        explicit StackView(const CreateParams& params, Args&&... args);
    public:
        // Whether the view holds a selection on top of the current item.
        DECLARE_PROPERTY(SelectionMode, selectionMode, SelectionMode::None)
    public:
        // The selection changed. See Selection-Model#stackview-selectionchangeevent
        DECLARE_EVENT(StackView::SelectionChangeEvent, OnSelectionChange, onSelectionChange)
        // Asked before an item joins the selection.
        DECLARE_EVENT(CanSelectItemEvent, OnCanSelectItem, onCanSelectItem)
    public:
        std::wstring_view diagnosticText() const override { return L"StackView"; }
        [[nodiscard]] ItemsViewSelection& selection() { return m_selection; }
        [[nodiscard]] const ItemsViewSelection& selection() const { return m_selection; }
        // Replaces the selection with these items. See Selection-Model#stackview-setselection
        void setSelection(std::span<Control* const>);
    protected:
        void toggleItemSelection(Control*, bool keepSelection = false);
        // Drag selected siblings together when the press starts on a selected item.
        [[nodiscard]] std::vector<Control*> itemsToDrag(Control& item) override;
        void selectRange(Control* anchor, Control* item, bool keepSelection = false);
        virtual void selectionChanged() {}
        // The answer after the handlers have had it; nullptr answers no, there being nothing
        // to add. defaultCanSelectItem is the answer before any handler sees it.
        [[nodiscard]] bool canSelectItem(const Control*) const;
        virtual bool defaultCanSelectItem(const Control&) const;
        void currentItemPicked(Control*, Control* previousItem, KeyModifiers, bool applyGesture) override;
        [[nodiscard]] bool isItemSelected(const Control&) const override;
        [[nodiscard]] MultiSelectionState multiSelectionStateFor(const Control& item) const override;
        void nestedControlDeleted(Control*) override;
        void nestedDrag(DragEvent&) override;
        void nestedPressUp(PressUpEvent&) override;
        void paintChildren(PaintEvent&) override;
    private:
        [[nodiscard]] bool isMultiSelect() const { return m_selectionMode == SelectionMode::Multi; }
        void doSelectionChanged();
        // Where the next Shift range starts, with the set it is measured against. Taken after
        // the pick has had its say, so an item the same gesture added is part of what a later
        // Ctrl+Shift range builds on.
        void recordSelectionAnchor(Control*);
        // The item a press landed on: the control itself where the view takes that as an item,
        // and the nearest ancestor it does otherwise. A press names whichever leaf is under the
        // pointer, and an item built out of parts is not that leaf. nullptr says the press
        // landed on the surface.
        [[nodiscard]] Control* pressedItem(Control*);
        void selectItemsInRect(FloatRect&, KeyModifiers);
        void applyBufferedSelection();
        bool replaceSelection(const ItemsViewSelection::UnorderedSet&);
        bool clearSelection();
        bool tryAddToSelection(Control* value);
        // Every item the view holds, whatever is on screen.
        void selectAll();
        // Whether there is anything to select at all, asked of a handler for the view as it stands.
        [[nodiscard]] bool hasSelectableItem();
        // The view volunteering as the subject of the commands that act on a selection. Connected
        // from the constructor, the way TextBox connects the edit actions.
        void connectSelectionActions();
        void invalidateSelectionOverlay();
    private:
        const inline static ItemsViewSelection::UnorderedSet s_emptySelectionBuffer{};
        inline static ItemsViewSelection::UnorderedSet s_tempSelectionBuffer{};
        inline static ItemsViewSelection::UnorderedSet s_previousSelectionBuffer{};
        //
        std::optional<FloatRect> m_selectionOverlayRect;
        ItemsViewSelection::UnorderedSet m_bandSelection{};
        ItemsViewSelection m_selection{ *this };
        // Per view rather than shared the way the scratch buffers above are: an anchor stands
        // between one gesture and the next, so a second view setting its own would take this
        // one with it.
        Control* m_selectionAnchor{};
        ItemsViewSelection::UnorderedSet m_anchorSelection{};
    };


    //-------------------------------------------------------------------------


    // StackView
    //
    // The constructor is the one definition that has to stay here: it is a template, so every
    // caller instantiates it from this interface. Every other body lives in StackView.cpp.

    template<typename ...Args>
    StackView::StackView(const CreateParams& params, Args && ...args)
        :
        StackViewBase{
            params,
            READ_DECLARED_PROPERTY(selectionMode) == SelectionMode::Multi
                ? ItemDragMode::SelectByRectangle : ItemDragMode::None,
            std::forward<Args>(args)...
        },
        INIT_PROPERTY(selectionMode)
    {
        connectSelectionActions();
    }

}
