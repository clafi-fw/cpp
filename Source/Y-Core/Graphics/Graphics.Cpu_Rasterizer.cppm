export module ClaFi.Core.Graphics.Cpu_Rasterizer;

import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.Core.Graphics.Types;
import ClaFi.StdLib;

namespace ClaFi::Graphics::Cpu
{

    struct RenderEdge {
        FloatPoint p1, p2;
        float dx, dy;
        float invDy;
        float invLenSq;
        float invLen;
        float len;
        float minY, maxY;
        bool isStartCap = false;
        bool isEndCap = false;
    };

    using EdgeIndices = std::vector<std::uint32_t>;

    export class RasterBuffers
    {
    public:
        void prepareForEffect(int width, int height, bool clearMask = true);
        void prepareEdgeBuckets(const FloatRect& bounds, float padding = 1.0f);
        void rasterizeFill(const FloatRect& bounds, float outset, FillRule rule);
        void rasterizeStrokeSegment(const FloatRect& totalBox, const RenderEdge& edge, float radius, StrokeCap cap);
        // Clears and writes each row of the mask only over the columns the stroke reaches.
        void rasterizeStrokeMask(const FloatRect& bounds, float radius, StrokeCap cap);
        // Clears and writes each row of the mask only over the columns the glow reaches.
        void rasterizeGlowMask(const FloatRect& bounds, float radius, StrokeCap cap, GlowFalloff falloff);
        // The glow over the mask as it stands, each pixel keeping the greater of the two.
        void rasterizeGlowOver(const FloatRect& bounds, float radius, StrokeCap cap,
            GlowFalloff falloff);
    public:
        // The one way to composite a brush. A painter hands the brush and the parameters below
        // rather than visiting the Brush itself, so the compositing rules are stated once.
        //
        // brushTransform carries a brush into the target's coordinates - a linear gradient's
        // endpoints, a glow's light position, a radial gradient whole; null leaves it as written.
        // glowSpreadScale scales a glow's radius, which is not always the transform's own scale -
        // PixelPathPainter carries a separate one.
        //
        // useOwnMask chooses between compositing through this instance's coverage mask and
        // writing every pixel of the target. A solid color has no mask-free form, because
        // compositeSolid reads the mask directly, so a solid brush with useOwnMask false paints
        // nothing - which is what RectPainter's mask-free route did by carrying no solid branch.
        void composite(
            const PixelView& target,
            const Brush& brush,
            const Matrix3x2* brushTransform = nullptr,
            float glowSpreadScale = 1.0f,
            bool useOwnMask = true
        );
        // Draws a fill directly or in narrow bands when its brush and edges allow it.
        [[nodiscard]] bool fillPath(
            const PixelView& target,
            const Brush& brush,
            const Matrix3x2* brushTransform,
            FillRule rule,
            const FloatRect& bounds
        );
    public:
        NoAllocFloatVector mask;
        NoAllocFloatVector clipMask; // Backing allocation for setClipPath rasterization

        // Zero-Copy Pointer Optimization: Reference active mask via direct memory pointer [CP]
        const float* activeClipMaskPtr = nullptr;

        int m_clipStride{ 0 };
        bool hasActiveClip = false;
        FloatRect clipBox;
        std::vector<RenderEdge> m_edgeCache;
        int m_maskStride{ 0 };
        std::vector<BakedPathPoint> m_worldPoints;
        std::vector<BakedPathPoint> m_bakedPointsCache;
    private:
        void compositeSolid(const PixelView&, Color color);
        [[nodiscard]] bool fillGradientBands(const PixelView& target, const FloatRect& bounds,
            FillRule rule, FloatPoint startPoint, FloatPoint endPoint, std::span<const GradientStop> stops);
        static void buildGradientRamp(std::span<const GradientStop> stops, ColorAsUint* ramp);

        // The coverage of a fill row by row, eight pixels at a time, handed to the sink.
        template<typename CoverageSink>
        void walkFill(const FloatRect& bounds, float outset, FillRule rule,
            const CoverageSink& sink);

        // The stops' ramp through the mask and the clip, rowPosition(py) placing that row on it.
        template<typename RowPosition>
        static void compositeRamp(
            const PixelView& target,
            std::span<const GradientStop> stops,
            const RowPosition& rowPosition,
            const float* maskBase,
            int maskStride
        );
        // The same ramp where the color is one a row, rowPosition(py) placing the row on it.
        template<typename RowPosition>
        static void compositeRampRows(
            const PixelView& target,
            std::span<const GradientStop> stops,
            const RowPosition& rowPosition,
            const float* maskBase,
            int maskStride
        );
        static void compositeLinearGradient(
            const PixelView& target,
            FloatPoint startPoint,
            FloatPoint endPoint,
            std::span<const GradientStop> stops,
            const float* maskBase = nullptr,
            int maskStride = 0
        );
        static void compositeRadialGradient(
            const PixelView& target,
            const RadialGradient& gradient,
            const Matrix3x2& brushTransform,
            const float* maskBase = nullptr,
            int maskStride = 0
        );
        static void compositePointGlow(
            const PixelView&,
            const PointGlow& p,
            const float* maskBase = nullptr,
            int maskStride = 0
        );
    private:
        // Columns of one row of the mask, `left` to `right`.
        struct MaskRun
        {
            int left{};
            int right{};
            [[nodiscard]] int width() const { return right - left; }
        };
        struct MaskRows;
    private:
        template<typename Coverage>
        void rasterizeEdge(const FloatRect& bounds, const RenderEdge& edge, float radius,
            StrokeCap cap, float capExtension, float coverageRadius, const Coverage& coverage);
        static FloatRect calculateEdgeBounds(const RenderEdge& edge, float radius, FloatRect bounds);
        const EdgeIndices& edgeIndices(int y, int topOffset);
        // Clears what `left` to `right` adds to the run of `row` and takes it into the run.
        void claimMaskRun(int row, int left, int right, int maskLeft);
        // The columns `left` to `right` of mask row `row` that hold coverage.
        [[nodiscard]] MaskRun coveredRun(int row, int left, int right) const;
    private:
        // The ramp carries one entry per 1/256th of the stops' 0..1 range, plus one for 1 itself,
        // so a position clamped to 0..1 and scaled by 256 indexes it.
        static constexpr int k_gradientRampLast = 256;
        // One bucket per scanline of the last prepareEdgeBuckets() bounds, holding the indices
        // into m_edgeCache whose padded vertical extent covers that scanline.
        std::vector<EdgeIndices> m_edgeBuckets;
        // The run each mask row was cleared and written over; empty while all of it holds coverage.
        std::vector<MaskRun> m_maskRuns;
    };

    // Each drawing thread owns its path scratch space and current clip.
    export extern thread_local RasterBuffers g_rasterBuffers;

    // Restores the thread's clip after a nested canvas has finished painting.
    export class HeldRasterClip
    {
    public:
        HeldRasterClip();
        HeldRasterClip(const HeldRasterClip&) = delete;
        HeldRasterClip& operator=(const HeldRasterClip&) = delete;
        ~HeldRasterClip();
    private:
        bool m_active{};
        const float* m_mask{};
        FloatRect m_box{};
        int m_stride{};
    };
}
