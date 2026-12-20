export module Themes_App.TabsPreview;

import Themes_App.PreviewPageBase;

import ClaFi.Controls.Label;
import ClaFi.Controls.TabbedBox;
import ClaFi.Controls.TabStrip;

import ClaFi.Core.System.Props;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace Themes_App
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;

    // Tabs across the top of a box and down the left of another, each over a page of one line.
    export class TabsPreview : public PreviewPageBase
    {
    public:
        using PreviewPageBase::PreviewPageBase;
    public:
        std::wstring_view previewSubtitle() const override { return k_previewSubtitle; }
    private:
        static constexpr std::wstring_view k_previewSubtitle{
            L"Tabs and their lines, along the top and the left"
        };
        static constexpr Padding k_pagePadding{ 12.0f, 10.0f };

        TabbedBox& m_waters{ add<TabbedBox>(
            TabsOrientation::HorizontalTop
        ) };

        Tab& m_pondTab{ m_waters.addPage<Label>(
            BodyProps{ L"Carp and tench under the lilies.", k_pagePadding }, L"Pond"
        ).tab.select() };
        Tab& m_reefTab{ m_waters.addPage<Label>(
            BodyProps{ L"Clownfish among the anemones.", k_pagePadding }, L"Reef"
        ).tab };
        Tab& m_riverTab{ m_waters.addPage<Label>(
            BodyProps{ L"Trout in the riffles below the weir.", k_pagePadding }, L"River"
        ).tab };

        TabbedBox& m_hours{ add<TabbedBox>(
            TabsOrientation::VerticalLeft
        ) };

        Tab& m_dawnTab{ m_hours.addPage<Label>(
            BodyProps{ L"The pike hunts the margins.", k_pagePadding }, L"Dawn"
        ).tab };
        Tab& m_noonTab{ m_hours.addPage<Label>(
            BodyProps{ L"The carp bask near the surface.", k_pagePadding }, L"Noon"
        ).tab.select() };
        Tab& m_duskTab{ m_hours.addPage<Label>(
            BodyProps{ L"The eels leave the mud.", k_pagePadding }, L"Dusk"
        ).tab };
    };
}
