export module Themes_App.Elements;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Styles;
import ClaFi.Core.AppTheme_Theme;
import ClaFi.StdLib;

namespace Themes_App
{
    using namespace ClaFi;

    export [[nodiscard]] ElementMetricsRule editorMetricsRule(const ElementTable&,
        std::wstring_view name);

    export [[nodiscard]] std::wstring newElementName(const ThemeStyles&,
        const RequiredElements& reserved = {});
    export bool addMissingElements(AppTheme&);
}
