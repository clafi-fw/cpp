module Themes_App.Elements;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Styles;
import ClaFi.Core.AppTheme_Theme;
import ClaFi.StdLib;

namespace Themes_App
{
    ElementMetricsRule editorMetricsRule(const ElementTable& elements, const std::wstring_view name)
    {
        const OptionalElementIndex element = elements.findStyle(name);
        return element ? elements.metricsRule(*element) : ElementMetricsRule::Standard;
    }

    std::wstring newElementName(const ThemeStyles& styles, const RequiredElements& reserved)
    {
        constexpr std::wstring_view k_baseName{ L"New element" };
        std::wstring name{ k_baseName };
        std::size_t next = 2ull;
        while (styles.find(name) || std::ranges::find(reserved, name) != reserved.end())
        {
            name = std::format(L"{} {}", k_baseName, next++);
        }
        return name;
    }

    bool addMissingElements(AppTheme& theme)
    {
        ThemeStyles& styles = theme.styles;
        const std::size_t count = styles.list.size();
        for (const std::wstring& name : theme.properties.requiredElements)
        {
            if (!name.empty() && !styles.find(name))
            {
                styles.list.push_back(ControlStyle{ .name = name });
            }
        }
        return styles.list.size() != count;
    }
}
