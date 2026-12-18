module;
#include <immintrin.h>
#include "Graphics.Cpu_Simd.h"
module ClaFi.Core.Graphics.Cpu_Rasterizer;

import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.Utils;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::Graphics::Cpu
{
    thread_local RasterBuffers g_rasterBuffers{};

    HeldRasterClip::HeldRasterClip()
        :
        m_active{ g_rasterBuffers.hasActiveClip },
        m_mask{ g_rasterBuffers.activeClipMaskPtr },
        m_box{ g_rasterBuffers.clipBox },
        m_stride{ g_rasterBuffers.m_clipStride }
    {
    }

    HeldRasterClip::~HeldRasterClip()
    {
        g_rasterBuffers.hasActiveClip = m_active;
        g_rasterBuffers.activeClipMaskPtr = m_mask;
        g_rasterBuffers.clipBox = m_box;
        g_rasterBuffers.m_clipStride = m_stride;
    }

    struct SimdEnv
    {
        const __m256 vZero = _mm256_setzero_ps();
        const __m256 vOne = _mm256_set1_ps(1.0f);
        const __m256 v05 = _mm256_set1_ps(0.5f);
        const __m256 v256 = _mm256_set1_ps(256.0f);
        const __m256 vSteps = _mm256_setr_ps(0.5f, 1.5f, 2.5f, 3.5f, 4.5f, 5.5f, 6.5f, 7.5f);
        const __m256i vZeroi = _mm256_setzero_si256();

        [[nodiscard]] __m256i loadMask(int remaining) const;
    };

    // Holds precalculated row invariants for distance field calculations
    struct RowSdfEdge
    {
        __m256 vP1x;
        __m256 vDx;
        __m256 vDy;
        __m256 vDyDy;     // Precalculated dy * e.dy as a broadcasted vector
        __m256 vDyScalar; // Precalculated dy as a broadcasted vector
        __m256 vInvLenSq;
    };

    // Number of active edges a single scanline can carry. Edges past this cap are ignored
    // for that row, so the bound has to exceed the worst-case crossing count of any real path.
    constexpr int k_maxRowEdges = 512;

    [[nodiscard]] static __m256 calcEdgeDistSq(__m256 vPx, __m256 vPy, const RenderEdge& e)
    {
        const __m256 vZero = _mm256_setzero_ps();
        const __m256 vOne = _mm256_set1_ps(1.0f);

        __m256 vP1x = _mm256_set1_ps(e.p1.x);
        __m256 vP1y = _mm256_set1_ps(e.p1.y);
        __m256 vDx = _mm256_set1_ps(e.dx);
        __m256 vDy = _mm256_set1_ps(e.dy);

        __m256 dx = _mm256_sub_ps(vPx, vP1x);
        __m256 dy = _mm256_sub_ps(vPy, vP1y);

        __m256 t = _mm256_min_ps(vOne, _mm256_max_ps(vZero,
            _mm256_mul_ps(_mm256_add_ps(_mm256_mul_ps(dx, vDx), _mm256_mul_ps(dy, vDy)), _mm256_set1_ps(e.invLenSq))));

        __m256 offsetX = _mm256_sub_ps(dx, _mm256_mul_ps(t, vDx));
        __m256 offsetY = _mm256_sub_ps(dy, _mm256_mul_ps(t, vDy));

        return _mm256_add_ps(_mm256_mul_ps(offsetX, offsetX), _mm256_mul_ps(offsetY, offsetY));
    }

    [[nodiscard]] static __m256 calcStrokeEdgeDistSq(__m256 vPx, __m256 vPy, const RenderEdge& e, StrokeCap cap, float radius)
    {
        const __m256 vZero = _mm256_setzero_ps();
        const __m256 vOne = _mm256_set1_ps(1.0f);

        __m256 vDx = _mm256_set1_ps(e.dx);
        __m256 vDy = _mm256_set1_ps(e.dy);
        __m256 dx = _mm256_sub_ps(vPx, _mm256_set1_ps(e.p1.x));
        __m256 dy = _mm256_sub_ps(vPy, _mm256_set1_ps(e.p1.y));

        __m256 dot = _mm256_add_ps(_mm256_mul_ps(dx, vDx), _mm256_mul_ps(dy, vDy));
        __m256 tUnclamped = _mm256_mul_ps(dot, _mm256_set1_ps(e.invLenSq));
        __m256 tClamped = _mm256_min_ps(vOne, _mm256_max_ps(vZero, tUnclamped));

        __m256 clampedX = _mm256_sub_ps(dx, _mm256_mul_ps(tClamped, vDx));
        __m256 clampedY = _mm256_sub_ps(dy, _mm256_mul_ps(tClamped, vDy));
        __m256 finalDistSq = _mm256_add_ps(_mm256_mul_ps(clampedX, clampedX), _mm256_mul_ps(clampedY, clampedY));

        if (e.isStartCap)
        {
            __m256 startMask = _mm256_cmp_ps(vZero, tUnclamped, 30);
            if (_mm256_movemask_ps(startMask) != 0)
            {
                __m256 perpX = _mm256_sub_ps(dx, _mm256_mul_ps(tUnclamped, vDx));
                __m256 perpY = _mm256_sub_ps(dy, _mm256_mul_ps(tUnclamped, vDy));
                __m256 perpDistSq = _mm256_add_ps(_mm256_mul_ps(perpX, perpX), _mm256_mul_ps(perpY, perpY));

                __m256 perpDist = _mm256_sqrt_ps(perpDistSq);
                __m256 longDist = _mm256_mul_ps(_mm256_sub_ps(vZero, dot), _mm256_set1_ps(e.invLen));
                // A butt end is its own cap line: the distance past it counts from the stroke's
                // edge, so the ramp is centered on that line as it is on the sides.
                if (cap == StrokeCap::Butt)
                {
                    longDist = _mm256_add_ps(longDist, _mm256_set1_ps(radius));
                }

                __m256 dist = _mm256_max_ps(perpDist, longDist);
                __m256 distSq = _mm256_mul_ps(dist, dist);
                finalDistSq = _mm256_blendv_ps(finalDistSq, distSq, startMask);
            }
        }

        if (e.isEndCap)
        {
            __m256 endMask = _mm256_cmp_ps(tUnclamped, vOne, 30);
            if (_mm256_movemask_ps(endMask) != 0)
            {
                __m256 perpX = _mm256_sub_ps(dx, _mm256_mul_ps(tUnclamped, vDx));
                __m256 perpY = _mm256_sub_ps(dy, _mm256_mul_ps(tUnclamped, vDy));
                __m256 perpDistSq = _mm256_add_ps(_mm256_mul_ps(perpX, perpX), _mm256_mul_ps(perpY, perpY));

                __m256 perpDist = _mm256_sqrt_ps(perpDistSq);
                __m256 longDist = _mm256_sub_ps(_mm256_mul_ps(dot, _mm256_set1_ps(e.invLen)), _mm256_set1_ps(e.len));
                if (cap == StrokeCap::Butt)
                {
                    longDist = _mm256_add_ps(longDist, _mm256_set1_ps(radius));
                }

                __m256 dist = _mm256_max_ps(perpDist, longDist);
                __m256 distSq = _mm256_mul_ps(dist, dist);
                finalDistSq = _mm256_blendv_ps(finalDistSq, distSq, endMask);
            }
        }

        return finalDistSq;
    }

    [[nodiscard]] static __m256 calcSdfAlpha(__m256 minEdgeDistSq, __m256i vInsideMask, float outset, const SimdEnv& env)
    {
        __m256 dist = _mm256_sqrt_ps(minEdgeDistSq);
        __m256 signedDist = _mm256_blendv_ps(_mm256_sub_ps(env.vZero, dist), dist, _mm256_castsi256_ps(vInsideMask));
        return _mm256_min_ps(env.vOne, _mm256_max_ps(env.vZero, _mm256_add_ps(signedDist, _mm256_set1_ps(0.5f + outset))));
    }

    static void blendAndStoreBlock(
        Color* dest,
        __m256i vLoadMask,
        __m256i vSrcColor,
        __m256i vAlphaI,
        const SimdEnv& env,
        bool useSolidFastPath = false)
    {
        if (_mm256_movemask_epi8(_mm256_cmpeq_epi32(vAlphaI, env.vZeroi)) == 0xFFFFFFFF)
        {
            return;
        }

        if (useSolidFastPath && _mm256_movemask_epi8(_mm256_cmpgt_epi32(vAlphaI, _mm256_set1_epi32(254))) == 0xFFFFFFFF)
        {
            _mm256_maskstore_epi32(reinterpret_cast<int*>(dest), vLoadMask, vSrcColor);
            return;
        }

        __m256i vDest = _mm256_maskload_epi32(reinterpret_cast<int*>(dest), vLoadMask);
        _mm256_maskstore_epi32(reinterpret_cast<int*>(dest), vLoadMask, blend8(vDest, vSrcColor, vAlphaI));
    }

    [[nodiscard]] static __m256 calcGlowDist(__m256 vDx, __m256 vDyNorm, __m256 vDySq, __m256 vDyQuad, GlowShape shape)
    {
        if (shape == GlowShape::Circle)
        {
            __m256 square = _mm256_add_ps(_mm256_mul_ps(vDx, vDx), vDySq);
            return _mm256_mul_ps(square, _mm256_rsqrt_ps(square));
        }

        if (shape == GlowShape::SoftRectangle)
        {
            __m256 vDxSq = _mm256_mul_ps(vDx, vDx);
            __m256 square = _mm256_add_ps(_mm256_mul_ps(vDxSq, vDxSq), vDyQuad);
            square = _mm256_mul_ps(square, _mm256_rsqrt_ps(square));
            square = _mm256_sqrt_ps(square);
            return _mm256_mul_ps(square, _mm256_rsqrt_ps(square));
        }

        return _mm256_max_ps(vDx, vDyNorm);
    }

    // A matrix with no area has no inverse; the infinities it answers meet the ramp's clamp.
    [[nodiscard]] static Matrix3x2 inverted(const Matrix3x2& matrix)
    {
        const float invDeterminant = 1.0f / (matrix.a * matrix.d - matrix.b * matrix.c);
        return {
            matrix.d * invDeterminant,
            -matrix.b * invDeterminant,
            -matrix.c * invDeterminant,
            matrix.a * invDeterminant,
            (matrix.c * matrix.f - matrix.d * matrix.e) * invDeterminant,
            (matrix.b * matrix.e - matrix.a * matrix.f) * invDeterminant,
        };
    }

    __m256i SimdEnv::loadMask(int remaining) const
    {
        if (remaining >= 8)
        {
            return _mm256_set1_epi32(-1);
        }
        return _mm256_loadu_si256(reinterpret_cast<const __m256i*>(g_maskTableMiddlePtr - remaining));
    }

    void RasterBuffers::prepareForEffect(int width, int height, bool clearMask)
    {
        m_maskRuns.clear();
        m_maskStride = (width + 7) & ~7;
        std::size_t needed = static_cast<std::size_t>(m_maskStride) * height + 8;
        if (mask.size() < needed)
        {
            // NoAllocFloatVector skips value-initialization, so the grown tail is indeterminate
            // until either the clearMask fill below or a full-coverage rasterize pass writes it.
            mask.resize(needed);
        }

        if (clearMask)
        {
            std::fill(mask.begin(), mask.begin() + needed, 0.0f);
        }
    }

    void RasterBuffers::prepareEdgeBuckets(const FloatRect& bounds, float padding)
    {
        int top = static_cast<int>(std::floor(bounds.top));
        int bottom = static_cast<int>(std::ceil(bounds.bottom));
        int height = bottom - top;

        // An inverted rect would otherwise reach resize() with a negative count, which converts
        // to a size_t large enough to throw.
        if (height < 0)
        {
            return;
        }

        if (m_edgeBuckets.size() < static_cast<std::size_t>(height) + 1)
        {
            m_edgeBuckets.resize(static_cast<std::size_t>(height) + 1);
        }

        for (int i = 0; i <= height; ++i)
        {
            m_edgeBuckets[i].clear();
        }

        for (std::uint32_t edgeIndex = 0; edgeIndex < m_edgeCache.size(); ++edgeIndex)
        {
            const RenderEdge& edge = m_edgeCache[edgeIndex];

            int startY = static_cast<int>(std::floor(edge.minY - padding)) - top;
            int endY = static_cast<int>(std::ceil(edge.maxY + padding));

            startY = std::max(startY, 0);
            endY = std::min(endY, bottom) - top;

            for (int y = startY; y < endY; ++y)
            {
                if (y <= height)
                {
                    m_edgeBuckets[y].push_back(edgeIndex);
                }
            }
        }
    }

    // Marks, as a count rising at the first group and falling after the last, the groups of
    // eight pixels from `left` that a point on row `py` within `reach` of the edge can fall in:
    // the edge's run over the rows `reach` either side, widened by `reach`.
    static void markNearEdge(const RenderEdge& edge, const float py, const float reach,
        const int left, std::vector<int>& nearEdges)
    {
        float from = 0.0f;
        float to = 1.0f;
        if (edge.dy != 0.0f)
        {
            const float above = (py - reach - edge.p1.y) / edge.dy;
            const float below = (py + reach - edge.p1.y) / edge.dy;
            from = std::max(0.0f, std::min(above, below));
            to = std::min(1.0f, std::max(above, below));
        }
        else if (std::abs(py - edge.p1.y) >= reach)
        {
            return;
        }
        if (from > to)
            return;

        const float fromX = edge.p1.x + from * edge.dx;
        const float toX = edge.p1.x + to * edge.dx;
        const int lastGroup = static_cast<int>(nearEdges.size()) - 2;
        const int first = static_cast<int>(std::floor((std::min(fromX, toX) - reach
            - static_cast<float>(left)) / 8.0f));
        const int last = static_cast<int>(std::floor((std::max(fromX, toX) + reach
            - static_cast<float>(left)) / 8.0f));
        if (last < 0 || first > lastGroup)
            return;
        ++nearEdges[static_cast<std::size_t>(std::max(first, 0))];
        --nearEdges[static_cast<std::size_t>(std::min(last, lastGroup) + 1)];
    }

    // **The coverage of a fill, row by row**, handed to the sink eight pixels at a time: a fill
    // that builds a mask stores it, and a fill that blends as it walks takes it instead, so what a
    // pixel is covered by is decided in one place for both.
    template<typename CoverageSink>
    void RasterBuffers::walkFill(const FloatRect& bounds, const float outset, const FillRule rule,
        const CoverageSink& sink)
    {
        SimdEnv env;

        const int startY = static_cast<int>(std::floor(bounds.top));
        const int endY = static_cast<int>(std::ceil(bounds.bottom));
        const int startX = static_cast<int>(std::floor(bounds.left));
        const int endX = static_cast<int>(std::ceil(bounds.right));
        const int width = endX - startX;

        // Stack-allocated row invariants, aligned to the AVX 32-byte boundary.
        alignas(32) __m256 crossingXInts[k_maxRowEdges];
        alignas(32) __m256i crossingDirs[k_maxRowEdges];
        alignas(32) RowSdfEdge preppedEdges[k_maxRowEdges];

        // **Only the pixels near an edge need the distance field.** Further than half a pixel
        // and the outset from every edge the alpha is the winding's 0 or 1, so each row marks the
        // groups of eight that any edge comes within reach of - a pixel more against rounding -
        // and gives the rest the winding alone. The inside of a large shape costs a store.
        const float reach = 1.5f + std::abs(outset);
        const int groups = (width + 7) / 8;
        std::vector<int> nearEdges(static_cast<std::size_t>(groups) + 1);

        for (int y = startY; y < endY; ++y)
        {
            const float py = static_cast<float>(y) + 0.5f;
            const EdgeIndices& activeEdges = edgeIndices(y, startY);

            int numCrossing = 0;
            int numSdf = 0;
            std::fill(nearEdges.begin(), nearEdges.end(), 0);

            // 1. Pre-pass: hoist every row invariant out of the horizontal loop.
            for (std::uint32_t idx : activeEdges)
            {
                const RenderEdge& e = m_edgeCache[idx];

                // Crossing check and xInt calculation, once per row per edge.
                if (py >= e.minY && py < e.maxY)
                {
                    if (numCrossing < k_maxRowEdges)
                    {
                        float xInt = e.p1.x + (py - e.p1.y) * e.dx * e.invDy;
                        crossingXInts[numCrossing] = _mm256_set1_ps(xInt);
                        crossingDirs[numCrossing] = _mm256_set1_epi32(e.dy > 0.0f ? 1 : -1);
                        ++numCrossing;
                    }
                }

                // Pre-broadcast distance parameters, once per row per edge.
                if (numSdf < k_maxRowEdges)
                {
                    float dy = py - e.p1.y;
                    RowSdfEdge& prepped = preppedEdges[numSdf++];
                    prepped.vP1x = _mm256_set1_ps(e.p1.x);
                    prepped.vDx = _mm256_set1_ps(e.dx);
                    prepped.vDy = _mm256_set1_ps(e.dy);
                    prepped.vDyDy = _mm256_set1_ps(dy * e.dy);
                    prepped.vDyScalar = _mm256_set1_ps(dy);
                    prepped.vInvLenSq = _mm256_set1_ps(e.invLenSq);
                    markNearEdge(e, py, reach, startX, nearEdges);
                }
            }
            int nearCount = 0;

            // 2. Horizontal loop: no branches, no divisions.
            for (int xOffset = 0; xOffset < width; xOffset += 8)
            {
                __m256 vPx = _mm256_add_ps(_mm256_set1_ps(static_cast<float>(startX + xOffset)), env.vSteps);
                __m256 minEdgeDistSq = _mm256_set1_ps(1e10f);

                // Inside the path by the rule the fill carries: parity of the crossings either
                // side of the pixel, or their net direction. SVG's initial rule is the net one.
                __m256i vInsideMask = env.vZeroi;
                if (rule == FillRule::EvenOdd)
                {
                    for (int i = 0; i < numCrossing; ++i)
                    {
                        vInsideMask = _mm256_xor_si256(
                            vInsideMask,
                            _mm256_castps_si256(_mm256_cmp_ps(vPx, crossingXInts[i], 30))
                        );
                    }
                }
                else
                {
                    __m256i vWinding = env.vZeroi;
                    for (int i = 0; i < numCrossing; ++i)
                    {
                        const __m256i crossed = _mm256_castps_si256(
                            _mm256_cmp_ps(vPx, crossingXInts[i], 30));
                        vWinding = _mm256_add_epi32(vWinding,
                            _mm256_and_si256(crossed, crossingDirs[i]));
                    }
                    // The winding is anything but zero, which is every lane the equality misses.
                    vInsideMask = _mm256_xor_si256(
                        _mm256_cmpeq_epi32(vWinding, env.vZeroi),
                        _mm256_set1_epi32(-1));
                }

                nearCount += nearEdges[static_cast<std::size_t>(xOffset / 8)];
                const int remaining = width - xOffset;
                if (nearCount == 0)
                {
                    sink(y - startY, xOffset, remaining,
                        _mm256_and_ps(_mm256_castsi256_ps(vInsideMask), env.vOne));
                    continue;
                }

                // Distance field, using the pre-broadcast row constants.
                for (int i = 0; i < numSdf; ++i)
                {
                    const RowSdfEdge& prepped = preppedEdges[i];

                    __m256 dx = _mm256_sub_ps(vPx, prepped.vP1x);

                    // t = clamp((dx * vDx + vDyDy) * vInvLenSq, 0.0, 1.0)
                    __m256 t = _mm256_min_ps(env.vOne, _mm256_max_ps(env.vZero,
                        _mm256_mul_ps(
                            _mm256_add_ps(_mm256_mul_ps(dx, prepped.vDx), prepped.vDyDy),
                            prepped.vInvLenSq
                        )
                    ));

                    __m256 offsetX = _mm256_sub_ps(dx, _mm256_mul_ps(t, prepped.vDx));
                    __m256 offsetY = _mm256_sub_ps(prepped.vDyScalar, _mm256_mul_ps(t, prepped.vDy));

                    __m256 distSq = _mm256_add_ps(_mm256_mul_ps(offsetX, offsetX), _mm256_mul_ps(offsetY, offsetY));
                    minEdgeDistSq = _mm256_min_ps(minEdgeDistSq, distSq);
                }

                __m256 alpha = calcSdfAlpha(minEdgeDistSq, vInsideMask, outset, env);

                sink(y - startY, xOffset, remaining, alpha);
            }
        }
    }

    void RasterBuffers::rasterizeFill(const FloatRect& bounds, const float outset,
        const FillRule rule)
    {
        SimdEnv env;
        float* const maskStart = mask.data();
        const int stride = m_maskStride;
        walkFill(bounds, outset, rule,
            [&](const int row, const int xOffset, const int remaining, const __m256 alpha) {
                float* maskRow = maskStart + static_cast<std::ptrdiff_t>(row) * stride;
                if (remaining >= 8)
                {
                    _mm256_storeu_ps(maskRow + xOffset, alpha);
                }
                else
                {
                    _mm256_maskstore_ps(maskRow + xOffset, env.loadMask(remaining), alpha);
                }
            });
    }

    void RasterBuffers::rasterizeStrokeSegment(const FloatRect& totalBox, const RenderEdge& edge, float radius, StrokeCap cap)
    {
        SimdEnv env;
        const __m256 vRadius = _mm256_set1_ps(radius);

        FloatRect segBox = calculateEdgeBounds(edge, radius, totalBox);
        if (segBox.empty())
        {
            return;
        }

        int startY = static_cast<int>(std::floor(segBox.top));
        int endY = static_cast<int>(std::ceil(segBox.bottom));
        int startX = static_cast<int>(std::floor(segBox.left));
        int endX = static_cast<int>(std::ceil(segBox.right));

        int totalTop = static_cast<int>(std::floor(totalBox.top));
        int totalLeft = static_cast<int>(std::floor(totalBox.left));

        bool isStandard = (cap == StrokeCap::Round) || (!edge.isStartCap && !edge.isEndCap);

        // A pixel's distance to the segment, butt ends included, is never less than its distance
        // to the segment's line, so a pixel the radius and the ramp's half pixel or more from the
        // line keeps the mask it has. A row of a slanting edge covers only the run within that
        // reach of where the line crosses it, a pixel wider either side against rounding.
        const bool slanting = edge.invDy != 0.0f;
        const float reach = (radius + 0.5f) * edge.len * std::abs(edge.invDy);
        const float boxLeft = static_cast<float>(startX);
        const float boxRight = static_cast<float>(endX);

        for (int y = startY; y < endY; ++y)
        {
            const float py = static_cast<float>(y) + 0.5f;
            int runStart = startX;
            int runEnd = endX;
            if (slanting)
            {
                const float lineX = edge.p1.x + (py - edge.p1.y) * edge.dx * edge.invDy;
                const float runLeft = std::clamp(lineX - reach, boxLeft, boxRight);
                const float runRight = std::clamp(lineX + reach, boxLeft, boxRight);
                runStart = std::max(startX, static_cast<int>(std::floor(runLeft)) - 1);
                runEnd = std::min(endX, static_cast<int>(std::ceil(runRight)) + 2);
            }

            if (runStart >= runEnd)
            {
                continue;
            }
            claimMaskRun(y - totalTop, runStart, runEnd, totalLeft);
            __m256 vPy = _mm256_set1_ps(py);
            float* maskPtr = &mask[(y - totalTop) * m_maskStride + (runStart - totalLeft)];

            for (int x = runStart; x < runEnd; x += 8)
            {
                __m256i vLoadMask = env.loadMask(runEnd - x);
                __m256 vPx = _mm256_add_ps(_mm256_set1_ps(static_cast<float>(x)), env.vSteps);

                __m256 distSq = isStandard ? calcEdgeDistSq(vPx, vPy, edge) : calcStrokeEdgeDistSq(vPx, vPy, edge, cap, radius);
                __m256 newAlpha = _mm256_min_ps(env.vOne, _mm256_max_ps(env.vZero,
                    _mm256_add_ps(_mm256_sub_ps(vRadius, _mm256_sqrt_ps(distSq)), env.v05)));

                _mm256_maskstore_ps(maskPtr, vLoadMask, _mm256_max_ps(_mm256_maskload_ps(maskPtr, vLoadMask), newAlpha));
                maskPtr += 8;
            }
        }
    }

    // A row starts with an empty run, and a segment reaching it clears only the columns its run
    // adds. The columns between a row's runs are cleared with them, so the run stays one span.
    void RasterBuffers::rasterizeStrokeMask(const FloatRect& bounds, float radius, StrokeCap cap)
    {
        const int rows = static_cast<int>(std::ceil(bounds.bottom))
            - static_cast<int>(std::floor(bounds.top));
        m_maskRuns.assign(static_cast<std::size_t>(std::max(rows, 0)), MaskRun{});
        for (const RenderEdge& edge : m_edgeCache)
        {
            rasterizeStrokeSegment(bounds, edge, radius, cap);
        }
    }

    // As rasterizeStrokeMask: a row starts with an empty run, and a segment reaching it clears
    // only the columns its run adds.
    void RasterBuffers::rasterizeGlowMask(const FloatRect& bounds, float radius, StrokeCap cap, GlowFalloff falloff)
    {
        const int rows = static_cast<int>(std::ceil(bounds.bottom))
            - static_cast<int>(std::floor(bounds.top));
        m_maskRuns.assign(static_cast<std::size_t>(std::max(rows, 0)), MaskRun{});
        rasterizeGlowOver(bounds, radius, cap, falloff);
    }

    // `falloff` shapes the ramp from the shape's edge out to `radius`. The curve is the one
    // Graphics::falloffAt states; this computes it eight pixels at a time and so cannot call it,
    // which is why that function carries the note that the two move together.
    //
    // A row's run is claimed before it is written, which clears what it adds while the mask keeps
    // runs - after rasterizeGlowMask - and does nothing while the whole mask holds coverage.
    void RasterBuffers::rasterizeGlowOver(const FloatRect& bounds, float radius, StrokeCap cap,
        GlowFalloff falloff)
    {
        if (radius <= 0.0f)
        {
            return;
        }

        SimdEnv env;
        const __m256 vInvRadius = _mm256_set1_ps(1.0f / radius);
        const bool squared = falloff == GlowFalloff::Smooth;

        int totalTop = static_cast<int>(std::floor(bounds.top));
        int totalLeft = static_cast<int>(std::floor(bounds.left));

        for (const RenderEdge& edge : m_edgeCache)
        {
            FloatRect segBox = calculateEdgeBounds(edge, radius, bounds);
            if (segBox.empty())
            {
                continue;
            }

            int startY = static_cast<int>(std::floor(segBox.top));
            int endY = static_cast<int>(std::ceil(segBox.bottom));
            int startX = static_cast<int>(std::floor(segBox.left));
            int endX = static_cast<int>(std::ceil(segBox.right));

            bool isStandard = (cap == StrokeCap::Round) || (!edge.isStartCap && !edge.isEndCap);

            // A pixel the radius or more from the segment's line takes no glow and keeps the mask
            // it has, so a row of a slanting edge covers only the run within that reach of where
            // the line crosses it, as rasterizeStrokeSegment's rows do.
            const bool slanting = edge.invDy != 0.0f;
            const float reach = radius * edge.len * std::abs(edge.invDy);
            const float boxLeft = static_cast<float>(startX);
            const float boxRight = static_cast<float>(endX);

            for (int y = startY; y < endY; ++y)
            {
                const float py = static_cast<float>(y) + 0.5f;
                int runStart = startX;
                int runEnd = endX;
                if (slanting)
                {
                    const float lineX = edge.p1.x + (py - edge.p1.y) * edge.dx * edge.invDy;
                    const float runLeft = std::clamp(lineX - reach, boxLeft, boxRight);
                    const float runRight = std::clamp(lineX + reach, boxLeft, boxRight);
                    runStart = std::max(startX, static_cast<int>(std::floor(runLeft)) - 1);
                    runEnd = std::min(endX, static_cast<int>(std::ceil(runRight)) + 2);
                }

                if (runStart >= runEnd)
                {
                    continue;
                }
                claimMaskRun(y - totalTop, runStart, runEnd, totalLeft);
                __m256 vPy = _mm256_set1_ps(py);
                float* maskPtr = &mask[(y - totalTop) * m_maskStride + (runStart - totalLeft)];

                for (int x = runStart; x < runEnd; x += 8)
                {
                    __m256i vLoadMask = env.loadMask(runEnd - x);
                    __m256 vPx = _mm256_add_ps(_mm256_set1_ps(static_cast<float>(x)), env.vSteps);

                    __m256 distSq = isStandard ? calcEdgeDistSq(vPx, vPy, edge) : calcStrokeEdgeDistSq(vPx, vPy, edge, cap, 0.0f);
                    __m256 dist = _mm256_sqrt_ps(distSq);
                    __m256 glowAlpha = _mm256_max_ps(env.vZero, _mm256_sub_ps(env.vOne, _mm256_mul_ps(dist, vInvRadius)));
                    // Squaring the linear ramp is the whole of the smooth curve: steep where the
                    // shape is and level where it ends, at the cost of one multiply. The branch
                    // is on a value that holds for the entire mask, so it predicts perfectly and
                    // costs nothing the ramp does not already spend.
                    if (squared)
                    {
                        glowAlpha = _mm256_mul_ps(glowAlpha, glowAlpha);
                    }

                    __m256 oldAlpha = _mm256_maskload_ps(maskPtr, vLoadMask);
                    _mm256_maskstore_ps(maskPtr, vLoadMask, _mm256_max_ps(oldAlpha, glowAlpha));
                    maskPtr += 8;
                }
            }
        }
    }

    void RasterBuffers::composite(const PixelView& target, const Brush& brush,
        const Matrix3x2* brushTransform, float glowSpreadScale, bool useOwnMask)
    {
        const float* maskBase = useOwnMask ? mask.data() : nullptr;
        int maskStride = useOwnMask ? m_maskStride : 0;

        std::visit([&](const auto& brushArg){
            using T = std::decay_t<decltype(brushArg)>;

            if constexpr (std::is_same_v<T, SolidColor>)
            {
                if (!useOwnMask)
                    return;
                compositeSolid(target, brushArg.color);
            }
            else if constexpr (std::is_same_v<T, LinearGradient>)
            {
                FloatPoint worldStart = brushTransform ? brushTransform->transform(brushArg.startPoint) : brushArg.startPoint;
                FloatPoint worldEnd = brushTransform ? brushTransform->transform(brushArg.endPoint) : brushArg.endPoint;
                compositeLinearGradient(target, worldStart, worldEnd, brushArg.stops, maskBase, maskStride);
            }
            else if constexpr (std::is_same_v<T, RadialGradient>)
            {
                const Matrix3x2 transform = brushTransform ? *brushTransform : Matrix3x2::Identity();
                compositeRadialGradient(target, brushArg, transform, maskBase, maskStride);
            }
            else if constexpr (std::is_same_v<T, PointGlow>)
            {
                PointGlow glowParams = brushArg;
                if (brushTransform)
                {
                    glowParams.lightPos = brushTransform->transform(glowParams.lightPos);
                }
                glowParams.lightSpread *= glowSpreadScale;
                compositePointGlow(target, glowParams, maskBase, maskStride);
            }
        }, brush);
    }

    // A diagonal strip can occupy only a few columns of a wide box at any one height.
    // Keep the original edges for coverage and the original gradient across all the bands.
    bool RasterBuffers::fillGradientBands(const PixelView& target, const FloatRect& bounds,
        const FillRule rule, const FloatPoint startPoint, const FloatPoint endPoint,
        const std::span<const GradientStop> stops)
    {
        constexpr int k_bandHeight{ 32 };
        constexpr int k_minExtent{ 128 };
        if (m_edgeCache.size() != 4 || bounds.width() < k_minExtent || bounds.height() < k_minExtent)
        {
            return false;
        }

        const IntRect box = bounds.roundedOut();
        // The smaller masks must save at least a third of the box to pay for band setup.
        double pixelBudget = (2.0 / 3.0) * box.width() * box.height();
        std::vector<IntRect> bands;
        for (int top = box.top; top < box.bottom;)
        {
            const int bottom = top + std::min(k_bandHeight, box.bottom - top);
            double left = box.right;
            double right = box.left;
            // Include the antialiased fringe even where an edge crosses a band boundary.
            constexpr double k_fringe{ 2.0 };
            for (const RenderEdge& edge : m_edgeCache)
            {
                if (edge.minY > bottom + k_fringe || edge.maxY < top - k_fringe)
                {
                    continue;
                }
                double fromX = edge.p1.x;
                double toX = edge.p2.x;
                if (edge.invDy != 0.0f)
                {
                    const auto xAt = [&](const double y) {
                        const double along = std::clamp((y - edge.p1.y) / edge.dy, 0.0, 1.0);
                        return std::lerp(static_cast<double>(edge.p1.x), static_cast<double>(edge.p2.x), along);
                    };
                    fromX = xAt(top - k_fringe);
                    toX = xAt(bottom + k_fringe);
                }
                // Far-offscreen endpoints can lose more than a pixel in the float crossing calculation.
                const double padding = k_fringe + 8.0 * std::numeric_limits<float>::epsilon() * std::abs(edge.dx);
                left = std::min(left, std::min(fromX, toX) - padding);
                right = std::max(right, std::max(fromX, toX) + padding);
            }
            const IntRect band{
                static_cast<int>(std::floor(std::max(left, static_cast<double>(box.left)))), top,
                static_cast<int>(std::ceil(std::min(right, static_cast<double>(box.right)))), bottom
            };
            if (!band.empty())
            {
                pixelBudget -= static_cast<double>(band.width()) * band.height();
                if (pixelBudget < 0)
                {
                    return false;
                }
                bands.push_back(band);
            }
            top = bottom;
        }

        for (const IntRect& band : bands)
        {
            const FloatRect clipped = FloatRect::intersection(band.toFloat(), bounds);
            prepareForEffect(band.width(), band.height(), false);
            prepareEdgeBuckets(clipped, 0.5f);
            rasterizeFill(clipped, 0.0f, rule);
            compositeLinearGradient(target.subView(clipped), startPoint, endPoint, stops, mask.data(), m_maskStride);
        }
        return true;
    }

    // Solid colors and vertical gradients blend as the rows are walked. A tilted linear
    // gradient can use a smaller coverage mask for each band of a four-edged fill.
    bool RasterBuffers::fillPath(const PixelView& target, const Brush& brush,
        const Matrix3x2* brushTransform, const FillRule rule, const FloatRect& bounds)
    {
        if (hasActiveClip)
        {
            return false;
        }

        SimdEnv env;
        const int startX = static_cast<int>(std::floor(bounds.left));
        const int startY = static_cast<int>(std::floor(bounds.top));

        return std::visit([&](const auto& brushArg) -> bool {
            using T = std::decay_t<decltype(brushArg)>;

            if constexpr (std::is_same_v<T, SolidColor>)
            {
                if (brushArg.color.alpha == 0)
                {
                    return true;
                }

                const __m256i vColor = _mm256_set1_epi32(
                    static_cast<int>(brushArg.color.fullyOpaque().asUint()));
                const __m256 vBaseAlpha = _mm256_set1_ps(brushArg.color.alpha / 255.0f);
                Color* row = nullptr;
                int cachedRow = -1;
                walkFill(bounds, 0.0f, rule,
                    [&](const int rowIndex, const int xOffset, const int remaining,
                        const __m256 coverage) {
                        if (rowIndex != cachedRow)
                        {
                            cachedRow = rowIndex;
                            row = target.scanLineAbs(static_cast<float>(startX),
                                static_cast<float>(startY + rowIndex));
                        }

                        const __m256i vAlphaI = _mm256_cvtps_epi32(
                            _mm256_mul_ps(_mm256_mul_ps(coverage, vBaseAlpha), env.v256));
                        blendAndStoreBlock(row + xOffset, env.loadMask(remaining), vColor,
                            vAlphaI, env);
                    });
                return true;
            }
            else if constexpr (std::is_same_v<T, LinearGradient>)
            {
                const FloatPoint startPoint = brushTransform
                    ? brushTransform->transform(brushArg.startPoint)
                    : brushArg.startPoint;
                const FloatPoint endPoint = brushTransform
                    ? brushTransform->transform(brushArg.endPoint)
                    : brushArg.endPoint;
                const FloatPoint axis = {
                    endPoint.x - startPoint.x,
                    endPoint.y - startPoint.y,
                };
                if (axis.x != 0.0f)
                {
                    return fillGradientBands(target, bounds, rule, startPoint, endPoint, brushArg.stops);
                }

                const float lenSq = axis.x * axis.x + axis.y * axis.y;
                const float invLenSq = (lenSq > 1e-6f) ? (1.0f / lenSq) : 0.0f;
                ColorAsUint ramp[k_gradientRampLast + 1];
                buildGradientRamp(brushArg.stops, ramp);

                // The row's stop is compositeRampRows' own arithmetic: the general path's three
                // products where the pixel's x cancels, then the clamp, the 256 step and the round.
                const __m256 vStartY = _mm256_set1_ps(startPoint.y);
                const __m256 vDy = _mm256_set1_ps(axis.y);
                const __m256 vInvLenSq = _mm256_set1_ps(invLenSq);
                const __m256 vAlphaNorm = _mm256_set1_ps(256.0f / 255.0f);
                constexpr std::uint32_t k_opaqueAlpha{ 0xFF000000u };

                Color* row = nullptr;
                int cachedRow = -1;
                __m256i vColor = _mm256_setzero_si256();
                __m256 vColorAlpha = env.vZero;
                walkFill(bounds, 0.0f, rule,
                    [&](const int rowIndex, const int xOffset, const int remaining,
                        const __m256 coverage) {
                        if (rowIndex != cachedRow)
                        {
                            cachedRow = rowIndex;
                            const float py = static_cast<float>(startY + rowIndex) + 0.5f;
                            const __m256 vRy = _mm256_sub_ps(_mm256_set1_ps(py), vStartY);
                            const float position = _mm256_cvtss_f32(
                                _mm256_mul_ps(_mm256_mul_ps(vRy, vDy), vInvLenSq));
                            const __m256 vT = _mm256_min_ps(env.vOne,
                                _mm256_max_ps(env.vZero, _mm256_set1_ps(position)));
                            const __m256i vTI = _mm256_min_epi32(
                                _mm256_set1_epi32(k_gradientRampLast),
                                _mm256_max_epi32(env.vZeroi,
                                    _mm256_cvtps_epi32(_mm256_mul_ps(vT, env.v256))));
                            const ColorAsUint color =
                                ramp[_mm_cvtsi128_si32(_mm256_castsi256_si128(vTI))];
                            vColor = _mm256_set1_epi32(
                                static_cast<int>(color | k_opaqueAlpha));
                            vColorAlpha = _mm256_set1_ps(static_cast<float>(color >> 24));
                            row = target.scanLineAbs(static_cast<float>(startX),
                                static_cast<float>(startY + rowIndex));
                        }

                        const __m256i vAlphaI = _mm256_cvtps_epi32(_mm256_mul_ps(vColorAlpha,
                            _mm256_mul_ps(vAlphaNorm, coverage)));
                        blendAndStoreBlock(row + xOffset, env.loadMask(remaining), vColor,
                            vAlphaI, env);
                    });
                return true;
            }
            else
            {
                return false;
            }
        }, brush);
    }

    void RasterBuffers::compositeSolid(const PixelView& surface, Color color)
    {
        SimdEnv env;
        const __m256 vBaseAlpha = _mm256_set1_ps(color.alpha / 255.0f);
        const __m256i vColorSimd = _mm256_set1_epi32(color.fullyOpaque().asUint());
        const bool useClip = hasActiveClip;

        FloatRect activeRect = surface.clippedBounds();
        if (activeRect.empty())
        {
            return;
        }

        int startY = static_cast<int>(std::floor(activeRect.top));
        int endY = static_cast<int>(std::ceil(activeRect.bottom));
        int startX = static_cast<int>(std::floor(activeRect.left));
        int endX = static_cast<int>(std::ceil(activeRect.right));

        int geomTop = static_cast<int>(std::floor(surface.top()));
        int geomLeft = static_cast<int>(std::floor(surface.left()));

        // --- **Hoist loop invariants** --- [CP]
        const float* clipBaseRow = nullptr;
        int clipYOffset = 0;
        int clipMaxHeight = 0;
        int clipLeft = 0;

        if (useClip && activeClipMaskPtr)
        {
            clipYOffset = -static_cast<int>(std::floor(clipBox.top));
            clipMaxHeight = static_cast<int>(std::ceil(clipBox.bottom)) - static_cast<int>(std::floor(clipBox.top));
            clipLeft = static_cast<int>(std::floor(clipBox.left));
            clipBaseRow = activeClipMaskPtr;
        }

        for (int y = startY; y < endY; ++y)
        {
            const MaskRun covered = coveredRun(y - geomTop, startX, endX);
            const int rowLeft = covered.left;
            const int rowWidth = covered.right - covered.left;
            if (rowWidth <= 0)
            {
                continue;
            }
            float* maskRow = &mask[(y - geomTop) * m_maskStride + (rowLeft - geomLeft)];
            const float* clipRow = nullptr;

            // Zero float-to-int conversions inside the row loop [CP]
            if (clipBaseRow)
            {
                int clipY = y + clipYOffset;
                if (clipY >= 0 && clipY < clipMaxHeight)
                {
                    clipRow = &clipBaseRow[clipY * m_clipStride];
                }
            }

            Color* pixelRow = surface.scanLineAbs(static_cast<float>(rowLeft),
                static_cast<float>(y));

            for (int xOffset = 0; xOffset < rowWidth; xOffset += 8)
            {
                __m256i vLoadMask = env.loadMask(rowWidth - xOffset);
                __m256 maskAlpha = _mm256_maskload_ps(maskRow, vLoadMask);

                if (clipRow)
                {
                    int clipX = (rowLeft + xOffset) - clipLeft;
                    maskAlpha = _mm256_mul_ps(maskAlpha, _mm256_maskload_ps(const_cast<float*>(clipRow + clipX), vLoadMask));
                }
                else if (useClip)
                {
                    maskAlpha = env.vZero;
                }

                __m256i vAlphaI = _mm256_cvtps_epi32(_mm256_mul_ps(_mm256_mul_ps(maskAlpha, vBaseAlpha), env.v256));
                blendAndStoreBlock(pixelRow, vLoadMask, vColorSimd, vAlphaI, env);

                pixelRow += 8;
                maskRow += 8;
            }
        }
    }

    // Walks the stop list once into a color ramp that the gradient loop then indexes with the
    // position it already computes. Stop positions are honored, which the two-color interpolation
    // this replaces could not do - it took the first and last stop and spread them evenly, so a
    // three stop gradient lost its middle color entirely.
    //
    // Positions are taken to ascend. Direct2D's own stop collection requires the same, so a brush
    // that renders correctly on the GPU backend renders the same way here.
    void RasterBuffers::buildGradientRamp(std::span<const GradientStop> stops, ColorAsUint* ramp)
    {
        if (stops.empty())
        {
            for (int i = 0; i <= k_gradientRampLast; ++i)
            {
                ramp[i] = Color{}.asUint();
            }
            return;
        }

        std::size_t segment = 0;
        for (int i = 0; i <= k_gradientRampLast; ++i)
        {
            float position = static_cast<float>(i) / static_cast<float>(k_gradientRampLast);
            while (segment + 1 < stops.size() && stops[segment + 1].position < position)
            {
                ++segment;
            }

            const GradientStop& from = stops[segment];
            if (segment + 1 == stops.size())
            {
                ramp[i] = from.color.asUint();
                continue;
            }

            // Before the first stop and after the last one the clamp holds that stop's color,
            // which is how a gradient extends past its own axis.
            const GradientStop& to = stops[segment + 1];
            float span = to.position - from.position;
            float k = span > 1e-6f ? (position - from.position) / span : 0.0f;
            k = std::min(1.0f, std::max(0.0f, k));
            ramp[i] = Color::between(from.color, to.color, k).asUint();
        }
    }

    template<typename RowPosition>
    void RasterBuffers::compositeRamp(const PixelView& target, std::span<const GradientStop> stops,
        const RowPosition& rowPosition, const float* maskBase, int maskStride)
    {
        const FloatRect activeRect = target.clippedBounds();
        if (activeRect.empty())
        {
            return;
        }

        SimdEnv env;
        const __m256i vRampLast = _mm256_set1_epi32(k_gradientRampLast);
        const __m256 vAlphaNorm = _mm256_set1_ps(256.0f / 255.0f);
        const __m256i vOpaqueMask = _mm256_set1_epi32(0xFF000000);

        // A kilobyte on the stack, built once per call. The inner loop reads it with a single
        // gather, so it blends no stop colors per pixel.
        ColorAsUint ramp[k_gradientRampLast + 1];
        buildGradientRamp(stops, ramp);

        RasterBuffers& buffers = g_rasterBuffers;
        const bool useClip = buffers.hasActiveClip;
        const FloatRect& clipBounds = buffers.clipBox;
        const int clipStride = buffers.m_clipStride;

        int startY = static_cast<int>(std::floor(activeRect.top));
        int endY = static_cast<int>(std::ceil(activeRect.bottom));
        int startX = static_cast<int>(std::floor(activeRect.left));
        int endX = static_cast<int>(std::ceil(activeRect.right));

        int geomTop = static_cast<int>(std::floor(target.top()));
        int geomLeft = static_cast<int>(std::floor(target.left()));

        // --- **Hoist loop invariants** --- [CP]
        const float* clipBaseRow = nullptr;
        int clipYOffset = 0;
        int clipMaxHeight = 0;
        int clipLeft = 0;

        if (useClip && buffers.activeClipMaskPtr)
        {
            clipYOffset = -static_cast<int>(std::floor(clipBounds.top));
            clipMaxHeight = static_cast<int>(std::ceil(clipBounds.bottom)) - static_cast<int>(std::floor(clipBounds.top));
            clipLeft = static_cast<int>(std::floor(clipBounds.left));
            clipBaseRow = buffers.activeClipMaskPtr;
        }

        for (int y = startY; y < endY; ++y)
        {
            // Through the mask, a row is read only over the columns that hold coverage.
            const MaskRun covered = maskBase
                ? buffers.coveredRun(y - geomTop, startX, endX)
                : MaskRun{ startX, endX };
            const int rowLeft = covered.left;
            const int rowWidth = covered.right - covered.left;
            if (rowWidth <= 0)
            {
                continue;
            }
            auto positionAt = rowPosition(static_cast<float>(y) + 0.5f);

            Color* pixelRow = target.scanLineAbs(static_cast<float>(rowLeft),
                static_cast<float>(y));
            const float* maskRow = maskBase
                ? &maskBase[(y - geomTop) * maskStride + (rowLeft - geomLeft)]
                : nullptr;
            const float* clipRow = nullptr;

            if (clipBaseRow)
            {
                int clipY = y + clipYOffset;
                if (clipY >= 0 && clipY < clipMaxHeight)
                {
                    clipRow = &clipBaseRow[clipY * clipStride];
                }
            }

            for (int xOffset = 0; xOffset < rowWidth; xOffset += 8)
            {
                __m256i vLoadMask = env.loadMask(rowWidth - xOffset);

                __m256 vPathAlpha = maskRow ? _mm256_maskload_ps(const_cast<float*>(maskRow), vLoadMask) : env.vOne;

                if (clipRow)
                {
                    int clipX = (rowLeft + xOffset) - clipLeft;
                    __m256 vClipAlpha = _mm256_maskload_ps(const_cast<float*>(clipRow + clipX), vLoadMask);
                    vPathAlpha = _mm256_mul_ps(vPathAlpha, vClipAlpha);
                }
                else if (useClip)
                {
                    vPathAlpha = env.vZero;
                }

                // Eight pixels the path and the clip leave uncovered take nothing, so the gradient
                // is not looked up for them - most of a thin stroke's box.
                if (_mm256_movemask_ps(_mm256_cmp_ps(vPathAlpha, env.vZero, _CMP_EQ_OQ)) == 0xFF)
                {
                    pixelRow += 8;
                    if (maskRow)
                    {
                        maskRow += 8;
                    }
                    continue;
                }

                __m256 vPx = _mm256_add_ps(_mm256_set1_ps(static_cast<float>(rowLeft + xOffset)),
                    env.vSteps);
                __m256 vT = _mm256_min_ps(env.vOne, _mm256_max_ps(env.vZero, positionAt(vPx)));
                __m256i vTI = _mm256_cvtps_epi32(_mm256_mul_ps(vT, env.v256));
                // A NaN position passes the float clamp and converts to INT_MIN.
                vTI = _mm256_min_epi32(vRampLast, _mm256_max_epi32(env.vZeroi, vTI));
                __m256i vSrcColors = _mm256_i32gather_epi32(reinterpret_cast<const int*>(ramp), vTI, 4);

                __m256 vColorAlphaF = _mm256_cvtepi32_ps(_mm256_srli_epi32(vSrcColors, 24));
                __m256i vWeightI = _mm256_cvtps_epi32(_mm256_mul_ps(vColorAlphaF,
                    _mm256_mul_ps(vAlphaNorm, vPathAlpha)));

                if (_mm256_movemask_epi8(_mm256_cmpeq_epi32(vWeightI, _mm256_setzero_si256())) != 0xFFFFFFFF)
                {
                    __m256i vDest = _mm256_maskload_epi32(reinterpret_cast<const int*>(pixelRow), vLoadMask);
                    __m256i vBlendColors = _mm256_or_si256(vSrcColors, vOpaqueMask);
                    _mm256_maskstore_epi32(reinterpret_cast<int*>(pixelRow), vLoadMask, blend8(vDest, vBlendColors, vWeightI));
                }

                pixelRow += 8;
                if (maskRow)
                {
                    maskRow += 8;
                }
            }
        }
    }

    // **A gradient whose color is one a row is resolved a row at a time.** Its position along the
    // axis is the row's alone - a sky, a field, a wall shaded from top to bottom - so the ramp is
    // read once a scanline and the pixel loop carries a color in a register. The general loop pays
    // three multiplications, a conversion and a gather for every eight pixels, and on a frame-wide
    // background that gather is the whole cost of the fill.
    //
    // The row's position and the step it lands on are the ones compositeRamp computes for a pixel:
    // the same clamp to 0..1 and the same round to the ramp's 1/256th, so a gradient drawn through
    // either path is the same color.
    template<typename RowPosition>
    void RasterBuffers::compositeRampRows(const PixelView& target, std::span<const GradientStop> stops,
        const RowPosition& rowPosition, const float* maskBase, int maskStride)
    {
        const FloatRect activeRect = target.clippedBounds();
        if (activeRect.empty())
        {
            return;
        }

        SimdEnv env;
        const __m256 vAlphaNorm = _mm256_set1_ps(256.0f / 255.0f);

        ColorAsUint ramp[k_gradientRampLast + 1];
        buildGradientRamp(stops, ramp);

        RasterBuffers& buffers = g_rasterBuffers;
        const bool useClip = buffers.hasActiveClip;
        const FloatRect& clipBounds = buffers.clipBox;
        const int clipStride = buffers.m_clipStride;

        const int startY = static_cast<int>(std::floor(activeRect.top));
        const int endY = static_cast<int>(std::ceil(activeRect.bottom));
        const int startX = static_cast<int>(std::floor(activeRect.left));
        const int endX = static_cast<int>(std::ceil(activeRect.right));

        const int geomTop = static_cast<int>(std::floor(target.top()));
        const int geomLeft = static_cast<int>(std::floor(target.left()));

        // A row as wide as a frame is written past the cache, as RectPainter's large fills are:
        // the row is a background nobody reads before overwriting it.
        constexpr int k_streamingRowPixels{ 2048 };
        bool streamed = false;

        // --- **Hoist loop invariants** --- [CP]
        const float* clipBaseRow = nullptr;
        int clipYOffset = 0;
        int clipMaxHeight = 0;
        int clipLeft = 0;

        if (useClip && buffers.activeClipMaskPtr)
        {
            clipYOffset = -static_cast<int>(std::floor(clipBounds.top));
            clipMaxHeight = static_cast<int>(std::ceil(clipBounds.bottom)) - static_cast<int>(std::floor(clipBounds.top));
            clipLeft = static_cast<int>(std::floor(clipBounds.left));
            clipBaseRow = buffers.activeClipMaskPtr;
        }

        for (int y = startY; y < endY; ++y)
        {
            const MaskRun covered = maskBase
                ? buffers.coveredRun(y - geomTop, startX, endX)
                : MaskRun{ startX, endX };
            const int rowLeft = covered.left;
            const int rowWidth = covered.right - covered.left;
            if (rowWidth <= 0)
            {
                continue;
            }

            const float position = rowPosition(static_cast<float>(y) + 0.5f);
            // The clamp, the step and the round are compositeRamp's own instructions, so a row
            // lands on the same stop a pixel of the general path would.
            const __m256 vT = _mm256_min_ps(env.vOne,
                _mm256_max_ps(env.vZero, _mm256_set1_ps(position)));
            const __m256i vTI = _mm256_min_epi32(_mm256_set1_epi32(k_gradientRampLast),
                _mm256_max_epi32(env.vZeroi,
                    _mm256_cvtps_epi32(_mm256_mul_ps(vT, env.v256))));
            const ColorAsUint color = ramp[_mm_cvtsi128_si32(_mm256_castsi256_si128(vTI))];

            Color* pixelRow = target.scanLineAbs(static_cast<float>(rowLeft),
                static_cast<float>(y));
            const float* maskRow = maskBase
                ? &maskBase[(y - geomTop) * maskStride + (rowLeft - geomLeft)]
                : nullptr;
            const float* clipRow = nullptr;

            if (clipBaseRow)
            {
                const int clipY = y + clipYOffset;
                if (clipY >= 0 && clipY < clipMaxHeight)
                {
                    clipRow = &clipBaseRow[clipY * clipStride];
                }
            }

            // A row neither the mask nor the clip reaches, in a color already opaque, is the
            // color written whole: no destination pixel is read and no blend is done.
            if (!maskRow && !clipRow && (color >> 24) == 0xFF)
            {
                if (rowWidth >= k_streamingRowPixels)
                {
                    streamFillPixels(pixelRow, rowWidth, color);
                    streamed = true;
                }
                else
                {
                    PixelView::fillPixelLine(pixelRow, static_cast<std::size_t>(rowWidth),
                        Color{ color });
                }
                continue;
            }

            // **The color the row mixes toward is opaque whatever the ramp states**, as
            // compositeRamp draws it: a gradient's alpha is the strength it mixes at, not a
            // translucency it leaves in the frame.
            constexpr std::uint32_t k_opaqueAlpha{ 0xFF000000u };
            const __m256i vColor = _mm256_set1_epi32(
                static_cast<int>(color | k_opaqueAlpha));
            const __m256 vColorAlpha = _mm256_set1_ps(static_cast<float>(color >> 24));

            for (int xOffset = 0; xOffset < rowWidth; xOffset += 8)
            {
                const __m256i vLoadMask = env.loadMask(rowWidth - xOffset);
                __m256 vCoverage = maskRow
                    ? _mm256_maskload_ps(const_cast<float*>(maskRow), vLoadMask)
                    : env.vOne;

                if (clipRow)
                {
                    const int clipX = (rowLeft + xOffset) - clipLeft;
                    vCoverage = _mm256_mul_ps(vCoverage,
                        _mm256_maskload_ps(const_cast<float*>(clipRow + clipX), vLoadMask));
                }
                else if (useClip)
                {
                    vCoverage = env.vZero;
                }

                const __m256i vAlphaI = _mm256_cvtps_epi32(_mm256_mul_ps(vColorAlpha,
                    _mm256_mul_ps(vAlphaNorm, vCoverage)));

                // **Blended, never stored whole.** blendAndStoreBlock's fast path writes a color
                // at 255 as it stands, and compositeRamp blends that one by its weight like any
                // other, so the fast path is not asked for and the two agree to the bit.
                blendAndStoreBlock(pixelRow, vLoadMask, vColor, vAlphaI, env);

                pixelRow += 8;
                if (maskRow)
                {
                    maskRow += 8;
                }
            }
        }

        if (streamed)
        {
            _mm_sfence();
        }
    }

    void RasterBuffers::compositeLinearGradient(const PixelView& target, FloatPoint startPoint,
        FloatPoint endPoint, std::span<const GradientStop> stops,
        const float* maskBase, int maskStride)
    {
        FloatPoint axis = {
            endPoint.x - startPoint.x,
            endPoint.y - startPoint.y,
        };
        float lenSq = axis.x * axis.x + axis.y * axis.y;
        float invLenSq = (lenSq > 1e-6f) ? (1.0f / lenSq) : 0.0f;

        // **An axis running straight down is the shape a background takes**, and its color is the
        // row's alone: it goes to the row path. A brush turned by a transform states the same
        // thing through its mapped endpoints. The position is the general path's own three
        // products, taken where the pixel's x cancels, so both put a row on the same stop.
        if (axis.x == 0.0f)
        {
            const __m256 vStartY = _mm256_set1_ps(startPoint.y);
            const __m256 vDy = _mm256_set1_ps(axis.y);
            const __m256 vInvLenSq = _mm256_set1_ps(invLenSq);
            compositeRampRows(target, stops, [&](const float py) {
                const __m256 vRy = _mm256_sub_ps(_mm256_set1_ps(py), vStartY);
                return _mm256_cvtss_f32(_mm256_mul_ps(_mm256_mul_ps(vRy, vDy), vInvLenSq));
            }, maskBase, maskStride);
            return;
        }

        const __m256 vP1x = _mm256_set1_ps(startPoint.x);
        const __m256 vP1y = _mm256_set1_ps(startPoint.y);
        const __m256 vDx = _mm256_set1_ps(axis.x);
        const __m256 vDy = _mm256_set1_ps(axis.y);
        const __m256 vInvLenSq = _mm256_set1_ps(invLenSq);

        compositeRamp(target, stops, [&](float py){
            const __m256 vRy = _mm256_sub_ps(_mm256_set1_ps(py), vP1y);
            return [&, vRy](__m256 vPx){
                __m256 vRx = _mm256_sub_ps(vPx, vP1x);
                __m256 vDot = _mm256_add_ps(_mm256_mul_ps(vRx, vDx), _mm256_mul_ps(vRy, vDy));
                return _mm256_mul_ps(vDot, vInvLenSq);
            };
        }, maskBase, maskStride);
    }

    void RasterBuffers::compositeRadialGradient(const PixelView& target,
        const RadialGradient& gradient, const Matrix3x2& brushTransform,
        const float* maskBase, int maskStride)
    {
        // A pixel is taken back into the brush and measured from the origin in radii, where the
        // ellipse is the unit circle. See Graphics-Types
        const FloatPoint origin = {
            gradient.center.x + gradient.offset.x,
            gradient.center.y + gradient.offset.y,
        };
        const FloatPoint focus = {
            gradient.offset.x / gradient.radiusX,
            gradient.offset.y / gradient.radiusY,
        };
        const Matrix3x2 pixelToRadii =
            Matrix3x2::Scale(1.0f / gradient.radiusX, 1.0f / gradient.radiusY)
            * Matrix3x2::Translation(-origin.x, -origin.y)
            * inverted(brushTransform);
        const float focusDepth = 1.0f - (focus.x * focus.x + focus.y * focus.y);

        const __m256 vStepX = _mm256_set1_ps(pixelToRadii.a);
        const __m256 vStepY = _mm256_set1_ps(pixelToRadii.b);
        const __m256 vFocusX = _mm256_set1_ps(focus.x);
        const __m256 vFocusY = _mm256_set1_ps(focus.y);
        const __m256 vDepth = _mm256_set1_ps(focusDepth);
        const __m256 vInvDepth = _mm256_set1_ps(1.0f / focusDepth);

        compositeRamp(target, gradient.stops, [&](float py){
            const __m256 vRowX = _mm256_set1_ps(pixelToRadii.c * py + pixelToRadii.e);
            const __m256 vRowY = _mm256_set1_ps(pixelToRadii.d * py + pixelToRadii.f);
            return [&, vRowX, vRowY](__m256 vPx){
                __m256 vX = _mm256_add_ps(vRowX, _mm256_mul_ps(vPx, vStepX));
                __m256 vY = _mm256_add_ps(vRowY, _mm256_mul_ps(vPx, vStepY));
                __m256 vAlong = _mm256_add_ps(_mm256_mul_ps(vX, vFocusX), _mm256_mul_ps(vY, vFocusY));
                __m256 vLengthSq = _mm256_add_ps(_mm256_mul_ps(vX, vX), _mm256_mul_ps(vY, vY));
                __m256 vAlongSq = _mm256_mul_ps(vAlong, vAlong);
                __m256 vRootSq = _mm256_add_ps(vAlongSq, _mm256_mul_ps(vDepth, vLengthSq));
                return _mm256_mul_ps(_mm256_add_ps(vAlong, _mm256_sqrt_ps(vRootSq)), vInvDepth);
            };
        }, maskBase, maskStride);
    }

    void RasterBuffers::compositePointGlow(const PixelView& view, const PointGlow& p, const float* maskBase, int maskStride)
    {
        if (p.lightSpread <= 0.0f || p.lightColor.alpha == 0)
        {
            return;
        }

        float radiusX = p.lightSpread / (p.xRatio > 0.0f ? p.xRatio : 1.0f);
        float radiusY = p.lightSpread;
        FloatRect glowBox = {
            p.lightPos.x - radiusX,
            p.lightPos.y - radiusY,
            p.lightPos.x + radiusX,
            p.lightPos.y + radiusY,
        };

        FloatRect activeBounds = view.clippedBounds();
        activeBounds.intersectWith(glowBox);
        if (activeBounds.empty())
        {
            return;
        }

        SimdEnv env;
        const __m256 vLightX = _mm256_set1_ps(p.lightPos.x);
        const __m256 vFactor = _mm256_set1_ps(p.lightColor.alpha / 255.0f);
        const __m256i vColor = _mm256_set1_epi32(p.lightColor.fullyOpaque().asUint());

        // --- **Hoist loop multiplier** --- [CP]
        // Folds the x-ratio and the reciprocal spread into one broadcast, so the inner loop
        // needs a single multiply rather than a divide plus a multiply.
        const __m256 vXRatioSpread = _mm256_set1_ps((p.xRatio > 0.0f ? p.xRatio : 1.0f) / p.lightSpread);

        RasterBuffers& buffers = g_rasterBuffers;

        int startY = static_cast<int>(std::floor(activeBounds.top));
        int endY = static_cast<int>(std::ceil(activeBounds.bottom));
        int startX = static_cast<int>(std::floor(activeBounds.left));
        int endX = static_cast<int>(std::ceil(activeBounds.right));

        int geomTop = static_cast<int>(std::floor(view.top()));
        int geomLeft = static_cast<int>(std::floor(view.left()));

        const float* clipBaseRow = nullptr;
        int clipYOffset = 0;
        int clipMaxHeight = 0;
        int clipLeft = 0;

        if (buffers.hasActiveClip && buffers.activeClipMaskPtr)
        {
            clipYOffset = -static_cast<int>(std::floor(buffers.clipBox.top));
            clipMaxHeight = static_cast<int>(std::ceil(buffers.clipBox.bottom)) - static_cast<int>(std::floor(buffers.clipBox.top));
            clipLeft = static_cast<int>(std::floor(buffers.clipBox.left));
            clipBaseRow = buffers.activeClipMaskPtr;
        }

        const auto compositeRow = [&](const int y) {
            float py = static_cast<float>(y) + 0.5f;
            float dyVal = std::abs(py - p.lightPos.y);
            float dyNormVal = dyVal / p.lightSpread;

            // --- **Early-row rejection** --- [CP]
            // Rows outside the vertical radius contribute nothing.
            if (dyNormVal >= 1.0f)
            {
                return;
            }

            __m256 vDyNorm = _mm256_set1_ps(dyNormVal);
            __m256 vDySq = _mm256_mul_ps(vDyNorm, vDyNorm);
            __m256 vDyQuad = _mm256_mul_ps(vDySq, vDySq);

            const MaskRun covered = maskBase
                ? buffers.coveredRun(y - geomTop, startX, endX)
                : MaskRun{ startX, endX };
            if (covered.left >= covered.right)
            {
                return;
            }
            Color* pixelRow = view.scanLineAbs(static_cast<float>(covered.left),
                static_cast<float>(y));
            const float* maskRow = maskBase
                ? &maskBase[(y - geomTop) * maskStride + (covered.left - geomLeft)]
                : nullptr;
            const float* clipRow = nullptr;

            if (clipBaseRow)
            {
                int clipY = y + clipYOffset;
                if (clipY >= 0 && clipY < clipMaxHeight)
                {
                    clipRow = &clipBaseRow[clipY * buffers.m_clipStride];
                }
            }

            for (int x = covered.left; x < covered.right; x += 8)
            {
                __m256i vLoadMask = env.loadMask(covered.right - x);

                __m256 vPx = _mm256_add_ps(_mm256_set1_ps(static_cast<float>(x)), env.vSteps);
                __m256 vDx = _mm256_mul_ps(mm256_abs_ps(_mm256_sub_ps(vPx, vLightX)), vXRatioSpread);

                __m256 vDist = calcGlowDist(vDx, vDyNorm, vDySq, vDyQuad, p.shape);
                __m256 vIntensity = _mm256_mul_ps(_mm256_max_ps(env.vZero, _mm256_sub_ps(env.vOne, vDist)), vFactor);

                // A glow goes through the path clip whether or not it has a mask of its own, as
                // a gradient does.
                if (maskRow || buffers.hasActiveClip)
                {
                    __m256 vPathAlpha = maskRow
                        ? _mm256_maskload_ps(const_cast<float*>(maskRow), vLoadMask)
                        : env.vOne;
                    if (clipRow)
                    {
                        int clipX = x - clipLeft;
                        vPathAlpha = _mm256_mul_ps(vPathAlpha, _mm256_maskload_ps(const_cast<float*>(clipRow + clipX), vLoadMask));
                    }
                    else if (buffers.hasActiveClip)
                    {
                        vPathAlpha = env.vZero;
                    }
                    vIntensity = _mm256_mul_ps(vIntensity, vPathAlpha);
                }

                __m256i vAlphaI = _mm256_cvtps_epi32(_mm256_mul_ps(vIntensity, env.v256));
                blendAndStoreBlock(pixelRow, vLoadMask, vColor, vAlphaI, env);

                pixelRow += 8;
                if (maskRow)
                {
                    maskRow += 8;
                }
            }
        };

        constexpr int k_stripeRows{ 32 };
        constexpr std::int64_t k_parallelPixels{ 512 * 1024 };
        const int rows = endY - startY;
        if (static_cast<std::int64_t>(endX - startX) * rows < k_parallelPixels)
        {
            for (int y = startY; y < endY; ++y)
            {
                compositeRow(y);
            }
            return;
        }
        spreadOverCores((rows + k_stripeRows - 1) / k_stripeRows, [&](const int stripe) {
            const int first = startY + stripe * k_stripeRows;
            const int end = std::min(first + k_stripeRows, endY);
            for (int y = first; y < end; ++y)
            {
                compositeRow(y);
            }
        });
    }

    FloatRect RasterBuffers::calculateEdgeBounds(const RenderEdge& edge, float radius, FloatRect bounds)
    {
        FloatRect segBox = {
            std::min(edge.p1.x, edge.p2.x) - radius,
            std::min(edge.p1.y, edge.p2.y) - radius,
            std::max(edge.p1.x, edge.p2.x) + radius,
            std::max(edge.p1.y, edge.p2.y) + radius,
        };
        segBox.intersectWith(bounds);
        return segBox;
    }

    const EdgeIndices& RasterBuffers::edgeIndices(int y, int topOffset)
    {
        return m_edgeBuckets[y - topOffset];
    }

    void RasterBuffers::claimMaskRun(const int row, const int left, const int right,
        const int maskLeft)
    {
        if (m_maskRuns.empty())
        {
            return;
        }
        MaskRun& run = m_maskRuns[static_cast<std::size_t>(row)];
        float* const maskRow = mask.data() + static_cast<std::ptrdiff_t>(row) * m_maskStride;
        const auto clear = [&](int from, int to) {
            std::fill(maskRow + (from - maskLeft), maskRow + (to - maskLeft), 0.0f);
        };
        if (run.left == run.right)
        {
            clear(left, right);
            run = { left, right };
            return;
        }
        if (left < run.left)
        {
            clear(left, run.left);
            run.left = left;
        }
        if (right > run.right)
        {
            clear(run.right, right);
            run.right = right;
        }
    }

    RasterBuffers::MaskRun RasterBuffers::coveredRun(const int row, const int left,
        const int right) const
    {
        if (m_maskRuns.empty())
        {
            return { left, right };
        }
        const MaskRun& run = m_maskRuns[static_cast<std::size_t>(row)];
        return { std::max(left, run.left), std::min(right, run.right) };
    }

}
