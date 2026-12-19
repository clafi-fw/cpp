module;
#include <immintrin.h>
#include "Graphics.Cpu_Simd.h"
module ClaFi.Core.Graphics.Cpu_Painter_Circle;

import ClaFi.Core.Graphics.Cpu_Rasterizer;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::Graphics::Cpu
{

    // A corner circle is a quarter arc: the distance field is folded so that only the quadrant
    // facing the corner contributes. A sign of zero means no fold, which is the full circle.
    struct CornerSigns
    {
        float x{ 0.0f };
        float y{ 0.0f };
    };

    [[nodiscard]] static CornerSigns cornerSigns(std::optional<Corner> corner)
    {
        if (!corner.has_value())
            return{};

        switch (corner.value())
        {
            case Corner::TopLeft:
                return { 1.0f, 1.0f };
            case Corner::TopRight:
                return { -1.0f, 1.0f };
            case Corner::BottomRight:
                return { -1.0f, -1.0f };
            case Corner::BottomLeft:
                return { 1.0f, -1.0f };
        }
        noReach();
    }

    void CirclePainter::initBoundary()
    {
        m_corner.reset();
        m_boundingBox = FloatRect::FromCenter(m_pivot, m_radius);
    }

    void CirclePainter::initBoundary(Corner corner)
    {
        m_corner = corner;

        float pivotX = m_pivot.x;
        float pivotY = m_pivot.y;
        float radius = m_radius;

        switch (corner)
        {
            case Corner::TopLeft:
                m_boundingBox = { pivotX - radius, pivotY - radius, pivotX, pivotY };
                break;
            case Corner::TopRight:
                m_boundingBox = { pivotX, pivotY - radius, pivotX + radius, pivotY };
                break;
            case Corner::BottomRight:
                m_boundingBox = FloatRect::FromDimensions(m_pivot, { radius, radius });
                break;
            case Corner::BottomLeft:
                m_boundingBox = { pivotX - radius, pivotY, pivotX, pivotY + radius };
                break;
            default:
                break;
        }
    }

    void CirclePainter::rasterize(const Matrix3x2* brushTransform)
    {
        FloatRect boundary = m_boundingBox;
        if (!boundary.intersectWith(m_pixelView.clippedBounds()))
        {
            return;
        }

        const SolidColor* solidBg = std::get_if<SolidColor>(&m_backGroundColor);
        const SolidColor* solidBorder = std::get_if<SolidColor>(&m_borderColor);

        bool canUseFastPath = true;

        if (!solidBg && m_backGroundColor.index() != 0)
        {
            canUseFastPath = false;
        }

        if (!solidBorder && m_borderColor.index() != 0)
        {
            canUseFastPath = false;
        }

        if (canUseFastPath)
        {
            rasterizeWithSolidColors(boundary);
            return;
        }

        const IntRect pixelBounds = boundary.roundedOut();

        const bool hasBg = m_backGroundColor.index() != 0 || (solidBg && !solidBg->color.isTransparent());
        const bool hasBorder = m_borderWidth > 0.0f
            && (m_borderColor.index() != 0 || (solidBorder && !solidBorder->color.isTransparent()));

        if (hasBg)
        {
            g_rasterBuffers.prepareForEffect(pixelBounds.width(), pixelBounds.height(), true);
            rasterizeCircleMask(false, boundary, g_rasterBuffers.mask.data(), g_rasterBuffers.m_maskStride);
            compositeBrush(m_pixelView.subView(boundary), m_backGroundColor, brushTransform);
        }

        if (hasBorder)
        {
            g_rasterBuffers.prepareForEffect(pixelBounds.width(), pixelBounds.height(), true);
            rasterizeCircleMask(true, boundary, g_rasterBuffers.mask.data(), g_rasterBuffers.m_maskStride);
            compositeBrush(m_pixelView.subView(boundary), m_borderColor, brushTransform);
        }
    }

    void CirclePainter::stroke(FloatPoint pivot, const Brush& borderBrush, float radius, float borderWidth, const Matrix3x2* brushTransform)
    {
        m_pivot = pivot;
        m_radius = radius;
        m_borderWidth = borderWidth;
        m_borderColor = borderBrush;
        m_backGroundColor = SolidColor{ Color{} };
        m_corner.reset();

        initBoundary();
        rasterize(brushTransform);
    }

    void CirclePainter::fill(FloatPoint pivot, const Brush& bgColor, float radius, const Matrix3x2* brushTransform)
    {
        m_pivot = pivot;
        m_radius = radius;
        m_borderWidth = 0.0f;
        m_borderColor = SolidColor{ Color{} };
        m_backGroundColor = bgColor;
        m_corner.reset();

        initBoundary();
        rasterize(brushTransform);
    }

    [[nodiscard]] static __m256 circleCoverage(const __m256 distance, const __m256 radius)
    {
        const __m256 alpha = _mm256_add_ps(_mm256_sub_ps(radius, distance), _mm256_set1_ps(0.5f));
        return _mm256_max_ps(_mm256_min_ps(alpha, _mm256_set1_ps(1.0f)), _mm256_setzero_ps());
    }

    [[nodiscard]] static __m256 ringCoverage(const __m256 distance, const __m256 middle,
        const __m256 halfWidth)
    {
        const __m256 fromMiddle = _mm256_andnot_ps(_mm256_set1_ps(-0.0f),
            _mm256_sub_ps(distance, middle));
        return circleCoverage(fromMiddle, halfWidth);
    }

    template<typename Visit>
    static void walkCircle(const IntRect& pixels, const FloatPoint pivot, const float radius,
        const CornerSigns signs, const Visit& visit)
    {
        const FloatPoint center = pivot - FloatPoint{ 0.5f, 0.5f };
        const __m256 steps = _mm256_setr_ps(0.0f, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f);
        const float reach = radius + 1.0f;
        const __m256 limit = _mm256_set1_ps(reach * reach);
        const auto folded = [](const __m256 delta, const float sign) {
            return sign == 0.0f
                ? _mm256_andnot_ps(_mm256_set1_ps(-0.0f), delta)
                : _mm256_max_ps(_mm256_setzero_ps(), _mm256_mul_ps(delta, _mm256_set1_ps(-sign)));
        };
        for (int y = pixels.top; y < pixels.bottom; ++y)
        {
            const __m256 dy = folded(_mm256_set1_ps(static_cast<float>(y) - center.y), signs.y);
            const __m256 dySquared = _mm256_mul_ps(dy, dy);
            for (int x = pixels.left; x < pixels.right; x += 8)
            {
                const __m256 base = _mm256_set1_ps(static_cast<float>(x) - center.x);
                const __m256 dx = folded(_mm256_add_ps(base, steps), signs.x);
                const __m256 squared = _mm256_fmadd_ps(dx, dx, dySquared);
                if (_mm256_movemask_ps(_mm256_cmp_ps(squared, limit, _CMP_GT_OQ)) != 0xFF)
                {
                    visit(y - pixels.top, x - pixels.left, pixels.right - x, _mm256_sqrt_ps(squared));
                }
            }
        }
    }

    void CirclePainter::rasterizeWithSolidColors(const FloatRect& boundary)
    {
        const IntRect pixels = boundary.roundedOut();
        const bool hasBg = std::holds_alternative<SolidColor>(m_backGroundColor)
            && !std::get<SolidColor>(m_backGroundColor).color.isTransparent();
        const bool hasBorder = m_borderWidth > 0.0f && std::holds_alternative<SolidColor>(m_borderColor)
            && !std::get<SolidColor>(m_borderColor).color.isTransparent();

        float bgRadius = m_radius - (hasBorder ? m_borderWidth - 0.5f : 0.0f);

        Color bgColor = hasBg ? std::get<SolidColor>(m_backGroundColor).color : Color{};
        Color borderColor = hasBorder ? std::get<SolidColor>(m_borderColor).color : Color{};

        const float bgAlphaScale = bgColor.opacity();
        const float borderAlphaScale = borderColor.opacity();

        const __m256i vBgColorSimd = _mm256_set1_epi32(bgColor.fullyOpaque().asUint());
        const __m256i vBorderColorSimd = _mm256_set1_epi32(borderColor.fullyOpaque().asUint());

        Color* const first = m_pixelView.scanLineAbs(pixels.topLeft());
        const __m256 fillRadius = _mm256_set1_ps(bgRadius);
        const __m256 middle = _mm256_set1_ps(m_radius - m_borderWidth * 0.5f);
        const __m256 halfWidth = _mm256_set1_ps(m_borderWidth * 0.5f);
        const auto weights = [](const __m256 coverage, const float opacity) {
            const __m256 alpha = _mm256_mul_ps(_mm256_set1_ps(opacity), coverage);
            return _mm256_cvtps_epi32(_mm256_mul_ps(alpha, _mm256_set1_ps(256.0f)));
        };
        walkCircle(pixels, m_pivot, m_radius, cornerSigns(m_corner),
            [&](const int row, const int x, const int remaining, const __m256 distance) {
                int* pixel = reinterpret_cast<int*>(first + row * m_pixelView.stride() + x);
                const __m256i lanes = laneMask(remaining);
                __m256i result = _mm256_maskload_epi32(pixel, lanes);
                if (hasBg)
                {
                    result = blend8(result, vBgColorSimd,
                        weights(circleCoverage(distance, fillRadius), bgAlphaScale));
                }
                if (hasBorder)
                {
                    result = blend8(result, vBorderColorSimd,
                        weights(ringCoverage(distance, middle, halfWidth), borderAlphaScale));
                }
                _mm256_maskstore_epi32(pixel, lanes, result);
            });
    }

    void CirclePainter::rasterizeCircleMask(bool isRing, const FloatRect& bounds, float* mask, int stride)
    {
        const IntRect pixels = bounds.roundedOut();
        const __m256 radius = _mm256_set1_ps(m_radius);
        const __m256 halfWidth = _mm256_set1_ps(m_borderWidth * 0.5f);
        const __m256 middle = _mm256_sub_ps(radius, halfWidth);
        // prepareForEffect cleared the mask, including blocks outside the circle.
        walkCircle(pixels, m_pivot, m_radius, cornerSigns(m_corner),
            [&](const int row, const int x, const int remaining, const __m256 distance) {
                float* destination = mask + row * stride + x;
                const __m256 alpha = isRing
                    ? ringCoverage(distance, middle, halfWidth)
                    : circleCoverage(distance, radius);
                if (remaining >= 8)
                {
                    _mm256_storeu_ps(destination, alpha);
                }
                else
                {
                    _mm256_maskstore_ps(destination, laneMask(remaining), alpha);
                }
            });
    }

    void CirclePainter::compositeBrush(const PixelView& target, const Brush& brush, const Matrix3x2* brushTransform)
    {
        float glowSpreadScale = transformScale(brushTransform);
        g_rasterBuffers.composite(target, brush, brushTransform, glowSpreadScale);
    }
}
