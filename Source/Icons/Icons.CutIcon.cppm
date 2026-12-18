export module ClaFi.Icons.CutIcon;

import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Icons.RowIcons;
import ClaFi.StdLib;

namespace ClaFi::Icons::CutIcon
{
    using namespace ::ClaFi::Graphics;

    export void draw(DrawIconEvent& event)
    {
        const FloatRect& iconRect = event.iconRect();

        float size = std::min(iconRect.width(), iconRect.height());
        const float strokeWidth = event.scaledStrokeWidth(Thickness::Thin);
        size -= strokeWidth;

        const Matrix3x2 transform = Matrix3x2::Translation(iconRect.topLeft() + FloatPoint{ strokeWidth * 0.5f });
        Canvas& canvas = event.canvas();
        PixelPath path;

        // A strong gray holds the object, the accent marks what names the command. Here that is
        // the blades: the handles are what any pair of scissors has, the crossing edges are the cut.
        const Color bodyColor = event.textRgb(InkGrade::Strong);
        const Color accentColor = event.accentRgb(InkGrade::Strongest);

        // The handles. The radius and the blade ends agree: each end sits on the ring it meets.
        RowIcons::addCircle(path, { size * 0.33f, size * 0.85f }, size * 0.15f);
        RowIcons::addCircle(path, { size * 0.67f, size * 0.85f }, size * 0.15f);
        canvas.drawPath(path, { PathDrawLayer::Stroke(bodyColor, strokeWidth) }, &transform);

        // The two blades. Each runs from a tip at the top into the ring diagonally opposite it,
        // so they cross on the icon's center line at 0.46 of its height.
        path.clear();
        path.moveTo(size * 0.28f, size * 0.02f);
        path.lineTo(size * 0.62f, size * 0.70f);
        path.moveTo(size * 0.72f, size * 0.02f);
        path.lineTo(size * 0.38f, size * 0.70f);
        canvas.drawPath(path, { PathDrawLayer::Stroke(accentColor, strokeWidth) }, &transform);
    }

}
