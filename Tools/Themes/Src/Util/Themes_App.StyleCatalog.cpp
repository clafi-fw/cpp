module Themes_App.StyleCatalog;

import Themes_App.Consts;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.StdLib;

namespace Themes_App
{
    ElementDeclarations editorElements()
    {
        return {
            .owner = L"Themes",
            .provided = { k_testee, k_bestee },
            .local = { k_stylePreview }
        };
    }

    const StyleCatalog& styleCatalog()
    {
        static const StyleCatalog s_catalog = []() {
            StyleCatalog catalog{};
            const auto add = [&catalog](const std::wstring_view name, ElementDeclarationList declarations) {
                if (catalog.empty() || name == L"Themes")
                {
                    declarations.push_back(editorElements());
                }
                catalog.push_back({ name, ElementTable{ declarations } });
            };
#include "ClaFi.StyleCatalog.h"
            return catalog;
        }();
        return s_catalog;
    }

    ElementMetricsRule catalogMetricsRule(const std::wstring_view name)
    {
        const ElementTable& elements = styleCatalog().front().elements;
        const OptionalElementIndex element = elements.findStyle(name);
        return element ? elements.metricsRule(*element) : ElementMetricsRule::Standard;
    }
}
