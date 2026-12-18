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
    AppTheme themeSubset(const AppTheme& theme, const AppElementNames names)
    {
        std::unordered_set<std::wstring_view> selected{};
        std::vector<std::wstring_view> pending{ names.begin(), names.end() };
        while (!pending.empty())
        {
            const std::wstring_view name = pending.back();
            pending.pop_back();
            if (name.empty() || !selected.insert(name).second)
            {
                continue;
            }
            if (const ControlStyle* style = theme.styles.of(name))
            {
                pending.push_back(style->base);
                pending.push_back(style->standsOn);
            }
        }

        AppTheme result{ .colors = theme.colors };
        for (const ControlStyle& style : theme.styles.list)
        {
            if (selected.erase(style.name))
            {
                result.styles.list.push_back(style);
            }
        }
        return result;
    }

    BakedColors bake(const AppTheme& theme, ColorMode mode, const ElementTable& elements)
    {
        BakedColors result{};
        result.lightness = lightnessOf(mode);
        result.anchorHue = theme.colors.anchorHue;
        result.darkModeFloor = theme.colors.darkModeFloor;

        result.accent = bake(theme.colors.accent, theme.colors);
        result.spot = bake(theme.colors.spot, theme.colors);

        for (std::size_t pigment = 0ull; pigment != k_pigmentsCount; ++pigment)
        {
            result.pigmentHues[pigment] = theme.colors.harmony()
                .pigmentColor(static_cast<Pigment>(pigment)).hsl().hue;
        }
        result.rules = bake(theme.styles, theme.colors, elements);
        return result;
    }

    ControlMetrics resolveControlMetrics(const ThemeStyles& styles, const std::wstring_view style,
        const ElementMetricsRule rule, MetricSources* sources)
    {
        ControlMetrics metrics = styles.resolvedMetrics(style, sources);
        switch (rule)
        {
            case ElementMetricsRule::FixedSquare:
                metrics.minSize.y = metrics.minSize.x;
                metrics.maxSize = MaxSize{ metrics.minSize };
                if (sources)
                {
                    (*sources)[MetricsField::MinSize].adjusted = true;
                    (*sources)[MetricsField::MaxSize] = (*sources)[MetricsField::MinSize];
                }
                break;
            case ElementMetricsRule::SquareMinimum:
                metrics.minSize.y = metrics.minSize.x;
                if (sources)
                    (*sources)[MetricsField::MinSize].adjusted = true;
                break;
            case ElementMetricsRule::TooltipPadding:
            {
                const ControlStyle* tooltip = styles.of(style);
                if (!tooltip || !tooltip->metrics.padding)
                {
                    metrics.padding = ThemeMetrics::TooltipPadding;
                    if (sources)
                        (*sources)[MetricsField::Padding] = { .adjusted = true };
                }
                break;
            }
            case ElementMetricsRule::Standard:
                break;
        }
        return metrics;
    }

    StyleMetrics resolveStyleMetrics(const AppTheme& theme, const ElementTable& elements)
    {
        const AppElementNames names = elements.styleNames();
        StyleMetrics result{ .table = &elements };
        result.elements.reserve(names.size());
        for (std::size_t i = 0ull; i != names.size(); ++i)
        {
            ControlMetrics& metrics = result.elements.emplace_back();
            if (!names[i].empty())
            {
                metrics = resolveControlMetrics(theme.styles, names[i],
                    elements.metricsRule(ElementIndex{ i }));
            }
        }
        return result;
    }

    namespace
    {
        // A style's resolved rules at rest on one channel. True where one of them names a hue.
        bool applyRestingRules(Hsl& color, const AppTheme& theme, const ColorRules& rules,
            const PaintChannel channel, const ColorMode mode)
        {
            bool namesHue = false;
            for (const ColorRule& rule : rules)
            {
                if (!rule.atRest() || rule.output != channel)
                {
                    continue;
                }
                rule.effect.applyTo(color, 1.0f, theme.colors, mode);
                if (rule.effect.hue.operation() != ColorRuleHueOp::NoChange)
                {
                    namesHue = true;
                }
            }
            return namesHue;
        }

        [[nodiscard]] Hsl bareInk(const AppTheme& theme, const ColorMode mode)
        {
            return {
                theme.colors.rootSurface(mode).hue,
                0.0f,
                mode == ColorMode::Dark ? 1.0f : 0.0f
            };
        }
    }

    RestingColors restingColors(const AppTheme& theme, const std::wstring_view style, const ColorMode mode)
    {
        StyleChain backgrounds{};
        for (const ControlStyle* layer = theme.styles.of(style); layer;
            layer = theme.styles.of(layer->standsOn))
        {
            if (std::ranges::find(backgrounds, layer) != backgrounds.end())
            {
                break;
            }
            backgrounds.push_back(layer);
        }

        RestingColors result = {
            .surface = theme.colors.rootSurface(mode),
            .ink = bareInk(theme, mode)
        };
        for (const ControlStyle* layer : backgrounds | std::views::reverse)
        {
            if (layer->seed)
            {
                result.surface.hue = theme.colors.harmony().pigmentColor(*layer->seed).hsl().hue;
            }
            const ColorRules rules = theme.styles.resolvedRules(layer->name);
            applyRestingRules(result.surface, theme, rules, PaintChannel::Surface, mode);
            // Each surface lends the ink its hue until a text rule names one.
            if (!result.inkHueNamed)
            {
                result.ink.hue = result.surface.hue;
            }
            if (applyRestingRules(result.ink, theme, rules, PaintChannel::Text, mode))
            {
                result.inkHueNamed = true;
            }
        }
        return result;
    }

    Hsl restingSurface(const AppTheme& theme, const std::wstring_view style, const ColorMode mode)
    {
        return restingColors(theme, style, mode).surface;
    }

    Hsl restingInk(const AppTheme& theme, const std::wstring_view style, const ColorMode mode)
    {
        return restingColors(theme, style, mode).ink;
    }

    Hsl restingStroke(const AppTheme& theme, const std::wstring_view style, const ColorMode mode)
    {
        Hsl result = restingSurface(theme, style, mode);
        applyRestingRules(result, theme, theme.styles.resolvedRules(style), PaintChannel::Stroke, mode);
        return result;
    }
}
