// =========================================================================
// Graphics.Cpu_Simd.h
//
// The AVX2 helpers the CPU painters share. A file that calls one includes
// this header in its global module fragment.
// =========================================================================
#pragma once
#include <immintrin.h>
#include <cstdint>

namespace ClaFi::Graphics::Cpu
{
    [[nodiscard]] inline __m256i laneMask(const int count)
    {
        return _mm256_cmpgt_epi32(_mm256_set1_epi32(count),
            _mm256_setr_epi32(0, 1, 2, 3, 4, 5, 6, 7));
    }

    struct DoubledPixels
    {
        __m256i first;
        __m256i second;
    };

    [[nodiscard]] inline DoubledPixels doubleEightPixels(const void* source)
    {
        const __m256i pixels = _mm256_loadu_si256(static_cast<const __m256i*>(source));
        const __m256i first = _mm256_setr_epi32(0, 0, 1, 1, 2, 2, 3, 3);
        const __m256i second = _mm256_setr_epi32(4, 4, 5, 5, 6, 6, 7, 7);
        return {
            _mm256_permutevar8x32_epi32(pixels, first),
            _mm256_permutevar8x32_epi32(pixels, second)
        };
    }
    // **Writes pixels straight past the cache.** A store that does not read its line first is one
    // pass over the memory rather than two, and a fill larger than the cache would hold - a
    // background, a sky - is never read before it is overwritten. The caller states the question
    // the size answers, and closes the fill with _mm_sfence() before anything reads the pixels back.
    //
    // A streaming store needs a 32-byte line, so the head runs up to the first one whole.
    inline void streamFillPixels(void* dest, const int count, const std::uint32_t value)
    {
        auto* pixels = static_cast<std::uint32_t*>(dest);
        int written = 0;
        while (written < count && (reinterpret_cast<std::uintptr_t>(pixels + written) & 31u) != 0u)
        {
            pixels[written] = value;
            ++written;
        }

        const __m256i color = _mm256_set1_epi32(static_cast<int>(value));
        for (; written + 8 <= count; written += 8)
        {
            _mm256_stream_si256(reinterpret_cast<__m256i*>(pixels + written), color);
        }

        for (; written < count; ++written)
        {
            pixels[written] = value;
        }
    }

    // A cached layer stores premultiplied color. The added coverage travels with the light.
    [[nodiscard]] inline __m256i addLight8(const __m256i destination, const __m256i source,
        const __m256i weight)
    {
        const __m256i pairs = _mm256_set1_epi32(0x00FF00FF);
        // Keep both products within their own 16 bits, including the rounding offset.
        const __m256i coverage = _mm256_min_epi32(_mm256_set1_epi32(256),
            _mm256_max_epi32(weight, _mm256_setzero_si256()));
        const auto scale = [&](const __m256i channels) {
            const __m256i product = _mm256_mullo_epi32(_mm256_and_si256(channels, pairs), coverage);
            return _mm256_srli_epi16(_mm256_add_epi32(product, _mm256_set1_epi32(0x00800080)), 8);
        };
        const __m256i rb = scale(source);
        const __m256i ga = scale(_mm256_srli_epi32(source, 8));
        return _mm256_adds_epu8(destination, _mm256_or_si256(rb, _mm256_slli_epi16(ga, 8)));
    }

    // The source is premultiplied and already scaled by coverage.
    template<typename Pixel>
    inline void addPixel(Pixel& destination, const Pixel& source)
    {
        static_assert(sizeof(Pixel) == 4);
        const __m128i sum = _mm_adds_epu8(_mm_loadu_si32(&destination), _mm_loadu_si32(&source));
        _mm_storeu_si32(&destination, sum);
    }

    // SIMD 8-pixel blend
    inline __m256i blend8(__m256i dest, __m256i src, __m256i alpha)
    {
        const __m256i rbMask = _mm256_set1_epi32(0x00FF00FF);
        const __m256i gaMask = _mm256_set1_epi32(0xFF00FF00);

        // 1. Prepare differences for both passes at once
        __m256i destRb = _mm256_and_si256(dest, rbMask);
        __m256i srcRb = _mm256_and_si256(src, rbMask);
        __m256i diffRb = _mm256_sub_epi32(srcRb, destRb);

        __m256i destGa = _mm256_and_si256(_mm256_srli_epi32(dest, 8), rbMask);
        __m256i srcGa = _mm256_and_si256(_mm256_srli_epi32(src, 8), rbMask);
        __m256i diffGa = _mm256_sub_epi32(srcGa, destGa);

        // 2. Fire both multiplications
        // Modern CPUs can often pipeline these two independent mullo instructions
        __m256i productRb = _mm256_mullo_epi32(diffRb, alpha);
        __m256i productGa = _mm256_mullo_epi32(diffGa, alpha);

        // 3. Shift and reconstruct
        __m256i resultRb = _mm256_and_si256(_mm256_add_epi32(destRb, _mm256_srai_epi32(productRb, 8)), rbMask);
        __m256i resultGa = _mm256_slli_epi32(_mm256_add_epi32(destGa, _mm256_srai_epi32(productGa, 8)), 8);

        // Blend using the gaMask to finalize the combine
        // This is often faster than a separate final mask + **or**
        return _mm256_blendv_epi8(resultRb, resultGa, gaMask);
    }

    template<typename Pixel>
    inline void compositePixel(Pixel& destination, const Pixel& pixel, const std::uint32_t scale)
    {
        const auto faded = [scale](const std::uint8_t channel) {
            return (static_cast<std::uint32_t>(channel) * scale) >> 8;
        };
        // Premultiplied source over keeps the fraction of the destination left uncovered.
        const auto over = [](const std::uint32_t source, const std::uint8_t destination,
            const std::uint32_t uncovered) {
            const std::uint32_t kept = (destination * uncovered + 127) / 255;
            return static_cast<std::uint8_t>(source + kept < 255 ? source + kept : 255);
        };
        const std::uint32_t alpha = faded(pixel.alpha);
        if (alpha == 0)
            return;
        if (alpha == 255)
        {
            destination = pixel;
            return;
        }
        const std::uint32_t uncovered = 255 - alpha;
        destination.red = over(faded(pixel.red), destination.red, uncovered);
        destination.green = over(faded(pixel.green), destination.green, uncovered);
        destination.blue = over(faded(pixel.blue), destination.blue, uncovered);
        destination.alpha = over(alpha, destination.alpha, uncovered);
    }

    // Eight clear pixels skip the destination. Eight opaque pixels at full opacity replace it.
    // For mixed coverage, multiplying by 0x8081 and shifting by 23 divides the rounded
    // destination contribution by 255 exactly across the range of an 8-bit channel.
    inline void compositeEight(void* destination, const __m256i pixels, const std::uint32_t scale)
    {
        const __m256i alphaBits = _mm256_set1_epi32(static_cast<int>(0xFF000000u));
        if (_mm256_testz_si256(pixels, alphaBits))
            return;
        __m256i* const target = reinterpret_cast<__m256i*>(destination);
        if (scale == 256)
        {
            const __m256i alphas = _mm256_and_si256(pixels, alphaBits);
            if (_mm256_movemask_epi8(_mm256_cmpeq_epi32(alphas, alphaBits)) == -1)
            {
                _mm256_storeu_si256(target, pixels);
                return;
            }
        }

        const __m256i under = _mm256_loadu_si256(target);
        const __m256i zero = _mm256_setzero_si256();
        const __m256i scale16 = _mm256_set1_epi16(static_cast<short>(scale));
        const __m256i full16 = _mm256_set1_epi16(255);
        const __m256i rounding16 = _mm256_set1_epi16(127);
        const __m256i reciprocal16 =
            _mm256_set1_epi16(static_cast<short>(0x8081u));
        const auto over = [&](const __m256i source16, const __m256i under16) {
            const __m256i faded = _mm256_srli_epi16(_mm256_mullo_epi16(source16, scale16), 8);
            const __m256i fadedAlpha = _mm256_shufflehi_epi16(
                _mm256_shufflelo_epi16(faded, 0xFF), 0xFF);
            const __m256i uncovered = _mm256_sub_epi16(full16, fadedAlpha);
            const __m256i product = _mm256_add_epi16(_mm256_mullo_epi16(under16, uncovered),
                rounding16);
            const __m256i kept = _mm256_srli_epi16(
                _mm256_mulhi_epu16(product, reciprocal16), 7);
            return _mm256_min_epu16(_mm256_add_epi16(faded, kept), full16);
        };
        const __m256i blended = _mm256_packus_epi16(
            over(_mm256_unpacklo_epi8(pixels, zero), _mm256_unpacklo_epi8(under, zero)),
            over(_mm256_unpackhi_epi8(pixels, zero), _mm256_unpackhi_epi8(under, zero)));

        // A pixel whose alpha fades to nothing is left as it was, whatever its color holds.
        const __m256i scale32 = _mm256_set1_epi32(static_cast<int>(scale));
        const __m256i fadedAlpha = _mm256_srli_epi32(
            _mm256_mullo_epi32(_mm256_srli_epi32(pixels, 24), scale32), 8);
        const __m256i untouched = _mm256_cmpeq_epi32(fadedAlpha, zero);
        _mm256_storeu_si256(target, _mm256_blendv_epi8(blended, under, untouched));
    }

    inline __m256 mm256_abs_ps(__m256 v)
    {
        // 0x7FFFFFFF mask clears the sign bit of a 32-bit float
        const __m256 mask = _mm256_castsi256_ps(_mm256_set1_epi32(0x7fffffff));
        return _mm256_and_ps(v, mask);
    }
}
