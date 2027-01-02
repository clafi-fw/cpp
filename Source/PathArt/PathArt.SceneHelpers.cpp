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
        // Direct2D transforms the entire primitive. The CPU maps a box by two corners and a circle by one radius.
        [[nodiscard]] bool usesDirect2D(const Canvas& canvas)
        {
            return canvas.backend() && canvas.backend()->type() == BackendType::Direct2D;
        }

        [[nodiscard]] bool keepsCirclesRound(const Matrix3x2& transform)
        {
            return (transform.a == transform.d && transform.b == -transform.c)
                || (transform.a == -transform.d && transform.b == transform.c);
        }
    }

    void SceneFade::draw(Canvas& canvas, const float progress)
    {
        if (progress < 1.0f && hasFrame(canvas))
        {
            canvas.drawImage(m_image, 1.0f - progress);
        }
        else
        {
            reset();
        }
    }

    void SceneFade::reset()
    {
        m_revision = 0;
    }

    bool SceneFade::hasFrame(const Canvas& canvas) const
    {
        return m_revision && m_revision == canvas.imageRevision(m_image);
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

    SceneFrame SceneFrame::mirroredAbout(const float y) const
    {
        return within(Matrix3x2::Translation(0.0f, 2.0f * y) * Matrix3x2::Scale(1.0f, -1.0f));
    }

    FloatRect SceneFrame::visibleBounds() const
    {
        const Matrix3x2 toPixels = canvas.transform() * toCanvas;
        if (toPixels.determinant() == 0)
        {
            return {};
        }
        const FloatRect clip = canvas.backend()->clipBounds();
        if (clip.empty())
        {
            return {};
        }
        const Matrix3x2 toFrame = toPixels.inverse();
        return FloatRect::FromCenter(toFrame.transform(clip.center()),
            toFrame.transformExtent(clip.dimensions() * .5f + FloatPoint{ 1 }));
    }

    void SceneFrame::drawLine(const FloatPoint from, const FloatPoint to,
        const Brush& brush, const float strokeWidth, const StrokeCap cap) const
    {
        if (cap == StrokeCap::Round)
        {
            const ScopedCanvasTransform transform{ canvas, toCanvas };
            canvas.drawLine(from, to, brush, strokeWidth);
            return;
        }
        PixelPath path;
        path.moveTo(from);
        path.lineTo(to);
        drawPath(path, brush, strokeWidth, cap);
    }

    void SceneFrame::fillCircle(const FloatPoint center, const float radius, const Brush& brush) const
    {
        if (radius <= 0.0f)
        {
            return;
        }
        if (keepsCirclesRound(canvas.transform() * toCanvas) || usesDirect2D(canvas))
        {
            const ScopedCanvasTransform transform{ canvas, toCanvas };
            canvas.fillCircle(center, radius, brush);
            return;
        }
        PixelPath path;
        path.drawCircle(center, radius);
        fillPath(path, brush);
    }

    void SceneFrame::fillEllipse(const FloatPoint center, const float radiusX, const float radiusY,
        const Brush& brush, const float angle) const
    {
        if (radiusX <= 0.0f || radiusY <= 0.0f)
        {
            return;
        }
        // The brush shares the oval's origin and rotation.
        const SceneFrame oval = within(Matrix3x2::Translation(center) * Matrix3x2::Rotation(angle));
        if (radiusX == radiusY)
        {
            oval.fillCircle({}, radiusX, brush);
            return;
        }
        const ScopedCanvasTransform transform{ oval.canvas, oval.toCanvas };
        oval.canvas.fillEllipse({}, radiusX, radiusY, brush);
    }

    void SceneFrame::fillRectangle(const FloatRect& rect, const Brush& brush, const BlendMode blendMode) const
    {
        const Matrix3x2 toPixels = canvas.transform() * toCanvas;
        if ((toPixels.b == 0 && toPixels.c == 0) || usesDirect2D(canvas))
        {
            const ScopedCanvasTransform transform{ canvas, toCanvas };
            canvas.fillRectangle(rect, brush, blendMode);
            return;
        }
        PixelPath path;
        path.addRect(rect);
        drawPath(path, { PathDrawLayer{ .brush = brush, .blendMode = blendMode } });
    }

    void SceneFrame::fillRoundedRectangle(const FloatRect& rect, const float radius,
        const Brush& brush) const
    {
        if (radius <= 0)
        {
            fillRectangle(rect, brush);
            return;
        }
        const Matrix3x2 toPixels = canvas.transform() * toCanvas;
        if ((toPixels.b == 0 && toPixels.c == 0 && keepsCirclesRound(toPixels)) || usesDirect2D(canvas))
        {
            const ScopedCanvasTransform transform{ canvas, toCanvas };
            canvas.fillRoundedRectangle(rect, std::min(radius, rect.width() * .5f),
                std::min(radius, rect.height() * .5f), brush);
            return;
        }
        PixelPath path;
        path.drawRoundedRect(rect, radius, radius);
        fillPath(path, brush);
    }

    void SceneFrame::fillPath(const PixelPath& path, const Brush& brush, const Matrix3x2& local) const
    {
        const Matrix3x2 transform = toCanvas * local;
        canvas.fillPath(path, brush, &transform);
    }

    void SceneFrame::drawPath(const PixelPath& path, const Brush& brush, const float strokeWidth,
        const StrokeCap cap, const Matrix3x2& local) const
    {
        drawPath(path, { PathDrawLayer{
            .geometry{
                .mode = PathRenderMode::Stroke,
                .strokeWidth = strokeWidth,
                .strokeCap = cap
            },
            .brush = brush
        } }, local);
    }

    void SceneFrame::drawPath(const PixelPath& path, const std::initializer_list<PathDrawLayer> layers,
        const Matrix3x2& local) const
    {
        const Matrix3x2 transform = toCanvas * local;
        canvas.drawPath(path, layers, &transform);
    }

    void SceneFrame::drawGlow(const FloatPoint center, const float spread,
        const Color color, const float xRatio, const BlendMode blendMode) const
    {
        if (color.isTransparent() || spread <= 0.0f)
        {
            return;
        }
        const float halfWidth = spread / xRatio;
        fillRectangle(
            FloatRect::FromCenter(center, { halfWidth, spread }),
            PointGlow{
                .lightPos = center,
                .lightColor = color,
                .lightSpread = spread,
                .xRatio = xRatio,
                .shape = GlowShape::Circle
            }, blendMode);
    }

    void SceneFrame::drawSparkle(const FloatPoint center, const float radius, const Color color) const
    {
        PixelPath path;
        addSparkle(path, center, radius);
        fillPath(path, SolidColor{ color });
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
        {
            return;
        }
        if (m_strokeWidth > 0.0f)
        {
            m_frame.drawPath(m_path, m_brush, m_strokeWidth, m_cap);
        }
        else
        {
            m_frame.fillPath(m_path, m_brush);
        }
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

    float easeOutBack(const float share)
    {
        if (share <= 0.0f)
            return 0.0f;
        constexpr float k_overshoot{ 1.70158f };
        const float rest = std::min(share, 1.0f) - 1.0f;
        return 1.0f + (k_overshoot + 1.0f) * rest * rest * rest + k_overshoot * rest * rest;
    }
}
