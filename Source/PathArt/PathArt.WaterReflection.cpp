module ClaFi.PathArt.WaterReflection;

import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Cpu.Canvas;
import ClaFi.Core.Graphics.Cpu_Rasterizer;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    using namespace ::ClaFi::Graphics;

    namespace
    {
        // Each row's shift is two waves, the second this share of the first.
        constexpr float k_secondWaveShare{ 0.4f };
        // How often each wave and the rows' shading run, in turns a cycle.
        constexpr float k_firstWaveTurns{ 13.0f };
        constexpr float k_secondWaveTurns{ 21.0f };
        constexpr float k_shadingTurns{ 9.0f };
        // The surface's kept images off the CPU: the still part, and each frame's whole mirror.
        constexpr int k_stillImage{ 6 };
        constexpr int k_mirrorImage{ 7 };

        // How the ripples move and shade one row.
        struct RowRipple
        {
            float shift; // sideways, in the frame's pixels
            float opacity;
        };

        // A run of the surface's rows laid into the water with one shift and one opacity.
        struct Strip
        {
            int top;
            int bottom;
            int shift;
            int opacity; // in 256ths
        };

        // The CPU rasterizer's clip as it stands, put back when this goes.
        class HeldRasterClip
        {
        public:
            HeldRasterClip() = default;
            HeldRasterClip(const HeldRasterClip&) = delete;
            HeldRasterClip& operator=(const HeldRasterClip&) = delete;
            ~HeldRasterClip();
        private:
            bool m_active{ Cpu::g_rasterBuffers.hasActiveClip };
            const float* m_mask{ Cpu::g_rasterBuffers.activeClipMaskPtr };
            FloatRect m_box{ Cpu::g_rasterBuffers.clipBox };
            int m_stride{ Cpu::g_rasterBuffers.m_clipStride };
        };

        // The frame's rows from `top` down, on a canvas whose top row is that row.
        [[nodiscard]] SceneFrame bandFrame(Canvas&, const SceneFrame&, float top);
        // The row at `y` of a band of water from `top` to `bottom`, all in the frame's pixels.
        [[nodiscard]] RowRipple rippleAt(const Ripples&, float y, float top, float bottom,
            float unit);
        // The parts drawn as they are, clipped to the water and faded, with no ripples.
        void drawStillMirror(const SceneFrame&, const PixelPath& water,
            const WaterReflection::Drawing& still, const WaterReflection::Drawing& moving,
            float opacity);
    }

    float rippleShiftAt(const Ripples& ripples, const SceneFrame& frame, const float y)
    {
        return rippleAt(ripples, y, ripples.top, frame.height, frame.unit).shift;
    }

    void drawWaterSparkle(const SceneFrame& frame, const Ripples& ripples, const FloatPoint center,
        const float halfWidth, const float thickness, const Color color)
    {
        const float top = center.y - thickness * 0.5f;
        const float bottom = center.y + thickness * 0.5f;
        PixelPath sparkle;
        for (float row = std::floor(top); row < bottom; row += 1.0f)
        {
            const float sliceTop = std::max(row, top);
            const float sliceBottom = std::min(row + 1.0f, bottom);
            const float shift = rippleShiftAt(ripples, frame, row + 0.5f);
            sparkle.moveTo(center.x - halfWidth + shift, sliceTop);
            sparkle.lineTo(center.x + halfWidth + shift, sliceTop);
            sparkle.lineTo(center.x + halfWidth + shift, sliceBottom);
            sparkle.lineTo(center.x - halfWidth + shift, sliceBottom);
            sparkle.close();
        }
        fillShape(frame, sparkle, SolidColor{ color });
    }

    void paintWaterFleck(const SceneFrame& frame, const FloatPoint center, const float halfWidth,
        const float thickness, const float phase, const Color ink, const bool glowing, const Ripples* ripples)
    {
        if (ink.alpha == 0)
            return;
        const float bend = 0.18f * halfWidth * std::sin(k_2Pi * phase);
        const float upper = bend - thickness;
        const float lower = bend + thickness;
        const float shift = ripples ? rippleShiftAt(*ripples, frame, center.y) : 0.0f;
        // Each quadratic reaches half its control height at the middle of the fleck.
        const auto control = [&](const float height) -> FloatPoint {
            const float offset = ripples ? rippleShiftAt(*ripples, frame, center.y + 0.5f * height) - shift : 0.0f;
            return { 2 * offset, height };
        };
        PixelPath fleck;
        fleck.moveTo(-halfWidth, 0);
        fleck.quadTo(control(lower), { halfWidth, 0 });
        fleck.quadTo(control(upper), { -halfWidth, 0 });
        fleck.close();
        const Matrix3x2 place = frame.toCanvas * Matrix3x2::Translation(center.x + shift, center.y);
        if (glowing)
        {
            const float reach = (thickness / 0.875f) * 3.4f;
            const PathDrawLayer halo = PathDrawLayer::OuterGlow(ink.faded(0.40f), reach,
                StrokeCap::Round, GlowFalloff::Smooth);
            frame.canvas.drawPath(fleck, { halo, PathDrawLayer::Fill(ink) }, &place);
        }
        else
            frame.canvas.fillPath(fleck, ink, &place);
    }

    void drawGlitterPathGlow(const SceneFrame& frame, const FloatPoint far, const FloatPoint near,
        const Color glow)
    {
        if (glow.alpha == 0)
            return;
        constexpr int k_glowCount{ 7 };
        for (int i = 0; i != k_glowCount; ++i)
        {
            const float along = (static_cast<float>(i) + 0.5f) / k_glowCount;
            drawGlow(frame, FloatPoint::between(far, near, along), (6.0f + 40.0f * along)
                * frame.unit, glow.faded(0.3f), 0.45f);
        }
    }

    void drawGlitterPathSource(const SceneFrame& frame, const FloatPoint far, const FloatPoint near,
        const Color glow, const int sparkleCount, const WaterSparkleDrawing& drawSparkle)
    {
        drawGlitterPathGlow(frame, far, near, glow);
        for (int i = 0; i < sparkleCount; ++i)
        {
            const float nudge = 0.8f * (pseudoRandom(i, 51.0f) - 0.5f);
            const float along = std::pow((static_cast<float>(i) + 0.5f + nudge)
                / static_cast<float>(sparkleCount), 0.7f);
            const FloatPoint middle = FloatPoint::between(far, near, along);
            const float spread = (2.0f + 80.0f * along * along) * frame.unit;
            const float across = fractionalPart(static_cast<float>(i) * 0.618034f
                + 0.08f * pseudoRandom(i, 52.0f));
            const float x = middle.x + (across - 0.5f) * 2.0f * spread;
            drawSparkle({ x, middle.y }, along, i);
        }
    }

    namespace
    {
        void drawGlitterTrail(const SceneFrame& frame, const float cycleTime, const FloatPoint far,
            const FloatPoint near, const Color glow, const Color sparkle, const auto& drawSparkle)
        {
            constexpr int k_sparkleCount{ 150 };
            drawGlitterPathSource(frame, far, near, glow, k_sparkleCount,
                [&](FloatPoint center, float along, int i) {
                    const float angle = cycleTime * k_2Pi * std::round(
                        14.0f + 12.0f * pseudoRandom(i, 53.0f)) + static_cast<float>(i) * 2.1f;
                    const float twinkle = std::sin(angle);
                    if (twinkle <= 0.0f)
                        return;
                    const float halfWidth = (1.0f + 7.0f * along) * frame.unit;
                    const float thickness = (0.4f + 1.1f * along) * frame.unit;
                    const Color color = sparkle.faded(0.75f * std::min(1.0f, twinkle * 1.4f));
                    drawSparkle(center, halfWidth, thickness, i, color, 2 * fractionalPart(angle / k_2Pi));
                });
        }
    }

    void drawGlitterPath(const SceneFrame& frame, const Ripples& ripples, const FloatPoint far,
        const FloatPoint near, const Color glow, const Color sparkle)
    {
        drawGlitterTrail(frame, ripples.cycleTime, far, near, glow, sparkle,
            [&](FloatPoint center, float halfWidth, float thickness, int, Color color, float phase) {
                paintWaterFleck(frame, center, halfWidth, thickness, phase, color, true, &ripples);
            });
    }

    void drawGlitterPathSource(const SceneFrame& frame, const float cycleTime, const FloatPoint far,
        const FloatPoint near, const Color glow, const Color sparkle, const WaterSparkleShape& shape)
    {
        drawGlitterTrail(frame, cycleTime, far, near, glow, sparkle,
            [&](FloatPoint center, float halfWidth, float thickness, int index, Color color, float) {
                fillShape(frame, shape(halfWidth, thickness, index), SolidColor{ color },
                    Matrix3x2::Translation(center));
            });
    }

    // WaterReflection

    WaterReflection::WaterReflection() = default;

    WaterReflection::~WaterReflection() = default;

    void WaterReflection::forget()
    {
        m_kept = false;
        m_stillImageKept = false;
    }

    void WaterReflection::draw(const SceneFrame& frame, const PixelPath& water,
        const Drawing& still, const Drawing& moving, const Ripples& ripples)
    {
        const IBackend* backend = frame.canvas.backend();
        if (backend == nullptr)
            return;
        if (backend->type() == BackendType::Cpu)
            drawRows(frame, water, still, moving, ripples);
        else
            drawStrips(frame, water, still, moving, ripples);
    }

    void WaterReflection::drawRows(const SceneFrame& frame, const PixelPath& water,
        const Drawing& still, const Drawing& moving, const Ripples& ripples)
    {
        Canvas& canvas = frame.canvas;
        const float top = std::floor(ripples.top);
        const IntSize size = {
            static_cast<int>(std::ceil(frame.width)),
            static_cast<int>(std::ceil(frame.height - top))
        };
        if (size.x <= 0 || size.y <= 0)
            return;
        if (!m_kept || size != m_keptSize || top != m_keptTop)
            keep(frame, water, still, top);

        // Ripples sample other columns, always within the same row.
        const IntRect mirrorRows = { 0, m_waterBounds.top, size.x, m_waterBounds.bottom };
        Bitmap* mirrored = nullptr;
        {
            const HeldRasterClip heldClip{};
            m_mirrorCanvas->beginPaint(nullptr, mirrorRows);
            if (still)
                m_mirrorCanvas->drawBitmap(m_still, {});
            moving(bandFrame(*m_mirrorCanvas, frame, top));
            m_mirrorCanvas->endPaint(nullptr, mirrorRows, mirrored);
        }
        if (m_waterBounds.empty())
        {
            return;
        }

        const float bottom = top + static_cast<float>(size.y);
        const Color* source = mirrored->data();
        Color* target = m_rippled.data();
        // **The rows are the surface's own, and each writes only itself**, so a band wide enough to
        // be worth the waking is worked in stripes across the cores. A band over little water is
        // worked through on this thread, where the helpers' waking would cost more than the rows.
        constexpr std::size_t k_spreadFromPixels{ 1000000 };
        constexpr int k_stripeRows{ 64 };
        // One stripe over the whole band runs on this thread alone.
        const int stripeRows = m_coveredPixels >= k_spreadFromPixels
            ? k_stripeRows : m_waterBounds.height();
        const int stripeCount = (m_waterBounds.height() + stripeRows - 1) / stripeRows;
        spreadOverCores(stripeCount, [&](const int stripe) {
            const int firstRow = m_waterBounds.top + stripe * stripeRows;
            const int endRow = std::min(firstRow + stripeRows, m_waterBounds.bottom);
            std::array<std::uint32_t, 256> scaleOfCoverage{}; // in 256ths, once a row
            for (int row = firstRow; row != endRow; ++row)
            {
                const ColumnSpan span = m_waterSpans[static_cast<std::size_t>(row)];
                if (span.first > span.last)
                    continue;
                const RowRipple ripple = rippleAt(ripples, top + static_cast<float>(row), top,
                    bottom, frame.unit);
                const int shift = static_cast<int>(std::lround(ripple.shift));
                const std::uint32_t rowOpacity = static_cast<std::uint32_t>(
                    std::clamp(ripple.opacity, 0.0f, 1.0f) * 256.0f);
                for (std::uint32_t coverage = 0; coverage != scaleOfCoverage.size(); ++coverage)
                    scaleOfCoverage[coverage] = rowOpacity * coverage / 255;

                const std::size_t rowStart = static_cast<std::size_t>(row)
                    * static_cast<std::size_t>(size.x);
                const Color* sourceRow = source + rowStart;
                Color* targetRow = target + static_cast<std::ptrdiff_t>(row - m_waterBounds.top)
                    * m_rippled.stride();
                const std::uint8_t* coverageRow = m_waterCoverage.data() + rowStart;
                // Premultiplied, so all four channels scale alike: blue with red, green with
                // alpha.
                const auto scaled = [&](const Color color, const std::uint8_t coverage) {
                    const std::uint32_t pixel = std::bit_cast<std::uint32_t>(color);
                    const std::uint32_t scale = scaleOfCoverage[coverage];
                    const std::uint32_t blueRed = (((pixel & 0x00FF00FFu) * scale) >> 8)
                        & 0x00FF00FFu;
                    const std::uint32_t greenAlpha = (((pixel >> 8) & 0x00FF00FFu) * scale)
                        & 0xFF00FF00u;
                    return std::bit_cast<Color>(blueRed | greenAlpha);
                };
                // A column whose source lies past the band's side repeats that side's pixel.
                const int firstInside = std::max(span.first, shift);
                const int lastInside = std::min(span.last, size.x - 1 + shift);
                for (int x = span.first; x <= span.last && x < firstInside; ++x)
                {
                    targetRow[x - m_waterBounds.left] = scaled(sourceRow[0], coverageRow[x]);
                }
                for (int x = firstInside; x <= lastInside; ++x)
                {
                    targetRow[x - m_waterBounds.left] = scaled(sourceRow[x - shift], coverageRow[x]);
                }
                for (int x = std::max(span.first, lastInside + 1); x <= span.last; ++x)
                {
                    targetRow[x - m_waterBounds.left] = scaled(sourceRow[size.x - 1], coverageRow[x]);
                }
            }
        });
        const FloatPoint at = frame.toCanvas.transform({ 0.0f, top });
        const FloatPoint waterAt = FloatPoint{ std::floor(at.x), std::floor(at.y) }
            + m_waterBounds.topLeft().toFloat();
        const PixelView waterView = m_rippled.pixelView(waterAt, canvas.clipBox());
        canvas.drawPixelViews(std::array{ waterView });
    }


    // **The still part is drawn once into its image**, and each frame's mirror is that image with
    // the moving parts over it. A backend that cannot build the images draws the still mirror.
    // With no still part the still image is left alone, for a reflection that has one.
    void WaterReflection::drawStrips(const SceneFrame& frame, const PixelPath& water,
        const Drawing& still, const Drawing& moving, const Ripples& ripples)
    {
        Canvas& canvas = frame.canvas;
        const bool hasStill = static_cast<bool>(still);
        if (hasStill && (!m_stillImageKept || !canvas.hasImage(k_stillImage)))
        {
            canvas.clearImage(k_stillImage);
            m_stillImageKept = canvas.hasImage(k_stillImage);
            if (m_stillImageKept)
            {
                const ScopedCanvasImage into{ canvas, k_stillImage };
                still(frame);
            }
        }
        canvas.clearImage(k_mirrorImage);
        if ((hasStill && !m_stillImageKept) || !canvas.hasImage(k_mirrorImage))
        {
            drawStillMirror(frame, water, still, moving, ripples.opacity);
            return;
        }
        {
            const ScopedCanvasImage into{ canvas, k_mirrorImage };
            if (hasStill)
                canvas.drawImage(k_stillImage, 1.0f);
            moving(frame);
        }

        // Rows are the surface's, so the ripples are as fine as its pixels at any scale.
        const Matrix3x2 toSurface = canvas.transform() * frame.toCanvas;
        const float surfacePerFrame = toSurface.getScaleFactor();
        const FloatPoint bandTopLeft = toSurface.transform({ 0.0f, ripples.top });
        const FloatPoint bandBottomRight = toSurface.transform({ frame.width, frame.height });
        const int left = static_cast<int>(std::floor(bandTopLeft.x));
        const int right = static_cast<int>(std::ceil(bandBottomRight.x));
        const int firstRow = static_cast<int>(std::floor(bandTopLeft.y));
        const int endRow = static_cast<int>(std::ceil(bandBottomRight.y));
        const auto lay = [&](const Strip& strip) {
            if (strip.bottom <= strip.top || strip.opacity <= 0)
                return;
            canvas.drawImagePart(k_mirrorImage, { left, strip.top, right, strip.bottom },
                { strip.shift, 0 }, static_cast<float>(strip.opacity) / 256.0f);
        };

        canvas.pushClip(water, &frame.toCanvas);
        Strip pending = { firstRow, firstRow, 0, 0 };
        for (int row = firstRow; row < endRow; ++row)
        {
            const float y = ripples.top
                + (static_cast<float>(row) - bandTopLeft.y) / surfacePerFrame;
            const RowRipple ripple = rippleAt(ripples, y, ripples.top, frame.height, frame.unit);
            const int shift = static_cast<int>(std::lround(ripple.shift * surfacePerFrame));
            const int opacity = static_cast<int>(std::clamp(ripple.opacity, 0.0f, 1.0f) * 256.0f);
            if (shift == pending.shift && opacity == pending.opacity)
            {
                pending.bottom = row + 1;
                continue;
            }
            lay(pending);
            pending = { row, row + 1, shift, opacity };
        }
        lay(pending);
        canvas.popClip();
    }

    // The water's coverage is drawn as white on clear, and its alpha read per pixel.
    void WaterReflection::keep(const SceneFrame& frame, const PixelPath& water,
        const Drawing& still, const float top)
    {
        const HeldRasterClip heldClip{};
        const IntSize size = {
            static_cast<int>(std::ceil(frame.width)),
            static_cast<int>(std::ceil(frame.height - top))
        };
        const IntRect whole = { 0, 0, size.x, size.y };
        auto backend = std::make_unique<Cpu::CpuBackend>(size);
        backend->setTransparentBase(true);
        m_mirrorCanvas = std::make_unique<Canvas>(std::move(backend));

        Bitmap* drawn = nullptr;
        m_mirrorCanvas->beginPaint(nullptr, whole);
        const SceneFrame band = bandFrame(*m_mirrorCanvas, frame, top);
        fillShape(band, water, SolidColor{ Color{ 0xFFFFFFFF } });
        m_mirrorCanvas->endPaint(nullptr, whole, drawn);
        const std::size_t pixelCount = static_cast<std::size_t>(size.x)
            * static_cast<std::size_t>(size.y);
        m_waterCoverage.assign(pixelCount, 0);
        m_waterSpans.assign(static_cast<std::size_t>(size.y), ColumnSpan{ 0, -1 });
        m_waterBounds = { size.x, size.y, 0, 0 };
        m_coveredPixels = 0;
        for (int row = 0; row != size.y; ++row)
        {
            ColumnSpan& span = m_waterSpans[static_cast<std::size_t>(row)];
            const std::size_t rowStart = static_cast<std::size_t>(row)
                * static_cast<std::size_t>(size.x);
            for (int x = 0; x != size.x; ++x)
            {
                const std::size_t index = rowStart + static_cast<std::size_t>(x);
                const std::uint8_t coverage = drawn->data()[index].alpha;
                m_waterCoverage[index] = coverage;
                if (coverage == 0)
                    continue;
                if (span.first > span.last)
                    span.first = x;
                span.last = x;
            }
            if (span.first <= span.last)
            {
                m_waterBounds.left = std::min(m_waterBounds.left, span.first);
                m_waterBounds.right = std::max(m_waterBounds.right, span.last + 1);
                m_waterBounds.top = std::min(m_waterBounds.top, row);
                m_waterBounds.bottom = row + 1;
                m_coveredPixels += static_cast<std::size_t>(span.last - span.first + 1);
            }
        }
        if (m_waterBounds.empty())
        {
            m_waterBounds = {};
        }
        if (still)
        {
            m_mirrorCanvas->beginPaint(nullptr, whole);
            still(band);
            m_mirrorCanvas->endPaint(nullptr, whole, drawn);
            m_still = *drawn;
        }
        else
        {
            m_still = {};
        }
        m_rippled = Bitmap{ m_waterBounds.dimensions() };
        m_rippled.pixelView().fill(Color{});

        m_keptSize = size;
        m_keptTop = top;
        m_kept = true;
    }

    namespace
    {
        // HeldRasterClip

        HeldRasterClip::~HeldRasterClip()
        {
            Cpu::g_rasterBuffers.hasActiveClip = m_active;
            Cpu::g_rasterBuffers.activeClipMaskPtr = m_mask;
            Cpu::g_rasterBuffers.clipBox = m_box;
            Cpu::g_rasterBuffers.m_clipStride = m_stride;
        }

        SceneFrame bandFrame(Canvas& canvas, const SceneFrame& frame, const float top)
        {
            return {
                .canvas = canvas,
                .width = frame.width,
                .height = frame.height,
                .unit = frame.unit,
                .toCanvas = Matrix3x2::Translation(0.0f, -top)
            };
        }

        RowRipple rippleAt(const Ripples& ripples, const float y, const float top,
            const float bottom, const float unit)
        {
            const float phase = ripples.cycleTime * k_2Pi;
            const float nearness = (y - top) / (bottom - top);
            const float rowInUnits = y / unit;
            const float reachInUnits = ripples.farReach
                + (ripples.nearReach - ripples.farReach) * nearness;
            const float wave = std::sin(rowInUnits * 0.81f / (0.4f + nearness)
                + phase * k_firstWaveTurns)
                + k_secondWaveShare * std::sin(rowInUnits * 2.34f - phase * k_secondWaveTurns);
            const float shading = 1.0f - ripples.shadingDepth * 0.5f * (1.0f + std::sin(
                rowInUnits * 1.62f / (0.3f + nearness) + phase * k_shadingTurns));
            return {
                .shift = reachInUnits * unit * wave,
                .opacity = ripples.opacity * shading
            };
        }

        void drawStillMirror(const SceneFrame& frame, const PixelPath& water,
            const WaterReflection::Drawing& still, const WaterReflection::Drawing& moving,
            const float opacity)
        {
            Canvas& canvas = frame.canvas;
            canvas.pushClip(water, &frame.toCanvas);
            canvas.pushOpacity(opacity);
            if (still)
                still(frame);
            moving(frame);
            canvas.popOpacity();
            canvas.popClip();
        }
    }
}
