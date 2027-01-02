export module ClaFi.Core.Graphics.Types;

export import :PixelView;
export import :Bitmap;

import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::Graphics
{
    // Allocation limits for encoded images.
    export [[nodiscard]] constexpr bool validBitmapSize(const std::int64_t width,
        const std::int64_t height)
    {
        constexpr std::int64_t k_maxSide = 65535;
        constexpr std::int64_t k_maxPixels = 1ll << 28;
        return width > 0 && height > 0 && width <= k_maxSide && height <= k_maxSide
            && width * height <= k_maxPixels;
    }

    export [[nodiscard]] IntSize roundedRenderSize(FloatSize size);

    // A stretch along a line that ink covers, left edge first.
    export struct InkExtent
    {
        float left{ 0.0f };
        float right{ 0.0f };
    };

    // Which backend draws.
    export enum class BackendType
    {
        Cpu,
        Direct2D
    };


    // How a stroke ends.
    export enum class StrokeCap {
        Round,
        Butt,
        Square
    };

    export class PainterBase
    {
    public:
        // Stays in the interface deliberately: a painter is constructed once per primitive, so
        // this runs thousands of times a frame. A body in the BMI can be inlined by importers;
        // a body in the implementation unit cannot, and there is no whole-program optimization
        // to recover it.
        PainterBase(const PixelView& pixelView)
            :
            m_pixelView{ pixelView }
        {
        }
        const PixelView& pixelView() const { return m_pixelView; }
    protected:
        const PixelView m_pixelView;
    };

    export struct GradientStop
    {
        float position;
        Color color;
        bool operator==(const GradientStop&) const = default;
    };

    export struct LinearGradient
    {
        FloatPoint startPoint;
        FloatPoint endPoint;
        std::vector<GradientStop> stops;
        static LinearGradient Simple(FloatPoint startPt, FloatPoint endPt, Color startColor, Color endColor)
        {
            return {
                .startPoint = startPt,
                .endPoint = endPt,
                .stops = {
                    { .position = 0.0f, .color = startColor },
                    { .position = 1.0f, .color = endColor } }
                };
        }
        bool operator==(const LinearGradient&) const = default;
    };

    export struct RadialGradient
    {
        FloatPoint center;
        FloatPoint offset;
        float radiusX;
        float radiusY;
        std::vector<GradientStop> stops;
        static RadialGradient Simple(FloatPoint center, float radius, Color startColor, Color endColor)
        {
            return {
                .center = center,
                .offset = {},
                .radiusX = radius,
                .radiusY = radius,
                .stops = {
                    { .position = 0.0f, .color = startColor },
                    { .position = 1.0f, .color = endColor }
                }
            };
        }
        bool operator==(const RadialGradient&) const = default;
    };

    // The shape a glow is cast from.
    export enum class GlowShape {
        Circle,         // Euclidean distance
        SoftRectangle,  // L4 Norm
        SharpRectangle  // Chebyshev distance (max)
    };

    export struct PointGlow
    {
        FloatPoint lightPos;
        Color lightColor;
        float lightSpread;
        float xRatio{ 1.0f };
        GlowShape shape{ GlowShape::Circle };
        bool operator==(const PointGlow&) const = default;
    };

    export struct SolidColor
    {
        Color color;
        bool operator==(const SolidColor&) const = default;
    };

    export using Brush = std::variant<SolidColor, LinearGradient, RadialGradient, PointGlow>;

    // How a fill decides which pixels lie inside a path. See Graphics-Types
    export enum class FillRule
    {
        Nonzero, // a figure inside another fills unless it runs the other way: SVG's initial rule
        EvenOdd // a figure inside another cuts a hole, whichever way either runs
    };

    // What a path is drawn as.
    export enum class PathRenderMode
    {
        Fill,
        Stroke,
        OuterGlow, // the ramp both ways from the outline, as far in as out. See Graphics-Types
        Shadow // the shape's own coverage, solid, and the ramp outward from it. See Graphics-Types
    };

    // How a glow thins out with distance from the shape casting it.
    export enum class GlowFalloff
    {
        Linear, // straight to nothing. See Graphics-Types
        Smooth // steep at the shape and level by the time it ends. See Graphics-Types
    };

    // How much of a glow stands at `t` of the way out, 1 against the shape and 0 at the reach.
    // The one statement of each curve: the mask that rasterizes a glow computes this eight
    // pixels at a time and cannot call it, so anything that changes here changes there too.
    export constexpr float falloffAt(GlowFalloff falloff, float t)
    {
        const float remaining = 1.0f - std::clamp(t, 0.0f, 1.0f);
        return falloff == GlowFalloff::Smooth ? remaining * remaining : remaining;
    }

    export struct PathGeometryOptions {
        PathRenderMode mode = PathRenderMode::Fill;
        float strokeWidth = 1.0f;
        StrokeCap strokeCap = StrokeCap::Round;
        // Read for OuterGlow and Shadow and ignored by the other modes.
        GlowFalloff falloff = GlowFalloff::Linear;
    };

    // A shadow cast by a shape onto whatever is already drawn behind it.
    export struct ShadowParams
    {
        // The shadow where it is darkest, against the shape's own edge. Everything further out
        // is a share of this, so its opacity is the whole of how heavy the shadow reads.
        Color color{};
        // How far the shadow reaches out past the shape.
        float blur{ 0.0f };
        // Which way the light falls, as the distance the shadow is carried. Zero is a light
        // straight in front of the shape, which casts an even ring around it.
        FloatPoint offset{};
        // How much the shape is grown before its shadow is taken. It moves the whole ramp out
        // rather than stretching it, which is what lets a shadow sit wider than what casts it
        // without also softening.
        float spread{ 0.0f };
        GlowFalloff falloff{ GlowFalloff::Smooth };
        bool operator==(const ShadowParams&) const = default;
        [[nodiscard]] RoundedRectangleParts silhouette(RoundedRectangleParts parts) const;
    };

    export struct PathDrawLayer {
        PathGeometryOptions geometry;
        Brush brush;
        BlendMode blendMode{ BlendMode::SourceOver };
        static PathDrawLayer Fill(Color color, BlendMode blendMode = BlendMode::SourceOver)
        {
            return { .geometry{}, .brush{ SolidColor{ color } }, .blendMode = blendMode };
        }
        static PathDrawLayer Stroke(Color color, float strokeWidth, BlendMode blendMode = BlendMode::SourceOver)
        {
            return {
                .geometry{ .mode = PathRenderMode::Stroke, .strokeWidth = strokeWidth },
                .brush{ SolidColor{ color } },
                .blendMode = blendMode
            };
        }
        static PathDrawLayer LinearGradient(FloatPoint startPt, FloatPoint endPt, Color startColor, Color endColor)
        {
            return { .geometry{}, .brush{ LinearGradient::Simple(startPt, endPt, startColor, endColor) } };
        }
        static PathDrawLayer PointGlow(const Graphics::PointGlow& pointGlow) { return { .geometry{}, .brush{ pointGlow } }; }

        static constexpr PathDrawLayer OuterGlow(Color color, float radius, StrokeCap cap = StrokeCap::Round,
            GlowFalloff falloff = GlowFalloff::Linear, BlendMode blendMode = BlendMode::SourceOver)
        {
            return {
                .geometry{ .mode = PathRenderMode::OuterGlow, .strokeWidth = radius, .strokeCap = cap, .falloff = falloff },
                .brush{ SolidColor{ color } },
                .blendMode = blendMode
            };
        }

        static constexpr PathDrawLayer Shadow(Color color, float reach, GlowFalloff falloff = GlowFalloff::Smooth,
            BlendMode blendMode = BlendMode::SourceOver)
        {
            return {
                .geometry{ .mode = PathRenderMode::Shadow, .strokeWidth = reach, .falloff = falloff },
                .brush{ SolidColor{ color } },
                .blendMode = blendMode
            };
        }
    };

    export [[nodiscard]] constexpr float radiansOf(const float degrees)
    {
        return degrees * std::numbers::pi_v<float> / 180.0f;
    }

    export [[nodiscard]] FloatPoint pointOnEllipse(FloatPoint center, FloatPoint radii, float radians);
    export [[nodiscard]] FloatPoint pointOnCircle(FloatPoint center, float radius, float radians);

    export struct Matrix3x2
    {
        // dont change anything here - it's binary compatible with D2D1_MATRIX_3X2_F

        float a{ 1.0f }, b{ 0.0f }; // m11, m12
        float c{ 0.0f }, d{ 1.0f }; // m21, m22
        float e{ 0.0f }, f{ 0.0f }; // dx,  dy

        inline constexpr FloatPoint transform(FloatPoint p) const {
            return { p.x * a + p.y * c + e, p.x * b + p.y * d + f };
        }

        inline constexpr FloatPoint transformVector(FloatPoint v) const {
            return { v.x * a + v.y * c, v.x * b + v.y * d };
        }

        [[nodiscard]] FloatPoint transformExtent(FloatPoint extent) const;

        float getScaleFactor() const {
            const float sx = std::sqrt(FloatPoint{ a, b }.lengthSquared());
            const float sy = std::sqrt(FloatPoint{ c, d }.lengthSquared());
            return std::max(sx, sy);
        }

        static constexpr Matrix3x2 Identity() { return {}; }
        static constexpr Matrix3x2 Translation(float dx, float dy) { return { 1.0f, 0.0f, 0.0f, 1.0f, dx, dy }; }
        static constexpr Matrix3x2 Translation(FloatPoint p) { return { 1.0f, 0.0f, 0.0f, 1.0f, p.x, p.y }; }
        static constexpr Matrix3x2 Scale(float s) { return { s, 0.0f, 0.0f, s, 0.0f, 0.0f }; }
        // Maps a nonempty design extent to the destination independently on each axis.
        [[nodiscard]] static Matrix3x2 FromExtent(FloatPoint origin, FloatSize dimensions,
            const FloatRect& destination);
        static constexpr Matrix3x2 Scale(float sx, float sy) { return { sx, 0.0f, 0.0f, sy, 0.0f, 0.0f }; }
        [[nodiscard]] static constexpr Matrix3x2 Scale(FloatPoint factors) { return Scale(factors.x, factors.y); }
        static Matrix3x2 Rotation(float rad) {
            float s = std::sin(rad), c = std::cos(rad);
            return { c, s, -s, c, 0.0f, 0.0f };
        }
        static Matrix3x2 RotationDeg(float deg) { return Rotation(radiansOf(deg)); }

        [[nodiscard]] constexpr float determinant() const { return a * d - b * c; }
        [[nodiscard]] Matrix3x2 inverseAxes() const;
        [[nodiscard]] Matrix3x2 inverse() const;

        constexpr Matrix3x2 operator*(const Matrix3x2& o) const {
            return {
                a * o.a + c * o.b,
                b * o.a + d * o.b,
                a * o.c + c * o.d,
                b * o.c + d * o.d,
                a * o.e + c * o.f + e,
                b * o.e + d * o.f + f
            };
        }
        // Maps an axis-aligned rectangle under translation and scaling.
        [[nodiscard]] FloatRect mapRect(const FloatRect& rect) const
        {
            return FloatRect::FromPoints(transform(rect.topLeft()), transform(rect.bottomRight()));
        }

        bool operator==(const Matrix3x2& o) const = default;
    };

    export [[nodiscard]] constexpr FloatPoint transformPoint(const Matrix3x2* matrix, FloatPoint point)
    {
        return matrix ? matrix->transform(point) : point;
    }

    export [[nodiscard]] constexpr float transformScale(const Matrix3x2* matrix)
    {
        return matrix ? matrix->getScaleFactor() : 1.0f;
    }

    // Which of the two arcs between two points on an ellipse an arc takes, as SVG's large-arc flag.
    export enum class ArcSize : std::uint8_t
    {
        Small,  // at most half a turn
        Large   // at least half a turn
    };

    // The way an arc turns on the screen, y running down, as SVG's sweep flag.
    export enum class ArcSweep : std::uint8_t
    {
        CounterClockwise,   // sweep flag 0
        Clockwise           // sweep flag 1
    };

    // One step of a path, absolute or relative.
    export enum class PathCommandType : std::uint8_t {
        MoveTo,      // M
        MoveBy,      // m
        LineTo,      // L
        LineBy,      // l
        HLineTo,     // H
        HLineBy,     // h
        VLineTo,     // V
        VLineBy,     // v
        QuadTo,      // Q
        QuadBy,      // q
        CubicTo,     // C
        CubicBy,     // c
        ArcTo,       // A
        ArcBy,       // a
        Close        // Z/z
    };

    // A step and its points; an arc's end is p1, its radii p2 and its rotation p3.x, in degrees.
    export struct PathCommand {
        PathCommandType type;
        FloatPoint p1{ 0.0f, 0.0f };
        FloatPoint p2{ 0.0f, 0.0f };
        FloatPoint p3{ 0.0f, 0.0f };
        ArcSize arcSize{ ArcSize::Small };
        ArcSweep arcSweep{ ArcSweep::CounterClockwise };
    };

    // An arc in center form, as SVG converts its endpoint form. See Graphics-Types#arcellipse
    export struct ArcEllipse
    {
        FloatPoint center{ 0.0f, 0.0f };
        FloatPoint radii{ 0.0f, 0.0f };
        float rotation{ 0.0f };     // radians
        float startAngle{ 0.0f };   // radians
        float sweepAngle{ 0.0f };   // radians, positive clockwise on the screen
    };

    // A cubic from wherever the path stands.
    export struct CubicSegment
    {
        FloatPoint control1{ 0.0f, 0.0f };
        FloatPoint control2{ 0.0f, 0.0f };
        FloatPoint end{ 0.0f, 0.0f };
    };

    // An arc as cubics of at most a quarter turn each.
    export struct ArcCubics
    {
        std::array<CubicSegment, 4> segments{};
        std::size_t count{ 0 };
        [[nodiscard]] constexpr std::span<const CubicSegment> usedSegments() const &
        {
            return std::span{ segments }.first(count);
        }
    };

    // The ellipse an arc from start to end lies on, or nothing where the arc is a straight line.
    export [[nodiscard]] std::optional<ArcEllipse> arcEllipse(FloatPoint start, FloatPoint end,
        FloatPoint radii, float rotation, ArcSize, ArcSweep);

    // The command already has an absolute endpoint, as delivered by visitAbsolute.
    export [[nodiscard]] std::optional<ArcEllipse> arcEllipse(FloatPoint start, const PathCommand& arc);

    // The arc as cubics of at most a quarter turn each, the last ending exactly on end.
    export [[nodiscard]] ArcCubics arcCubics(const ArcEllipse& arc, FloatPoint end);

    // Sends a closed outline to a path or a point transform. Supply one cut or one per corner.
    export template<typename Sink>
    void traceRoundedPolygon(Sink& sink, const std::span<const FloatPoint> points,
        const std::span<const float> radii)
    {
        const std::size_t count = points.size();
        if (count < 3 || (radii.size() != 1 && radii.size() != count))
            return;

        for (std::size_t i = 0; i < count; ++i)
        {
            const FloatPoint corner = points[i];
            const FloatPoint previous = points[i == 0 ? count - 1 : i - 1];
            const FloatPoint next = points[(i + 1) % count];
            const float before = distanceBetweenPoints(corner, previous);
            const float after = distanceBetweenPoints(corner, next);
            const float radius = radii.size() == 1 ? radii.front() : radii[i];
            const float cut = (std::min)(radius, (std::min)(before, after) * 0.5f);
            const FloatPoint entry = cut > 0.0f
                ? FloatPoint::between(corner, previous, cut / before)
                : corner;
            if (i == 0)
                sink.moveTo(entry);
            else
                sink.lineTo(entry);
            if (cut > 0.0f)
                sink.quadTo(corner, FloatPoint::between(corner, next, cut / after));
        }
        sink.close();
    }

    export class PixelPath {
    public:
        void moveTo(FloatPoint point) { append({ PathCommandType::MoveTo, point }); }
        void moveTo(float x, float y) { moveTo({ x, y }); }
        void moveBy(FloatPoint delta);
        void moveBy(float dx, float dy) { moveBy({ dx, dy }); }

        void lineTo(FloatPoint p) { append({ PathCommandType::LineTo, p }); }
        void lineTo(float x, float y) { lineTo({ x, y }); }
        void lineBy(FloatPoint delta);
        void lineBy(float dx, float dy) { lineBy({ dx, dy }); }

        void hLineTo(float x) { append({ PathCommandType::HLineTo, { x, 0.0f } }); }
        void vLineTo(float y) { append({ PathCommandType::VLineTo, { 0.0f, y } }); }
        void hLineBy(float dx) { append({ PathCommandType::HLineBy, { dx, 0.0f } }); }
        void vLineBy(float dy) { append({ PathCommandType::VLineBy, { 0.0f, dy } }); }

        void quadTo(FloatPoint ctrl, FloatPoint end) { append({ PathCommandType::QuadTo, ctrl, end }); }
        void bezierBy(FloatPoint dCtrl, FloatPoint dEnd);

        void cubicTo(FloatPoint ctrl1, FloatPoint ctrl2, FloatPoint end) { append({ PathCommandType::CubicTo, ctrl1, ctrl2, end }); }
        void appendCubics(std::span<const CubicSegment> segments);
        void cubicBy(FloatPoint dCtrl1, FloatPoint dCtrl2, FloatPoint dEnd);

        // SVG's A and a, the rotation in degrees.
        void arcTo(FloatPoint radii, float rotation, ArcSize, ArcSweep, FloatPoint end);
        void arcBy(FloatPoint radii, float rotation, ArcSize, ArcSweep, FloatPoint delta);

        void close() { append({ PathCommandType::Close }); }
        // A cleared path is a new path: its fill rule returns to Nonzero.
        void clear();

        // Appends a closed polygon with its corners rounded: each corner is cut back along both
        // of its edges and the two cuts joined by a quadratic through the corner. How far back a
        // corner is cut is the radius, or half of its shorter edge where that is less, so the two
        // corners sharing an edge cannot cross and a corner's round stays symmetric about it.
        //
        // Adds rather than draws: the draw... calls below start a fresh path, which is what stops
        // one of them being combined with any other geometry. Fewer than three points is not a
        // polygon and appends nothing.
        void addRoundedPolygon(std::span<const FloatPoint> points, float radius);
        // One cut per corner. A zero leaves the corner square. Counts must match.
        void addRoundedPolygon(std::span<const FloatPoint> points, std::span<const float> radii);

        void addRect(const FloatRect&);
        // Appends an open arc in radians, clockwise for increasing angles, up to one turn.
        void addCircularArc(FloatPoint center, float radius, float startAngle, float endAngle);
        void addEllipse(FloatPoint center, float radiusX, float radiusY);
        // Four cubic curves starting at the rightmost point.
        void addCubicEllipse(FloatPoint center, float radiusX, float radiusY);

        void drawRoundedRect(float w, float h, float r);
        void drawRoundedRect(const FloatRect& rect, float radiusX, float radiusY); // as SVG's rect
        void drawEllipse(FloatPoint center, float radiusX, float radiusY);
        void drawCircle(FloatPoint center, float radius) { drawEllipse(center, radius, radius); }

        void transform(const Matrix3x2& matrix);

        bool isEmpty() const { return m_commands.empty(); }
        const std::vector<PathCommand>& commands() const { return m_commands; }
        FloatPoint currentPoint() const { return m_cursor.point; }
        // Includes curve controls before any stroke or glow. An empty path has no bounds.
        [[nodiscard]] std::optional<FloatRect> controlBounds(const Matrix3x2* transform = nullptr) const;
        // How a fill of this path decides what lies inside it, SVG's fill-rule. See Graphics-Types
        [[nodiscard]] FillRule fillRule() const { return m_fillRule; }
        void setFillRule(FillRule rule) { m_fillRule = rule; }

        // Visits absolute commands with the point from which each one starts.
        template<typename Visitor>
        void visitAbsolute(Visitor&& visit) const;
    private:
        struct Cursor
        {
            FloatPoint point{};
            FloatPoint origin{};

            PathCommand advance(PathCommand command);
        };
    private:
        void append(const PathCommand& command);
    private:
        std::vector<PathCommand> m_commands;
        Cursor m_cursor{};
        FillRule m_fillRule{ FillRule::Nonzero };
    };

    template<typename Visitor>
    void PixelPath::visitAbsolute(Visitor&& visit) const
    {
        Cursor cursor{};
        for (const PathCommand& command : m_commands)
        {
            const FloatPoint start = cursor.point;
            const PathCommand absolute = cursor.advance(command);
            visit(start, absolute);
        }
    }

    // What a graphics backend provides, every stroke laid inside its bounds. See Graphics-Types
    export class IBackend
    {
    public:
        // Storage for a drawing's recurring sets of gradient stops.
        class GradientPalette
        {
            friend class IBackend;
        private:
            std::any m_data{};
        };

        // Places cached pixels on a compatible backend under its current transform. See Graphics-Types
        using CachedDrawing = std::function<bool(IBackend&, const Matrix3x2& pixelsToCanvas)>;
        // Receives an independent target with a paint open and an identity transform.
        using DrawToTarget = std::function<void(std::unique_ptr<IBackend>)>;
        using CacheBuilderFactory = std::function<std::unique_ptr<IBackend>()>;
    public:
        virtual ~IBackend() = default;
        virtual BackendType type() const = 0;
        virtual void resize(IntPoint) = 0;
        virtual IntSize size() const = 0;
        // A conservative bound on the active clip in target pixels.
        [[nodiscard]] virtual FloatRect clipBounds() const { return FloatRect::FromSize(size().toFloat()); }
        // Premultiplied pixels from the last frame. An unavailable rectangle returns an empty bitmap.
        [[nodiscard]] virtual Bitmap capturePixels(const IntRect&) const { return {}; }
        // Renders once into transparent device pixels. An unavailable cache returns an empty function. See Graphics-Types
        [[nodiscard]] virtual CachedDrawing cacheDrawing(IntSize, const DrawToTarget&) { return {}; }
        // Makes a backend for cacheDrawing on a worker, independent of the window.
        [[nodiscard]] virtual CacheBuilderFactory cacheBuilderFactory() const { return {}; }
        // Tints cached artwork without changing its alpha. See Graphics-Types
        virtual void tintCachedDrawing(const Brush&, const Matrix3x2&) {}
        // Reuses a drawing's gradient stops across frames. See Graphics-Types
        void withGradientPalette(GradientPalette&, const std::function<void()>& draw);
        virtual void pushClip(const FloatRect& exactClipRect) = 0;
        virtual void pushClip(const PixelPath& path, const Matrix3x2* transform = nullptr) = 0;
        virtual void popClip() = 0;
        // Everything drawn until the matching pop reaches the surface as one image at this
        // opacity, rather than primitive by primitive. Two shapes that overlap inside a layer do
        // not show each other through where they cross, and a shape drawn over another inside one
        // covers it as completely as it would at full strength.
        //
        // That is the whole reason a layer exists here rather than an opacity multiplied into
        // every brush: a control tree painted at half strength through its brushes would show its
        // own surface through its own text. Pair these through ScopedCanvasOpacity rather than
        // by hand.
        virtual void pushOpacity(float opacity) = 0;
        virtual void popOpacity() = 0;

        // **A kept image** the size of the surface, named by index. Everything drawn between
        // pushImage and the matching pop goes into it instead of the surface, and drawImage puts it
        // back at an opacity. Unlike an opacity layer it outlives the frame that drew it, which is
        // what makes it worth having: a crossfade builds its next image out of its last one, so a
        // caller holds two and trades them over.
        //
        // An image spans the surface and is drawn into under the surface's own transform, so a
        // pixel keeps the address it would have had without one. A newly built image is
        // transparent; what a caller does not cover, it does not get back.
        //
        // The store belongs to the surface, so a resize and anything that discards the surface
        // empty it. hasImage is how a caller finds out that what it drew is gone and has to be
        // drawn again.
        virtual void pushImage(int index) = 0;
        virtual void popImage() = 0;
        virtual void drawImage(int index, float opacity) = 0;
        // A part of the image laid over the surface, moved by `offset`. See Graphics-Types
        virtual void drawImagePart(int index, const IntRect& part, IntPoint offset,
            float opacity) = 0;
        [[nodiscard]] virtual bool hasImage(int index) const = 0;
        // The image emptied to transparent, and built first if the store holds none of this size.
        virtual void clearImage(int index) = 0;

        // **Whether a frame starts from nothing.** Off by default: a frame otherwise keeps whatever
        // the last one left, which costs nothing and is invisible for as long as the children
        // cover every pixel. A window whose alpha is read by whoever shows it cannot rely on that:
        // a transparent base clears the whole dirty rect, content included, before the pass paints
        // it.
        virtual void setTransparentBase(bool) {}
        virtual void beginPaint(void* nativeContext, const IntRect* dirtyRect) = 0;
        virtual void endPaint(void* nativeContext, const IntRect* dirtyRect, Bitmap*& outData) = 0;
        virtual void* getNativeRenderTarget() const = 0;
        virtual void* getNativeBrush(const Brush& brush) = 0;


        // Transforms
        virtual void setTransform(const Matrix3x2& matrix) = 0;
        virtual void resetTransform() = 0;

        // Thin Abstracted Drawing Primitives
        virtual PixelView stagingView(const FloatRect& requestedRect) = 0;
        virtual void commitStagingView(const PixelView& view) = 0;
        // Lays the view over what is there, read premultiplied and scaled by opacity.
        virtual void drawPixelView(const PixelView& view, float opacity,
            BlendMode blendMode = BlendMode::SourceOver) = 0;
        // Lays each view in turn as drawPixelView does, at one opacity. See Graphics-Types
        virtual void drawPixelViews(std::span<const PixelView> views, float opacity);
        virtual void drawLine(FloatPoint pt1, FloatPoint pt2, const Brush& brush, float strokeWidth) = 0;

        virtual void drawRectangle(const FloatRect& rect, const Brush& brush, float strokeWidth) = 0;
        virtual void fillRectangle(const FloatRect& rect, const Brush&, BlendMode = BlendMode::SourceOver) = 0;

        virtual void drawRoundedRectangle(const FloatRect& rect, float radiusX, float radiusY, const Brush& brush, float strokeWidth) = 0;
        virtual void fillRoundedRectangle(const FloatRect& rect, float radiusX, float radiusY, const Brush& brush) = 0;

        virtual void drawEllipse(FloatPoint center, float radiusX, float radiusY, const Brush& brush, float strokeWidth) = 0;
        virtual void fillEllipse(FloatPoint center, float radiusX, float radiusY, const Brush& brush) = 0;

        virtual bool fillPartialRoundedRectangle(const RoundedRectangleParts& parts, const Brush& brush) = 0;
        virtual bool drawPartialRoundedRectangle(const RoundedRectangleParts& parts, const Brush& brush, float strokeWidth) = 0;

        // The shadow of `parts`, and not the shape itself. Answers false to be given the shared
        // construction instead - Canvas::castShadowDef, which asks for a Shadow layer on the
        // shape's silhouette and so arrives back at this backend's own glow.
        //
        // A backend claims it for a shadow it can answer in one piece, where handing the work
        // over beats laying the ramp down through the glow. Direct2D does: a rounded rectangle's
        // distance field is rectangles filled with gradients, stated exactly.
        virtual bool castShadow(const RoundedRectangleParts& parts, const ShadowParams&) = 0;

        virtual void fillPath(const PixelPath& path, const Brush& brush, const Matrix3x2* transform = nullptr) = 0;
        virtual void drawPath(const PixelPath& path, std::span<const PathDrawLayer> layers, const Matrix3x2* transform = nullptr) = 0;
    protected:
        [[nodiscard]] static bool isPathOutsideClip(const PixelPath& path, const Matrix3x2& toPixels,
            const FloatRect& clip, std::span<const PathDrawLayer> layers = {});
        [[nodiscard]] std::any* gradientPalette() { return m_gradientPalette; }
    private:
        std::any* m_gradientPalette{};
    };


}
