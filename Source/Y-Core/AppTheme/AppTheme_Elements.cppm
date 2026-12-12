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

    // Selects the sizing or padding defaults applied when resolving a style.
    export enum class ElementMetricsRule
    {
        Standard,
        FixedSquare,
        SquareMinimum,
        TooltipPadding
    };

    export struct UiElementDescriptor
    {
        std::wstring_view token{};
        ElementMetricsRule metricsRule{ ElementMetricsRule::Standard };
    };

    // One owner declares the element. Several groups can require its style.
    export struct ElementRegistration
    {
        std::wstring owner{};
        UiElement index{};
        std::vector<std::wstring> requiredBy{};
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
        [[nodiscard]] const ElementRegistration& registrationOf(ElementId) const;
        [[nodiscard]] UiElement indexOf(ElementId id) const { return registrationOf(id).index; }
        [[nodiscard]] OptionalUiElement findStyle(std::wstring_view name) const;
        [[nodiscard]] std::wstring_view styleName(UiElement) const;
        [[nodiscard]] ElementMetricsRule metricsRule(UiElement) const;
        // A local binding reserves an index with an empty style name.
        [[nodiscard]] AppElementNames styleNames() const { return m_styleNames; }
        [[nodiscard]] AppElementNames themeRequirements() const { return m_themeRequirements; }
    private:
        using Names = std::vector<std::wstring_view>;
    private:
        void declare(std::wstring_view owner, ElementId, bool local,
            ElementMetricsRule = ElementMetricsRule::Standard);
        void requireStyle(std::wstring_view owner, ElementId);
    private:
        // The map owns the strings in both lists. Insertion keeps their addresses stable.
        std::map<std::wstring, ElementRegistration, std::less<>> m_byToken{};
        Names m_styleNames{};
        std::vector<ElementMetricsRule> m_metricsRules{};
        Names m_themeRequirements{};
    };
}
