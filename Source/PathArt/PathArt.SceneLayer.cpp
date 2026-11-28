module;
#include <immintrin.h>
module ClaFi.PathArt.SceneLayer;

import ClaFi.PathArt.Scene;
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
        // Rows kept as one band, each band cut to its own drawn columns and laid in with one blit.
        constexpr int k_bandRows{ 32 };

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

        // The smallest rect holding every pixel not clear in rows `top` to `bottom` of the bitmap.
        [[nodiscard]] IntRect drawnArea(const Bitmap&, int top, int bottom);
        // The pixels of `area` copied out of the bitmap.
        [[nodiscard]] Bitmap copied(const Bitmap&, const IntRect& area);
        void filterBand(const Bitmap& source, const PixelView& target, int leftWeight, int topWeight);
        void transformBand(const Bitmap& source, FloatPoint at, const PixelView& target, const Matrix3x2& inverse);
    }

    // SceneLayer

    SceneLayer::SceneLayer(const Drawing drawing, const Sampling sampling)
        :
        m_drawing{ drawing },
        m_sampling{ sampling }
    {
    }

    // The CPU rasterizer's clip is one state for every canvas, and this may run in the middle of
    // a paint, so the clip that paint stated is held across the drawing.
    void SceneLayer::prepare(const SceneParams& params)
    {
        const Matrix3x2 sceneToPixels = params.transform
            * Matrix3x2::Translation(params.bounds.topLeft());
        const FloatPoint frameSize = { params.bounds.width(), params.bounds.height() };
        const bool gpu = params.backend == BackendType::Direct2D && m_sampling == Sampling::Bilinear
            && !params.bounds.empty() && sceneToPixels.a > 0 && sceneToPixels.d > 0
            && sceneToPixels.b == 0 && sceneToPixels.c == 0;
        if (gpu && m_gpuPrepared && sceneToPixels == m_sceneToPixels && frameSize == m_frameSize)
        {
            return;
        }
        m_gpuDrawing = {};
        m_gpuPrepared = gpu;
        if (params.backend != BackendType::Cpu)
        {
            m_sceneToPixels = sceneToPixels;
            m_frameSize = frameSize;
            m_kept = false;
            m_bands.clear();
            return;
        }

        if (m_kept && sceneToPixels == m_sceneToPixels && frameSize == m_frameSize)
            return;

        const IntRect scene = params.transform.mapRect(params.bounds).roundedOut();
        if (scene.empty())
        {
            m_kept = false;
            m_bands.clear();
            return;
        }

        const HeldRasterClip heldClip{};
        auto backend = std::make_unique<Cpu::CpuBackend>(IntSize{ scene.width(), scene.height() });
        backend->setTransparentBase(true);
        Canvas canvas{ std::move(backend) };
        const IntRect whole = { 0, 0, scene.width(), scene.height() };
        canvas.beginPaint(nullptr, whole);
        const FloatPoint sceneCorner = scene.topLeft().toFloat();
        canvas.setTransform(Matrix3x2::Translation(-sceneCorner.x, -sceneCorner.y)
            * params.transform);
        m_drawing(SceneFrame::FromBounds(canvas, params.bounds));
        Bitmap* drawn = nullptr;
        canvas.endPaint(nullptr, whole, drawn);

        m_bands.clear();
        const bool filtered = m_sampling == Sampling::Bilinear;
        const int border = filtered ? 1 : 0;
        for (int top = 0; top < scene.height() + border; top += k_bandRows)
        {
            const int bottom = std::min(top + k_bandRows, scene.height() + border);
            IntRect area = drawnArea(*drawn, std::max(0, top - border), std::min(bottom, scene.height()));
            if (area.empty())
                continue;
            if (filtered)
            {
                // The preceding row and column supply the other three samples at a fractional shift.
                area.right += 1;
                area.bottom = std::min(bottom, area.bottom + 1);
                area.top = std::max(top, area.top);
            }
            const IntRect source{ area.left - border, area.top - border, area.right, area.bottom };
            m_bands.push_back({ copied(*drawn, source), sceneCorner + area.topLeft().toFloat() });
        }
        m_sceneToPixels = sceneToPixels;
        m_frameSize = frameSize;
        m_kept = true;
    }

    void SceneLayer::draw(const SceneFrame& frame, const FloatPoint shift) const
    {
        if (m_gpuPrepared && frame.canvas.backend()->type() == BackendType::Direct2D
            && FloatPoint{ frame.width, frame.height } == m_frameSize && drawGpu(frame, shift))
        {
            return;
        }
        const Matrix3x2 frameToPixels = frame.canvas.transform() * frame.toCanvas;
        // The frame may stand whole pixels away from the one kept, on this canvas or another.
        const FloatPoint offset = {
            frameToPixels.e - m_sceneToPixels.e,
            frameToPixels.f - m_sceneToPixels.f
        };
        const bool sameFrame = m_kept
            && frame.canvas.backend()->type() == BackendType::Cpu
            && FloatPoint{ frame.width, frame.height } == m_frameSize;
        const bool fits = sameFrame
            && frameToPixels.a == m_sceneToPixels.a && frameToPixels.b == m_sceneToPixels.b
            && frameToPixels.c == m_sceneToPixels.c && frameToPixels.d == m_sceneToPixels.d
            && (m_sampling == Sampling::Bilinear || (offset.x == std::round(offset.x) && offset.y == std::round(offset.y)));
        if (!fits)
        {
            if (sameFrame && m_sampling == Sampling::Bilinear && drawTransformed(frame, frameToPixels, shift))
                return;
            const bool shifted = shift.x != 0.0f || shift.y != 0.0f;
            m_drawing(shifted ? frame.within(Matrix3x2::Translation(shift)) : frame);
            return;
        }
        const FloatPoint pixelShift = frameToPixels.transformVector(shift);
        // The bands stand in rows of their own, which the CPU backend lays in on several cores.
        std::vector<PixelView> views;
        views.reserve(m_bands.size());
        // Bands occupy device pixels. The backend clips their final blit to the active paint area.
        const FloatRect canvasClip = FloatRect::FromDimensions({}, frame.canvas.backend()->size().toFloat());
        if (m_sampling == Sampling::Nearest)
        {
            const FloatPoint at = offset + FloatPoint{ std::round(pixelShift.x), std::round(pixelShift.y) };
            for (const Band& band : m_bands)
                views.push_back(band.pixels.pixelView(band.at + at, canvasClip));
        }
        else
        {
            const FloatPoint displacement = pixelShift + offset;
            const FloatPoint whole{ std::floor(displacement.x), std::floor(displacement.y) };
            const FloatPoint fraction = displacement - whole;
            const int leftWeight = static_cast<int>(std::round(fraction.x * 256));
            const int topWeight = static_cast<int>(std::round(fraction.y * 256));
            if (leftWeight == 0 && topWeight == 0)
            {
                for (const Band& band : m_bands)
                {
                    // The first row and column are the preceding samples for fractional shifts.
                    const FloatPoint at = band.at + whole;
                    const PixelView padded = band.pixels.pixelView(at - FloatPoint{ 1, 1 }, canvasClip);
                    views.push_back(padded.subView({ at.x, at.y, padded.right(), padded.bottom() }));
                }
                frame.canvas.drawPixelViews(views);
                return;
            }
            // All views live through the blit. Each drawing thread reuses its own storage across layers.
            thread_local BitmapData scratch;
            std::size_t count = 0;
            for (const Band& band : m_bands)
                count += static_cast<std::size_t>(band.pixels.width() - 1) * (band.pixels.height() - 1);
            scratch.growTo(count);
            std::size_t first = 0;
            for (const Band& band : m_bands)
            {
                const IntSize size{ band.pixels.width() - 1, band.pixels.height() - 1 };
                const FloatRect bounds = FloatRect::FromDimensions(band.at + whole, size.toFloat());
                views.emplace_back(bounds, canvasClip, ScanLines{ scratch.data() + first, size.x, size.x, size.y });
                first += static_cast<std::size_t>(size.x) * size.y;
            }
            spreadOverCores(static_cast<int>(views.size()), [&](const int i) {
                filterBand(m_bands[i].pixels, views[i], leftWeight, topWeight);
            });
        }
        frame.canvas.drawPixelViews(views);
    }

    bool SceneLayer::drawGpu(const SceneFrame& frame, const FloatPoint shift) const
    {
        const Matrix3x2& transform = frame.canvas.transform();
        if (transform.a != m_sceneToPixels.a || transform.d != m_sceneToPixels.d
            || transform.b != 0 || transform.c != 0)
        {
            return false;
        }
        IBackend& backend = *frame.canvas.backend();
        // Align the neutral pose to the original device pixel grid, including fractional window origins.
        const FloatPoint offset = { m_sceneToPixels.e - std::floor(m_sceneToPixels.e),
            m_sceneToPixels.f - std::floor(m_sceneToPixels.f) };
        const Matrix3x2 scale = Matrix3x2::Scale(m_sceneToPixels.a, m_sceneToPixels.d);
        const Matrix3x2 placement = frame.toCanvas * Matrix3x2::Translation(shift)
            * Matrix3x2::Scale(1 / scale.a, 1 / scale.d) * Matrix3x2::Translation(-offset.x, -offset.y);
        if (m_gpuDrawing && m_gpuDrawing(backend, placement))
        {
            return true;
        }
        m_gpuDrawing = {};
        const FloatPoint end = scale.transform(m_frameSize) + offset;
        constexpr float k_sizeLimit = static_cast<float>(std::numeric_limits<int>::max());
        if (!(end.x < k_sizeLimit && end.y < k_sizeLimit))
        {
            return false;
        }
        const IntSize size = { static_cast<int>(std::ceil(end.x)), static_cast<int>(std::ceil(end.y)) };
        m_gpuDrawing = backend.cacheDrawing(size, [&](std::unique_ptr<IBackend> target) {
            Canvas canvas{ std::move(target) };
            const SceneFrame recording = { canvas, frame.width, frame.height, frame.unit,
                Matrix3x2::Translation(offset) * scale };
            m_drawing(recording);
        });
        return m_gpuDrawing && m_gpuDrawing(backend, placement);
    }

    bool SceneLayer::drawTransformed(const SceneFrame& frame, const Matrix3x2& moved, const FloatPoint shift) const
    {
        const Matrix3x2& kept = m_sceneToPixels;
        const float keptArea = kept.a * kept.d - kept.b * kept.c;
        if (keptArea == 0)
            return false;
        const Matrix3x2 pixelToScene{ kept.d / keptArea, -kept.b / keptArea, -kept.c / keptArea, kept.a / keptArea };
        Matrix3x2 placement = moved * pixelToScene;
        // Camera roll keeps a row at its prepared scale. Street parallax also shifts and stretches successive rows.
        if (placement.a < .995f || std::abs(placement.a * placement.a + placement.b * placement.b - 1) > .000002f
            || std::abs(placement.c + placement.b) > .05f || std::abs(placement.d - placement.a) > .05f)
            return false;

        const FloatPoint translation = moved.transform(shift) - placement.transformVector({ kept.e, kept.f });
        placement.e = translation.x;
        placement.f = translation.y;
        const float areaScale = placement.a * placement.d - placement.b * placement.c;
        const Matrix3x2 inverse = Matrix3x2{ placement.d / areaScale, -placement.b / areaScale,
            -placement.c / areaScale, placement.a / areaScale }
            * Matrix3x2::Translation(-translation.x, -translation.y);
        const FloatRect clip = FloatRect::FromDimensions({}, frame.canvas.backend()->size().toFloat());
        std::vector<IntRect> areas;
        areas.reserve(m_bands.size());
        std::size_t count = 0;
        for (const Band& band : m_bands)
        {
            const FloatPoint half{ .5f * (band.pixels.width() - 1), .5f * (band.pixels.height() - 1) };
            const FloatPoint center = placement.transform(band.at + half - FloatPoint{ .5f, .5f });
            const FloatPoint extent{ placement.a * half.x + std::abs(placement.c) * half.y,
                std::abs(placement.b) * half.x + placement.d * half.y };
            IntRect area = FloatRect::intersection({ center.x - extent.x, center.y - extent.y,
                center.x + extent.x, center.y + extent.y }, clip).roundedOut();
            if (area.empty())
                area = {};
            count += static_cast<std::size_t>(area.width()) * area.height();
            areas.push_back(area);
        }
        if (count == 0)
            return true;
        thread_local BitmapData scratch;
        scratch.growTo(count);
        std::vector<PixelView> views;
        views.reserve(areas.size());
        std::size_t first = 0;
        for (const IntRect& area : areas)
        {
            views.emplace_back(area.toFloat(), clip, ScanLines{ scratch.data() + first,
                area.width(), area.width(), area.height() });
            first += static_cast<std::size_t>(area.width()) * area.height();
        }
        spreadOverCores(static_cast<int>(views.size()), [&](const int i) {
            transformBand(m_bands[i].pixels, m_bands[i].at, views[i], inverse);
        });
        frame.canvas.drawPixelViews(views);
        return true;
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

        // A row is searched from each end for its first pixel that is not clear, so a covered row
        // costs two pixels and only a clear one is read through.
        IntRect drawnArea(const Bitmap& bitmap, const int top, const int bottom)
        {
            const auto isDrawn = [](const Color& pixel) {
                return pixel.alpha != 0;
            };
            IntRect area = { bitmap.width(), bottom, 0, top };
            for (int y = top; y != bottom; ++y)
            {
                const Color* rowStart = bitmap.data()
                    + static_cast<std::ptrdiff_t>(y) * bitmap.stride();
                const Color* rowEnd = rowStart + bitmap.width();
                const Color* first = std::find_if(rowStart, rowEnd, isDrawn);
                if (first == rowEnd)
                    continue;
                const Color* last = std::find_if(std::make_reverse_iterator(rowEnd),
                    std::make_reverse_iterator(first), isDrawn).base();
                area.left = std::min(area.left, static_cast<int>(first - rowStart));
                area.right = std::max(area.right, static_cast<int>(last - rowStart));
                area.top = std::min(area.top, y);
                area.bottom = y + 1;
            }
            return area.left < area.right ? area : IntRect{};
        }

        Bitmap copied(const Bitmap& bitmap, const IntRect& area)
        {
            Bitmap result{ IntSize{ area.width(), area.height() } };
            IntRect inside = area;
            if (!inside.intersectWith({ 0, 0, bitmap.width(), bitmap.height() }))
                return {};
            if (inside != area)
                result.pixelView().fill(Color{});
            const std::size_t rowBytes = static_cast<std::size_t>(inside.width()) * sizeof(Color);
            for (int y = inside.top; y != inside.bottom; ++y)
            {
                const Color* from = bitmap.data() + static_cast<std::ptrdiff_t>(y) * bitmap.stride() + inside.left;
                std::memcpy(result.pixel(inside.left - area.left, y - area.top), from, rowBytes);
            }
            return result;
        }

        void filterBand(const Bitmap& source, const PixelView& target, const int leftWeight, const int topWeight)
        {
            const unsigned topLeft = (leftWeight * topWeight + 128) >> 8;
            const unsigned topRight = topWeight - topLeft;
            const unsigned bottomLeft = leftWeight - topLeft;
            const unsigned bottomRight = 256 - topRight - leftWeight;
            for (int y = 0; y < target.rows(); ++y)
            {
                const auto* top = reinterpret_cast<const unsigned char*>(source.data() + y * source.stride());
                const auto* bottom = top + source.stride() * sizeof(Color);
                auto* out = reinterpret_cast<unsigned char*>(target.scanLineRel(y));
                for (std::size_t i = 0; i < static_cast<std::size_t>(target.columns()) * sizeof(Color); ++i)
                {
                    const unsigned mix = top[i] * topLeft + top[i + sizeof(Color)] * topRight
                        + bottom[i] * bottomLeft + bottom[i + sizeof(Color)] * bottomRight;
                    out[i] = static_cast<unsigned char>((mix + 128) >> 8);
                }
            }
        }

        // Eight consecutive samples from the same two rows, with bilinear weights in 256ths.
        void filterEight(const Color* upper, const Color* lower, Color* out, const __m256i right, const __m256i bottom)
        {
            const __m256i rounding = _mm256_set1_epi32(128);
            const __m256i bottomRight = _mm256_srli_epi32(_mm256_add_epi32(_mm256_mullo_epi32(right, bottom), rounding), 8);
            const __m256i bottomLeft = _mm256_sub_epi32(bottom, bottomRight);
            const __m256i topRight = _mm256_sub_epi32(right, bottomRight);
            const __m256i topLeft = _mm256_sub_epi32(_mm256_set1_epi32(256), _mm256_add_epi32(right, bottomLeft));

            const __m256i mask = _mm256_set1_epi16(255);
            const auto weighted = [&](const Color* pixels, const __m256i weight, __m256i& blueRed, __m256i& greenAlpha) {
                const __m256i colors = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(pixels));
                const __m256i weights = _mm256_or_si256(weight, _mm256_slli_epi32(weight, 16));
                blueRed = _mm256_add_epi16(blueRed, _mm256_mullo_epi16(_mm256_and_si256(colors, mask), weights));
                greenAlpha = _mm256_add_epi16(greenAlpha, _mm256_mullo_epi16(_mm256_srli_epi16(colors, 8), weights));
            };
            __m256i blueRed = _mm256_set1_epi16(128);
            __m256i greenAlpha = _mm256_set1_epi16(128);
            weighted(upper, topLeft, blueRed, greenAlpha);
            weighted(upper + 1, topRight, blueRed, greenAlpha);
            weighted(lower, bottomLeft, blueRed, greenAlpha);
            weighted(lower + 1, bottomRight, blueRed, greenAlpha);
            const __m256i result = _mm256_or_si256(_mm256_srli_epi16(blueRed, 8), _mm256_andnot_si256(mask, greenAlpha));
            _mm256_storeu_si256(reinterpret_cast<__m256i*>(out), result);
        }

        void transformBand(const Bitmap& source, const FloatPoint at, const PixelView& target, const Matrix3x2& inverse)
        {
            // Adjacent bands use the same inverse map of device pixel centers, including at their shared edge.
            constexpr std::int64_t unit{ 1LL << 24 };
            const auto stepX = std::llround(static_cast<double>(inverse.a) * unit);
            const auto stepY = std::llround(static_cast<double>(inverse.b) * unit);
            const auto xOffset = static_cast<std::int64_t>(target.left()) * stepX - static_cast<std::int64_t>(at.x) * unit;
            const auto yOffset = static_cast<std::int64_t>(target.left()) * stepY - static_cast<std::int64_t>(at.y) * unit;
            const auto limitX = static_cast<std::uint64_t>(source.width() - 1) * unit;
            const auto limitY = static_cast<std::uint64_t>(source.height() - 1) * unit;
            const __m256i lanes = _mm256_setr_epi32(0, 1, 2, 3, 4, 5, 6, 7);
            const __m256i across = _mm256_mullo_epi32(lanes, _mm256_set1_epi32(static_cast<int>(stepX - unit)));
            const __m256i down = _mm256_mullo_epi32(lanes, _mm256_set1_epi32(static_cast<int>(stepY)));
            const auto weights = [](const std::int64_t start, const __m256i increments) {
                const __m256i positions = _mm256_add_epi32(_mm256_set1_epi32(static_cast<int>(start & (unit - 1))), increments);
                return _mm256_and_si256(_mm256_srli_epi32(positions, 16), _mm256_set1_epi32(255));
            };
            for (int y = 0; y < target.rows(); ++y)
            {
                const double py = static_cast<double>(target.top()) + y + .5;
                auto u = xOffset + std::llround((.5 * inverse.a + py * inverse.c + inverse.e + .5) * unit);
                auto v = yOffset + std::llround((.5 * inverse.b + py * inverse.d + inverse.f + .5) * unit);
                Color* out = target.scanLineRel(y);
                for (int x = 0; x < target.columns(); ++x, u += stepX, v += stepY)
                {
                    if (static_cast<std::uint64_t>(u) >= limitX || static_cast<std::uint64_t>(v) >= limitY)
                    {
                        out[x] = {};
                        continue;
                    }
                    const Color* upper = source.data() + (v >> 24) * source.stride() + (u >> 24);
                    const Color* lower = upper + source.stride();
                    // With a slight roll, most groups advance one column per pixel and stay on one row.
                    const auto lastU = u + 7 * stepX;
                    const auto lastV = v + 7 * stepY;
                    if (x + 8 <= target.columns() && static_cast<std::uint64_t>(lastU) < limitX
                        && (lastU >> 24) == (u >> 24) + 7 && (lastV >> 24) == (v >> 24))
                    {
                        filterEight(upper, lower, out + x, weights(u, across), weights(v, down));
                        x += 7;
                        u = lastU;
                        v = lastV;
                        continue;
                    }
                    const unsigned right = (u >> 16) & 255;
                    const unsigned bottom = (v >> 16) & 255;
                    const unsigned br = (right * bottom + 128) >> 8;
                    const unsigned tr = right - br;
                    const unsigned bl = bottom - br;
                    const unsigned tl = 256 - right - bl;
                    const auto p = std::bit_cast<std::uint32_t>(upper[0]);
                    const auto q = std::bit_cast<std::uint32_t>(upper[1]);
                    const auto r = std::bit_cast<std::uint32_t>(lower[0]);
                    const auto s = std::bit_cast<std::uint32_t>(lower[1]);
                    const auto channels = [&](const unsigned shift) {
                        constexpr unsigned mask{ 0x00FF00FFu };
                        const unsigned mix = ((p >> shift) & mask) * tl + ((q >> shift) & mask) * tr
                            + ((r >> shift) & mask) * bl + ((s >> shift) & mask) * br;
                        return ((mix + 0x00800080u) >> 8) & mask;
                    };
                    out[x] = std::bit_cast<Color>(channels(0) | (channels(8) << 8));
                }
            }
        }
    }
}
