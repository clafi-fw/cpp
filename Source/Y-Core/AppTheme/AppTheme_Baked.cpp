module ClaFi.Core.AppTheme_Baked;

import ClaFi.Core.AppTheme_Styles;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Colors;
import ClaFi.StdLib;

namespace ClaFi
{
    const BakedColorRule* BakedElementRules::firstRestingRule(const PaintChannel channel) const
    {
        for (const BakedColorRule& rule : rules)
        {
            if (rule.output == channel && rule.atRest())
                return &rule;
        }
        return nullptr;
    }

    namespace
    {
        [[nodiscard]] BakedElementRules bakeStyle(const ThemeStyles& styles,
            const ThemeColors& colors, const std::wstring_view name)
        {
            const ControlStyle* style = styles.find(name);
            if (!style)
            {
                return {};
            }
            return {
                .rules = bake(styles.resolvedRules(name), colors),
                .ownRules = bake(style->rules, colors),
                .seedPigment = style->seedPigment
            };
        }
    }

    void BakedRules::bind(const ElementIndex element, const ThemeStyles& styles,
        const ThemeColors& colors, const std::wstring_view styleName)
    {
        elements.at(element.value) = bakeStyle(styles, colors, styleName);
    }

    BakedRules bake(const ThemeStyles& styles, const ThemeColors& themeColors,
        const ElementTable& elements)
    {
        const AppElementNames elementNames = elements.styleNames();
        BakedRules result{ .table = &elements };
        result.elements.reserve(elementNames.size());
        for (const std::wstring_view name : elementNames)
        {
            result.elements.push_back(name.empty()
                ? BakedElementRules{} : bakeStyle(styles, themeColors, name));
        }
        return result;
    }
}
