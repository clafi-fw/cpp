module ClaFi.Application.ThemesManager_Elements;

import ClaFi.Core.AppTheme_Baked;
import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.AppTheme_Palette;
import ClaFi.Core.AppTheme_Styles;
import ClaFi.Core.AppTheme_Theme;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi
{
    namespace
    {
        void settle(const UiElement element, ControlMetrics& metrics)
        {
            switch (element)
            {
                case UiElement::SelectionIndicator:
                case UiElement::HoverIndicator:
                    metrics.minSize.y = metrics.minSize.x;
                    metrics.maxSize = MaxSize{ metrics.minSize };
                    break;
                case UiElement::ScrollButton:
                    metrics.minSize.y = metrics.minSize.x;
                    break;
                default:
                    break;
            }
        }
    }

    BakedColors bake(const AppTheme& theme, ColorMode mode, const ElementTable& elements)
    {
        BakedColors result{};
        result.lightness = lightnessOf(mode);
        result.anchorHue = theme.colors.anchorHue;
        result.darkModeFloor = theme.colors.darkModeFloor;

        for (std::size_t i = 0; i < k_uiElements.size(); ++i)
        {
            const UiElementDescriptor& descriptor = k_uiElements[i];
            if (descriptor.effect != nullptr)
            {
                result.effects[i] = bake(theme.colors.*descriptor.effect, theme.colors);
            }
        }

        for (std::size_t pigment = 0ull; pigment != k_pigmentsCount; ++pigment)
        {
            result.pigmentHues[pigment] = theme.colors.harmony()
                .pigmentColor(static_cast<Pigment>(pigment)).hsl().hue;
        }
        result.rules = bake(theme.styles, theme.colors, elements.styleNames());
        return result;
    }

    StyleMetrics resolveStyleMetrics(const AppTheme& theme, const ElementTable& elements)
    {
        const AppElementNames names = elements.styleNames();
        StyleMetrics result{};
        result.elements.reserve(names.size());
        for (std::size_t i = 0ull; i != names.size(); ++i)
        {
            ControlMetrics& metrics = result.elements.emplace_back();
            if (!names[i].empty())
            {
                metrics = theme.styles.resolvedMetrics(names[i]);
                settle(static_cast<UiElement>(i), metrics);
            }
        }
        return result;
    }
}
