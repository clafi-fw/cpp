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
    }

    PixelView::PixelView(const FloatRect& bounds, const FloatRect& clip, const ScanLines& scanLines)
        :
        PixelView{ bounds, clip, scanLines,
            { static_cast<int>(std::floor(bounds.left)), static_cast<int>(std::floor(bounds.top)) } }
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
        if (subBox.empty() || !pixels.intersectWith(clip.roundedOut()))
        {
            return { subBox, clip, { .stride = m_scanLines.stride } };
        }

        return { subBox, clip, {
            .data = m_scanLines.data + (pixels.top - m_pixelOrigin.y) * m_scanLines.stride
                + (pixels.left - m_pixelOrigin.x),
            .stride = m_scanLines.stride,
            .columns = pixels.width(),
            .rows = pixels.height()
        }, pixels.topLeft() };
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
        const IntRect area = clippedBounds().roundedOut();
        if (area.empty())
        {
            return;
        }

        int width = area.width();
        Color* firstLinePtr = scanLineAbs(static_cast<float>(area.left), static_cast<float>(area.top));
        PixelView::fillPixelLine(firstLinePtr, width, color);

        std::size_t lineSize = width * sizeof(Color);
        const std::intptr_t stride = m_scanLines.stride;
        for (int row = 1; row < area.height(); ++row)
        {
            std::memcpy(firstLinePtr + row * stride, firstLinePtr, lineSize);
        }
    }

    void PixelView::drawSurface(const PixelView& source, const FloatPoint& destPos) const
    {
        // A whole pixel offset, so a surface landing between two device pixels is placed on
        // one of them and each row stays a straight memcpy.
        const int offsetX = static_cast<int>(std::round(destPos.x - source.left()));
        const int offsetY = static_cast<int>(std::round(destPos.y - source.top()));

        IntRect area = source.clippedBounds().roundedOut();
        area.offset(offsetX, offsetY);
        if (!area.intersectWith(clippedBounds().roundedOut()))
        {
            return;
        }

        const std::size_t bytesPerRow = static_cast<std::size_t>(area.width()) * sizeof(Color);
        const float srcX = static_cast<float>(area.left - offsetX);

        for (int y = area.top; y < area.bottom; ++y)
        {
            Color* destRow = scanLineAbs(static_cast<float>(area.left), static_cast<float>(y));
            const Color* srcRow = source.scanLineAbs(srcX, static_cast<float>(y - offsetY));
            std::memcpy(destRow, srcRow, bytesPerRow);
        }
    }

    void PixelView::blendSurface(const PixelView& source, const FloatPoint& destPos,
        float amount) const
    {
        if (amount <= 0.0f)
        {
            return;
        }

        const int offsetX = static_cast<int>(std::round(destPos.x - source.left()));
        const int offsetY = static_cast<int>(std::round(destPos.y - source.top()));

        IntRect area = source.clippedBounds().roundedOut();
        area.offset(offsetX, offsetY);
        if (!area.intersectWith(clippedBounds().roundedOut()))
        {
            return;
        }

        const int width = area.width();
        const float srcX = static_cast<float>(area.left - offsetX);
        // Taken in 1/256ths so the whole row runs in integers, which is the range
        // Color::blend_fixed states. An amount of 1 lands on 256, where the destination keeps
        // nothing and the source arrives exactly.
        const int mix = static_cast<int>(std::clamp(amount, 0.0f, 1.0f) * 256.0f);

        for (int y = area.top; y < area.bottom; ++y)
        {
            Color* destRow = scanLineAbs(static_cast<float>(area.left), static_cast<float>(y));
            const Color* srcRow = source.scanLineAbs(srcX, static_cast<float>(y - offsetY));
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

        // Placed and bounded as drawSurface and blendSurface are.
        const int offsetX = static_cast<int>(std::round(destPos.x - source.left()));
        const int offsetY = static_cast<int>(std::round(destPos.y - source.top()));

        IntRect area = source.clippedBounds().roundedOut();
        area.offset(offsetX, offsetY);
        if (!area.intersectWith(clippedBounds().roundedOut()))
        {
            return;
        }

        const int width = area.width();
        const float srcX = static_cast<float>(area.left - offsetX);
        // In 1/256ths, as blendSurface takes its amount. A premultiplied pixel is faded by
        // scaling all four channels alike.
        const std::uint32_t scale =
            static_cast<std::uint32_t>(std::clamp(opacity, 0.0f, 1.0f) * 256.0f);
        // Eight pixels at a time, and the ones left over at the end of a row one at a time.
        for (int y = area.top; y < area.bottom; ++y)
        {
            Color* destRow = scanLineAbs(static_cast<float>(area.left), static_cast<float>(y));
            const Color* srcRow = source.scanLineAbs(srcX, static_cast<float>(y - offsetY));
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
