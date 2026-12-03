module;
#include "../Y-Core/Graphics/Graphics.Cpu_Simd.h"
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
        constexpr float k_maxCachedZoom{ 1.25f };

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
        // Clip in device coordinates before converting a possibly off-screen band to integers.
        [[nodiscard]] IntRect visiblePixels(FloatRect band, const IntRect& reach);
        void compositeShiftedBand(const Bitmap& source, IntPoint at, const PixelView& target,
            const IntRect& area, int leftWeight, int topWeight);
        void compositeScaledBand(const Bitmap& source, FloatPoint at, const PixelView& target,
            const IntRect& area, float scale);
        void compositeTransformedBand(const Bitmap& source, FloatPoint at, const PixelView& target,
            const IntRect& area, const Matrix3x2& inverse);
    }

    // SceneLayer

    SceneLayer::SceneLayer(const Drawing drawing, const Sampling sampling, const float resolution, const Extent extent)
        :
        m_drawing{ drawing },
        m_sampling{ sampling },
        m_extent{ extent },
        m_resolution{ std::clamp(resolution, 0.05f, 1.0f) }
    {
    }

    void SceneLayer::prepare(const SceneParams& params)
    {
        prepareRegion(params, nullptr);
    }

    void SceneLayer::prepareRegion(const SceneParams& params, const FloatRect* region)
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
        m_gpuCloseup = {};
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
        const float resolution = m_resolution;
        const IntSize fullSize = {
            std::max(1, static_cast<int>(std::round(scene.width() * resolution))),
            std::max(1, static_cast<int>(std::round(scene.height() * resolution)))
        };
        const FloatPoint sceneCorner = scene.topLeft().toFloat();
        const Matrix3x2 toPixels = Matrix3x2::Scale(resolution)
            * Matrix3x2::Translation(-sceneCorner.x, -sceneCorner.y) * params.transform;
        IntRect artwork = m_extent == Extent::Artwork ? artworkBounds(fullSize, toPixels, params.bounds)
            : IntRect::FromDimensions({}, fullSize);
        if (region)
        {
            artwork.intersectWith(toPixels.mapRect(*region).roundedOut());
        }
        m_bands.clear();
        m_sceneToPixels = sceneToPixels;
        m_frameSize = frameSize;
        m_kept = artwork.empty();
        if (m_kept)
            return;

        const IntSize layerSize = artwork.dimensions();
        auto backend = std::make_unique<Cpu::CpuBackend>(layerSize);
        backend->setTransparentBase(true);
        Canvas canvas{ std::move(backend) };
        const IntRect whole = { 0, 0, layerSize.x, layerSize.y };
        canvas.beginPaint(nullptr, whole);
        const FloatPoint origin = artwork.topLeft().toFloat();
        canvas.setTransform(Matrix3x2::Translation(-origin.x, -origin.y) * toPixels);
        m_drawing(SceneFrame::FromBounds(canvas, params.bounds));
        Bitmap* drawn = nullptr;
        canvas.endPaint(nullptr, whole, drawn);

        const bool filtered = m_sampling == Sampling::Bilinear;
        const int border = filtered ? 1 : 0;
        // Keep the band boundaries on the original sampling grid after cropping.
        for (int top = 0, bottom = 0; top < layerSize.y + border; top = bottom)
        {
            bottom = std::min(top + k_bandRows - (artwork.top + top) % k_bandRows, layerSize.y + border);
            IntRect area = drawnArea(*drawn, std::max(0, top - border), std::min(bottom, layerSize.y));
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
            const FloatPoint cell = (artwork.topLeft() + area.topLeft()).toFloat();
            m_bands.push_back({ copied(*drawn, source),
                sceneCorner + FloatPoint{ cell.x / resolution, cell.y / resolution } });
        }
        m_kept = true;
    }

    void SceneLayer::draw(const SceneFrame& frame, const FloatPoint shift, const ZoomDetail zoomDetail) const
    {
        if (m_gpuPrepared && frame.canvas.backend()->type() == BackendType::Direct2D
            && FloatPoint{ frame.width, frame.height } == m_frameSize && drawGpu(frame, shift, zoomDetail))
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
        const bool magnified = fits && m_sampling == Sampling::Bilinear && m_resolution < 1.0f;
        if (!fits || magnified)
        {
            if (sameFrame && m_sampling == Sampling::Bilinear
                && drawTransformed(frame, frameToPixels, shift, magnified ? ZoomDetail::Prepared : zoomDetail))
                return;
            const bool shifted = shift.x != 0.0f || shift.y != 0.0f;
            m_drawing(shifted ? frame.within(Matrix3x2::Translation(shift)) : frame);
            return;
        }
        const FloatPoint pixelShift = frameToPixels.transformVector(shift);
        IBackend& backend = *frame.canvas.backend();
        const FloatRect surface = FloatRect::FromDimensions({}, backend.size().toFloat());
        const bool padded = m_sampling == Sampling::Bilinear;
        FloatPoint whole{};
        if (padded)
        {
            const FloatPoint displacement = pixelShift + offset;
            whole = { std::floor(displacement.x), std::floor(displacement.y) };
            const FloatPoint fraction = displacement - whole;
            const int leftWeight = static_cast<int>(std::round(fraction.x * 256));
            const int topWeight = static_cast<int>(std::round(fraction.y * 256));
            if (leftWeight != 0 || topWeight != 0)
            {
                const PixelView target = backend.stagingView(surface);
                const FloatRect clip = target.clippedBounds();
                if (clip.empty())
                    return;
                const IntRect reach = IntRect::intersection(target.ownedPixels(), clip.roundedOut());
                // A common translation keeps each band's rows disjoint.
                spreadOverCores(static_cast<int>(m_bands.size()), [&](const int i) {
                    const Band& band = m_bands[i];
                    const FloatPoint start = band.at + whole;
                    const IntSize size{ band.pixels.width() - 1, band.pixels.height() - 1 };
                    const IntRect area = visiblePixels(FloatRect::FromDimensions(start, size.toFloat()), reach);
                    if (!area.empty())
                    {
                        const IntPoint at{ static_cast<int>(start.x), static_cast<int>(start.y) };
                        compositeShiftedBand(band.pixels, at, target, area, leftWeight, topWeight);
                    }
                });
                backend.commitStagingView(target);
                return;
            }
        }
        else
            whole = offset + FloatPoint{ std::round(pixelShift.x), std::round(pixelShift.y) };

        if (m_resolution < 1.0f)
        {
            const PixelView target = backend.stagingView(surface);
            const FloatRect clip = target.clippedBounds();
            if (clip.empty())
                return;
            const IntRect reach = IntRect::intersection(target.ownedPixels(), clip.roundedOut());
            const float scale = 1.0f / m_resolution;
            const int resolutionScale = static_cast<int>(std::round(scale));
            spreadOverCores(static_cast<int>(m_bands.size()), [&](const int i) {
                const Band& band = m_bands[i];
                const FloatPoint start = band.at + whole;
                const IntSize size{ (band.pixels.width() - 1) * resolutionScale,
                    (band.pixels.height() - 1) * resolutionScale };
                const IntRect area = visiblePixels(FloatRect::FromDimensions(start, size.toFloat()), reach);
                if (!area.empty())
                    compositeScaledBand(band.pixels, start, target, area, scale);
            });
            backend.commitStagingView(target);
            return;
        }

        std::vector<PixelView> views;
        views.reserve(m_bands.size());
        for (const Band& band : m_bands)
        {
            const FloatPoint at = band.at + whole;
            if (padded)
            {
                // The first row and column are the preceding samples for fractional shifts.
                const PixelView source = band.pixels.pixelView(at - FloatPoint{ 1, 1 }, surface);
                views.push_back(source.subView({ at.x, at.y, source.right(), source.bottom() }));
            }
            else
                views.push_back(band.pixels.pixelView(at, surface));
        }
        frame.canvas.drawPixelViews(views);
    }

    bool SceneLayer::drawGpu(const SceneFrame& frame, const FloatPoint shift, const ZoomDetail zoomDetail) const
    {
        const Matrix3x2& transform = frame.canvas.transform();
        if (transform.a != m_sceneToPixels.a || transform.d != m_sceneToPixels.d
            || transform.b != 0 || transform.c != 0)
        {
            return false;
        }
        const float resolution = m_resolution;
        IBackend& backend = *frame.canvas.backend();
        // Align the neutral pose to the original device pixel grid, including fractional window origins.
        FloatPoint offset = { m_sceneToPixels.e - std::floor(m_sceneToPixels.e),
            m_sceneToPixels.f - std::floor(m_sceneToPixels.f) };
        Matrix3x2 scale = Matrix3x2::Scale(m_sceneToPixels.a, m_sceneToPixels.d);
        FloatPoint end = scale.transform(m_frameSize) + offset;
        const Matrix3x2 layerToCanvas = frame.toCanvas * Matrix3x2::Translation(shift);
        const bool closeup = zoomDetail == ZoomDetail::Automatic && layerToCanvas.getScaleFactor() > 1.6f;
        IBackend::CachedDrawing& drawing = closeup ? m_gpuCloseup : m_gpuDrawing;
        if (closeup)
        {
            // Keep the magnified part at higher resolution. Spare pixels cover camera sway between frames.
            constexpr float k_detailScale{ 2.75f };
            scale = scale * Matrix3x2::Scale(k_detailScale);
            const FloatRect layer = FloatRect::FromDimensions({}, m_frameSize);
            const FloatRect visible = FloatRect::intersection(layer,
                visibleLayerBounds(transform * layerToCanvas, FloatRect::FromDimensions({}, backend.size().toFloat())));
            if (visible.empty())
            {
                return true;
            }
            if (!drawing || FloatRect::intersection(visible, m_closeupBounds) != visible)
            {
                const FloatRect padded = visible.inflated(visible.width() * .06f, visible.height() * .06f);
                m_closeupBounds = FloatRect::intersection(padded, layer);
                drawing = {};
            }
            offset = scale.transformVector(m_closeupBounds.topLeft()) * -1.0f;
            end = scale.transformVector(m_closeupBounds.dimensions());
        }
        // A smooth layer keeps fewer pixels than the frame; the composite stretches them back.
        end.x *= resolution;
        end.y *= resolution;
        const Matrix3x2 placement = layerToCanvas * Matrix3x2::Scale(1 / scale.a, 1 / scale.d)
            * Matrix3x2::Translation(-offset.x, -offset.y)
            * Matrix3x2::Scale(1 / resolution, 1 / resolution);
        if (drawing && drawing(backend, placement))
        {
            return true;
        }
        drawing = {};
        constexpr float k_sizeLimit = static_cast<float>(std::numeric_limits<int>::max());
        if (!(end.x < k_sizeLimit && end.y < k_sizeLimit))
        {
            return false;
        }
        const IntSize size = { static_cast<int>(std::ceil(end.x)), static_cast<int>(std::ceil(end.y)) };
        drawing = backend.cacheDrawing(size, [&](std::unique_ptr<IBackend> target) {
            Canvas canvas{ std::move(target) };
            const SceneFrame recording = { canvas, frame.width, frame.height,
                frame.unit * resolution,
                Matrix3x2::Scale(resolution) * Matrix3x2::Translation(offset) * scale };
            m_drawing(recording);
        });
        return drawing && drawing(backend, placement);
    }

    bool SceneLayer::drawTransformed(const SceneFrame& frame, const Matrix3x2& moved, const FloatPoint shift,
        const ZoomDetail zoomDetail, const std::span<const IntRect> clips) const
    {
        const Matrix3x2& kept = m_sceneToPixels;
        const float keptArea = kept.a * kept.d - kept.b * kept.c;
        if (keptArea == 0)
            return false;
        const Matrix3x2 pixelToScene{ kept.d / keptArea, -kept.b / keptArea, -kept.c / keptArea, kept.a / keptArea };
        const Matrix3x2 devicePlacement = moved * pixelToScene;
        Matrix3x2 placement = devicePlacement * Matrix3x2::Scale(1.0f / m_resolution);
        const float scaleSquared = placement.a * placement.a + placement.b * placement.b;
        const float areaScale = placement.a * placement.d - placement.b * placement.c;
        // Bound each inverse sampling step to 2.5 source pixels, including in a zoomed-out pane.
        const float largestAxis = std::max({ placement.a, std::abs(placement.b), std::abs(placement.c), placement.d });
        if (placement.a <= 0 || placement.d <= 0 || areaScale < .4f * largestAxis
            || (zoomDetail == ZoomDetail::Automatic && (placement.a < .995f
                || scaleSquared < .999998f || scaleSquared > k_maxCachedZoom * k_maxCachedZoom
                || std::abs(placement.b) > .1f * placement.a
                || std::abs(placement.c + placement.b) > .05f * placement.a
                || std::abs(placement.d - placement.a) > .05f * placement.a)))
        {
            return false;
        }

        const FloatPoint translation = moved.transform(shift) - devicePlacement.transformVector({ kept.e, kept.f });
        placement.e = translation.x;
        placement.f = translation.y;
        const Matrix3x2 inverse = Matrix3x2{ placement.d / areaScale, -placement.b / areaScale,
            -placement.c / areaScale, placement.a / areaScale }
            * Matrix3x2::Translation(-translation.x, -translation.y);
        IBackend& backend = *frame.canvas.backend();
        const PixelView target = backend.stagingView(FloatRect::FromDimensions({}, backend.size().toFloat()));
        const FloatRect clip = target.clippedBounds();
        if (clip.empty())
            return true;
        const IntRect reach = IntRect::intersection(target.ownedPixels(), clip.roundedOut());
        std::vector<IntRect> areas;
        areas.reserve(m_bands.size());
        int firstRow = reach.bottom;
        int lastRow = reach.top;
        for (const Band& band : m_bands)
        {
            const FloatPoint half{ .5f * (band.pixels.width() - 1), .5f * (band.pixels.height() - 1) };
            const FloatPoint center = placement.transform(band.at * m_resolution + half - FloatPoint{ .5f, .5f });
            const FloatPoint extent{ placement.a * half.x + std::abs(placement.c) * half.y,
                std::abs(placement.b) * half.x + placement.d * half.y };
            const FloatRect bounds{ center.x - extent.x, center.y - extent.y,
                center.x + extent.x, center.y + extent.y };
            const IntRect area = visiblePixels(bounds, reach);
            areas.push_back(area);
            if (!area.empty())
            {
                firstRow = std::min(firstRow, area.top);
                lastRow = std::max(lastRow, area.bottom);
            }
        }
        if (firstRow >= lastRow)
            return true;

        // After a roll two bands can cover the same destination rows. Give each worker its
        // own rows and visit their bands in drawing order.
        const int stripeCount = (lastRow - firstRow + k_bandRows - 1) / k_bandRows;
        spreadOverCores(stripeCount, [&](const int stripe) {
            const int top = firstRow + stripe * k_bandRows;
            const IntRect rows{ reach.left, top, reach.right, std::min(top + k_bandRows, lastRow) };
            const auto drawRows = [&](const IntRect& part) {
                for (std::size_t i = 0; i < areas.size(); ++i)
                {
                    IntRect area = areas[i];
                    if (area.intersectWith(part))
                        compositeTransformedBand(m_bands[i].pixels, m_bands[i].at * m_resolution, target, area, inverse);
                }
            };
            if (clips.empty())
            {
                drawRows(rows);
                return;
            }
            auto clip = std::ranges::upper_bound(clips, top, {}, &IntRect::bottom);
            for (; clip != clips.end() && clip->top < rows.bottom; ++clip)
            {
                IntRect part = rows;
                if (part.intersectWith(*clip))
                    drawRows(part);
            }
        });
        backend.commitStagingView(target);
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

        IntRect visiblePixels(FloatRect band, const IntRect& reach)
        {
            return band.intersectWith(reach.toFloat()) ? band.roundedOut() : IntRect{};
        }

        Color samplePixel(const Color* upper, const Color* lower, const unsigned tl, const unsigned tr,
            const unsigned bl, const unsigned br)
        {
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
            return std::bit_cast<Color>(channels(0) | (channels(8) << 8));
        }

        __m256i loadEight(const Color* pixels)
        {
            return _mm256_loadu_si256(reinterpret_cast<const __m256i*>(pixels));
        }

        // Eight samples from the same two rows, with bilinear weights in 256ths.
        template<typename Load>
        __m256i sampleEight(const Color* upper, const Color* lower, const __m256i topLeft, const __m256i topRight,
            const __m256i bottomLeft, const __m256i bottomRight, const Load& load)
        {
            const __m256i mask = _mm256_set1_epi16(255);
            const auto weighted = [&](const Color* pixels, const __m256i weight, __m256i& blueRed, __m256i& greenAlpha) {
                const __m256i colors = load(pixels);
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
            return _mm256_or_si256(_mm256_srli_epi16(blueRed, 8), _mm256_andnot_si256(mask, greenAlpha));
        }

        void compositeShiftedBand(const Bitmap& source, const IntPoint at, const PixelView& target,
            const IntRect& area, const int leftWeight, const int topWeight)
        {
            const int tl = (leftWeight * topWeight + 128) >> 8;
            const int tr = topWeight - tl;
            const int bl = leftWeight - tl;
            const int br = 256 - tr - leftWeight;
            const __m256i topLeft = _mm256_set1_epi32(tl);
            const __m256i topRight = _mm256_set1_epi32(tr);
            const __m256i bottomLeft = _mm256_set1_epi32(bl);
            const __m256i bottomRight = _mm256_set1_epi32(br);
            const int width = area.width();
            for (int y = area.top; y < area.bottom; ++y)
            {
                const int sy = y - at.y;
                const Color* upper = source.data() + static_cast<std::ptrdiff_t>(sy) * source.stride();
                const Color* lower = upper + source.stride();
                Color* out = target.scanLineAbs(static_cast<float>(area.left), static_cast<float>(y));
                int x = 0;
                for (; x + 8 <= width; x += 8)
                {
                    const int sx = area.left + x - at.x;
                    const __m256i samples = sampleEight(upper + sx, lower + sx,
                        topLeft, topRight, bottomLeft, bottomRight, loadEight);
                    Cpu::compositeEight(out + x, samples, 256);
                }
                for (; x < width; ++x)
                {
                    const int sx = area.left + x - at.x;
                    Cpu::compositePixel(out[x], samplePixel(upper + sx, lower + sx, tl, tr, bl, br), 256);
                }
            }
        }

        // The kept band at a lower resolution, stretched across its destination. A doubled band, the
        // common 50% share, duplicates eight source pixels into sixteen with one load and two stores.
        void compositeScaledBand(const Bitmap& source, const FloatPoint at, const PixelView& target,
            const IntRect& area, const float scale)
        {
            const bool doubled = std::abs(scale - 2.0f) < 0.01f;
            const __m256i first = _mm256_setr_epi32(0, 0, 1, 1, 2, 2, 3, 3);
            const __m256i second = _mm256_setr_epi32(4, 4, 5, 5, 6, 6, 7, 7);
            for (int y = area.top; y < area.bottom; ++y)
            {
                const int sy = std::clamp(
                    static_cast<int>((static_cast<float>(y) - at.y) / scale), 0, source.height() - 1);
                const Color* row = source.data() + static_cast<std::ptrdiff_t>(sy) * source.stride();
                Color* out = target.scanLineAbs(static_cast<float>(area.left), static_cast<float>(y));
                int x = 0;
                if (doubled)
                {
                    for (; x + 16 <= area.width(); x += 16)
                    {
                        const int sx = std::clamp(
                            static_cast<int>((static_cast<float>(area.left + x) - at.x) / scale), 0,
                            source.width() - 8);
                        const __m256i colors = _mm256_loadu_si256(
                            reinterpret_cast<const __m256i*>(row + sx));
                        Cpu::compositeEight(out + x,
                            _mm256_permutevar8x32_epi32(colors, first), 256);
                        Cpu::compositeEight(out + x + 8,
                            _mm256_permutevar8x32_epi32(colors, second), 256);
                    }
                }
                for (; x < area.width(); ++x)
                {
                    const int sx = std::clamp(
                        static_cast<int>((static_cast<float>(area.left + x) - at.x) / scale), 0,
                        source.width() - 1);
                    Cpu::compositePixel(out[x], row[sx], 256);
                }
            }
        }

        void compositeTransformedBand(const Bitmap& source, const FloatPoint at, const PixelView& target,
            const IntRect& area, const Matrix3x2& inverse)
        {
            // Adjacent bands use the same inverse map of device pixel centers, including at their shared edge.
            constexpr std::int64_t unit{ 1LL << 24 };
            const auto stepX = std::llround(static_cast<double>(inverse.a) * unit);
            const auto stepY = std::llround(static_cast<double>(inverse.b) * unit);
            const auto xOffset = static_cast<std::int64_t>(area.left) * stepX - std::llround(static_cast<double>(at.x) * unit);
            const auto yOffset = static_cast<std::int64_t>(area.left) * stepY - std::llround(static_cast<double>(at.y) * unit);
            const auto limitX = static_cast<std::uint64_t>(source.width() - 1) * unit;
            const auto limitY = static_cast<std::uint64_t>(source.height() - 1) * unit;
            const __m256i lanes = _mm256_setr_epi32(0, 1, 2, 3, 4, 5, 6, 7);
            const __m256i across = _mm256_mullo_epi32(lanes, _mm256_set1_epi32(static_cast<int>(stepX - unit)));
            const __m256i down = _mm256_mullo_epi32(lanes, _mm256_set1_epi32(static_cast<int>(stepY)));
            const __m256i columnSteps = _mm256_mullo_epi32(lanes, _mm256_set1_epi32(static_cast<int>(stepX)));
            const auto weights = [](const std::int64_t start, const __m256i increments) {
                const __m256i positions = _mm256_add_epi32(_mm256_set1_epi32(static_cast<int>(start & (unit - 1))), increments);
                return _mm256_and_si256(_mm256_srli_epi32(positions, 16), _mm256_set1_epi32(255));
            };
            for (int y = area.top; y < area.bottom; ++y)
            {
                const double py = static_cast<double>(y) + .5;
                auto u = xOffset + std::llround((.5 * inverse.a + py * inverse.c + inverse.e + .5) * unit);
                auto v = yOffset + std::llround((.5 * inverse.b + py * inverse.d + inverse.f + .5) * unit);
                Color* out = target.scanLineAbs(static_cast<float>(area.left), static_cast<float>(y));
                for (int x = 0; x < area.width(); ++x, u += stepX, v += stepY)
                {
                    if (static_cast<std::uint64_t>(u) >= limitX || static_cast<std::uint64_t>(v) >= limitY)
                        continue;
                    const Color* upper = source.data() + (v >> 24) * source.stride() + (u >> 24);
                    const Color* lower = upper + source.stride();
                    // With a slight roll, most groups advance one column per pixel and stay on one row.
                    const auto lastU = u + 7 * stepX;
                    const auto lastV = v + 7 * stepY;
                    const bool consecutive = (lastU >> 24) == (u >> 24) + 7;
                    if (x + 8 <= area.width() && (u >> 24) + 8 < source.width()
                        && (consecutive || stepX <= unit) && (lastV >> 24) == (v >> 24))
                    {
                        const __m256i right = weights(u, across);
                        const __m256i bottom = weights(v, down);
                        const __m256i br = _mm256_srli_epi32(_mm256_add_epi32(_mm256_mullo_epi32(right, bottom),
                            _mm256_set1_epi32(128)), 8);
                        const __m256i bl = _mm256_sub_epi32(bottom, br);
                        const __m256i tr = _mm256_sub_epi32(right, br);
                        const __m256i tl = _mm256_sub_epi32(_mm256_set1_epi32(256), _mm256_add_epi32(right, bl));
                        __m256i colors;
                        if (consecutive)
                        {
                            colors = sampleEight(upper, lower, tl, tr, bl, br, loadEight);
                        }
                        else
                        {
                            // In a magnified preview several output pixels sample the same source column.
                            const __m256i columns = _mm256_srli_epi32(_mm256_add_epi32(columnSteps,
                                _mm256_set1_epi32(static_cast<int>(u & (unit - 1)))), 24);
                            colors = sampleEight(upper, lower, tl, tr, bl, br, [&](const Color* pixels) {
                                return _mm256_permutevar8x32_epi32(loadEight(pixels), columns);
                            });
                        }
                        Cpu::compositeEight(out + x, colors, 256);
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
                    Cpu::compositePixel(out[x], samplePixel(upper, lower, tl, tr, bl, br), 256);
                }
            }
        }
    }
}
