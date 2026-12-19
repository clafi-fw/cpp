#pragma once
#include <cstddef>
#include <immintrin.h>

namespace ClaFi::PathArt
{
    [[nodiscard]] inline __m256 smoothShare(const __m256 scaled)
    {
        const __m256 share = _mm256_min_ps(_mm256_max_ps(scaled, _mm256_setzero_ps()),
            _mm256_set1_ps(1.0f));
        return _mm256_mul_ps(_mm256_mul_ps(share, share),
            _mm256_fnmadd_ps(_mm256_set1_ps(2.0f), share, _mm256_set1_ps(3.0f)));
    }

    enum class LaneFill
    {
        LastPoint,
        Zero
    };

    // Padded coordinates must still address a valid texel. Darkness is zero outside the query.
    struct MapBatch
    {
        std::size_t first;
        int count;

        [[nodiscard]] __m256 load(const float* values, LaneFill = LaneFill::LastPoint) const;
        void store(float* values, __m256 lanes) const;
    private:
        [[nodiscard]] __m256i mask() const;
    };

    inline __m256 MapBatch::load(const float* values, const LaneFill fill) const
    {
        const float* start = values + first;
        if (count == 8)
            return _mm256_loadu_ps(start);
        const __m256i active = mask();
        const __m256 lanes = _mm256_maskload_ps(start, active);
        if (fill == LaneFill::Zero)
            return lanes;
        return _mm256_blendv_ps(_mm256_set1_ps(start[count - 1]), lanes, _mm256_castsi256_ps(active));
    }

    inline void MapBatch::store(float* values, const __m256 lanes) const
    {
        if (count == 8)
            _mm256_storeu_ps(values + first, lanes);
        else
            _mm256_maskstore_ps(values + first, mask(), lanes);
    }

    inline __m256i MapBatch::mask() const
    {
        return _mm256_cmpgt_epi32(_mm256_set1_epi32(count), _mm256_setr_epi32(0, 1, 2, 3, 4, 5, 6, 7));
    }

    template<typename Visit>
    void forEachMapBatch(const std::size_t count, const Visit& visit)
    {
        std::size_t first = 0;
        for (; count - first >= 8; first += 8)
            visit(MapBatch{ first, 8 });
        if (first < count)
            visit(MapBatch{ first, static_cast<int>(count - first) });
    }

    template<typename Output, typename Read>
    void readMapValues(const Output& values, const Read& read)
    {
        forEachMapBatch(values.size(), [&](const MapBatch& batch) {
            batch.store(values.data(), read(batch));
        });
    }

    struct MapFootprint
    {
        __m256i upper;
        __m256i lower;
        __m256 acrossShare;
        __m256 downShare;
    };

    // Each level repeats its first column after its last, so the right neighbor is one texel on.
    [[nodiscard]] inline MapFootprint mapFootprint(const int columns, const int rows, const float pi,
        const __m256i offsets, const __m256i level, const __m256 longitudes, const __m256 latitudes)
    {
        const __m256i one = _mm256_set1_epi32(1);
        const __m256i width = _mm256_srlv_epi32(_mm256_set1_epi32(columns), level);
        const __m256i lastRow = _mm256_sub_epi32(
            _mm256_srlv_epi32(_mm256_set1_epi32(rows), level), one);
        // Two to the minus level, its exponent laid in the bits.
        const __m256 coarseness = _mm256_castsi256_ps(_mm256_slli_epi32(
            _mm256_sub_epi32(_mm256_set1_epi32(127), level), 23));
        const __m256 columnsPerRadian = _mm256_mul_ps(coarseness,
            _mm256_set1_ps(static_cast<float>(columns) / (2.0f * pi)));
        const __m256 rowsPerRadian = _mm256_mul_ps(coarseness,
            _mm256_set1_ps(static_cast<float>(rows) / pi));
        const __m256 half = _mm256_set1_ps(0.5f);
        const __m256 across = _mm256_fmsub_ps(longitudes, columnsPerRadian, half);
        // Put zero second so a NaN selects the first row.
        const __m256 down = _mm256_min_ps(_mm256_max_ps(_mm256_fmsub_ps(
            _mm256_sub_ps(_mm256_set1_ps(0.5f * pi), latitudes), rowsPerRadian, half),
            _mm256_setzero_ps()), _mm256_cvtepi32_ps(lastRow));
        const __m256 leftColumn = _mm256_floor_ps(across);
        const __m256 topRow = _mm256_floor_ps(down);
        const __m256i left = _mm256_and_si256(_mm256_cvttps_epi32(leftColumn),
            _mm256_sub_epi32(width, one));
        const __m256i top = _mm256_cvttps_epi32(topRow);
        const __m256i bottom = _mm256_min_epi32(_mm256_add_epi32(top, one), lastRow);
        const __m256i rowLength = _mm256_add_epi32(width, one);
        const __m256i levelStart = _mm256_permutevar8x32_epi32(offsets, level);
        return {
            _mm256_add_epi32(levelStart, _mm256_add_epi32(_mm256_mullo_epi32(top, rowLength), left)),
            _mm256_add_epi32(levelStart, _mm256_add_epi32(_mm256_mullo_epi32(bottom, rowLength), left)),
            _mm256_sub_ps(across, leftColumn),
            _mm256_sub_ps(down, topRow)
        };
    }

    // The exponent gives the integer part. A quadratic approximates the mantissa's logarithm.
    [[nodiscard]] inline __m256 quickLog2(const __m256 values)
    {
        const __m256i bits = _mm256_castps_si256(values);
        const __m256 exponent = _mm256_cvtepi32_ps(_mm256_sub_epi32(_mm256_srli_epi32(bits, 23),
            _mm256_set1_epi32(127)));
        const __m256 mantissa = _mm256_sub_ps(_mm256_castsi256_ps(_mm256_or_si256(
            _mm256_and_si256(bits, _mm256_set1_epi32(0x7FFFFF)),
            _mm256_set1_epi32(0x3F800000))), _mm256_set1_ps(1.0f));
        return _mm256_fmadd_ps(mantissa, _mm256_fnmadd_ps(mantissa,
            _mm256_set1_ps(0.3465557f), _mm256_set1_ps(1.3465557f)), exponent);
    }
}
