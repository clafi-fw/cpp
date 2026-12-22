module;
#include "../Y-Core/System/EventBindings.h"
export module ClaFi.Controls.ComboBox;

import ClaFi.Controls.TextBox;
import ClaFi.Controls.TextItems;
import ClaFi.Controls.InPlaceEdit;
import ClaFi.Controls.Base.DropdownControlBase;
import ClaFi.Controls.Base.ButtonBase;
import ClaFi.Controls.Button;
import ClaFi.Controls.Base.StackBase;
import ClaFi.Controls.StackView;
import ClaFi.Controls.Stack;
import ClaFi.Controls.Panel;
import ClaFi.Controls.ScrollBox;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.Foundation;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.UiTypes;

import ClaFi.Core.TextEngine.Text;

import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    export class ComboBox;

    // ComboBoxEventBase

    class ComboBoxEventBase : public Event
    {
    public:
        explicit ComboBoxEventBase(const ComboBox& comboBox);
        const ComboBox& comboBox() const { return m_comboBox; }
    private:
        const ComboBox& m_comboBox;
    };

    export class ComboBoxPickEvent : public ComboBoxEventBase
    {
    public:
        ComboBoxPickEvent(const ComboBox&, std::size_t itemIndex);
    public:
        [[nodiscard]] std::size_t itemIndex() const { return m_itemIndex; }
    private:
        std::size_t m_itemIndex;
    };

    // ComboBoxAcceptTextEvent

    // The text typed over the face, before it is looked up among the items. See Controls
    export class ComboBoxAcceptTextEvent : public ComboBoxEventBase
    {
    public:
        ComboBoxAcceptTextEvent(const ComboBox&, AcceptEditEvent&);
        AcceptEditEvent& accept; // the typed text, and the refusal that answers it
    };

    // TextItemEventBase

    export class TextItemEventBase : public ComboBoxEventBase
    {
    public:
        TextItemEventBase(const ComboBox&, const TextItem&);
        const TextItem& item() const { return m_item; }
    private:
        const TextItem& m_item;
    };

    // AdjustItemTextEvent

    // The text one item is about to be written with.
    export class AdjustItemTextEvent : public TextItemEventBase
    {
    public:
        AdjustItemTextEvent(const ComboBox&, const TextItem&, Text&, EventPhase);
        Text& text() const { return m_text; }
        EventPhase phase() const { return m_phase; };
    private:
        Text& m_text;
        EventPhase m_phase;
    };

    // The number of items in a dropdown column and how the count is applied.
    export struct DropdownLaneSize
    {
        std::size_t itemsPerLane{ k_maxSize };
        LaneSizing sizing{ LaneSizing::Exact };
    };

    // How large the popup list may become, unconstrained by default. See Controls
    export struct DropdownMaxSize : public DesignDimensions
    {
        using DesignDimensions::DesignDimensions;
    };

    // DrawItemIconEvent

    // The icon one item is drawn with.
    export class DrawItemIconEvent : public DrawIconEvent
    {
    public:
        DrawItemIconEvent(DrawIconEvent&, const TextItem&);
        const TextItem& item() const { return m_item; }
    private:
        const TextItem& m_item;
    };

    // ComboBoxItemControl

    // One line of the combo box's popup list.
    export class ComboBoxItemControl : public ButtonSurface
    {
        friend class ComboBoxItemList;
    public:
        ComboBoxItemControl(const CreateParams&, ComboBox&, std::size_t itemIndex);
        // The index of this row in the combo box.
        [[nodiscard]] std::size_t itemIndex() const { return m_itemIndex; }
    protected:
        void drawIcon(DrawIconEvent&) override;
        void adjustText(AdjustTextEvent&) const override;
        void nestedAdjustTooltip(AdjustTooltipEvent&) override;
        void click(ClickEvent&) override;
    private:
        void applyDropdownItemLayout();
    private:
        ComboBox& m_comboBox;
        std::size_t m_itemIndex;
    };

    // The dropdown items and the highlight used for previews.
    class ComboBoxItemList : public StackView
    {
    public:
        ComboBoxItemList(const CreateParams& params, ComboBox& comboBox);
    protected:
        void itemPreviewReady(StackViewBase::ItemPreviewEvent& event) override;
    private:
        ComboBox& m_comboBox;
        ScopedEventConnection m_itemLayoutConnection{};
    };

    // The list as it is dropped: a box that scrolls, holding the stack of items.
    using ComboBoxDropdown = ScrollBoxWith<ComboBoxItemList>;

    // ComboBox

    using ComboBoxBaseClass = WithInPlaceEdit<DropdownControlBase>;
    // A button that drops a list of texts and shows the one chosen.
    export class ComboBox : public ComboBoxBaseClass, public TextItemsContainer
    {
        friend ComboBoxItemControl;
        friend ComboBoxItemList;
    public:
        // The selected item index changed. See Controls#combobox-selectionchangeevent
        class SelectionChangeEvent : public ComboBoxEventBase
        {
        public:
            using ComboBoxEventBase::ComboBoxEventBase;
        };

        // The dropdown item to preview. See Controls#combobox-itempreviewevent
        class ItemPreviewEvent : public TextItemEventBase
        {
        public:
            ItemPreviewEvent(ComboBox& comboBox, std::size_t itemIndex);
            [[nodiscard]] std::size_t itemIndex() const { return m_itemIndex; }
        private:
            std::size_t m_itemIndex;
        };
    public:
        // Shared items
        template <typename... Args>
        ComboBox(const CreateParams&, TextItems&, Args&&...);
        // Own items
        template <typename... Args>
        ComboBox(const CreateParams&, TextItems&&, Args&&...);
    public:
        // Access to the in-place editor on the box. See UI-Types#combobox-editoraccess
        DECLARE_PROPERTY_STORAGE(EditorAccess, editorAccess, EditorAccess::None)
        // The layout of every item in the dropdown. See Controls#combobox
        DECLARE_WRITABLE_PROPERTY(DropdownItemLayout, dropdownItemLayout, setDropdownItemLayout, DropdownItemLayout{ ButtonLayout::TextOnly })
    public:
        // Reports a change of selection. See Controls#combobox-selectionchangeevent
        DECLARE_EVENT(ComboBox::SelectionChangeEvent, OnSelectionChange, onSelectionChange)
        DECLARE_EVENT(ComboBoxPickEvent, OnPick, onPick) // an item chosen from the dropdown
        // The text one item is about to be written with.
        DECLARE_EVENT(AdjustItemTextEvent, OnAdjustItemText, onAdjustItemText)
        // The icon one item is drawn with.
        DECLARE_EVENT(DrawItemIconEvent, OnDrawItemIcon, onDrawItemIcon)
        // Reports the item to preview. See Controls#combobox-itempreviewevent
        DECLARE_EVENT(ComboBox::ItemPreviewEvent, OnItemPreview, onItemPreview)
        // The text typed over the face, before it is looked up among the items. See Controls
        DECLARE_EVENT(ComboBoxAcceptTextEvent, OnAcceptText, onAcceptText)
    public:
        void setDropdownItemLayout(DropdownItemLayout layout);
        [[nodiscard]] EditorAccess editorAccess() const override { return m_editorAccess; }
        [[nodiscard]] float dropdownWidth() const override;
    protected:
        // Whether a click on the face opens the list.
        [[nodiscard]] bool openDropdownOnPrimaryClick() const override;
        void showDropdown(Control&) override;
        void selectedItemIndexChanged() override;
        void drawItemIcon(DrawItemIconEvent&) const;
        void drawIcon(DrawIconEvent&) override;
        void adjustMainText(AdjustTextEvent&) const override;
        // The widest face of any item, so that a pick never changes the size.
        ScaledSize measureText(AlignEvent&, ScaledSize maxDimensions, const Text&) override;
        void adjustPaint(AdjustPaintEvent&) override;
        [[nodiscard]] bool clickOpensEditor() const override;
        void getEditorText(Text&) const override;
        void acceptEditorText(AcceptEditEvent&) override;
        [[nodiscard]] FloatPoint editorMaxTextSize(const FloatRect&) const override;
        // The items, listed under the editor as their names are typed.
        [[nodiscard]] const TextItems* editorSuggestions() const override;
        [[nodiscard]] bool editingIsPrimaryAction() const override
        {
            return editorAccess() == EditorAccess::Editable;
        }
    private:
        template <typename... Args>
        ComboBox(const CreateParams&, TextItems* ownItems, TextItems* sharedItems, Args&&...);
        void adjustItemText(const TextItem&, Text&, EventPhase) const;
        // What the face and the list show for an item - its placeholder while its text is empty.
        void appendItemDisplayText(const TextItem& item, Text& text, EventPhase phase) const;
        void emitItemPreview(std::size_t itemIndex);
        void pickItem(std::size_t itemIndex);
        // The picked item's text, in the plain text a user would type over it.
        [[nodiscard]] std::wstring selectedValueText() const;
        [[nodiscard]] std::optional<std::size_t> findMatchingItemIndex(
            std::wstring_view typed) const;
    private:
        struct DropdownItemLayoutChangeEvent : Event
        {
        };
    private:
        inline static constexpr std::wstring_view k_noItems = L"No items";
        inline static constexpr IconSize k_defaultIconSize{ 16.0f, 16.0f };
        inline static constexpr DropdownMaxSize k_defaultDropdownMaxSize{ k_maxFloat, k_maxFloat };
        inline static constexpr ButtonLayout k_defaultButtonLayout = ButtonLayout::TextOnly;
        std::optional<std::size_t> m_lastPreviewedItemIndex;
        PlaceholderText m_placeholderText{};
        IconSize m_dropdownItemIconSize{ k_defaultIconSize };
        DropdownLaneSize m_dropdownLaneSize;
        DropdownMaxSize m_dropdownMaxSize;
    };


    export using DropdownValues = std::vector<std::wstring>;

    // Converts between the text in the field and the checked values. See Controls
    export struct DropdownMultiValueFormat
    {
        std::function<DropdownValues(std::wstring_view)> parse{};
        std::function<std::wstring(const DropdownValues&)> format{};
    };

    export struct EditableDropdownOptions
    {
        TextItems items{};
        std::optional<DropdownMultiValueFormat> multiValueFormat{};   // Enables multiple selection.
        std::function<bool(std::wstring_view, std::wstring_view)> valuesEqual{};
        ReadOnly readOnly{ ReadOnly::No };
        TooltipText fieldTooltip{};
        DropdownMaxSize maxMenuSize{ 420.0f, 320.0f };
    };

    // A persistent one-line editor with single or multiple choice. See Controls
    export class EditableDropdown : public Panel
    {
    public:
        EditableDropdown(const CreateParams&, EditableDropdownOptions);
    public:
        [[nodiscard]] SingleLinePrompt& inputField() { return m_inputField; }
        [[nodiscard]] const SingleLinePrompt& inputField() const { return m_inputField; }
        // Opens the menu with the current values selected.
        void openDropdown();
    protected:
        void nestedKeyDown(KeyDownEvent&) override;
    private:
        [[nodiscard]] bool valuesEqual(std::wstring_view left, std::wstring_view right) const;
    private:
        EditableDropdownOptions m_options;
        SingleLinePrompt& m_inputField;
        ToolButton& m_dropdownButton;
    };


    //-------------------------------------------------------------------------

    // ComboBoxEventBase

    ComboBoxEventBase::ComboBoxEventBase(const ComboBox& comboBox)
        : m_comboBox{ comboBox }
    {
    }

    // TextItemEventBase

    TextItemEventBase::TextItemEventBase(const ComboBox& comboBox, const TextItem& item)
        :
        ComboBoxEventBase{ comboBox },
        m_item{ item }
    {
    }

    // AdjustItemTextEvent

    AdjustItemTextEvent::AdjustItemTextEvent(const ComboBox& comboBox,
        const TextItem& item, Text& text, EventPhase phase)
        :
        TextItemEventBase{ comboBox, item },
        m_text{ text },
        m_phase{ phase }
    {
    }

    // DrawItemIconEvent

    DrawItemIconEvent::DrawItemIconEvent(DrawIconEvent& event, const TextItem& item)
        :
        DrawIconEvent{ event },
        m_item{ item }
    {
    }

    // ComboBoxItemControl

    ComboBoxItemControl::ComboBoxItemControl(const CreateParams& params, ComboBox& comboBox, std::size_t itemIndex)
        :
        ButtonSurface{
            params,
            NavigationReach::Yes,
            MouseFocus::Self,
            ClickTarget::Self,
            Elements::ToolButton,
            ShowSelectionOnSurface::Yes,
            comboBox.dropdownItemLayout().buttonLayout,
            comboBox.m_dropdownItemIconSize,
            Tag{ itemIndex }
        },
        m_comboBox{ comboBox },
        m_itemIndex{ itemIndex }
    {
    }

    void ComboBoxItemControl::drawIcon(DrawIconEvent& event)
    {
        DrawItemIconEvent event2{ event, m_comboBox.items()[m_itemIndex] };
        m_comboBox.drawItemIcon(event2);
    }

    void ComboBoxItemControl::adjustText(AdjustTextEvent& event) const
    {
        m_comboBox.appendItemDisplayText(m_comboBox.items()[m_itemIndex], event.text,
            event.phase());
    }

    void ComboBoxItemControl::nestedAdjustTooltip(AdjustTooltipEvent& event)
    {
        event.text << m_comboBox.items()[m_itemIndex].tooltipText();
        ButtonSurface::nestedAdjustTooltip(event);
    }

    void ComboBoxItemControl::click(ClickEvent& event)
    {
        m_comboBox.pickItem(m_itemIndex);
        event.closeForm();
    }

    template<typename ...Args>
    ComboBox::ComboBox(const CreateParams& params, TextItems& items, Args&&... args)
        :
        ComboBox{ params, nullptr, &items, std::forward<Args>(args)... }
    {
    }

    template<typename ...Args>
    ComboBox::ComboBox(const CreateParams& params, TextItems&& items, Args && ... args)
        :
        ComboBox{
            params,
            new TextItems(std::move(items)),
            nullptr,
            std::forward<Args>(args)...
        }
    {
    }

    void ComboBox::drawItemIcon(DrawItemIconEvent& event) const
    {
        emitEvent(event);
    }

    void ComboBox::drawIcon(DrawIconEvent& event)
    {
        if (const TextItem* item = selectedItem())
        {
            DrawItemIconEvent itemEvent{ event, *item };
            drawItemIcon(itemEvent);
        }
    }

    void ComboBox::adjustMainText(AdjustTextEvent& event) const
    {
        // Only the selected item. Where the mark goes, and whether it goes here or on a strip,
        // is the base's business.
        if (const TextItem* item = selectedItem())
            appendItemDisplayText(*item, event.text, event.phase());
        else if (items().empty() && m_placeholderText.empty() && editorAccess() == EditorAccess::Editable)
            event.text << ColoredText{ InkGrade::Muted, k_noItems };
        else
            event.text << m_placeholderText;
    }

    ScaledSize ComboBox::measureText(AlignEvent& event, ScaledSize maxDimensions,
        const Text& text)
    {
        // The face as it reads now counts too - a derived control may word it unlike any item.
        ScaledSize result = ComboBoxBaseClass::measureText(event, maxDimensions, text);
        for (const TextItem& item : items())
        {
            Text face{};
            appendItemDisplayText(item, face, EventPhase::Calculate);
            const ScaledSize faceSize = ComboBoxBaseClass::measureText(event, maxDimensions, face);
            result = result.componentMax(faceSize);
        }
        return result;
    }

    void ComboBox::adjustPaint(AdjustPaintEvent& event)
    {
        // SplitButtonBase leaves the face's color rules to the derived control.
        ComboBoxBaseClass::adjustPaint(event);
        event.setColorRules(style().value_or(event.indices().button));
    }

    // ComboBox

    template <typename ... Args>
    ComboBox::ComboBox(const CreateParams& params, TextItems* ownItems, TextItems* sharedItems, Args&&... args)
        :
        ComboBoxBaseClass{
            params,
            Elements::Button,
            NavigationReach::Yes,
            MouseFocus::Self,
            ClickTarget::Self,
            // The face is one line. A label too wide for it fades at the end rather than breaking,
            // which a control of one line's height would collapse.
            WordWrap::No,
            // The size the combo box draws its own icon at.
            READ_PROPERTY(IconSize, k_defaultIconSize),
            // How the combo box lays that icon out against its text.
            READ_PROPERTY(ButtonLayout, k_defaultButtonLayout),
            std::forward<Args>(args)...
        },
        TextItemsContainer{ ownItems, sharedItems, std::forward<Args>(args)... },
        INIT_PROPERTY(editorAccess),
        INIT_PROPERTY(dropdownItemLayout),
        // The face shows the prompt while the list has no selection.
        m_placeholderText{ READ_PROPERTY(PlaceholderText, PlaceholderText{}) },
        // The size the items of the popup list draw their icons at.
        m_dropdownItemIconSize{ READ_PROPERTY(DropdownItemIconSize, k_defaultIconSize) },
        // How many items one lane of the popup list takes, and how that count is read.
        m_dropdownLaneSize{ READ_PROPERTY(DropdownLaneSize, DropdownLaneSize{}) },
        // How large that list may become.
        m_dropdownMaxSize{ READ_PROPERTY(DropdownMaxSize, k_defaultDropdownMaxSize) }
    {
        if (editorAccess() == EditorAccess::Editable)
            adjustChildVisibility(*secondaryPart(), true);
    }

    void ComboBox::adjustItemText(const TextItem& item, Text& text, EventPhase phase) const
    {
        text << item.text();
        emitEvent<AdjustItemTextEvent>(*this, item, text, phase);
    }
}
