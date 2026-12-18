module ClaFi.Tools.WhatsClip.Encodings;

import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::Tools::WhatsClip
{
    namespace
    {
        using Bom = std::span<const unsigned char>;

        constexpr char32_t k_replacement = 0xFFFD;
        constexpr auto k_utf8Bom = std::to_array<unsigned char>({ 0xEF, 0xBB, 0xBF });
        constexpr auto k_utf16LeBom = std::to_array<unsigned char>({ 0xFF, 0xFE });

        [[nodiscard]] unsigned char byteAt(const std::string_view bytes, const std::size_t index)
        {
            return static_cast<unsigned char>(bytes[index]);
        }

        [[nodiscard]] bool startsWith(const std::string_view bytes, const Bom bom)
        {
            if (bytes.size() < bom.size())
                return false;

            for (std::size_t index = 0; index != bom.size(); ++index)
            {
                if (byteAt(bytes, index) != bom[index])
                    return false;
            }

            return true;
        }

        // How many bytes the mark takes at the start - none where it is not there.
        [[nodiscard]] std::size_t bomLength(const std::string_view bytes, const Bom bom)
        {
            return startsWith(bytes, bom) ? bom.size() : 0;
        }

        [[nodiscard]] bool isSurrogate(const char32_t codePoint)
        {
            return codePoint >= 0xD800 && codePoint <= 0xDFFF;
        }

        [[nodiscard]] bool isHighSurrogate(const char32_t unit)
        {
            return unit >= 0xD800 && unit <= 0xDBFF;
        }

        [[nodiscard]] bool isLowSurrogate(const char32_t unit)
        {
            return unit >= 0xDC00 && unit <= 0xDFFF;
        }

        void appendCharacter(DecodedText& decoded, const char32_t codePoint,
            const std::size_t byteStart)
        {
            appendCodePoint(decoded.text, codePoint);
            decoded.byteStarts.resize(decoded.text.size(), static_cast<std::uint32_t>(byteStart));
        }

        // A control byte other than the three that text is full of.
        [[nodiscard]] bool isControl(const unsigned char value)
        {
            return value < 0x20 && value != '\t' && value != '\n' && value != '\r';
        }

        // Whether the high byte of most units is a control byte. Text in a Latin or Cyrillic
        // script has 00 or 04 there, and a byte string that is not UTF-16 has control bytes
        // almost nowhere - tabs and line ends excepted, which is why those do not count. More
        // than half, strictly: a short ASCII string ending in its NUL has one in every two.
        [[nodiscard]] bool looksUtf16Le(const std::string_view bytes)
        {
            if (bytes.size() < 2 || bytes.size() % 2 != 0)
                return false;

            std::size_t controlHighs = 0;
            for (std::size_t index = 1; index < bytes.size(); index += 2)
            {
                if (isControl(byteAt(bytes, index)))
                    ++controlHighs;
            }

            return controlHighs * 2 > bytes.size() / 2;
        }
    }

    void DecodedText::appendUnit(const wchar_t unit, const std::size_t byteStart)
    {
        text.push_back(unit);
        byteStarts.push_back(static_cast<std::uint32_t>(byteStart));
    }

    void DecodedText::finish(const std::size_t byteEnd)
    {
        byteStarts.push_back(static_cast<std::uint32_t>(byteEnd));
    }

    std::optional<EncodingEntry> detectEncoding(const EncodingList& encodings,
        const std::wstring_view formatName, const std::string_view bytes)
    {
        for (const EncodingEntry& entry : encodings)
        {
            if (entry.claims && entry.claims(formatName, bytes))
                return entry;
        }

        return std::nullopt;
    }

    namespace Claims
    {
        bool utf16Le(const std::wstring_view formatName, const std::string_view bytes)
        {
            // The W is the Windows convention for a format's sixteen-bit spelling - FileNameW,
            // UniformResourceLocatorW - and nothing else names a format that way.
            return startsWith(bytes, k_utf16LeBom)
                || formatName.ends_with(L'W')
                || looksUtf16Le(bytes);
        }

        bool utf8(std::wstring_view, const std::string_view bytes)
        {
            return startsWith(bytes, k_utf8Bom) || isValidUtf8(bytes);
        }

        bool anyBytes(std::wstring_view, std::string_view)
        {
            return true;
        }
    }

    namespace Decode
    {
        // A lone surrogate, and the odd byte a string of units has no room for, each become one
        // replacement character.
        DecodedText utf16Le(const std::string_view bytes)
        {
            DecodedText result{};
            result.text.reserve(bytes.size() / 2);
            result.byteStarts.reserve(bytes.size() / 2 + 1);
            std::size_t index = bomLength(bytes, k_utf16LeBom);
            while (index + 1 < bytes.size())
            {
                const std::size_t characterStart = index;
                const char32_t unit = byteAt(bytes, index) | (byteAt(bytes, index + 1) << 8);
                index += 2;

                if (isHighSurrogate(unit) && index + 1 < bytes.size())
                {
                    const char32_t low = byteAt(bytes, index) | (byteAt(bytes, index + 1) << 8);
                    if (isLowSurrogate(low))
                    {
                        index += 2;
                        appendCharacter(result,
                            0x10000 + ((unit - 0xD800) << 10) + (low - 0xDC00),
                            characterStart);
                        continue;
                    }
                }

                appendCharacter(result, isSurrogate(unit) ? k_replacement : unit, characterStart);
            }

            if (index != bytes.size())
                appendCharacter(result, k_replacement, index);

            result.finish(bytes.size());
            return result;
        }

        DecodedText utf8(const std::string_view bytes)
        {
            DecodedText result{};
            result.text.reserve(bytes.size());
            result.byteStarts.reserve(bytes.size() + 1);
            std::size_t index = bomLength(bytes, k_utf8Bom);
            while (index != bytes.size())
            {
                const Utf8Character character = readUtf8Character(bytes.substr(index));
                appendCharacter(result, character.codePoint.value_or(k_replacement), index);
                index += character.length;
            }

            result.finish(bytes.size());
            return result;
        }

        DecodedText latin1(const std::string_view bytes)
        {
            DecodedText result{};
            result.text.reserve(bytes.size());
            result.byteStarts.reserve(bytes.size() + 1);
            for (std::size_t index = 0; index != bytes.size(); ++index)
                result.appendUnit(static_cast<wchar_t>(byteAt(bytes, index)), index);

            result.finish(bytes.size());
            return result;
        }
    }

    // UTF-16 before UTF-8, because ASCII in sixteen bits is UTF-8 all the way through: a NUL is
    // as valid a byte as any.
    EncodingList defaultEncodings()
    {
        return {
            { L"UTF-16 LE", Decode::utf16Le, Claims::utf16Le },
            { L"UTF-8", Decode::utf8, Claims::utf8 },
            { L"Latin-1", Decode::latin1, Claims::anyBytes },
        };
    }
}
