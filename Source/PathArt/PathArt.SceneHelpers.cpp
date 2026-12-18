module ClaFi.PathArt.SceneHelpers;

import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    using namespace ::ClaFi::Graphics;

    namespace
    {
        // The brush placed the way `toCanvas` places the box it fills: moved, and scaled alike
        // both ways.
        [[nodiscard]] Brush brushOnCanvas(const Brush& brush, const Matrix3x2& toCanvas)
        {
            const float scale = toCanvas.a;
            const auto place = [&](FloatPoint point) {
                return FloatPoint{ point.x * scale + toCanvas.e, point.y * scale + toCanvas.f };
            };
            return std::visit([&](const auto& source) -> Brush {
                using Kind = std::decay_t<decltype(source)>;
                Kind placed = source;
                if constexpr (std::is_same_v<Kind, LinearGradient>)
                {
                    placed.startPoint = place(source.startPoint);
                    placed.endPoint = place(source.endPoint);
                }
                else if constexpr (std::is_same_v<Kind, RadialGradient>)
                {
                    placed.center = place(source.center);
                    placed.offset = source.offset * scale;
                    placed.radiusX = source.radiusX * scale;
                    placed.radiusY = source.radiusY * scale;
                }
                else if constexpr (std::is_same_v<Kind, PointGlow>)
                {
                    placed.lightPos = place(source.lightPos);
                    placed.lightSpread = source.lightSpread * scale;
                }
                return placed;
            }, brush);
        }
    }

    SceneFrame SceneFrame::FromBounds(Canvas& canvas, const FloatRect& bounds)
    {
        return Spanning(canvas, bounds, 600.0f);
    }

    SceneFrame SceneFrame::Spanning(Canvas& canvas, const FloatRect& bounds, const float units)
    {
        return {
            .canvas = canvas,
            .width = bounds.width(),
            .height = bounds.height(),
            .unit = bounds.shortSide() / units,
            .toCanvas = Matrix3x2::Translation(bounds.topLeft())
        };
    }

    SceneFrame SceneFrame::within(const Matrix3x2& local) const
    {
        return {
            .canvas = canvas,
            .width = width,
            .height = height,
            .unit = unit,
            .toCanvas = toCanvas * local
        };
    }

    bool nearSegment(const FloatPoint offset, const FloatPoint edge, const float reachSquared)
    {
        const float lengthSquared = edge.lengthSquared();
        if (lengthSquared == 0.0f)
            return false;
        const float share = std::clamp(offset.dot(edge) / lengthSquared, 0.0f, 1.0f);
        return (offset - edge * share).lengthSquared() <= reachSquared;
    }

    ScatteredShapes::ScatteredShapes(const SceneFrame& frame, const Brush& brush,
        const float strokeWidth, const StrokeCap cap)
        :
        m_frame{ frame },
        m_brush{ brush },
        m_strokeWidth{ strokeWidth },
        m_cap{ cap },
        m_oneByOne{ frame.canvas.backend() == nullptr
            || frame.canvas.backend()->type() == BackendType::Cpu }
    {
    }

    PixelPath& ScatteredShapes::next()
    {
        if (m_oneByOne)
            draw();
        return m_path;
    }

    void ScatteredShapes::draw()
    {
        if (m_path.isEmpty())
            return;
        if (m_strokeWidth > 0.0f)
            strokeShape(m_frame, m_path, m_brush, m_strokeWidth, m_cap);
        else
            fillShape(m_frame, m_path, m_brush);
        m_path.clear();
    }

    // The sine and its multiple are in double: a float past 32768 steps by 1/256.
    float pseudoRandom(const int index, const float shift)
    {
        const float angle = static_cast<float>(index) * 12.9898f + shift;
        const double value = std::abs(std::sin(static_cast<double>(angle))) * 43758.5453;
        return static_cast<float>(std::fmod(value, 1.0));
    }

    bool peekingEyesOpen(const double elapsedSeconds)
    {
        const double second = elapsedSeconds - 20.0 * std::floor(elapsedSeconds / 20.0);
        return second < 10.5 || second >= 14.5;
    }

    float bump(const float value, const float center, const float width)
    {
        const float distance = (value - center) / width;
        return std::exp(-distance * distance);
    }

    FloatPoint rotated(const FloatPoint point, const float angle)
    {
        return Matrix3x2::Rotation(angle).transformVector(point);
    }

    float calculateSyncRotation(const float cycleTime, const int index, const float symmetryFactor)
    {
        const float spinDirection = index % 2 == 0 ? 1.0f : -1.0f;
        const float rotationsPerLoop = static_cast<float>(1 + index % 2);
        return cycleTime * (1.0f / symmetryFactor) * spinDirection * rotationsPerLoop
            + static_cast<float>(index);
    }

    Limb reachToward(const FloatPoint root, const FloatPoint target, const float upperLength,
        const float lowerLength, const BendToward bendToward)
    {
        FloatPoint toTarget = target - root;
        float distance = toTarget.length();
        const float longest = (upperLength + lowerLength) * 0.998f;
        FloatPoint end = target;
        if (distance > longest)
        {
            end = root + toTarget * (longest / distance);
            distance = longest;
        }
        distance = std::max(distance, std::abs(upperLength - lowerLength) + 0.001f);

        // The law of cosines gives the angle the upper part leaves the line to the end at.
        const float cosine = (upperLength * upperLength + distance * distance
            - lowerLength * lowerLength) / (2.0f * upperLength * distance);
        const float bend = std::acos(std::clamp(cosine, -1.0f, 1.0f));
        const float toEnd = std::atan2(end.y - root.y, end.x - root.x);
        const FloatPoint jointOne = pointOnCircle(root, upperLength, toEnd + bend);
        const FloatPoint jointTwo = pointOnCircle(root, upperLength, toEnd - bend);

        FloatPoint joint = jointOne;
        switch (bendToward)
        {
            case BendToward::Left:
                joint = jointOne.x < jointTwo.x ? jointOne : jointTwo;
                break;
            case BendToward::Right:
                joint = jointOne.x > jointTwo.x ? jointOne : jointTwo;
                break;
            case BendToward::Down:
                joint = jointOne.y > jointTwo.y ? jointOne : jointTwo;
                break;
        }
        return { joint, end };
    }

    PixelPath stoneOutline()
    {
        PixelPath rock;
        rock.moveTo(-17.0f, 0.0f);
        rock.cubicTo({ -20.0f, -9.0f }, { -14.0f, -20.0f }, { -3.0f, -22.0f });
        rock.cubicTo({ 7.0f, -24.0f }, { 16.0f, -17.0f }, { 18.0f, -9.0f });
        rock.cubicTo({ 20.0f, -3.0f }, { 18.0f, 0.5f }, { 14.0f, 0.5f });
        rock.close();
        return rock;
    }

    PixelPath stoneCrack()
    {
        PixelPath crack;
        crack.moveTo(5.0f, -15.0f);
        crack.lineTo(8.0f, -10.0f);
        crack.lineTo(6.0f, -6.0f);
        crack.lineTo(8.5f, -2.5f);
        return crack;
    }

    void addSparkle(PixelPath& path, const FloatPoint center, const float radius)
    {
        const float inner = radius * 0.25f;
        path.moveTo(center.x, center.y - radius);
        path.lineTo(center.x + inner, center.y - inner);
        path.lineTo(center.x + radius, center.y);
        path.lineTo(center.x + inner, center.y + inner);
        path.lineTo(center.x, center.y + radius);
        path.lineTo(center.x - inner, center.y + inner);
        path.lineTo(center.x - radius, center.y);
        path.lineTo(center.x - inner, center.y - inner);
        path.close();
    }

    void fillShape(const SceneFrame& frame, const PixelPath& path, const Brush& brush,
        const Matrix3x2& local)
    {
        const Matrix3x2 toCanvas = frame.toCanvas * local;
        frame.canvas.fillPath(path, brush, &toCanvas);
    }

    void strokeShape(const SceneFrame& frame, const PixelPath& path, const Brush& brush,
        const float width, const StrokeCap cap, const Matrix3x2& local)
    {
        const Matrix3x2 toCanvas = frame.toCanvas * local;
        const PathDrawLayer stroke{
            .geometry{
                .mode = PathRenderMode::Stroke,
                .strokeWidth = width,
                .strokeCap = cap
            },
            .brush = brush
        };
        frame.canvas.drawPath(path, std::span<const PathDrawLayer>{ &stroke, 1 }, &toCanvas);
    }

    void drawSegment(const SceneFrame& frame, const FloatPoint from, const FloatPoint to,
        const Brush& brush, const float width, const StrokeCap cap)
    {
        PixelPath path;
        path.moveTo(from);
        path.lineTo(to);
        strokeShape(frame, path, brush, width, cap);
    }

    void fillDisc(const SceneFrame& frame, const FloatPoint center, const float radius,
        const Brush& brush)
    {
        if (radius <= 0.0f)
            return;
        PixelPath path;
        path.drawCircle(center, radius);
        fillShape(frame, path, brush);
    }

    void fillOval(const SceneFrame& frame, const FloatPoint center, const float radiusX,
        const float radiusY, const Brush& brush, const float angle)
    {
        if (radiusX <= 0.0f || radiusY <= 0.0f)
            return;
        PixelPath path;
        path.drawEllipse({}, radiusX, radiusY);
        fillShape(frame, path, brush, Matrix3x2::Translation(center) * Matrix3x2::Rotation(angle));
    }

    // Under a frame that only moves and scales, the box is a rectangle fill, which the CPU backend
    // paints without the path rasterizer and Direct2D without building a geometry.
    void fillBox(const SceneFrame& frame, const FloatRect& box, const Brush& brush)
    {
        const Matrix3x2& toCanvas = frame.toCanvas;
        const bool square = toCanvas.b == 0.0f && toCanvas.c == 0.0f && toCanvas.a == toCanvas.d;
        if (square && toCanvas.a > 0.0f)
        {
            const float scale = toCanvas.a;
            const FloatRect onCanvas = {
                box.left * scale + toCanvas.e,
                box.top * scale + toCanvas.f,
                box.right * scale + toCanvas.e,
                box.bottom * scale + toCanvas.f
            };
            frame.canvas.fillRectangle(onCanvas, brushOnCanvas(brush, toCanvas));
            return;
        }
        PixelPath path;
        path.addRect(box);
        fillShape(frame, path, brush);
    }

    void fillRoundedBox(const SceneFrame& frame, const FloatRect& box, const float radius,
        const Brush& brush)
    {
        PixelPath path;
        path.drawRoundedRect(box, radius, radius);
        fillShape(frame, path, brush);
    }

    void drawGlow(const SceneFrame& frame, const FloatPoint center, const float spread,
        const Color color, const float xRatio)
    {
        if (color.isTransparent() || spread <= 0.0f)
            return;
        const float halfWidth = spread / xRatio;
        fillBox(frame,
            FloatRect::FromCenter(center, { halfWidth, spread }),
            PointGlow{
                .lightPos = center,
                .lightColor = color,
                .lightSpread = spread,
                .xRatio = xRatio,
                .shape = GlowShape::Circle
            });
    }

    void drawSparkle(const SceneFrame& frame, const FloatPoint center, const float radius,
        const Color color)
    {
        PixelPath path;
        addSparkle(path, center, radius);
        fillShape(frame, path, SolidColor{ color });
    }

    float easeOutBack(const float share)
    {
        if (share <= 0.0f)
            return 0.0f;
        constexpr float k_overshoot{ 1.70158f };
        const float rest = std::min(share, 1.0f) - 1.0f;
        return 1.0f + (k_overshoot + 1.0f) * rest * rest * rest + k_overshoot * rest * rest;
    }
}
