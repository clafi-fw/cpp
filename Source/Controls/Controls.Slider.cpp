module ClaFi.Controls.Slider;

import ClaFi.Icons.Magnifier;
import ClaFi.Icons.PlusMark;
import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.Foundation;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;

namespace ClaFi::Controls
{
    void Slider::paintButtonMark(PaintEvent& event, const float size,
        const ScrollDirection scrollDirection)
    {
        if (m_buttonMark == SliderButtonMark::PlusMinus)
        {
            // A ring the size of the glass, with the sign inside it.
            const Color ink = event.textRgb(InkGrade::Strong);
            const float stroke = event.scaledStrokeWidth(Thickness::Thin);
            event.canvas().drawCircle(event.center(), size, ink, stroke);
            Icons::PlusMark sign{
                .canvas = event.canvas(),
                .center = event.center(),
                .size = size * 1.32f,
                .lineWidth = stroke,
                .color = ink
            };
            sign.drawPlusOrMinus(scrollDirection == ScrollDirection::ToEnd);
            return;
        }

        const FloatRect bounds = Icons::Magnifier::rectForLensRadius(event.center(), size);
        DrawIconEvent iconEvent = event.iconEvent(bounds);
        const auto lens = scrollDirection == ScrollDirection::ToEnd
            ? Icons::Magnifier::Lens::Plus : Icons::Magnifier::Lens::Minus;
        const auto handle = m_magnifierHandlesVisible
            ? Icons::Magnifier::Handle::Yes : Icons::Magnifier::Handle::No;
        Icons::Magnifier::draw(iconEvent, lens, handle);
    }
}
