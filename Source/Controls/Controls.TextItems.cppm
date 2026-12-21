module;
#include "../Y-Core/System/EventBindings.h"
export module ClaFi.Controls.TextItems;

import ClaFi.StdLib;

import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Props;

import ClaFi.Controls.Base.ButtonBase;

namespace ClaFi::Controls
{

    // TextItem

    export class TextItem
    {
    public:
        template<typename... Args>
            requires (sizeof...(Args) > 0 && (!std::same_as<std::decay_t<Args>, ButtonLayout> && ...)
                && (!std::same_as<std::decay_t<Args>, DropdownItemLayout> && ...)
                && !std::is_same_v<std::decay_t<std::tuple_element_t<0, std::tuple<Args...>>>, TextItem>)
        explicit TextItem(Args&&...);
        TextItem(const TextItem&) = default;
    public:
        DECLARE_REF_PROPERTY(Text, text, Text{}) // what the item says
        // Shown while the item's text is empty, for the item that stands for no value. See Controls
        DECLARE_REF_PROPERTY(PlaceholderText, placeholderText, PlaceholderText{})
        DECLARE_REF_PROPERTY(TooltipText, tooltipText, TooltipText{}) // the item's tooltip
        DECLARE_PROPERTY(Tag, tag, Tag{}) // whatever the caller hangs on the item
    };

    // TextItems

    export class TextItems : public std::vector<TextItem>
    {
    public:
        using std::vector<TextItem>::vector;
    };

    // Returns the plain text without inline object markers.
    export [[nodiscard]] std::wstring textWithoutInlineObjects(const Text& text);
    // The item text or, when empty, its placeholder. See Controls#combobox
    export [[nodiscard]] std::wstring itemInputText(const TextItem& item);

    export class TextItemsContainer
    {
    public:
        template <typename... Args>
        TextItemsContainer(TextItems* ownItems, TextItems* sharedItems, Args&&...);
    public:
        // Shared items
        template <typename... Args>
        explicit TextItemsContainer(TextItems&, Args&&...);
        // Own items
        template <typename... Args>
        explicit TextItemsContainer(TextItems&&, Args&&...);
        virtual ~TextItemsContainer();
    public:
        [[nodiscard]] const TextItem* selectedItem() const;
        void setSelectedItemIndex(std::size_t index);
        [[nodiscard]] std::optional<std::size_t> selectedItemIndex() const
            { return m_selectedItemIndex; }
        const TextItems& items() const { return m_items; }
    protected:
        virtual void selectedItemIndexChanged() = 0;
    private:
        const TextItems& m_items;
        TextItems* m_ownedItems;
        std::optional<std::size_t> m_selectedItemIndex;
    };


    //-------------------------------------------------------------------------


    // TextItem

    template<typename ...Args>
        requires (sizeof...(Args) > 0 && (!std::same_as<std::decay_t<Args>, ButtonLayout> && ...)
            && (!std::same_as<std::decay_t<Args>, DropdownItemLayout> && ...)
            && !std::is_same_v<std::decay_t<std::tuple_element_t<0, std::tuple<Args...>>>, TextItem>)
    TextItem::TextItem(Args && ... args)
        :
        INIT_PROPERTY(text),
        INIT_PROPERTY(placeholderText),
        INIT_PROPERTY(tooltipText),
        INIT_PROPERTY(tag)
    {
    }

    // TextItemsContainer

    template <typename ... Args>
    TextItemsContainer::TextItemsContainer(TextItems* ownItems, TextItems* sharedItems, Args&&... args)
        :
        m_items{ ownItems ? *ownItems : *sharedItems },
        m_ownedItems{ ownItems },
        m_selectedItemIndex{ READ_PROPERTY(SelectedItemIndex, SelectedItemIndex{}).value }
    {
    }

    template <typename ... Args>
    TextItemsContainer::TextItemsContainer(TextItems& items, Args&&... args)
        :
        TextItemsContainer{ nullptr, &items, std::forward<Args>(args)... }
    {
    }

    template <typename ... Args>
    TextItemsContainer::TextItemsContainer(TextItems&& items, Args&&... args)
        :
        TextItemsContainer{
            new TextItems(std::move(items)),
            nullptr,
            std::forward<Args>(args)...
    }
    {
    }
}
