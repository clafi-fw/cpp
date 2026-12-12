module ClaFi.Core.AppTheme_Baked;

import ClaFi.Core.AppTheme_Styles;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Colors;
import ClaFi.StdLib;

namespace ClaFi
{
    namespace
    {
        [[nodiscard]] BakedElementRules bakeStyle(const ThemeStyles& styles,
            const ThemeColors& colors, const std::wstring_view name)
        {
            const ControlStyle* style = styles.of(name);
            if (!style)
            {
                return {};
            }
            return {
                .rules = bake(styles.resolvedRules(name), colors),
                .ownRules = bake(style->rules, colors),
                .seed = style->seed
            };
        }
    }

    void BakedRules::bind(const UiElement element, const ThemeStyles& styles,
        const ThemeColors& colors, const std::wstring_view styleName)
    {
        elements.at(static_cast<std::size_t>(element)) = bakeStyle(styles, colors, styleName);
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
