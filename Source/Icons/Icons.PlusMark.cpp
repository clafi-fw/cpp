module ClaFi.Icons.PlusMark;

import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.System.UiTypes;

namespace ClaFi::Icons
{
    void PlusMark::drawPlusOrMinus(const bool plus)
    {
        const float reach = (size - lineWidth) * 0.5f;
        canvas.drawLine({ center.x - reach, center.y }, { center.x + reach, center.y }, color, lineWidth);
        if (plus)
            canvas.drawLine({ center.x, center.y - reach }, { center.x, center.y + reach }, color, lineWidth);
    }

    void PlusMark::draw(DrawIconEvent& event)
    {
        drawWithInk(event, InkGrade::Strongest);
    }

    void PlusMark::drawWithInk(DrawIconEvent& event, const InkGrade inkGrade)
    {
        PlusMark mark = {
            .canvas = event.canvas(),
            .center = event.iconCenter(),
            .size = event.iconWidth(),
            .lineWidth = event.scaledStrokeWidth(Thickness::Thin),
            .color = event.textRgb(inkGrade)
        };
        mark.drawPlusOrMinus(true);
    }
}
