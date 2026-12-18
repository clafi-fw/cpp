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

    // ComboBoxChangeEvent

    // The combo box has settled on a different item.
    export class ComboBoxChangeEvent : public ComboBoxEventBase
    {
    public:
        using ComboBoxEventBase::ComboBoxEventBase;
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

    // PreviewItemEvent

    // An item is being looked at before it is chosen.
    export class PreviewItemEvent : public TextItemEventBase
    {
    public:
        PreviewItemEvent(ComboBox&, std::size_t itemIndex);
        std::size_t itemIndex() const { return m_itemIndex; }
    private:
        std::size_t m_itemIndex;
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

    // How many items one lane of a popup list takes, and how that count is read.
    export struct ItemsLaneSize {
        std::size_t value{ k_maxSize };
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
        friend class ComboBoxDropdownStack;
    public:
        ComboBoxItemControl(const CreateParams&, ComboBox&, std::size_t itemIndex);
        // Which of the combo box's items this control stands for. The dropdown reads it back off
        // the item the preview settled on, that preview naming a control and the combo box's own
        // event an index.
        [[nodiscard]] std::size_t itemIndex() const { return m_itemIndex; }
    protected:
        void drawIcon(DrawIconEvent&) override;
        void adjustText(AdjustTextEvent&) const override;
        void nestedAdjustTooltip(AdjustTooltipEvent&) override;
        void click(ClickEvent&) override;
    private:
        void applyItemsViewMode();
    private:
        ComboBox& m_comboBox;
        std::size_t m_itemIndex;
    };

    // ComboBoxDropdownStack // The 'Stack' part here is very misleading

    class ComboBoxDropdownStack : public StackView
    {
    public:
        ComboBoxDropdownStack(const CreateParams&, ComboBox&);
    protected:
        void previewItemChanged(PreviewEvent&) override;
    private:
        ComboBox& m_comboBox;
        ScopedEventConnection m_modeChanged{};
    };

    // The list as it is dropped: a box that scrolls, holding the stack of items.
    using ComboBoxDropdown = ScrollBoxWith<ComboBoxDropdownStack>;

    // ComboBox

    using ComboBoxBaseClass = WithInPlaceEdit<DropdownControlBase>;
    // A button that drops a list of texts and shows the one chosen.
    export class ComboBox : public ComboBoxBaseClass, public TextItemsContainer
    {
        friend ComboBoxItemControl;
        friend ComboBoxDropdownStack;
    public:
        // Shared items
        template <typename... Args>
        ComboBox(const CreateParams&, TextItems&, Args&&...);
        // Own items
        template <typename... Args>
        ComboBox(const CreateParams&, TextItems&&, Args&&...);
    public:
        // Which editor the face opens, if any. See UI-Types#combobox-editormode
        DECLARE_PROPERTY_STORAGE(EditorMode, editorMode, EditorMode::None)
        // The layout of every item in the dropdown. See Controls#combobox
        DECLARE_WRITABLE_PROPERTY(ItemsViewMode, itemsViewMode, setItemsViewMode, ItemsViewMode{ ButtonViewMode::TextLabel })
    public:
        // The combo box has settled on a different item.
        DECLARE_EVENT(ComboBoxChangeEvent, OnChange, onChange)
        DECLARE_EVENT(ComboBoxPickEvent, OnPick, onPick) // an item chosen from the dropdown
        // The text one item is about to be written with.
        DECLARE_EVENT(AdjustItemTextEvent, OnAdjustItemText, onAdjustItemText)
        // The icon one item is drawn with.
        DECLARE_EVENT(DrawItemIconEvent, OnDrawItemIcon, onDrawItemIcon)
        // An item is being looked at before it is chosen.
        DECLARE_EVENT(PreviewItemEvent, OnPreviewItem, onPreviewItem)
        // The text typed over the face, before it is looked up among the items. See Controls
        DECLARE_EVENT(ComboBoxAcceptTextEvent, OnAcceptText, onAcceptText)
    public:
        void setItemsViewMode(ItemsViewMode);
        [[nodiscard]] EditorMode editorMode() const override { return m_editorMode; }
    protected:
        // Whether a press on the face drops the list rather than opening the editor.
        [[nodiscard]] bool dropOnPrimaryPress() const override;
        void showDropdown(Control&) override;
        void itemIndexChanged() override;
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
        void nestedKeyDown(KeyDownEvent&) override;
        void charPress(CharPressEvent&) override;
    private:
        template <typename... Args>
        ComboBox(const CreateParams&, TextItems* ownItems, TextItems* sharedItems, Args&&...);
        void adjustItemText(const TextItem&, Text&, EventPhase) const;
        // What the face and the list show for an item - its placeholder while its text is empty.
        void itemFaceText(const TextItem&, Text&, EventPhase) const;
        void previewItem(std::size_t itemIndex);
        void pickItem(std::size_t itemIndex);
        // The picked item's text, in the plain text a user would type over it.
        [[nodiscard]] std::wstring valueText() const;
        [[nodiscard]] ItemIndexValue lookUpItem(std::wstring_view typed) const;
    private:
        struct ItemsViewModeChangeEvent : Event
        {
        };
    private:
        inline static constexpr IconSize s_defaultIconSize{ 16.0f, 16.0f };
        inline static constexpr DropdownMaxSize s_defaultDropdownMaxSize{ k_maxFloat, k_maxFloat };
        inline static constexpr ButtonViewMode s_defaultViewMode = ButtonViewMode::TextLabel;
        ItemIndexValue m_previewedItemIndex;
        PlaceHolderText m_placeHolderText{};
        IconSize m_itemsIconSize{ s_defaultIconSize };
        ItemsLaneSize m_itemsLaneSize;
        DropdownMaxSize m_dropdownMaxSize;
    };


    export using DropdownValues = std::vector<std::wstring>;

    // Converts between the text in the field and the checked values. See Controls
    export struct DropdownListFormat
    {
        std::function<DropdownValues(std::wstring_view)> parse{};
        std::function<std::wstring(const DropdownValues&)> format{};
    };

    export struct EditableDropdownOptions
    {
        TextItems items{};
        std::optional<DropdownListFormat> list{};   // multiple selection when supplied
        std::function<bool(std::wstring_view, std::wstring_view)> equal{};
        ReadOnly readOnly{ ReadOnly::No };
        TooltipText help{};
        DropdownMaxSize maxSize{ 420.0f, 320.0f };
    };

    // A persistent one-line editor with single or multiple choice. See Controls
    export class EditableDropdown : public Panel
    {
    public:
        EditableDropdown(const CreateParams&, EditableDropdownOptions);
    public:
        [[nodiscard]] SingleLinePrompt& box() { return m_box; }
        [[nodiscard]] const SingleLinePrompt& box() const { return m_box; }
    public:
        void dropDown();
    protected:
        void nestedKeyDown(KeyDownEvent&) override;
    private:
        [[nodiscard]] bool equal(std::wstring_view left, std::wstring_view right) const;
        void replaceValue(std::wstring_view value);
    private:
        EditableDropdownOptions m_options;
        SingleLinePrompt& m_box;
        ToolButton& m_button;
    };


    //-------------------------------------------------------------------------

    // ComboBoxChangeEvent

    ComboBoxEventBase::ComboBoxEventBase(const ComboBox& comboBox)
        : m_comboBox{ comboBox }
    {
    }

    // ComboBoxItemEventBase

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

    // PreviewItemEvent

    PreviewItemEvent::PreviewItemEvent(ComboBox& comboBox, std::size_t itemIndex)
        :
        TextItemEventBase{ comboBox, comboBox.items()[itemIndex] },
        m_itemIndex{ itemIndex }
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
            comboBox.itemsViewMode().value,
            comboBox.m_itemsIconSize,
            Tag{ itemIndex }
        },
        m_comboBox{ comboBox },
        m_itemIndex{ itemIndex }
    {
    }

    void ComboBoxItemControl::applyItemsViewMode()
    {
        applyButtonLayout(m_comboBox.itemsViewMode().value, m_comboBox.m_itemsIconSize, indicatorPlacement());
    }

    void ComboBoxItemControl::drawIcon(DrawIconEvent& event)
    {
        DrawItemIconEvent event2{ event, m_comboBox.items()[m_itemIndex] };
        m_comboBox.drawItemIcon(event2);
    }

    void ComboBoxItemControl::adjustText(AdjustTextEvent& event) const
    {
        m_comboBox.itemFaceText(m_comboBox.items()[m_itemIndex], event.text, event.phase());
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

    // ComboBoxDropdownStack

    ComboBoxDropdownStack::ComboBoxDropdownStack(const CreateParams& params, ComboBox& comboBox)
        :
        StackView{ params,
            Orientation::VerticalWrap,
            PlaceHolderText{ L"No items" },
            LaneSize{ comboBox.m_itemsLaneSize.value, comboBox.m_itemsLaneSize.sizing },
            // **A scrolled body keeps the size it measured.** The box states its viewport as a
            // wrapping body's maximum width, and a list measured against a viewport the bar
            // has already taken its strip out of comes back a bar narrower than the window.
            WordWrap::No,
            // The item under the pointer is the one the list is asked about, and so is the one
            // the keys stop on as they arrow down the list.
            PreviewMode::Hover
        },
        m_comboBox{ comboBox }
    {
        for (std::size_t i = 0; i != comboBox.items().size(); ++i)
        {
            Control& newItem = add<ComboBoxItemControl>(comboBox, i);
            if (comboBox.itemIndex().has_value() && comboBox.itemIndex().value() == i)
            {
                recordCurrentItem(newItem);
                // The combo box is already wearing this item, so reaching it asks for nothing.
                recordPreviewItem(newItem);
                newItem.scrollIntoViewOnAlign();
            }
        }
        m_modeChanged = comboBox.connectEvent([this](ComboBox::ItemsViewModeChangeEvent&) {
            for (ComboBoxItemControl& item : controlsAs<ComboBoxItemControl>())
            {
                item.applyItemsViewMode();
            }
            if (Control* item = currentItem())
                item->scrollIntoViewOnAlign();
        });
        // Sized by its items, so a bar the list needs is room the window grows by.
        // See Controls#combobox
        params.form.setAutoFit(AutoFit::Yes);
    }

    void ComboBoxDropdownStack::previewItemChanged(PreviewEvent& event)
    {
        StackView::previewItemChanged(event);
        // Every control this stack holds is one of the combo box's items, so the item the preview
        // settled on is one of them and nothing else can reach here.
        m_comboBox.previewItem(static_cast<ComboBoxItemControl&>(event.item).itemIndex());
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

    void ComboBox::showDropdown(Control&)
    {
        m_previewedItemIndex.reset();
        dropPopup<ComboBoxDropdown>(
            form(),
            HostProps{
                Elements::Dropdown,
                // **A list taller than the room it fell into scrolls.** The placement cuts the
                // window to the room the side it took had, and the pass that follows is
                // measured against that window - which is where Auto reads the overrun.
                ScrollBars::Auto,
                MaxSize{ m_dropdownMaxSize },
                // The items carry the focus themselves, and the box around them is not a
                // focus scope of its own.
                ClickTarget::Self,
                MouseFocus::Keep
            },
            BodyProps{ *this }
        );

        // Restore preview after execute.
        // That needs when popup is canceled with keyboard
        if (itemIndex().has_value() && m_previewedItemIndex.has_value())
          if (itemIndex().value() != m_previewedItemIndex.value())
              previewItem(itemIndex().value());
    }

    void ComboBox::itemIndexChanged()
    {
        ComboBoxChangeEvent event{ *this };
        emitEvent<ComboBoxChangeEvent>(event);
        invalidate();
    }

    void ComboBox::drawItemIcon(DrawItemIconEvent& event) const
    {
        emitEvent(event);
    }

    void ComboBox::drawIcon(DrawIconEvent& event)
    {
        if (itemIndex().has_value())
        {
            DrawItemIconEvent event2{ event, items()[itemIndex().value()] };
            drawItemIcon(event2);
        }
    }

    void ComboBox::adjustMainText(AdjustTextEvent& event) const
    {
        // Only the selected item. Where the mark goes, and whether it goes here or on a strip,
        // is the base's business.
        // TODO: selected index routine
        if (itemIndex())
        {
            const TextItem& item = items()[itemIndex().value()];
            itemFaceText(item, event.text, event.phase());
        }
        else
            event.text << m_placeHolderText;
    }

    ScaledSize ComboBox::measureText(AlignEvent& event, ScaledSize maxDimensions,
        const Text& text)
    {
        // The face as it reads now counts too - a derived control may word it unlike any item.
        ScaledSize result = ComboBoxBaseClass::measureText(event, maxDimensions, text);
        for (const TextItem& item : items())
        {
            Text face{};
            itemFaceText(item, face, EventPhase::Calculate);
            const ScaledSize faceSize = ComboBoxBaseClass::measureText(event, maxDimensions, face);
            result.x = std::max(result.x, faceSize.x);
            result.y = std::max(result.y, faceSize.y);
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
            READ_PROPERTY(IconSize, s_defaultIconSize),
            // How the combo box lays that icon out against its text.
            READ_PROPERTY(ButtonViewMode, s_defaultViewMode),
            std::forward<Args>(args)...
        },
        TextItemsContainer{ ownItems, sharedItems, std::forward<Args>(args)... },
        INIT_PROPERTY(editorMode),
        INIT_PROPERTY(itemsViewMode),
        // The face shows the prompt while the list has no selection.
        m_placeHolderText{ READ_PROPERTY(PlaceHolderText, PlaceHolderText{}) },
        // The size the items of the popup list draw their icons at.
        m_itemsIconSize{ READ_PROPERTY(ItemsIconSize, s_defaultIconSize) },
        // How many items one lane of the popup list takes, and how that count is read.
        m_itemsLaneSize{ READ_PROPERTY(ItemsLaneSize, ItemsLaneSize{}) },
        // How large that list may become.
        m_dropdownMaxSize{ READ_PROPERTY(DropdownMaxSize, s_defaultDropdownMaxSize) }
    {
    }

    void ComboBox::adjustItemText(const TextItem& item, Text& text, EventPhase phase) const
    {
        text << item.text();
        AdjustItemTextEvent event{ *this, item, text, phase };
        emitEvent(event);
    }

    void ComboBox::previewItem(std::size_t itemIndex)
    {
        m_previewedItemIndex = itemIndex;
        PreviewItemEvent event{ *this, itemIndex };
        emitEvent(event);
    }

}
