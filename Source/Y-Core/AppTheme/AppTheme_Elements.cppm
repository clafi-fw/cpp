export module ClaFi.Core.AppTheme_Elements;

import ClaFi.Core.AppTheme_Colors;
import ClaFi.StdLib;

namespace ClaFi
{
    // The token identifies an element across applications and theme files.
    export struct ElementId
    {
        std::wstring_view token{};
        [[nodiscard]] constexpr bool operator==(const ElementId&) const = default;
    };

    export using ElementIds = std::vector<ElementId>;

    // A requirement can name an element provided by any owner in the application.
    export struct ElementDeclarations
    {
        std::wstring_view owner{};
        ElementIds provided{};
        ElementIds required{};
        ElementIds local{}; // the application supplies these styles directly
    };

    export using ElementDeclarationList = std::vector<ElementDeclarations>;

    // A framework element can also name an effect in the palette.
    export struct UiElementDescriptor
    {
        std::wstring_view name{};
        std::wstring_view codeName{};
        std::wstring_view token{};
        ColorEffect ThemeColors::* effect{ nullptr };
    };

    // Indices stay fixed for the lifetime of the application, including theme changes.
    export class ElementTable
    {
    public:
        using FrameworkElements = std::span<const UiElementDescriptor, k_uiElementCount>;
    public:
        ElementTable(FrameworkElements framework, const ElementDeclarationList& declarations);
        ElementTable(const ElementTable&) = delete;
        ElementTable(ElementTable&&) = default;
    public:
        [[nodiscard]] UiElement indexOf(ElementId) const;
        // A local binding reserves an index with an empty style name.
        [[nodiscard]] AppElementNames styleNames() const { return m_styleNames; }
        [[nodiscard]] AppElementNames themeRequirements() const { return m_themeRequirements; }
    private:
        struct Entry
        {
            std::wstring owner{};
            UiElement index{};
        };
        using Names = std::vector<std::wstring_view>;
    private:
        void declare(std::wstring_view owner, ElementId, bool local);
        void requireStyle(std::wstring_view owner, ElementId);
    private:
        // The map owns the strings in both lists. Insertion keeps their addresses stable.
        std::map<std::wstring, Entry, std::less<>> m_byToken{};
        Names m_styleNames{};
        Names m_themeRequirements{};
    };
}
