export module ClaFi.Core.AppTheme_Elements;

import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi
{
    // The token identifies an element across applications and theme files.
    export struct ElementId
    {
        std::wstring_view token{};
        [[nodiscard]] constexpr bool operator==(const ElementId&) const = default;
    };

    export namespace Elements
    {
        constexpr ElementId Dialog{ L"Dialog" };
        constexpr ElementId Page{ L"Page" };
        constexpr ElementId Tab{ L"Tab" };
        constexpr ElementId Section{ L"Section" };
        constexpr ElementId SectionHeader{ L"SectionHeader" };
        constexpr ElementId Expander{ L"Expander" };
        constexpr ElementId Field{ L"Field" };
        constexpr ElementId ToolBar{ L"ToolBar" };
        constexpr ElementId DialogTitle{ L"DialogTitle" };
        constexpr ElementId Menu{ L"Menu" };
        constexpr ElementId Tooltip{ L"Tooltip" };
        constexpr ElementId Dropdown{ L"Dropdown" };
        constexpr ElementId Divider{ L"Divider" };
        constexpr ElementId Button{ L"Button" };
        constexpr ElementId ToolButton{ L"ToolButton" };
        constexpr ElementId ListItem{ L"ListItem" };
        constexpr ElementId TextBox{ L"TextBox" };
        constexpr ElementId Slider{ L"Slider" };
        constexpr ElementId SelectedText{ L"SelectedText" };
        constexpr ElementId FoundText{ L"FoundText" };
        constexpr ElementId SelectionIndicator{ L"SelectionIndicator" };
        constexpr ElementId HoverIndicator{ L"HoverIndicator" };
        constexpr ElementId ScrollBar{ L"ScrollBar" };
        constexpr ElementId ScrollButton{ L"ScrollButton" };
        constexpr ElementId ScrollThumb{ L"ScrollThumb" };
        constexpr ElementId InfoCallout{ L"InfoCallout" };
        constexpr ElementId QuestionCallout{ L"QuestionCallout" };
        constexpr ElementId WarningCallout{ L"WarningCallout" };
        constexpr ElementId ErrorCallout{ L"ErrorCallout" };
        constexpr ElementId OkCallout{ L"OkCallout" };
    }

    // The callout element a note of this kind wears. A note naming no kind is information.
    export [[nodiscard]] constexpr ElementId calloutElementOf(MessageIcon kind)
    {
        switch (kind)
        {
            case MessageIcon::Question:
                return Elements::QuestionCallout;
            case MessageIcon::Warning:
                return Elements::WarningCallout;
            case MessageIcon::Error:
                return Elements::ErrorCallout;
            case MessageIcon::Ok:
                return Elements::OkCallout;
            case MessageIcon::None:
            case MessageIcon::Information:
                break;
        }
        return Elements::InfoCallout;
    }

    // A dense index belongs to one application table. See AppTheme
    export struct ElementIndex
    {
        std::size_t value{};
        [[nodiscard]] constexpr bool operator==(const ElementIndex&) const = default;
    };

    export using OptionalElementIndex = std::optional<ElementIndex>;
    export using AppElementNames = std::span<const std::wstring_view>;

    // Selects the sizing or padding defaults applied when resolving a style.
    export enum class ElementMetricsRule
    {
        Standard,
        FixedSquare,
        SquareMinimum,
        TooltipPadding
    };

    export struct ElementDescriptor
    {
        constexpr ElementDescriptor(ElementId, ElementMetricsRule = ElementMetricsRule::Standard);

        ElementId id{};
        ElementMetricsRule metricsRule{};
    };

    export using ElementIds = std::vector<ElementId>;

    // A requirement can name an element provided by any owner in the application.
    export struct ElementDeclarations
    {
        std::wstring_view owner{};
        std::vector<ElementDescriptor> provided{};
        ElementIds required{};
        ElementIds local{}; // the application supplies these styles directly
    };

    export using ElementDeclarationList = std::vector<ElementDeclarations>;

    // One owner declares the element. Several groups can require its style.
    export struct ElementRegistration
    {
        std::wstring owner{};
        ElementIndex index{};
        std::vector<std::wstring> requiredBy{};
    };

    // Indices stay fixed for the lifetime of the application, including theme changes.
    export class ElementTable
    {
    public:
        explicit ElementTable(const ElementDeclarationList& declarations);
        ElementTable(const ElementTable&) = delete;
        ElementTable(ElementTable&&) = default;
    public:
        [[nodiscard]] const ElementRegistration& registrationOf(ElementId) const;
        [[nodiscard]] ElementIndex indexOf(ElementId id) const { return registrationOf(id).index; }
        [[nodiscard]] OptionalElementIndex findStyle(std::wstring_view name) const;
        [[nodiscard]] std::wstring_view styleName(ElementIndex) const;
        [[nodiscard]] ElementMetricsRule metricsRule(ElementIndex) const;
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

    // Shared controls read these indices during paint and layout.
    export struct ControlIndices
    {
        explicit ControlIndices(const ElementTable&);

        ElementIndex button{};
        ElementIndex toolButton{};
        ElementIndex tab{};
        ElementIndex divider{};
        ElementIndex selectionIndicator{};
        ElementIndex hoverIndicator{};
        ElementIndex scrollButton{};
        ElementIndex scrollThumb{};
        ElementIndex selectedText{};
        ElementIndex foundText{};
        ElementIndex dialog{};
        ElementIndex listItem{};
        ElementIndex menu{};
        ElementIndex tooltip{};
        ElementIndex expander{};
        ElementIndex sectionHeader{};
    };

    constexpr ElementDescriptor::ElementDescriptor(const ElementId id,
        const ElementMetricsRule metricsRule)
        :
        id{ id },
        metricsRule{ metricsRule }
    {
    }
}
