export module ClaFi.Core.AppTheme_Styles;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.StdLib;

namespace ClaFi
{
    // The color rules and the sizes one element wears, stated over its base's. See AppTheme
    export struct ControlStyle
    {
        std::wstring name{};        // what a theme file and an application know the style by
        std::wstring base{};        // the style its chain continues from, none when empty
        std::wstring standsOn{};    // what it is painted on, the mode's bare color when empty
        OptionalPigment seed{};     // where its surface's hue starts, if not at its standsOn's
        ColorRules rules{};
        RuleSelectors dropped{};    // the inherited rules it leaves out
        StatedMetrics metrics{};    // the sizes it states, over the ones its chain gives it
        [[nodiscard]] bool operator==(const ControlStyle&) const = default;
    };

    export using ControlStyleList = std::vector<ControlStyle>;
    export using StyleChain = std::vector<const ControlStyle*>;

    export struct MetricSource
    {
        const ControlStyle* style{};   // borrowed from the style table, null for a default
        std::size_t level{};           // zero for the named style
        bool adjusted{};               // an element rule set part or all of the value
    };

    export struct MetricSources
    {
        std::array<MetricSource, static_cast<std::size_t>(MetricsField::Count)> fields{};

        [[nodiscard]] const MetricSource& operator[](const MetricsField field) const
        {
            return fields[static_cast<std::size_t>(field)];
        }

        [[nodiscard]] MetricSource& operator[](const MetricsField field)
        {
            return fields[static_cast<std::size_t>(field)];
        }
    };

    // The named styles a theme states, each found by name. See AppTheme#themestyles
    export struct ThemeStyles
    {
    public:
        // The style a name stands for, and nullptr where the theme states none.
        [[nodiscard]] const ControlStyle* of(std::wstring_view name) const;
        [[nodiscard]] ControlStyle* of(std::wstring_view name);
        ControlStyle& add(ControlStyle); // appended, replacing a style of the same name
        void remove(std::wstring_view name);
        // A style's chain: the style first, then its base and so on up, ended where a base is
        // stated nowhere or has been walked already.
        [[nodiscard]] StyleChain chainOf(std::wstring_view name) const;
        // The first style below the rule's level that drops it, starting at the named style.
        [[nodiscard]] static std::optional<std::size_t> dropLevel(const StyleChain&,
            std::size_t level, const ColorRule&);
        // A style's rules as the paint path applies them. See AppTheme#themestyles-resolvedrules
        [[nodiscard]] ColorRules resolvedRules(std::wstring_view name) const;
        // A style's sizes as the layout reads them. See AppTheme#themestyles-resolvedmetrics
        [[nodiscard]] ControlMetrics resolvedMetrics(std::wstring_view name,
            MetricSources* sources = nullptr) const;
        [[nodiscard]] bool operator==(const ThemeStyles&) const = default;
    public:
        ControlStyleList list{};
    };

    export using ElementMetricsList = std::vector<ControlMetrics>;

    // Every style's sizes as the layout reads them, one entry per element. See AppTheme
    export struct StyleMetrics
    {
    public:
        // An element past the entries - of a style not yet resolved - holds the defaults.
        [[nodiscard]] const ControlMetrics& of(ElementIndex) const;
        [[nodiscard]] bool operator==(const StyleMetrics&) const = default;
    public:
        const ElementTable* table{};
        ElementMetricsList elements{};
    };


    //-------------------------------------------------------------------------


    // ThemeStyles

    const ControlStyle* ThemeStyles::of(const std::wstring_view name) const
    {
        const auto found = std::ranges::find(list, name, &ControlStyle::name);
        return found == list.end() ? nullptr : &*found;
    }

    ControlStyle* ThemeStyles::of(const std::wstring_view name)
    {
        const auto found = std::ranges::find(list, name, &ControlStyle::name);
        return found == list.end() ? nullptr : &*found;
    }

    ControlStyle& ThemeStyles::add(ControlStyle style)
    {
        remove(style.name);
        return list.emplace_back(std::move(style));
    }

    void ThemeStyles::remove(const std::wstring_view name)
    {
        std::erase_if(list, [name](const ControlStyle& style) {
            return style.name == name;
        });
    }

    StyleChain ThemeStyles::chainOf(const std::wstring_view name) const
    {
        StyleChain result{};
        const ControlStyle* style = of(name);
        while (style)
        {
            if (std::ranges::find(result, style) != result.end())
                break;
            result.push_back(style);
            style = style->base.empty() ? nullptr : of(style->base);
        }
        return result;
    }

    std::optional<std::size_t> ThemeStyles::dropLevel(const StyleChain& chain,
        const std::size_t level, const ColorRule& rule)
    {
        for (std::size_t below = 0; below < level && below < chain.size(); ++below)
        {
            for (const RuleSelector& selector : chain[below]->dropped)
                if (selector.matches(rule))
                    return below;
        }
        return std::nullopt;
    }

    // The chain's resting rules root first, then its state rules root first - a surface is
    // established before a state modifies it. A rule a style further down the chain has dropped
    // is left out.
    ColorRules ThemeStyles::resolvedRules(const std::wstring_view name) const
    {
        const StyleChain chain = chainOf(name);
        ColorRules result{};
        for (const bool atRest : { true, false })
        {
            for (std::size_t step = 0ull; step != chain.size(); ++step)
            {
                const std::size_t level = chain.size() - 1ull - step;
                for (const ColorRule& rule : chain[level]->rules)
                {
                    if (rule.atRest() == atRest and !dropLevel(chain, level, rule))
                        result.push_back(rule);
                }
            }
        }
        return result;
    }

    // Root first, so a size a style states stands over the one its base states.
    ControlMetrics ThemeStyles::resolvedMetrics(const std::wstring_view name,
        MetricSources* sources) const
    {
        const StyleChain chain = chainOf(name);
        ControlMetrics result{};
        if (sources)
            *sources = {};
        for (std::size_t step = chain.size(); step > 0; --step)
        {
            const std::size_t level = step - 1;
            const ControlStyle* style = chain[level];
            const MetricsFields stated = style->metrics.applyTo(result);
            if (!sources)
                continue;
            for (std::size_t i = 0; i < sources->fields.size(); ++i)
            {
                if (stated.has(static_cast<MetricsField>(i)))
                    sources->fields[i] = { style, level };
            }
        }
        return result;
    }

    // StyleMetrics

    const ControlMetrics& StyleMetrics::of(const ElementIndex element) const
    {
        static const ControlMetrics s_defaults{};
        const std::size_t index = element.value;
        return index < elements.size() ? elements[index] : s_defaults;
    }
}
