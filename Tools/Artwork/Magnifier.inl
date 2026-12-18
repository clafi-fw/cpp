constexpr float k_glassRadius{ 0.272f };
constexpr float k_glassWidth{ 0.078f };
constexpr FloatPoint k_tailEnd{ 0.278f, 0.907f };
constexpr float k_tailWidth{ 0.070f };
constexpr float k_paperEdgeWidth{ 0.028f };
constexpr float k_frameEdgeWidth{ 0.018f };
constexpr float k_tailCorner{ 0.016f };   // keeps the flat end's corners off a razor
constexpr float k_lensRadius{ k_glassRadius - k_glassWidth * 0.5f };
constexpr int k_lensSteps{ 8 };

constexpr float k_rimInset{ 0.012f };
constexpr float k_rimWidth{ 0.024f };
constexpr float k_highlightRadius{ k_lensRadius * 0.72f };
constexpr float k_highlightWidth{ 0.030f };
constexpr float k_highlightFromDegrees{ 194.4f };
constexpr float k_highlightToDegrees{ 255.6f };
constexpr Color k_rimShade{ 0x291E1432 };
constexpr Color k_highlight{ 0xB8FFFFFF };

// The lens bends each point of the paper underneath.
class PathSink
{
public:
    explicit PathSink(PixelPath& path);
    void moveTo(FloatPoint);
    void lineTo(FloatPoint);
    void quadTo(FloatPoint control, FloatPoint end);
    void close();
private:
    void emit(FloatPoint);
private:
    PixelPath& m_path;
    FloatPoint m_current{};
    FloatPoint m_subpathStart{};
};

[[nodiscard]] FloatPoint lensPoint(const FloatPoint point)
{
    const float distance = lensDistance(point);
    if (distance < k_epsilon)
        return point;

    const float reach = std::min(distance / k_lensRadius, 1.0f);
    const float factor = k_magnification - (k_magnification - 1.0f) * reach * reach;
    return k_glassCenter + (point - k_glassCenter) * factor;
}

PathSink::PathSink(PixelPath& path)
    :
    m_path{ path }
{
}

void PathSink::moveTo(const FloatPoint point)
{
    m_current = point;
    m_subpathStart = point;
    m_path.moveTo(lensPoint(point));
}

void PathSink::lineTo(const FloatPoint point)
{
    for (int step = 1; step <= k_lensSteps; ++step)
        emit(FloatPoint::between(m_current, point, static_cast<float>(step) / k_lensSteps));

    m_current = point;
}

void PathSink::quadTo(const FloatPoint control, const FloatPoint end)
{
    const FloatPoint start = m_current;
    for (int step = 1; step <= k_lensSteps; ++step)
    {
        const float amount = static_cast<float>(step) / k_lensSteps;
        const FloatPoint from = FloatPoint::between(start, control, amount);
        const FloatPoint to = FloatPoint::between(control, end, amount);
        emit(FloatPoint::between(from, to, amount));
    }

    m_current = end;
}

void PathSink::close()
{
    m_path.close();
    m_current = m_subpathStart;
}

void PathSink::emit(const FloatPoint point)
{
    m_path.lineTo(lensPoint(point));
}

Corners tailQuad()
{
    const FloatPoint direction = k_tailEnd - k_glassCenter;
    const float length = lensDistance(k_tailEnd);
    const FloatPoint along = direction / length;
    const FloatPoint across = FloatPoint{ -along.y, along.x } * (k_tailWidth * 0.5f);
    // The near end sits inside the ring, which is drawn over the joint.
    const FloatPoint near = k_glassCenter + along * k_lensRadius;

    return {
        near + across,
        k_tailEnd + across,
        k_tailEnd - across,
        near - across
    };
}

void drawGlass(Canvas& canvas, const Matrix3x2& transform)
{
    PixelPath path;
    path.drawCircle(k_glassCenter, k_lensRadius - k_rimInset);
    canvas.drawPath(path, { PathDrawLayer::Stroke(k_rimShade, k_rimWidth) }, &transform);

    path.clear();
    constexpr float k_radians = radiansOf(1.0f);
    path.addCircularArc(k_glassCenter, k_highlightRadius,
        k_highlightFromDegrees * k_radians, k_highlightToDegrees * k_radians);
    canvas.drawPath(path, { PathDrawLayer::Stroke(k_highlight, k_highlightWidth) }, &transform);

    PixelPath ring;
    ring.drawCircle(k_glassCenter, k_glassRadius);

    PixelPath tail;
    tail.addRoundedPolygon(tailQuad(),
        std::array{ 0.0f, k_tailCorner, k_tailCorner, 0.0f });

    // Both edges before either fill, so only the fringe outside ring and tail shows.
    canvas.drawPath(ring,
        { PathDrawLayer::Stroke(k_frameEdgeColor, k_glassWidth + k_frameEdgeWidth * 2.0f) }, &transform);
    canvas.drawPath(tail,
        { PathDrawLayer::Stroke(k_frameEdgeColor, k_frameEdgeWidth * 2.0f) }, &transform);
    canvas.drawPath(tail, { PathDrawLayer::Fill(k_frameColor) }, &transform);
    canvas.drawPath(ring, { PathDrawLayer::Stroke(k_frameColor, k_glassWidth) }, &transform);
}
