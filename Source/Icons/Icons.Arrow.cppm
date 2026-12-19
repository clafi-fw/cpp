export module ClaFi.Icons.Arrow;

import ClaFi.Icons.Geometry;
import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

namespace ClaFi::Icons
{
    // Undo and Restart share the two strokes. Redo and Reset reflect them together.
    export template<bool Mirrored, typename Shaft, typename Head, typename... Shape>
    void drawCurvedArrow(DrawIconEvent& event, Shaft shaft, Head head, const Shape&... shape)
    {
        const FloatRect& iconRect = event.iconRect();
        const float width = event.scaledStrokeWidth(Thickness::Thin);
        const float size = iconRect.shortSide() - width;
        Graphics::Matrix3x2 transform = strokeTransform(iconRect, width);
        if constexpr (Mirrored)
        {
            transform = transform * Graphics::Matrix3x2::Translation(size, 0.0f)
                * Graphics::Matrix3x2::Scale(-1.0f, 1.0f);
        }

        Graphics::Canvas& canvas = event.canvas();
        Graphics::PixelPath path;
        shaft(path, size, shape...);
        canvas.drawPath(path, {
            Graphics::PathDrawLayer::Stroke(event.textRgb(InkGrade::Strong), width)
        }, &transform);

        path.clear();
        head(path, size, shape...);
        canvas.drawPath(path, {
            Graphics::PathDrawLayer::Stroke(event.accentRgb(InkGrade::Strongest), width)
        }, &transform);
    }
}
