module ClaFi.Controls.TextItems;

import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    std::wstring textWithoutInlineObjects(const Text& text)
    {
        // What an inline object - a gap, an icon, a tab stop - stands as in the plain text.
        constexpr wchar_t k_objectCharacter{ L'\uFFFC' };
        std::wstring result{ text.plainText() };
        std::erase(result, k_objectCharacter);
        return result;
    }

    std::wstring itemInputText(const TextItem& item)
    {
        std::wstring name = textWithoutInlineObjects(item.text());
        if (name.empty())
            name = textWithoutInlineObjects(item.placeholderText());
        return name;
    }

    // TextItemsContainer

    TextItemsContainer::~TextItemsContainer()
    {
        delete m_ownedItems;
    }

    const TextItem* TextItemsContainer::selectedItem() const
    {
        if (const std::optional<std::size_t> index = selectedItemIndex())
            return &m_items[*index];
        return nullptr;
    }

    std::optional<std::size_t> TextItemsContainer::selectedItemIndex() const
    {
        // The owner of a shared list can remove the selected item between reads.
        if (m_selectedItemIndex && *m_selectedItemIndex < m_items.size())
            return m_selectedItemIndex;
        return std::nullopt;
    }

    void TextItemsContainer::setSelectedItemIndex(const std::size_t index)
    {
        if (m_selectedItemIndex == index)
            return;
        m_selectedItemIndex = index;
        selectedItemIndexChanged();
    }
}
