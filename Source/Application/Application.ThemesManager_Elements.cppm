export module ClaFi.Application.ThemesManager_Elements;

import ClaFi.Core.AppTheme_Baked;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.AppTheme_Styles;
import ClaFi.Core.AppTheme_Theme;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi
{
    export [[nodiscard]] ElementTable applicationElements(ElementDeclarationList declarations = {});
    // Copies the palette and the named styles with their bases and backgrounds. See Application
    export [[nodiscard]] AppTheme themeSubset(const AppTheme&, AppElementNames names);
    export [[nodiscard]] BakedColors bake(const AppTheme&, ColorMode, const ElementTable&);
    export [[nodiscard]] ControlMetrics resolveControlMetrics(const ThemeStyles&,
        std::wstring_view style, ElementMetricsRule, MetricSources* sources = nullptr);
    export [[nodiscard]] StyleMetrics resolveStyleMetrics(const AppTheme&, const ElementTable&);

    // The surface and ink a child inherits, including whether the ink already has its own hue.
    export struct RestingColors
    {
        Hsl surface{};
        Hsl ink{};
        bool inkHueNamed{};
    };

    export [[nodiscard]] RestingColors restingColors(const AppTheme&, std::wstring_view style, ColorMode);
    // A style's surface at rest, walked down from the bare color of the mode along standsOn.
    export [[nodiscard]] Hsl restingSurface(const AppTheme&, std::wstring_view style, ColorMode);
    // The ink a style's text starts from, walked down the same nesting through text rules.
    export [[nodiscard]] Hsl restingInk(const AppTheme&, std::wstring_view style, ColorMode);
    // A style's stroke at rest, which starts at its resting surface.
    export [[nodiscard]] Hsl restingStroke(const AppTheme&, std::wstring_view style, ColorMode);
}
