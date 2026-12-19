module Themes_App.FloorSlider;

import Themes_App.RuleSlider;
import ClaFi.Controls.Slider;

import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace Themes_App
{
    using namespace ClaFi;

    void FloorSlider::setBase(const Hsl base)
    {
        m_base = base;
        invalidate();
    }

    void FloorSlider::paintSlot(PaintEvent& event, const FloatRect& slotRect, SlotSpan span)
    {
        paintRamp(event, slotRect, span, [this](const float position) {
            return sampleAt(position, m_base);
        });
    }

    // The thumb carries the color under it, so its hole reads as the slot showing through.
    Color FloorSlider::thumbColor(PaintEvent&, FloatPoint&)
    {
        return sampleAt(relativePosition(), m_base);
    }

    // Every floor is spelled in the same four cells, so the text measured is the text shown.
    void FloorSlider::writeValueTooltip(Text& text, EventPhase) const
    {
        text << StyledText{ TextStyles::Code, std::format(L"{:.2f}", position()) };
    }

    Color FloorSlider::sampleAt(float position, const Hsl& base) const
    {
        const float lightness = lightnessOf(0.0f, k_darkLightness, position * maxPosition());
        return base.withLightness(lightness).toColor();
    }
}
