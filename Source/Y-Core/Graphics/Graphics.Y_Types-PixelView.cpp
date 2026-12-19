module;
#include "Graphics.Cpu_Simd.h"
module ClaFi.Core.Graphics.Types;

import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::Graphics
{
    //-------------------------------------------------------------------------

    namespace
    {
        // Beyond the exact integer range of float, the last representable edge must still lie inside the scan lines.
        float upperPixelEdge(const int edge)
        {
            const float rounded = static_cast<float>(edge);
            if (static_cast<double>(rounded) > edge)
            {
                return std::nextafter(rounded, -std::numeric_limits<float>::infinity());
            }
            return rounded;
        }

        template<typename Pixel>
        void copyRows(const Pixel* source, const std::intptr_t sourceStep,
            Color* destination, const std::intptr_t destinationStride, const IntSize size)
        {
            if (!hasArea(size))
                return;
            const std::size_t bytes = static_cast<std::size_t>(size.x) * sizeof(Color);
            for (int y = 0; y < size.y; ++y)
                std::memcpy(destination + y * destinationStride, source + y * sourceStep, bytes);
        }
    }

    void copyPixelRows(const Color* source, const std::intptr_t sourceStride,
        Color* destination, const std::intptr_t destinationStride, const IntSize size)
    {
        copyRows(source, sourceStride, destination, destinationStride, size);
    }

    void copyPixelRowsFromBytes(const void* source, const std::intptr_t sourcePitch,
        Color* destination, const std::intptr_t destinationStride, const IntSize size)
    {
        copyRows(static_cast<const std::byte*>(source), sourcePitch, destination,
            destinationStride, size);
    }

    void expandDoubledRow(const std::span<const Color> source, const std::span<Color> destination)
    {
        if (source.size() > destination.size() / 2)
        {
            throw std::invalid_argument("Destination row is too short");
        }
        std::size_t x = 0;
#if defined(__AVX2__)
        for (; x + 8 <= source.size(); x += 8)
        {
            const Cpu::DoubledPixels pixels = Cpu::doubleEightPixels(source.data() + x);
            Color* output = destination.data() + 2 * x;
            _mm256_storeu_si256(reinterpret_cast<__m256i*>(output), pixels.first);
            _mm256_storeu_si256(reinterpret_cast<__m256i*>(output + 8), pixels.second);
        }
#endif
        for (; x < source.size(); ++x)
        {
            destination[2 * x] = source[x];
            destination[2 * x + 1] = source[x];
        }
    }

    PixelView::PixelView(const FloatRect& bounds, const FloatRect& clip, const ScanLines& scanLines)
        :
        PixelView{ bounds, clip, scanLines, bounds.topLeft().flooredToInt() }
    {
    }

    PixelView::PixelView(const FloatRect& bounds, const FloatRect& clip, const ScanLines& scanLines,
        const IntPoint pixelOrigin)
        :
        m_bounds{ bounds },
        m_clipBox{ clip },
        m_scanLines{ scanLines },
        m_pixelOrigin{ pixelOrigin },
        m_clippedBounds{ bounds }
    {
        const IntRect owned = scanLines.data
            ? IntRect::FromDimensions(pixelOrigin, { scanLines.columns, scanLines.rows })
            : IntRect{};
        const FloatRect storage{ static_cast<float>(owned.left), static_cast<float>(owned.top),
            upperPixelEdge(owned.right), upperPixelEdge(owned.bottom) };
        if (!m_clippedBounds.intersectWith(clip) || !m_clippedBounds.intersectWith(storage))
        {
            m_clippedBounds = {};
        }
    }

    PixelView PixelView::subView(const FloatRect& subBox) const
    {
        const FloatRect clip = clippedBounds();
        IntRect pixels = subBox.roundedOut();
        if (subBox.empty() || !pixels.intersectWith(clippedPixels()))
        {
            return { subBox, clip, { .stride = m_scanLines.stride } };
        }

        return { subBox, clip, {
            .data = scanLineAbs(pixels.topLeft()),
            .stride = m_scanLines.stride,
            .columns = pixels.width(),
            .rows = pixels.height()
        }, pixels.topLeft() };
    }

    IntRect PixelView::transferArea(const PixelView& source, const IntPoint offset) const
    {
        IntRect area = source.clippedPixels();
        area.offset(offset);
        if (!area.intersectWith(clippedPixels()))
            return {};
        return area;
    }

    void PixelView::fillPixelLine(Color* lineStart, std::size_t lineLength, Color lineColor)
    {
#if 1
        std::fill_n(lineStart, lineLength, lineColor);
#else
        // preparing the first segment of 64 pixels length
        Color* currentPix = lineStart;
        std::size_t bufferLengthInPixels = (std::min)(64ull, lineLength);
        const Color* segmentEnd = currentPix + bufferLengthInPixels;
        while (currentPix < segmentEnd)
        {
            *currentPix = lineColor;
            ++currentPix;
        }
        // propagating prepared 64 pixels segment along the line
        segmentEnd = lineStart + lineLength - bufferLengthInPixels;
        std::size_t buffBytesNum = bufferLengthInPixels * sizeof(Color);
        while (currentPix < segmentEnd)
        {
            std::memcpy(currentPix, lineStart, buffBytesNum);
            currentPix += bufferLengthInPixels;
        }
        // fill remaining tail
        segmentEnd += bufferLengthInPixels;
        while (currentPix < segmentEnd)
        {
            *currentPix = lineColor;
            ++currentPix;
        }
#endif
    }

    void PixelView::fill(Color color) const
    {
        const IntRect area = clippedPixels();
        if (area.empty())
        {
            return;
        }

        const int width = area.width();
        Color* firstRow = scanLineAbs(area.topLeft());
        fillPixelLine(firstRow, width, color);
        if (area.height() > 1)
        {
            const std::intptr_t stride = m_scanLines.stride;
            copyPixelRows(firstRow, 0, firstRow + stride, stride, { width, area.height() - 1 });
        }
    }

    namespace
    {
        struct SurfaceTransfer
        {
            IntRect area;
            int sourceX;
            int offsetY;
        };

        [[nodiscard]] SurfaceTransfer surfaceTransfer(const PixelView& target, const PixelView& source,
            const FloatPoint destPos)
        {
            const IntPoint offset = (destPos - source.topLeft()).rounded();
            const IntRect area = target.transferArea(source, offset);
            if (area.empty())
                return {};
            return { area, area.left - offset.x, offset.y };
        }
    }

    void PixelView::drawSurface(const PixelView& source, const FloatPoint& destPos) const
    {
        const auto [area, srcX, offsetY] = surfaceTransfer(*this, source, destPos);
        if (area.empty())
            return;

        copyPixelRows(source.scanLineAbs({ srcX, area.top - offsetY }), source.stride(),
            scanLineAbs(area.topLeft()), stride(), area.dimensions());
    }

    void PixelView::blendSurface(const PixelView& source, const FloatPoint& destPos,
        float amount) const
    {
        if (amount <= 0.0f)
        {
            return;
        }

        const auto [area, srcX, offsetY] = surfaceTransfer(*this, source, destPos);
        if (area.empty())
            return;

        const int width = area.width();
        const int mix = blendFactor256(amount);

        for (int y = area.top; y < area.bottom; ++y)
        {
            Color* destRow = scanLineAbs({ area.left, y });
            const Color* srcRow = source.scanLineAbs({ srcX, y - offsetY });
            for (int x = 0; x < width; ++x)
            {
                destRow[x].blend0256(srcRow[x], mix);
            }
        }
    }

    void PixelView::compositeSurface(const PixelView& source, const FloatPoint& destPos,
        const float opacity) const
    {
        if (opacity <= 0.0f)
        {
            return;
        }

        const auto [area, srcX, offsetY] = surfaceTransfer(*this, source, destPos);
        if (area.empty())
            return;

        const int width = area.width();
        const std::uint32_t scale = static_cast<std::uint32_t>(blendFactor256(opacity));
        // Eight pixels at a time, and the ones left over at the end of a row one at a time.
        for (int y = area.top; y < area.bottom; ++y)
        {
            Color* destRow = scanLineAbs({ area.left, y });
            const Color* srcRow = source.scanLineAbs({ srcX, y - offsetY });
            int x = 0;
            for (; x + 8 <= width; x += 8)
            {
                const __m256i pixels = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(srcRow + x));
                Cpu::compositeEight(destRow + x, pixels, scale);
            }
            for (; x < width; ++x)
                Cpu::compositePixel(destRow[x], srcRow[x], scale);
        }
    }
}
