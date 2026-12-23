module ClaFi.Core.Graphics.Cpu_Painter_RoundedRect;

import ClaFi.Core.Graphics.Cpu_Painter_Circle;
import ClaFi.Core.Graphics.Cpu_Painter_Rect;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::Graphics::Cpu
{
    // Where each corner's arc meets the two edges it joins, snapped to whole pixels - floor on the
    // near edge, ceil on the far one - so the bodies between the joints meet on exact integer
    // lines while the outer fractional edges stay where the bounds put them. A square corner has
    // no arc, so its joint is the corner point itself.
    struct CornerJoints
    {
        CornerRadii radii{};
        FloatPoint topLeft{};
        FloatPoint topRight{};
        FloatPoint bottomRight{};
        FloatPoint bottomLeft{};
    };

    static FloatPoint cornerJoint(const FloatPoint edge, float& radius, const Corner corner)
    {
        const bool left = corner == Corner::TopLeft || corner == Corner::BottomLeft;
        const bool top = corner == Corner::TopLeft || corner == Corner::TopRight;
        const float x = left ? std::floor(edge.x + radius) : std::ceil(edge.x - radius);
        const float y = top ? std::floor(edge.y + radius) : std::ceil(edge.y - radius);
        // A subpixel arc can lose either span when snapped. Keep both bands inside the bounds.
        if ((left ? x <= edge.x : x >= edge.x) || (top ? y <= edge.y : y >= edge.y))
        {
            radius = 0.0f;
            return edge;
        }
        return { x, y };
    }

    // No corner reaches past the middle of the shorter side, so two corners on one edge never
    // cross.
    static CornerJoints cornerJoints(const RoundedRectangleParts& parts)
    {
        const FloatRect& bounds = parts.bounds;
        const float cap = bounds.shortSide() / 2.0f;
        CornerJoints result;
        result.radii = parts.radii;
        result.radii.clamp(0.0f, cap);

        result.topLeft = cornerJoint(bounds.topLeft(), result.radii.topLeft, Corner::TopLeft);
        result.topRight = cornerJoint(bounds.topRight(), result.radii.topRight, Corner::TopRight);
        result.bottomRight = cornerJoint(bounds.bottomRight(), result.radii.bottomRight, Corner::BottomRight);
        result.bottomLeft = cornerJoint(bounds.bottomLeft(), result.radii.bottomLeft, Corner::BottomLeft);
        return result;
    }

    // The arc's radius is the mean of the joint's two distances from the edges, which keeps the
    // outer fractional edges in place.
    static void rasterizeCorner(CirclePainter& painter, Corner corner, FloatPoint joint, float reachX, float reachY, const Matrix3x2* brushTransform)
    {
        painter.setPivot(joint);
        painter.setRadius((reachX + reachY) * 0.5f);
        painter.initBoundary(corner);
        painter.rasterize(brushTransform);
    }

    void RoundedRectPainter::fillPartial(const RoundedRectangleParts& parts, const Brush& brush, const Matrix3x2* brushTransform)
    {
        if (parts.bounds.empty())
        {
            return;
        }

        RectPainter rectPainter{ m_pixelView };
        if (parts.radii.isSquare())
        {
            rectPainter.fill(parts.bounds, brush, brushTransform);
            return;
        }

        const float left = parts.bounds.left;
        const float top = parts.bounds.top;
        const float right = parts.bounds.right;
        const float bottom = parts.bounds.bottom;
        const CornerJoints joints = cornerJoints(parts);

        auto fill = [&](const FloatRect& rect) {
            if (!rect.empty())
                rectPainter.fill(rect, brush, brushTransform);
        };

        // The bodies: a band across the middle, one between the two corners of the top edge and
        // one of the bottom edge, and under the shorter corner of an edge the strip its neighbor
        // stands taller by.
        const float topBand = std::max(joints.topLeft.y, joints.topRight.y);
        const float bottomBand = std::min(joints.bottomRight.y, joints.bottomLeft.y);
        fill({ left, topBand, right, bottomBand });
        fill({ joints.topLeft.x, top, joints.topRight.x, topBand });
        fill({ joints.bottomLeft.x, bottomBand, joints.bottomRight.x, bottom });
        fill({ left, joints.topLeft.y, joints.topLeft.x, topBand });
        fill({ joints.topRight.x, joints.topRight.y, right, topBand });
        fill({ left, bottomBand, joints.bottomLeft.x, joints.bottomLeft.y });
        fill({ joints.bottomRight.x, bottomBand, right, joints.bottomRight.y });

        CirclePainter circlePainter{ m_pixelView };
        circlePainter.setBackgroundColor(brush);

        if (joints.radii.topLeft > 0.0f)
            rasterizeCorner(circlePainter, Corner::TopLeft, joints.topLeft, joints.topLeft.x - left, joints.topLeft.y - top, brushTransform);
        if (joints.radii.topRight > 0.0f)
            rasterizeCorner(circlePainter, Corner::TopRight, joints.topRight, right - joints.topRight.x, joints.topRight.y - top, brushTransform);
        if (joints.radii.bottomRight > 0.0f)
            rasterizeCorner(circlePainter, Corner::BottomRight, joints.bottomRight, right - joints.bottomRight.x, bottom - joints.bottomRight.y, brushTransform);
        if (joints.radii.bottomLeft > 0.0f)
            rasterizeCorner(circlePainter, Corner::BottomLeft, joints.bottomLeft, joints.bottomLeft.x - left, bottom - joints.bottomLeft.y, brushTransform);
    }

    void RoundedRectPainter::drawPartial(const RoundedRectangleParts& parts, const Brush& brush, float borderWidth, const Matrix3x2* brushTransform)
    {
        if (borderWidth <= 0.0f || parts.bounds.empty())
        {
            return;
        }

        RectPainter rectPainter{ m_pixelView };
        if (parts.radii.isSquare() && parts.sides == RectSides::All())
        {
            rectPainter.stroke(parts.bounds, brush, borderWidth, brushTransform);
            return;
        }

        const float left = parts.bounds.left;
        const float top = parts.bounds.top;
        const float right = parts.bounds.right;
        const float bottom = parts.bounds.bottom;
        const CornerJoints joints = cornerJoints(parts);
        const bool roundTopLeft = joints.radii.topLeft > 0.0f;
        const bool roundTopRight = joints.radii.topRight > 0.0f;
        const bool roundBottomRight = joints.radii.bottomRight > 0.0f;
        const bool roundBottomLeft = joints.radii.bottomLeft > 0.0f;

        CirclePainter circlePainter{ m_pixelView };
        circlePainter.setBorderColor(brush);
        circlePainter.setBorderWidth(borderWidth);

        // Butt joint layout mapping. A square corner runs its two sides to the outer edge; a round
        // one stops them at the joint so the arc can close the gap. A square corner's joint is the
        // corner point, so a horizontal side runs between the joints either way.
        //
        // At a square corner the horizontal side owns the square the two sides share, so a
        // vertical one steps clear of it - but only where that horizontal side is drawn. Where it
        // is not, the vertical side runs to the outer edge itself: the corner square is then the
        // butt joint against whatever shape shares this edge, and a side stopping short of it
        // leaves a notch one border wide in the line the two shapes form together.
        const float verticalStart = parts.sides.top ? top + borderWidth : top;
        const float verticalEnd = parts.sides.bottom ? bottom - borderWidth : bottom;

        const float rightStart = roundTopRight ? joints.topRight.y : verticalStart;
        const float rightEnd = roundBottomRight ? joints.bottomRight.y : verticalEnd;

        const float leftStart = roundTopLeft ? joints.topLeft.y : verticalStart;
        const float leftEnd = roundBottomLeft ? joints.bottomLeft.y : verticalEnd;

        if (parts.sides.top && joints.topLeft.x < joints.topRight.x)
        {
            rectPainter.fill({ joints.topLeft.x, top, joints.topRight.x, top + borderWidth }, brush, brushTransform);
        }

        if (parts.sides.right && rightStart < rightEnd)
        {
            rectPainter.fill({ right - borderWidth, rightStart, right, rightEnd }, brush, brushTransform);
        }

        if (parts.sides.bottom && joints.bottomLeft.x < joints.bottomRight.x)
        {
            rectPainter.fill({ joints.bottomLeft.x, bottom - borderWidth, joints.bottomRight.x, bottom }, brush, brushTransform);
        }

        if (parts.sides.left && leftStart < leftEnd)
        {
            rectPainter.fill({ left, leftStart, left + borderWidth, leftEnd }, brush, brushTransform);
        }

        // A corner arc is drawn only when at least one of the two sides it joins is present.

        if (roundTopLeft && (parts.sides.top || parts.sides.left))
            rasterizeCorner(circlePainter, Corner::TopLeft, joints.topLeft, joints.topLeft.x - left, joints.topLeft.y - top, brushTransform);

        if (roundTopRight && (parts.sides.top || parts.sides.right))
            rasterizeCorner(circlePainter, Corner::TopRight, joints.topRight, right - joints.topRight.x, joints.topRight.y - top, brushTransform);

        if (roundBottomRight && (parts.sides.right || parts.sides.bottom))
            rasterizeCorner(circlePainter, Corner::BottomRight, joints.bottomRight, right - joints.bottomRight.x, bottom - joints.bottomRight.y, brushTransform);

        if (roundBottomLeft && (parts.sides.bottom || parts.sides.left))
            rasterizeCorner(circlePainter, Corner::BottomLeft, joints.bottomLeft, joints.bottomLeft.x - left, bottom - joints.bottomLeft.y, brushTransform);
    }
}
