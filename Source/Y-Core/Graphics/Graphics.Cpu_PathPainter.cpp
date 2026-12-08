module;
#include "Graphics.Cpu_Simd.h"
module ClaFi.Core.Graphics.Cpu_PathPainter;

import ClaFi.Core.Graphics.Cpu_Rasterizer;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::Graphics::Cpu
{
    bool PixelPathPainter::drawShortStroke(const PixelPath& path, const PathDrawLayer& layer,
        const Matrix3x2* transform)
    {
        const auto& commands = path.commands();
        const auto* solid = std::get_if<SolidColor>(&layer.brush);
        if (commands.size() != 2 || m_rasterBuffers.hasActiveClip || !solid
            || layer.geometry.mode != PathRenderMode::Stroke
            || layer.geometry.strokeCap != StrokeCap::Round
            || commands[0].type != PathCommandType::MoveTo || commands[1].type != PathCommandType::LineTo)
        {
            return false;
        }

        const FloatPoint start = transform ? transform->transform(commands[0].p1) : commands[0].p1;
        const FloatPoint end = transform ? transform->transform(commands[1].p1) : commands[1].p1;
        const FloatPoint delta = end - start;
        const float radius = layer.geometry.strokeWidth * (transform ? transform->getScaleFactor() : 1.0f) * 0.5f;
        // Longer diagonals cost less as the rasterizer's narrow runs along each scanline.
        if (std::abs(delta.x) + 2 * radius > 32 || std::abs(delta.y) + 2 * radius > 32 || radius <= 0)
        {
            return false;
        }
        if (start == end)
        {
            return true;
        }

        FloatRect bounds{
            std::min(start.x, end.x) - radius, std::min(start.y, end.y) - radius,
            std::max(start.x, end.x) + radius, std::max(start.y, end.y) + radius
        };
        if (!bounds.intersectWith(m_surface.clippedBounds()))
        {
            return true;
        }
        const IntRect pixels = bounds.roundedOut();

        const float inverseLengthSquared = 1.0f / (delta.x * delta.x + delta.y * delta.y);
        const __m256 pixelCenters = _mm256_setr_ps(0.5f, 1.5f, 2.5f, 3.5f, 4.5f, 5.5f, 6.5f, 7.5f);
        const __m256 segmentX = _mm256_set1_ps(delta.x);
        const __m256 segmentY = _mm256_set1_ps(delta.y);
        const __m256 vRadius = _mm256_set1_ps(radius);
        const __m256 opacity = _mm256_set1_ps(solid->color.alpha / 255.0f);
        const __m256i ink = _mm256_set1_epi32(solid->color.fullyOpaque().asUint());
        Color* const firstRow = m_surface.scanLineAbs(static_cast<float>(pixels.left), static_cast<float>(pixels.top));
        for (int y = pixels.top; y < pixels.bottom; ++y)
        {
            Color* const row = firstRow + (y - pixels.top) * m_surface.stride();
            const __m256 py = _mm256_set1_ps(static_cast<float>(y) + 0.5f);
            for (int x = pixels.left; x < pixels.right; x += 8)
            {
                const __m256 px = _mm256_add_ps(_mm256_set1_ps(static_cast<float>(x)), pixelCenters);
                const __m256 dx = _mm256_sub_ps(px, _mm256_set1_ps(start.x));
                const __m256 dy = _mm256_sub_ps(py, _mm256_set1_ps(start.y));
                const __m256 dot = _mm256_add_ps(_mm256_mul_ps(dx, segmentX), _mm256_mul_ps(dy, segmentY));
                const __m256 t = _mm256_min_ps(_mm256_set1_ps(1.0f), _mm256_max_ps(_mm256_setzero_ps(),
                    _mm256_mul_ps(dot, _mm256_set1_ps(inverseLengthSquared))));
                const __m256 offsetX = _mm256_sub_ps(dx, _mm256_mul_ps(t, segmentX));
                const __m256 offsetY = _mm256_sub_ps(dy, _mm256_mul_ps(t, segmentY));
                const __m256 distance = _mm256_sqrt_ps(_mm256_add_ps(
                    _mm256_mul_ps(offsetX, offsetX), _mm256_mul_ps(offsetY, offsetY)));
                const __m256 ramp = _mm256_add_ps(_mm256_sub_ps(vRadius, distance), _mm256_set1_ps(0.5f));
                const __m256 coverage = _mm256_min_ps(_mm256_set1_ps(1.0f),
                    _mm256_max_ps(_mm256_setzero_ps(), ramp));
                const __m256i alpha = _mm256_cvtps_epi32(
                    _mm256_mul_ps(_mm256_mul_ps(coverage, opacity), _mm256_set1_ps(256.0f)));
                const int count = std::min(8, pixels.right - x);
                const __m256i lanes = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(g_maskTableMiddlePtr - count));
                int* destination = reinterpret_cast<int*>(row + (x - pixels.left));
                const __m256i previous = _mm256_maskload_epi32(destination, lanes);
                _mm256_maskstore_epi32(destination, lanes, blend8(previous, ink, alpha));
            }
        }
        return true;
    }
}
