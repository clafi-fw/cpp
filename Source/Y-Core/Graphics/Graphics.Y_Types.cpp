module ClaFi.Core.Graphics.Types;

import :PixelView;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::Graphics
{
    IntSize roundedRenderSize(const FloatSize size)
    {
        return IntSize{ 1 }.componentMax(size.rounded());
    }

    RoundedRectangleParts ShadowParams::silhouette(RoundedRectangleParts parts) const
    {
        parts.bounds.offset(offset);
        parts.bounds.inflate(spread);
        parts.radii.spread(spread);
        return parts;
    }

    // ========================================================================
    // Implementation: arcs
    // ========================================================================

    static constexpr float k_radiansPerDegree = radiansOf(1.0f);
    static constexpr float k_quarterTurn = std::numbers::pi_v<float> * 0.5f;

    std::optional<ArcEllipse> arcEllipse(FloatPoint start, const PathCommand& arc)
    {
        return arcEllipse(start, arc.p1, arc.p2, arc.p3.x, arc.arcSize, arc.arcSweep);
    }

    // In double: near radii that just span the ends, float rounding moves the center visibly.
    std::optional<ArcEllipse> arcEllipse(FloatPoint start, FloatPoint end,
        FloatPoint radii, float rotation, ArcSize arcSize, ArcSweep arcSweep)
    {
        double radiusX = std::abs(static_cast<double>(radii.x));
        double radiusY = std::abs(static_cast<double>(radii.y));
        if (start == end || radiusX == 0.0 || radiusY == 0.0)
            return std::nullopt;

        const double angle = static_cast<double>(rotation) * std::numbers::pi / 180.0;
        const double cosAngle = std::cos(angle);
        const double sinAngle = std::sin(angle);

        // Half the chord from end to start, in the ellipse's own axes.
        const double chordX = (static_cast<double>(start.x) - end.x) * 0.5;
        const double chordY = (static_cast<double>(start.y) - end.y) * 0.5;
        const double x = cosAngle * chordX + sinAngle * chordY;
        const double y = cosAngle * chordY - sinAngle * chordX;

        const double reach = (x * x) / (radiusX * radiusX) + (y * y) / (radiusY * radiusY);
        if (reach > 1.0)
        {
            const double growth = std::sqrt(reach);
            radiusX *= growth;
            radiusY *= growth;
        }

        const double squaredX = radiusX * radiusX;
        const double squaredY = radiusY * radiusY;
        const double across = squaredX * y * y + squaredY * x * x;
        double offset = std::sqrt((std::max)(0.0, (squaredX * squaredY - across) / across));
        if ((arcSize == ArcSize::Large) == (arcSweep == ArcSweep::Clockwise))
            offset = -offset;
        const double centerX = offset * radiusX * y / radiusY;
        const double centerY = -offset * radiusY * x / radiusX;

        const double startAngle = std::atan2((y - centerY) / radiusY, (x - centerX) / radiusX);
        const double endAngle = std::atan2((-y - centerY) / radiusY, (-x - centerX) / radiusX);
        double sweepAngle = endAngle - startAngle;
        if (arcSweep == ArcSweep::Clockwise && sweepAngle < 0.0)
            sweepAngle += 2.0 * std::numbers::pi;
        else if (arcSweep == ArcSweep::CounterClockwise && sweepAngle > 0.0)
            sweepAngle -= 2.0 * std::numbers::pi;

        return ArcEllipse{
            .center = {
                static_cast<float>(cosAngle * centerX - sinAngle * centerY + (static_cast<double>(start.x) + end.x) * 0.5),
                static_cast<float>(sinAngle * centerX + cosAngle * centerY + (static_cast<double>(start.y) + end.y) * 0.5),
            },
            .radii = { static_cast<float>(radiusX), static_cast<float>(radiusY) },
            .rotation = static_cast<float>(angle),
            .startAngle = static_cast<float>(startAngle),
            .sweepAngle = static_cast<float>(sweepAngle),
        };
    }

    ArcCubics arcCubics(const ArcEllipse& arc, FloatPoint end)
    {
        const float cosAngle = std::cos(arc.rotation);
        const float sinAngle = std::sin(arc.rotation);
        auto pointAt = [&](float angle){
            const float x = arc.radii.x * std::cos(angle);
            const float y = arc.radii.y * std::sin(angle);
            return FloatPoint{
                arc.center.x + cosAngle * x - sinAngle * y,
                arc.center.y + sinAngle * x + cosAngle * y,
            };
        };
        auto tangentAt = [&](float angle){
            const float x = -arc.radii.x * std::sin(angle);
            const float y = arc.radii.y * std::cos(angle);
            return FloatPoint{ cosAngle * x - sinAngle * y, sinAngle * x + cosAngle * y };
        };

        // A sweep a hair over a whole number of quarter turns takes no extra piece.
        const float quarters = std::ceil(std::abs(arc.sweepAngle) / k_quarterTurn - 0.001f);

        ArcCubics result;
        result.count = (std::max)(std::size_t{ 1 }, static_cast<std::size_t>(quarters));
        const float step = arc.sweepAngle / static_cast<float>(result.count);
        const float handle = std::tan(step * 0.25f) * (4.0f / 3.0f);
        for (std::size_t i = 0; i < result.count; ++i)
        {
            const float from = arc.startAngle + step * static_cast<float>(i);
            const float to = from + step;
            const FloatPoint toPoint = i + 1 == result.count ? end : pointAt(to);
            result.segments[i] = {
                pointAt(from) + tangentAt(from) * handle,
                toPoint - tangentAt(to) * handle,
                toPoint,
            };
        }
        return result;
    }

    // The ellipse carried through the matrix's linear part, and its turn reversed by a mirror.
    static void transformArc(PathCommand& arc, const Matrix3x2& matrix)
    {
        const float angle = arc.p3.x * k_radiansPerDegree;
        const float cosAngle = std::cos(angle);
        const float sinAngle = std::sin(angle);
        const FloatPoint axisX = matrix.transformVector({ arc.p2.x * cosAngle, arc.p2.x * sinAngle });
        const FloatPoint axisY = matrix.transformVector({ -arc.p2.y * sinAngle, arc.p2.y * cosAngle });

        // The mapped ellipse's axes are the eigenvectors of this symmetric matrix. The shorter one
        // comes from the area, which a thin ellipse keeps where the smaller eigenvalue loses it.
        const float xx = axisX.x * axisX.x + axisY.x * axisY.x;
        const float xy = axisX.x * axisX.y + axisY.x * axisY.y;
        const float yy = axisX.y * axisX.y + axisY.y * axisY.y;
        const float mean = (xx + yy) * 0.5f;
        const float spread = std::hypot((xx - yy) * 0.5f, xy);
        const float determinant = matrix.determinant();
        const float longer = std::sqrt(mean + spread);
        const float shorter = longer > 0.0f ? std::abs(determinant * arc.p2.x * arc.p2.y) / longer : 0.0f;
        arc.p2 = { longer, shorter };
        arc.p3.x = std::atan2(2.0f * xy, xx - yy) * 0.5f / k_radiansPerDegree;

        if (determinant < 0.0f)
        {
            arc.arcSweep = arc.arcSweep == ArcSweep::Clockwise
                ? ArcSweep::CounterClockwise
                : ArcSweep::Clockwise;
        }
    }

    // ========================================================================
    // Implementation: PixelPath
    // ========================================================================

    FloatPoint pointOnEllipse(const FloatPoint center, const FloatPoint radii, const float radians)
    {
        return center + FloatPoint{ std::cos(radians), std::sin(radians) } * radii;
    }

    FloatPoint pointOnCircle(const FloatPoint center, const float radius, const float radians)
    {
        return pointOnEllipse(center, { radius, radius }, radians);
    }

    FloatPoint Matrix3x2::transformExtent(const FloatPoint extent) const
    {
        return {
            std::abs(a) * extent.x + std::abs(c) * extent.y,
            std::abs(b) * extent.x + std::abs(d) * extent.y
        };
    }

    Matrix3x2 Matrix3x2::inverseAxes() const
    {
        const float area = determinant();
        return { d / area, -b / area, -c / area, a / area };
    }

    Matrix3x2 Matrix3x2::inverse() const
    {
        const float reciprocal = 1.0f / determinant();
        return {
            d * reciprocal,
            -b * reciprocal,
            -c * reciprocal,
            a * reciprocal,
            (c * f - d * e) * reciprocal,
            (b * e - a * f) * reciprocal
        };
    }

    Matrix3x2 Matrix3x2::FromExtent(const FloatPoint origin, const FloatSize dimensions,
        const FloatRect& destination)
    {
        const FloatPoint scale = destination.dimensions() / dimensions;
        const FloatPoint translation = destination.topLeft() - origin * scale;
        return { scale.x, 0.0f, 0.0f, scale.y, translation.x, translation.y };
    }

    PathCommand PixelPath::Cursor::advance(PathCommand command)
    {
        switch (command.type)
        {
            case PathCommandType::MoveBy:
                command.type = PathCommandType::MoveTo;
                command.p1 += point;
                [[fallthrough]];
            case PathCommandType::MoveTo:
                origin = command.p1;
                point = origin;
                break;

            case PathCommandType::HLineTo:
                command.type = PathCommandType::LineTo;
                command.p1.y = point.y;
                point = command.p1;
                break;

            case PathCommandType::VLineTo:
                command.type = PathCommandType::LineTo;
                command.p1.x = point.x;
                point = command.p1;
                break;

            case PathCommandType::LineBy:
            case PathCommandType::HLineBy:
            case PathCommandType::VLineBy:
                command.type = PathCommandType::LineTo;
                command.p1 += point;
                [[fallthrough]];
            case PathCommandType::LineTo:
                point = command.p1;
                break;

            case PathCommandType::QuadBy:
                command.type = PathCommandType::QuadTo;
                command.p1 += point;
                command.p2 += point;
                [[fallthrough]];
            case PathCommandType::QuadTo:
                point = command.p2;
                break;

            case PathCommandType::CubicBy:
                command.type = PathCommandType::CubicTo;
                command.p1 += point;
                command.p2 += point;
                command.p3 += point;
                [[fallthrough]];
            case PathCommandType::CubicTo:
                point = command.p3;
                break;

            case PathCommandType::ArcBy:
                command.type = PathCommandType::ArcTo;
                command.p1 += point;
                [[fallthrough]];
            case PathCommandType::ArcTo:
                point = command.p1;
                break;

            case PathCommandType::Close:
                point = origin;
                break;
        }
        return command;
    }

    std::optional<FloatRect> PixelPath::controlBounds(const Matrix3x2* transform) const
    {
        PointBounds points;
        const auto includePoint = [&](const FloatPoint point) {
            points.include(transformPoint(transform, point));
        };

        // An arc can swing past both endpoints. Include the control points of every cubic.
        const auto includeArc = [&](const FloatPoint start, const PathCommand& arc) {
            const std::optional<ArcEllipse> ellipse = arcEllipse(start, arc);
            if (!ellipse)
                return;
            const ArcCubics cubics = arcCubics(*ellipse, arc.p1);
            for (const CubicSegment& segment : cubics.usedSegments())
            {
                includePoint(segment.control1);
                includePoint(segment.control2);
                includePoint(segment.end);
            }
        };

        visitAbsolute([&](const FloatPoint start, const PathCommand& command) {
            if (command.type == PathCommandType::Close)
                return;
            includePoint(command.p1);
            if (command.type == PathCommandType::QuadTo || command.type == PathCommandType::CubicTo)
                includePoint(command.p2);
            if (command.type == PathCommandType::CubicTo)
                includePoint(command.p3);
            if (command.type == PathCommandType::ArcTo)
                includeArc(start, command);
        });
        return points.bounds();
    }

    void PixelPath::append(const PathCommand& command)
    {
        m_commands.push_back(command);
        m_cursor.advance(command);
    }

    void PixelPath::clear()
    {
        m_commands.clear();
        m_cursor = {};
        m_fillRule = FillRule::Nonzero;
    }

    void PixelPath::moveBy(const FloatPoint delta)
    {
        append({ PathCommandType::MoveBy, delta });
    }

    void PixelPath::lineBy(const FloatPoint delta)
    {
        append({ PathCommandType::LineBy, delta });
    }

    void PixelPath::bezierBy(const FloatPoint dCtrl, const FloatPoint dEnd)
    {
        append({ PathCommandType::QuadBy, dCtrl, dEnd });
    }

    void PixelPath::cubicBy(const FloatPoint dCtrl1, const FloatPoint dCtrl2, const FloatPoint dEnd)
    {
        append({ PathCommandType::CubicBy, dCtrl1, dCtrl2, dEnd });
    }

    void PixelPath::arcTo(FloatPoint radii, float rotation, ArcSize arcSize, ArcSweep arcSweep, FloatPoint end)
    {
        append({ PathCommandType::ArcTo, end, radii, { rotation, 0.0f }, arcSize, arcSweep });
    }

    void PixelPath::arcBy(FloatPoint radii, float rotation, ArcSize arcSize, ArcSweep arcSweep, FloatPoint delta)
    {
        append({ PathCommandType::ArcBy, delta, radii, { rotation, 0.0f }, arcSize, arcSweep });
    }

    void PixelPath::addRoundedPolygon(const std::span<const FloatPoint> points, const float radius)
    {
        traceRoundedPolygon(*this, points, { &radius, 1 });
    }

    void PixelPath::addRoundedPolygon(const std::span<const FloatPoint> points,
        const std::span<const float> radii)
    {
        if (points.size() == radii.size())
            traceRoundedPolygon(*this, points, radii);
    }

    void PixelPath::addRect(const FloatRect& rect)
    {
        moveTo(rect.topLeft());
        lineTo(rect.topRight());
        lineTo(rect.bottomRight());
        lineTo(rect.bottomLeft());
        close();
    }

    void PixelPath::appendCubics(const std::span<const CubicSegment> segments)
    {
        for (const CubicSegment& segment : segments)
            cubicTo(segment.control1, segment.control2, segment.end);
    }

    void PixelPath::addCircularArc(const FloatPoint center, const float radius,
        const float startAngle, const float endAngle)
    {
        const float sweep = endAngle - startAngle;
        if (radius <= 0.0f || sweep == 0.0f || !std::isfinite(sweep) || std::abs(sweep) > k_2Pi)
            return;
        const ArcEllipse arc{
            .center = center,
            .radii = { radius, radius },
            .startAngle = startAngle,
            .sweepAngle = sweep
        };
        moveTo(pointOnCircle(center, radius, startAngle));
        const ArcCubics cubics = arcCubics(arc, pointOnCircle(center, radius, endAngle));
        appendCubics(cubics.usedSegments());
    }

    void PixelPath::drawRoundedRect(float w, float h, float r)
    {
        const float halfWidth = w * 0.5f;
        const float halfHeight = h * 0.5f;
        const float radius = std::min({ r, halfWidth, halfHeight });
        drawRoundedRect({ -halfWidth, -halfHeight, halfWidth, halfHeight }, radius, radius);
    }

    // Each radius is cut to half its own side, as SVG cuts a rect's.
    void PixelPath::drawRoundedRect(const FloatRect& rect, float radiusX, float radiusY)
    {
        const FloatPoint radii = {
            (std::max)(0.0f, (std::min)(radiusX, rect.width() * 0.5f)),
            (std::max)(0.0f, (std::min)(radiusY, rect.height() * 0.5f)),
        };

        clear();
        moveTo(rect.left + radii.x, rect.top);
        lineTo(rect.right - radii.x, rect.top);
        arcTo(radii, 0.0f, ArcSize::Small, ArcSweep::Clockwise, { rect.right, rect.top + radii.y });
        lineTo(rect.right, rect.bottom - radii.y);
        arcTo(radii, 0.0f, ArcSize::Small, ArcSweep::Clockwise, { rect.right - radii.x, rect.bottom });
        lineTo(rect.left + radii.x, rect.bottom);
        arcTo(radii, 0.0f, ArcSize::Small, ArcSweep::Clockwise, { rect.left, rect.bottom - radii.y });
        lineTo(rect.left, rect.top + radii.y);
        arcTo(radii, 0.0f, ArcSize::Small, ArcSweep::Clockwise, { rect.left + radii.x, rect.top });
        close();
    }

    // Two half turns, as an SVG path states an ellipse.
    void PixelPath::drawEllipse(FloatPoint center, float radiusX, float radiusY)
    {
        clear();
        addEllipse(center, radiusX, radiusY);
    }

    void PixelPath::addEllipse(FloatPoint center, float radiusX, float radiusY)
    {
        const FloatPoint radii = { radiusX, radiusY };
        const FloatPoint top = { center.x, center.y - radiusY };
        const FloatPoint bottom = { center.x, center.y + radiusY };

        moveTo(top);
        arcTo(radii, 0.0f, ArcSize::Small, ArcSweep::Clockwise, bottom);
        arcTo(radii, 0.0f, ArcSize::Small, ArcSweep::Clockwise, top);
        close();
    }

    void PixelPath::addCubicEllipse(const FloatPoint center, const float radiusX, const float radiusY)
    {
        constexpr float k_quarterEllipseControl{ 0.5523f };
        const float controlX = radiusX * k_quarterEllipseControl;
        const float controlY = radiusY * k_quarterEllipseControl;
        const float left = center.x - radiusX;
        const float right = center.x + radiusX;
        const float top = center.y - radiusY;
        const float bottom = center.y + radiusY;
        moveTo(right, center.y);
        cubicTo({ right, center.y + controlY }, { center.x + controlX, bottom },
            { center.x, bottom });
        cubicTo({ center.x - controlX, bottom }, { left, center.y + controlY },
            { left, center.y });
        cubicTo({ left, center.y - controlY }, { center.x - controlX, top },
            { center.x, top });
        cubicTo({ center.x + controlX, top }, { right, center.y - controlY },
            { right, center.y });
        close();
    }

    // Resolve the missing coordinate before mapping either axis. Relative commands keep
    // their deltas, except that a first relative move also places the translated origin.
    void PixelPath::transform(const Matrix3x2& matrix)
    {
        Cursor source{};
        m_cursor = {};
        for (PathCommand& command : m_commands)
        {
            const PathCommand absolute = source.advance(command);
            switch (command.type)
            {
                case PathCommandType::HLineTo:
                case PathCommandType::VLineTo:
                    command = absolute;
                    [[fallthrough]];
                case PathCommandType::MoveTo:
                case PathCommandType::LineTo:
                    command.p1 = matrix.transform(command.p1);
                    break;

                case PathCommandType::MoveBy:
                    if (&command == &m_commands.front())
                    {
                        command.type = PathCommandType::MoveTo;
                        command.p1 = matrix.transform(absolute.p1);
                    }
                    else
                        command.p1 = matrix.transformVector(command.p1);
                    break;

                case PathCommandType::HLineBy:
                case PathCommandType::VLineBy:
                case PathCommandType::LineBy:
                    command.type = PathCommandType::LineBy;
                    command.p1 = matrix.transformVector(command.p1);
                    break;

                case PathCommandType::CubicTo:
                    command.p3 = matrix.transform(command.p3);
                    [[fallthrough]];
                case PathCommandType::QuadTo:
                    command.p1 = matrix.transform(command.p1);
                    command.p2 = matrix.transform(command.p2);
                    break;

                case PathCommandType::CubicBy:
                    command.p3 = matrix.transformVector(command.p3);
                    [[fallthrough]];
                case PathCommandType::QuadBy:
                    command.p1 = matrix.transformVector(command.p1);
                    command.p2 = matrix.transformVector(command.p2);
                    break;

                case PathCommandType::ArcTo:
                case PathCommandType::ArcBy:
                    command.p1 = command.type == PathCommandType::ArcTo
                        ? matrix.transform(command.p1) : matrix.transformVector(command.p1);
                    transformArc(command, matrix);
                    break;

                case PathCommandType::Close:
                    break;
            }
            m_cursor.advance(command);
        }
    }

    // ========================================================================
    // Implementation: IBackend
    // ========================================================================

    void IBackend::withGradientPalette(GradientPalette& palette, const std::function<void()>& draw)
    {
        const ScopedPushPop binding{ m_gradientPalette, &palette.m_data };
        draw();
    }

    bool IBackend::isPathOutsideClip(const PixelPath& path, const Matrix3x2& toPixels,
        const FloatRect& clip, const std::span<const PathDrawLayer> layers)
    {
        if (clip.empty() || path.isEmpty())
        {
            return true;
        }

        // Most visible paths need only one point to rule out early rejection.
        const FloatPoint current = toPixels.transform(path.currentPoint());
        if (clip.contains(current))
        {
            return false;
        }

        const std::optional<FloatRect> bounds = path.controlBounds(&toPixels);
        if (!bounds)
        {
            return true;
        }

        float reach = 0;
        for (const PathDrawLayer& layer : layers)
        {
            const PathGeometryOptions& geometry = layer.geometry;
            if (geometry.mode == PathRenderMode::Stroke)
            {
                // Direct2D's miter limit is ten half-widths. A single segment has only caps.
                const float factor = path.commands().size() > 2 ? 5.0f : 1.0f;
                reach = std::max(reach, factor * geometry.strokeWidth);
            }
            else if (geometry.mode == PathRenderMode::OuterGlow || geometry.mode == PathRenderMode::Shadow)
            {
                // Include the grown outline and the Gaussian blur beyond it.
                reach = std::max(reach, 2.0f * geometry.strokeWidth);
            }
        }
        // The CPU scales widths uniformly. Direct2D also stretches the outline under shear.
        const float padding = 1.0f + reach * std::numbers::sqrt2_v<float> * toPixels.getScaleFactor();
        return !clip.intersects(bounds->inflated(padding));
    }

    // A backend with no faster way lays the views in one by one.
    void IBackend::drawPixelViews(const std::span<const PixelView> views, const float opacity)
    {
        for (const PixelView& view : views)
            drawPixelView(view, opacity);
    }
}
