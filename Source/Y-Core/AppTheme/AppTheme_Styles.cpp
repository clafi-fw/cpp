module ClaFi.Core.AppTheme_Styles;

import ClaFi.StdLib;

namespace ClaFi
{
    namespace
    {
        template<typename Next>
        [[nodiscard]] StyleChain walkStyles(const ControlStyle* style, Next next)
        {
            StyleChain result;
            while (style && std::ranges::find(result, style) == result.end())
            {
                result.push_back(style);
                style = next(*style);
            }
            return result;
        }
    }

    StyleChain ThemeStyles::chainOf(const std::wstring_view name) const
    {
        return walkStyles(of(name), [this](const ControlStyle& style) {
            return style.base.empty() ? nullptr : of(style.base);
        });
    }

    StyleChain ThemeStyles::backgroundChainOf(const std::wstring_view name) const
    {
        return walkStyles(of(name), [this](const ControlStyle& style) {
            return of(style.standsOn);
        });
    }
}
