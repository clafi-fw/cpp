export module ClaFi.Icons.ResetIcon;

import ClaFi.Icons.RestartIcon;

import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::Icons::ResetIcon
{
    using namespace ::ClaFi::Graphics;

    export void draw(DrawIconEvent& event)
    {
        const FloatRect& iconRect = event.iconRect();

        float size = iconRect.shortSide();
        const float strokeWidth = event.scaledStrokeWidth(Thickness::Thin);
        size -= strokeWidth;

        // Reset is the restart ring run back the other way, so this icon reflects that ring across
        // the vertical center of its own square. The reflection is the right operand: a point
        // meets that one first, and the placement second.
        const Matrix3x2 mirror = Matrix3x2::Translation(size, 0.0f)
            * Matrix3x2::Scale(-1.0f, 1.0f);
        const Matrix3x2 transform = Matrix3x2::Translation(iconRect.topLeft() + FloatPoint{ strokeWidth * 0.5f }) * mirror;
        Canvas& canvas = event.canvas();
        PixelPath path;

        RestartIcon::buildRingPath(path, size);
        canvas.drawPath(path, { PathDrawLayer::Stroke(event.textRgb(InkGrade::Strong), strokeWidth) }, &transform);

        path.clear();
        RestartIcon::buildHeadPath(path, size);
        canvas.drawPath(path, { PathDrawLayer::Stroke(event.accentRgb(InkGrade::Strongest), strokeWidth) }, &transform);
    }
}
