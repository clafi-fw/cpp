#pragma once
#include <immintrin.h>

namespace ClaFi::PathArt
{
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
