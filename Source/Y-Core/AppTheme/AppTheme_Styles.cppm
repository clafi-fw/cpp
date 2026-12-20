export module ClaFi.Core.AppTheme_Styles;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.StdLib;

namespace ClaFi
{
    // Colors and layout metrics for a named element. See AppTheme
    export struct ControlStyle
    {
        std::wstring name{};
        std::wstring baseStyle{};        // Inherit rules and metrics from this style.
        std::wstring backgroundStyle{};  // Empty selects the mode's bare color in previews.
        OptionalPigment seedPigment{};   // Initial surface hue, before applying rules.
        ColorRules rules{};
        RuleSelectors ruleExclusions{};  // Omit matching inherited rules.
        StatedMetrics metrics{};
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
        // Returns nullptr if the name is absent.
        [[nodiscard]] const ControlStyle* find(std::wstring_view name) const;
        [[nodiscard]] ControlStyle* find(std::wstring_view name);
        ControlStyle& add(ControlStyle); // Replaces a style of the same name.
        void remove(std::wstring_view name);
        // Starts with the named style. Stops before a missing or repeated base.
        [[nodiscard]] StyleChain inheritanceChain(std::wstring_view name) const;
        // Starts with the named style. Stops before a missing or repeated background.
        [[nodiscard]] StyleChain backgroundChain(std::wstring_view name) const;
        // Index of the first derived style that excludes the rule, counting from zero.
        [[nodiscard]] static std::optional<std::size_t> ruleExclusionLevel(const StyleChain&,
            std::size_t ruleLevel, const ColorRule&);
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

    const ControlStyle* ThemeStyles::find(const std::wstring_view name) const
    {
        const auto found = std::ranges::find(list, name, &ControlStyle::name);
        return found == list.end() ? nullptr : &*found;
    }

    ControlStyle* ThemeStyles::find(const std::wstring_view name)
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

    std::optional<std::size_t> ThemeStyles::ruleExclusionLevel(const StyleChain& chain,
        const std::size_t ruleLevel, const ColorRule& rule)
    {
        for (std::size_t derivedLevel = 0;
            derivedLevel < ruleLevel && derivedLevel < chain.size(); ++derivedLevel)
        {
            for (const RuleSelector& selector : chain[derivedLevel]->ruleExclusions)
                if (selector.matches(rule))
                    return derivedLevel;
        }
        return std::nullopt;
    }

    // Apply resting rules before state rules. Within each group, start with the root
    // and skip rules excluded by a derived style.
    ColorRules ThemeStyles::resolvedRules(const std::wstring_view name) const
    {
        const StyleChain chain = inheritanceChain(name);
        ColorRules result{};
        for (const bool atRest : { true, false })
        {
            for (std::size_t step = 0ull; step != chain.size(); ++step)
            {
                const std::size_t level = chain.size() - 1ull - step;
                for (const ColorRule& rule : chain[level]->rules)
                {
                    if (rule.atRest() == atRest
                        and !ruleExclusionLevel(chain, level, rule))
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
        const StyleChain chain = inheritanceChain(name);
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
