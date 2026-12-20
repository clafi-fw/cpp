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

    StyleChain ThemeStyles::inheritanceChain(const std::wstring_view name) const
    {
        return walkStyles(find(name), [this](const ControlStyle& style) {
            return style.baseStyle.empty() ? nullptr : find(style.baseStyle);
        });
    }

    StyleChain ThemeStyles::backgroundChain(const std::wstring_view name) const
    {
        return walkStyles(find(name), [this](const ControlStyle& style) {
            return find(style.backgroundStyle);
        });
    }
}
