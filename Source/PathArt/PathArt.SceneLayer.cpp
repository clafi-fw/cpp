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

    std::optional<IntSize> checkedCacheSize(const FloatSize size)
    {
        constexpr float k_limit = static_cast<float>(k_maxInt);
        constexpr float k_minimum = static_cast<float>(std::numeric_limits<int>::min());
        if (!(size.x >= k_minimum && size.x < k_limit
            && size.y >= k_minimum && size.y < k_limit))
        {
            return std::nullopt;
        }
        return size.roundOut();
    }

    namespace
    {
        // Rows kept as one band, each band cut to its own drawn columns and laid in with one blit.
        constexpr int k_bandRows{ 32 };
        constexpr float k_maxCachedZoom{ 1.25f };

        class LayerTarget final : public Cpu::CpuBackend
        {
        public:
            using Cpu::CpuBackend::CpuBackend;
        public:
            void tintCachedDrawing(const Brush&, const Matrix3x2& brushToPixels) override;
            void tintBand(Bitmap& band, IntPoint origin);
        private:
            std::optional<Brush> m_tint{};
            Matrix3x2 m_brushToPixels{};
            Bitmap m_samples{};
        };

        void LayerTarget::tintCachedDrawing(const Brush& brush, const Matrix3x2& brushToPixels)
        {
            m_tint = brush;
            m_brushToPixels = brushToPixels;
        }

        void LayerTarget::tintBand(Bitmap& band, const IntPoint origin)
        {
            if (!m_tint)
            {
                return;
            }
            m_samples.resize(band.size());
            const PixelView samples = m_samples.pixelView(origin.toFloat());
            if (const auto* solid = std::get_if<SolidColor>(&*m_tint))
            {
                const Color color = solid->color;
                samples.fill(Color::between(k_noColor, color.fullyOpaque(), color.opacity()));
            }
            else
            {
                samples.fill(k_noColor);
                Cpu::g_rasterBuffers.composite(samples, *m_tint, &m_brushToPixels, m_brushToPixels.getScaleFactor(), false);
            }

            // Source-atop on premultiplied pixels keeps the band's original coverage.
            const int count = band.width() * band.height();
            for (int i = 0; i < count; ++i)
            {
                Color& pixel = band.data()[i];
                const Color tint = m_samples.data()[i];
                const auto channel = [&](const int base, const int source) {
                    return static_cast<ColorByte>((base * (255 - tint.alpha) + source * pixel.alpha + 127) / 255);
                };
                pixel.red = channel(pixel.red, tint.red);
                pixel.green = channel(pixel.green, tint.green);
                pixel.blue = channel(pixel.blue, tint.blue);
            }
        }

        // The smallest rect holding every pixel not clear in rows `top` to `bottom` of the bitmap.
        [[nodiscard]] IntRect drawnArea(const Bitmap&, int top, int bottom);
        [[nodiscard]] std::pair<int, int> centralGap(const Bitmap& source, const IntRect& area);
        // Clip in device coordinates before converting a possibly off-screen band to integers.
        [[nodiscard]] IntRect visiblePixels(FloatRect band, const IntRect& reach);
        void compositeShiftedBand(const Bitmap& source, IntPoint at, const PixelView& target,
            const IntRect& area, int leftWeight, int topWeight);
        void compositeScaledBand(const Bitmap& source, FloatPoint at, const PixelView& target,
            const IntRect& area, float scale);
        template<bool hasPathClip>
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
        const FloatPoint frameSize = params.bounds.dimensions();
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

        const Cpu::HeldRasterClip heldClip{};
        const float resolution = m_resolution;
        const IntSize fullSize = roundedRenderSize(scene.dimensions().toFloat() * resolution);
        const FloatPoint sceneCorner = scene.topLeft().toFloat();
        const Matrix3x2 toPixels = Matrix3x2::Scale(resolution)
            * Matrix3x2::Translation(-sceneCorner) * params.transform;
        IntRect artwork = m_extent == Extent::Artwork ? artworkBounds(fullSize, toPixels, params.bounds)
            : IntRect::FromSize(fullSize);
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
        auto backend = std::make_unique<LayerTarget>(layerSize);
        LayerTarget& target = *backend;
        backend->setTransparentBase(true);
        Canvas canvas{ std::move(backend) };
        const IntRect whole = IntRect::FromSize(layerSize);
        canvas.beginPaint(nullptr, whole);
        const FloatPoint origin = artwork.topLeft().toFloat();
        canvas.setTransform(Matrix3x2::Translation(-origin) * toPixels);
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
            {
                continue;
            }
            const auto keep = [&](IntRect block) {
                if (filtered)
                {
                    // The preceding row and column supply the other three samples at a fractional shift.
                    block.right += 1;
                    block.bottom = std::min(bottom, block.bottom + 1);
                    block.top = std::max(top, block.top);
                }
                const IntRect source{ block.left - border, block.top - border, block.right, block.bottom };
                const FloatPoint cell = (artwork.topLeft() + block.topLeft()).toFloat();
                m_bands.push_back({ drawn->copyRegion(source, Bitmap::OutsidePolicy::TransparentPad),
                    sceneCorner + cell / resolution });
                target.tintBand(m_bands.back().pixels, source.topLeft());
            };
            // At full resolution the second origin stays on the same integer sampling grid.
            if (filtered && resolution == 1)
            {
                const auto [left, right] = centralGap(*drawn, area);
                if (left < right)
                {
                    keep({ area.left, area.top, left, area.bottom });
                    area.left = right;
                }
            }
            keep(area);
        }
        m_kept = true;
    }

    bool SceneLayer::cacheOnDevice(const SceneFrame& frame) const
    {
        return m_gpuPrepared && !m_gpuDrawing && drawGpu(frame, {}, ZoomDetail::Prepared, true);
    }

    void SceneLayer::draw(const SceneFrame& frame, const FloatPoint shift, const ZoomDetail zoomDetail) const
    {
        if (m_gpuPrepared && drawGpu(frame, shift, zoomDetail))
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
        const bool hasPathClip = sameFrame && m_sampling == Sampling::Bilinear && Cpu::g_rasterBuffers.hasActiveClip;
        if (!fits || magnified || hasPathClip)
        {
            if (sameFrame && m_sampling == Sampling::Bilinear
                && drawTransformed(frame, frameToPixels, shift, magnified ? ZoomDetail::Prepared : zoomDetail))
                return;
            const bool shifted = shift != FloatPoint{};
            m_drawing(shifted ? frame.within(Matrix3x2::Translation(shift)) : frame);
            return;
        }
        const FloatPoint pixelShift = frameToPixels.transformVector(shift);
        IBackend& backend = *frame.canvas.backend();
        const FloatRect surface = FloatRect::FromSize(backend.size().toFloat());
        const bool padded = m_sampling == Sampling::Bilinear;
        FloatPoint whole{};
        if (padded)
        {
            const FloatPoint displacement = pixelShift + offset;
            whole = displacement.floored();
            const FloatPoint fraction = displacement - whole;
            const auto [leftWeight, topWeight] = (fraction * 256.0f).rounded();
            if (leftWeight != 0 || topWeight != 0)
            {
                const PixelView target = backend.stagingView(surface);
                const IntRect reach = target.clippedPixels();
                if (reach.empty())
                    return;
                // A common translation keeps the bands disjoint.
                spreadOverCores(static_cast<int>(m_bands.size()), [&](const int i) {
                    const Band& band = m_bands[i];
                    const FloatPoint start = band.at + whole;
                    const IntSize size{ band.pixels.width() - 1, band.pixels.height() - 1 };
                    const IntRect area = visiblePixels(FloatRect::FromDimensions(start, size.toFloat()), reach);
                    if (!area.empty())
                    {
                        const IntPoint at = start.toInt();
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
            const IntRect reach = target.clippedPixels();
            if (reach.empty())
                return;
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

    bool SceneLayer::drawGpu(const SceneFrame& frame, const FloatPoint shift, const ZoomDetail zoomDetail,
        const bool cacheOnly) const
    {
        const Matrix3x2& transform = frame.canvas.transform();
        if (frame.canvas.backend()->type() != BackendType::Direct2D
            || FloatPoint{ frame.width, frame.height } != m_frameSize
            || transform.a != m_sceneToPixels.a || transform.d != m_sceneToPixels.d
            || transform.b != 0 || transform.c != 0)
        {
            return false;
        }
        const float resolution = m_resolution;
        IBackend& backend = *frame.canvas.backend();
        // Align the neutral pose to the original device pixel grid, including fractional window origins.
        FloatPoint offset = {
            fractionalPart(m_sceneToPixels.e),
            fractionalPart(m_sceneToPixels.f)
        };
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
            const FloatRect layer = FloatRect::FromSize(m_frameSize);
            const FloatRect visible = FloatRect::intersection(layer,
                visibleLayerBounds(transform * layerToCanvas, FloatRect::FromSize(backend.size().toFloat())));
            if (visible.empty())
            {
                return true;
            }
            if (!drawing || !m_closeupBounds.containsRect(visible))
            {
                const FloatRect padded = visible.inflated(visible.width() * .06f, visible.height() * .06f);
                m_closeupBounds = FloatRect::intersection(padded, layer);
                drawing = {};
            }
            offset = scale.transformVector(m_closeupBounds.topLeft()) * -1.0f;
            end = scale.transformVector(m_closeupBounds.dimensions());
        }
        // A smooth layer keeps fewer pixels than the frame; the composite stretches them back.
        end *= resolution;
        const Matrix3x2 placement = layerToCanvas * Matrix3x2::Scale(1 / scale.a, 1 / scale.d)
            * Matrix3x2::Translation(-offset)
            * Matrix3x2::Scale(1 / resolution, 1 / resolution);
        if (drawing && (cacheOnly || drawing(backend, placement)))
        {
            return true;
        }
        drawing = {};
        const std::optional<IntSize> size = checkedCacheSize(end);
        if (!size)
        {
            return false;
        }
        drawing = backend.cacheDrawing(*size, [&](std::unique_ptr<IBackend> target) {
            Canvas canvas{ std::move(target) };
            const SceneFrame recording = { canvas, frame.width, frame.height,
                frame.unit * resolution,
                Matrix3x2::Scale(resolution) * Matrix3x2::Translation(offset) * scale };
            m_drawing(recording);
        });
        return drawing && (cacheOnly || drawing(backend, placement));
    }

    bool SceneLayer::drawTransformed(const SceneFrame& frame, const Matrix3x2& moved, const FloatPoint shift,
        const ZoomDetail zoomDetail, const std::span<const IntRect> clips) const
    {
        const Matrix3x2& kept = m_sceneToPixels;
        const float keptArea = kept.determinant();
        if (keptArea == 0)
            return false;
        const Matrix3x2 pixelToScene = kept.inverseAxes();
        const Matrix3x2 devicePlacement = moved * pixelToScene;
        Matrix3x2 placement = devicePlacement * Matrix3x2::Scale(1.0f / m_resolution);
        const float scaleSquared = FloatPoint{ placement.a, placement.b }.lengthSquared();
        const float areaScale = placement.determinant();
        // Path clips can expose just a few pixels of a reduced layer.
        const float largestAxis = std::max({ placement.a, std::abs(placement.b), std::abs(placement.c), placement.d });
        const Cpu::RasterBuffers& raster = Cpu::g_rasterBuffers;
        const float minimumScale = raster.hasActiveClip ? .05f : .4f;
        if (placement.a <= 0 || placement.d <= 0 || areaScale < minimumScale * largestAxis
            || (zoomDetail == ZoomDetail::Automatic && (placement.a < .995f
                || !inRange(scaleSquared, .999998f, k_maxCachedZoom * k_maxCachedZoom)
                || std::abs(placement.b) > .1f * placement.a
                || std::abs(placement.c + placement.b) > .05f * placement.a
                || std::abs(placement.d - placement.a) > .05f * placement.a)))
        {
            return false;
        }

        const FloatPoint translation = moved.transform(shift) - devicePlacement.transformVector({ kept.e, kept.f });
        placement.e = translation.x;
        placement.f = translation.y;
        const Matrix3x2 inverse = placement.inverseAxes() * Matrix3x2::Translation(-translation);
        IBackend& backend = *frame.canvas.backend();
        const PixelView target = backend.stagingView(FloatRect::FromSize(backend.size().toFloat()));
        IntRect reach = target.clippedPixels();
        if (raster.hasActiveClip && (!raster.activeClipMaskPtr || !reach.intersectWith(raster.clipBox.roundedOut())))
        {
            return true;
        }
        if (reach.empty())
            return true;
        const bool hasOnlyPathClip = raster.hasActiveClip && clips.empty();
        std::vector<IntRect> areas;
        if (!hasOnlyPathClip)
        {
            areas.reserve(m_bands.size());
        }
        int firstRow = reach.bottom;
        int lastRow = reach.top;
        for (const Band& band : m_bands)
        {
            const FloatPoint half{ .5f * (band.pixels.width() - 1), .5f * (band.pixels.height() - 1) };
            const FloatPoint center = placement.transform(band.at * m_resolution + half - FloatPoint{ .5f, .5f });
            const FloatRect bounds = FloatRect::FromCenter(center, placement.transformExtent(half));
            const IntRect area = visiblePixels(bounds, reach);
            // A path mask belongs to the calling thread. Its bands need no worker partition.
            if (hasOnlyPathClip)
            {
                if (!area.empty())
                {
                    compositeTransformedBand<true>(band.pixels, band.at * m_resolution, target, area, inverse);
                }
                continue;
            }
            areas.push_back(area);
            if (!area.empty())
            {
                firstRow = std::min(firstRow, area.top);
                lastRow = std::max(lastRow, area.bottom);
            }
        }
        if (hasOnlyPathClip)
        {
            backend.commitStagingView(target);
            return true;
        }
        if (firstRow >= lastRow)
        {
            return true;
        }

        // After a roll two bands can cover the same destination rows. Give each worker its
        // own rows and visit their bands in drawing order.
        const auto drawStripe = [&]<bool hasPathClip>(const IntRect& rows) {
            const auto drawRows = [&](const IntRect& part) {
                for (std::size_t i = 0; i < areas.size(); ++i)
                {
                    IntRect area = areas[i];
                    if (area.intersectWith(part))
                    {
                        compositeTransformedBand<hasPathClip>(m_bands[i].pixels, m_bands[i].at * m_resolution, target, area, inverse);
                    }
                }
            };
            if (clips.empty())
            {
                drawRows(rows);
                return;
            }
            auto clip = std::ranges::upper_bound(clips, rows.top, {}, &IntRect::bottom);
            for (; clip != clips.end() && clip->top < rows.bottom; ++clip)
            {
                IntRect part = rows;
                if (part.intersectWith(*clip))
                    drawRows(part);
            }
        };
        // The coverage mask belongs to the drawing thread. A staging view carries only its bounds.
        if (raster.hasActiveClip)
        {
            drawStripe.template operator()<true>(reach);
        }
        else
        {
            const int stripeCount = (lastRow - firstRow + k_bandRows - 1) / k_bandRows;
            spreadOverCores(stripeCount, [&](const int stripe) {
                const int top = firstRow + stripe * k_bandRows;
                drawStripe.template operator()<false>({ reach.left, top, reach.right, std::min(top + k_bandRows, lastRow) });
            });
        }
        backend.commitStagingView(target);
        return true;
    }

    namespace
    {
        // A row is searched from each end for its first pixel that is not clear, so a covered row
        // costs two pixels and only a clear one is read through.
        IntRect drawnArea(const Bitmap& bitmap, const int top, const int bottom)
        {
            const auto isDrawn = [](const Color& pixel) {
                return !pixel.isTransparent();
            };
            IntRect area{};
            for (int y = top; y != bottom; ++y)
            {
                const Color* rowStart = bitmap.pixel(0, y);
                const Color* rowEnd = rowStart + bitmap.width();
                const Color* first = std::find_if(rowStart, rowEnd, isDrawn);
                if (first == rowEnd)
                    continue;
                const Color* last = std::find_if(std::make_reverse_iterator(rowEnd),
                    std::make_reverse_iterator(first), isDrawn).base();
                area.unionWith({ static_cast<int>(first - rowStart), y,
                    static_cast<int>(last - rowStart), y + 1 });
            }
            return area;
        }

        __m256i loadEight(const Color* pixels)
        {
            return _mm256_loadu_si256(reinterpret_cast<const __m256i*>(pixels));
        }

        // Two distant sides of a layer can leave most of the band transparent.
        std::pair<int, int> centralGap(const Bitmap& source, const IntRect& area)
        {
            constexpr int k_minGap{ 128 };
            if (area.width() < 2 * k_minGap)
            {
                return {};
            }
            const int center = std::midpoint(area.left, area.right);
            int left = area.left;
            int right = area.right;
            const auto isClear = [](const Color* pixels) {
                const __m256i group = loadEight(pixels);
                return _mm256_testz_si256(group, _mm256_set1_epi32(static_cast<int>(0xFF000000u))) != 0;
            };
            for (int y = area.top; y < area.bottom; ++y)
            {
                const Color* row = source.pixel(0, y);
                int start = center;
                int end = center;
                while (start - 8 >= left && isClear(row + start - 8))
                {
                    start -= 8;
                }
                while (right - end >= 8 && isClear(row + end))
                {
                    end += 8;
                }
                left = start;
                right = end;
                if (right - left < k_minGap)
                {
                    return {};
                }
            }
            return { left, right };
        }

        IntRect visiblePixels(FloatRect band, const IntRect& reach)
        {
            return band.intersectWith(reach.toFloat()) ? band.roundedOut() : IntRect{};
        }

        Color samplePixel(const Color* upper, const Color* lower, const unsigned tl, const unsigned tr,
            const unsigned bl, const unsigned br)
        {
            const std::uint32_t p = upper[0].asUint();
            const std::uint32_t q = upper[1].asUint();
            const std::uint32_t r = lower[0].asUint();
            const std::uint32_t s = lower[1].asUint();
            const auto channels = [&](const unsigned shift) {
                constexpr unsigned mask{ 0x00FF00FFu };
                const unsigned mix = ((p >> shift) & mask) * tl + ((q >> shift) & mask) * tr
                    + ((r >> shift) & mask) * bl + ((s >> shift) & mask) * br;
                return ((mix + 0x00800080u) >> 8) & mask;
            };
            return std::bit_cast<Color>(channels(0) | (channels(8) << 8));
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
                const Color* upper = source.pixel(0, sy);
                const Color* lower = upper + source.stride();
                Color* out = target.scanLineAbs({ area.left, y });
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
            const bool doubled = source.width() >= 8 && std::abs(scale - 2.0f) < 0.01f;
            for (int y = area.top; y < area.bottom; ++y)
            {
                const int sy = std::clamp(
                    static_cast<int>((static_cast<float>(y) - at.y) / scale), 0, source.height() - 1);
                const Color* row = source.pixel(0, sy);
                Color* out = target.scanLineAbs({ area.left, y });
                int x = 0;
                if (doubled)
                {
                    for (; x + 16 <= area.width(); x += 16)
                    {
                        const int sx = std::clamp(
                            static_cast<int>((static_cast<float>(area.left + x) - at.x) / scale), 0,
                            source.width() - 8);
                        const Cpu::DoubledPixels pixels = Cpu::doubleEightPixels(row + sx);
                        Cpu::compositeEight(out + x, pixels.first, 256);
                        Cpu::compositeEight(out + x + 8, pixels.second, 256);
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

        template<bool hasPathClip>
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
                if (stepY == 0 && static_cast<std::uint64_t>(v) >= limitY)
                {
                    continue;
                }
                Color* out = target.scanLineAbs({ area.left, y });
                const float* coverage = nullptr;
                if constexpr (hasPathClip)
                {
                    const Cpu::RasterBuffers& clip = Cpu::g_rasterBuffers;
                    const IntPoint origin = clip.clipBox.topLeft().flooredToInt();
                    coverage = clip.activeClipMaskPtr + static_cast<std::ptrdiff_t>(y - origin.y) * clip.m_clipStride
                        + (area.left - origin.x);
                }
                for (int x = 0; x < area.width(); ++x, u += stepX, v += stepY)
                {
                    if (hasPathClip && coverage[x] == 0)
                    {
                        continue;
                    }
                    if (static_cast<std::uint64_t>(u) >= limitX || static_cast<std::uint64_t>(v) >= limitY)
                        continue;
                    const Color* upper = source.pixel(static_cast<int>(u >> 24), static_cast<int>(v >> 24));
                    const Color* lower = upper + source.stride();
                    // With a slight roll, most groups advance one column per pixel and stay on one row.
                    const auto lastU = u + 7 * stepX;
                    const auto lastV = v + 7 * stepY;
                    if (x + 8 <= area.width() && (u >> 24) + 8 < source.width()
                        && stepX <= 2 * unit && static_cast<std::uint64_t>(lastU) < limitX
                        && (lastV >> 24) == (v >> 24)
                        && (!hasPathClip || _mm256_movemask_ps(_mm256_cmp_ps(
                            _mm256_loadu_ps(coverage + x), _mm256_set1_ps(1.0f), _CMP_EQ_OQ)) == 255))
                    {
                        const __m256i right = weights(u, across);
                        const __m256i bottom = weights(v, down);
                        const __m256i br = _mm256_srli_epi32(_mm256_add_epi32(_mm256_mullo_epi32(right, bottom),
                            _mm256_set1_epi32(128)), 8);
                        const __m256i bl = _mm256_sub_epi32(bottom, br);
                        const __m256i tr = _mm256_sub_epi32(right, br);
                        const __m256i tl = _mm256_sub_epi32(_mm256_set1_epi32(256), _mm256_add_epi32(right, bl));
                        __m256i colors;
                        const int columnSpan = static_cast<int>((lastU >> 24) - (u >> 24));
                        if (columnSpan == 7)
                        {
                            colors = sampleEight(upper, lower, tl, tr, bl, br, loadEight);
                        }
                        else
                        {
                            const __m256i columns = _mm256_srli_epi32(_mm256_add_epi32(columnSteps,
                                _mm256_set1_epi32(static_cast<int>(u & (unit - 1)))), 24);
                            if (columnSpan < 7)
                            {
                                colors = sampleEight(upper, lower, tl, tr, bl, br, [&](const Color* pixels) {
                                    return _mm256_permutevar8x32_epi32(loadEight(pixels), columns);
                                });
                            }
                            else
                            {
                                // At up to two columns per pixel each half fits in one eight-column load.
                                const int offset = columnSpan - 7;
                                const __m256i highColumns = _mm256_sub_epi32(columns, _mm256_set1_epi32(offset));
                                colors = sampleEight(upper, lower, tl, tr, bl, br, [&](const Color* pixels) {
                                    const __m256i first = _mm256_permutevar8x32_epi32(loadEight(pixels), columns);
                                    const __m256i last = _mm256_permutevar8x32_epi32(loadEight(pixels + offset), highColumns);
                                    return _mm256_blend_epi32(first, last, 0xF0);
                                });
                            }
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
                    const unsigned opacity = hasPathClip ? static_cast<unsigned>(coverage[x] * 256) : 256;
                    Cpu::compositePixel(out[x], samplePixel(upper, lower, tl, tr, bl, br), opacity);
                }
            }
        }
    }
}
