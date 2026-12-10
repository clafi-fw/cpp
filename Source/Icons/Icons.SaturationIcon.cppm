export module ClaFi.Icons.SaturationIcon;

import ClaFi.Icons.ColorChannelSweep;
import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.AppTheme_Baked;
import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::Icons::SaturationIcon
{
    using namespace ::ClaFi::Graphics;
    namespace Sweep = ::ClaFi::Icons::ColorChannelSweep;

    export void draw(DrawIconEvent&);


    //----------------------------------------------------------------------------


    namespace
    {
        // Lightness is pinned near mid so the two ends differ in the channel the icon is about. It
        // still has to move a little: a fully desaturated gray and a saturated color at one
        // lightness carry different apparent weight, and the drift compensates. The pair flips on a
        // light theme, where the same reading needs the ramp to run the other way.
        constexpr float k_endLightness = 0.7f;
        constexpr float k_startLightness = 0.45f;
    }

    void draw(DrawIconEvent& event)
    {
        // The saturated end follows the theme accent, so the icon reads as part of the theme it is
        // sitting in rather than as a fixed sample. The accent rule names a palette hue; anything
        // that leaves the hue alone falls back to the anchor.
        const BakedColors& bakedColors = event.bakedColors();
        const BakedHue& accent = bakedColors.effect(UiElement::Accent).hue;
        float accentHue = accent.setPull > 0.0f ? accent.hue : bakedColors.anchorHue;

        const float startLightness = std::lerp(k_startLightness, 1.0f - k_startLightness, bakedColors.lightness);
        const float endLightness = std::lerp(k_endLightness, 1.0f - k_endLightness, bakedColors.lightness);

        Sweep::BoundaryColors colors{};

        for (int i = 0; i <= Sweep::k_segmentCount; ++i)
        {
            float saturation = static_cast<float>(i) / Sweep::k_segmentCount;
            const float lightness = startLightness * (1.0f - saturation) + endLightness * saturation;
            // Squared, because saturation reads faster than it climbs: a linear ramp spends most of
            // the sweep looking saturated, and the gray end is what the icon is contrasting against.
            saturation *= saturation;
            // Mixed here rather than taken from textColor(), so the fade has to be applied by
            // hand - the accent hue is the theme's, but this lightness ramp is the icon's own.
            colors[i] = event.applyDisabledFactor(Hsl{ accentHue, saturation, lightness }.toColor());
        }

        Sweep::drawChannelSweep(event.canvas(), event.iconRect(), colors, Sweep::SweepEnds::Stepped);
    }

}
