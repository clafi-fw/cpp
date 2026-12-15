export module ClaFi.Icons.PropertiesIcon;

import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::Icons::PropertiesIcon
{
    using namespace ::ClaFi::Graphics;

    // A folded sheet with a check mark. See Icons#propertiesicon
    export void draw(DrawIconEvent&);


    //-------------------------------------------------------------------------


    void draw(DrawIconEvent& event)
    {
        const FloatRect& rect = event.iconRect();
        const float stroke = event.scaledStrokeWidth(Thickness::Thin);
        const float size = std::min(rect.width(), rect.height()) - stroke;
        const Matrix3x2 transform = Matrix3x2::Translation(rect.centerRect(size).topLeft());
        Canvas& canvas = event.canvas();

        PixelPath sheet;
        sheet.moveTo(size * 0.12f, size * 0.02f);
        sheet.lineTo(size * 0.59f, size * 0.02f);
        sheet.lineTo(size * 0.86f, size * 0.29f);
        sheet.lineTo(size * 0.86f, size * 0.98f);
        sheet.lineTo(size * 0.12f, size * 0.98f);
        sheet.close();
        sheet.moveTo(size * 0.59f, size * 0.02f);
        sheet.lineTo(size * 0.59f, size * 0.29f);
        sheet.lineTo(size * 0.86f, size * 0.29f);
        canvas.drawPath(sheet, { PathDrawLayer::Stroke(event.textRgb(InkGrade::Strong), stroke) },
            &transform);

        PixelPath check;
        check.moveTo(size * 0.31f, size * 0.59f);
        check.lineTo(size * 0.47f, size * 0.75f);
        check.lineTo(size * 0.96f, size * 0.36f);
        canvas.drawPath(check, { PathDrawLayer::Stroke(event.surfaceRgb(), stroke * 3.5f) },
            &transform);
        canvas.drawPath(check, { PathDrawLayer::Stroke(event.accentRgb(InkGrade::Strongest), stroke * 1.9f) },
            &transform);
    }
}
