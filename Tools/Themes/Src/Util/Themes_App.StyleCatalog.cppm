export module Themes_App.StyleCatalog;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.StdLib;

namespace Themes_App
{
    using namespace ClaFi;

    export struct StyleSelection
    {
        std::wstring_view name;
        ElementTable elements;
    };

    export using StyleCatalog = std::vector<StyleSelection>;

    export [[nodiscard]] ElementDeclarations editorElements();
    export [[nodiscard]] const StyleCatalog& styleCatalog();
    export [[nodiscard]] ElementMetricsRule catalogMetricsRule(std::wstring_view name);
}
