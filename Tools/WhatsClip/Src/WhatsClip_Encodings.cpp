module ClaFi.Tools.WhatsClip.Encodings;

import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::Tools::WhatsClip
{
    namespace
    {
        constexpr char32_t k_replacement = 0xFFFD;
        constexpr std::string_view k_utf16LeBom{ "\xFF\xFE" };

        [[nodiscard]] unsigned char byteAt(const std::string_view bytes, const std::size_t index)
        {
            return static_cast<unsigned char>(bytes[index]);
        }

        void appendCharacter(DecodedText& decoded, const char32_t codePoint,
            const std::size_t byteStart)
        {
            appendCodePoint(decoded.text, codePoint);
            decoded.byteOffsets.resize(decoded.text.size(), static_cast<std::uint32_t>(byteStart));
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

            std::size_t controlHighByteCount = 0;
            for (std::size_t index = 1; index < bytes.size(); index += 2)
            {
                if (isControl(byteAt(bytes, index)))
                    ++controlHighByteCount;
            }

            return controlHighByteCount * 2 > bytes.size() / 2;
        }
    }

    void DecodedText::reserve(const std::size_t units)
    {
        text.reserve(units);
        byteOffsets.reserve(units + 1);
    }

    void DecodedText::appendUnit(const wchar_t unit, const std::size_t byteStart)
    {
        text.push_back(unit);
        byteOffsets.push_back(static_cast<std::uint32_t>(byteStart));
    }

    void DecodedText::appendEndOffset(const std::size_t byteEnd)
    {
        byteOffsets.push_back(static_cast<std::uint32_t>(byteEnd));
    }

    std::optional<EncodingEntry> detectEncoding(const EncodingList& encodings,
        const std::wstring_view formatName, const std::string_view bytes)
    {
        for (const EncodingEntry& entry : encodings)
        {
            if (entry.matches && entry.matches(formatName, bytes))
                return entry;
        }

        return std::nullopt;
    }

    namespace MatchesEncoding
    {
        bool utf16Le(const std::wstring_view formatName, const std::string_view bytes)
        {
            // The W is the Windows convention for a format's sixteen-bit spelling - FileNameW,
            // UniformResourceLocatorW - and nothing else names a format that way.
            return bytes.starts_with(k_utf16LeBom)
                || formatName.ends_with(L'W')
                || looksUtf16Le(bytes);
        }

        bool utf8(std::wstring_view, const std::string_view bytes)
        {
            return utf8Bytes(bytes).hasBom || isValidUtf8(bytes);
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
            result.reserve(bytes.size() / 2);
            const auto unitAt = [bytes](const std::size_t offset) {
                const int unit = byteAt(bytes, offset) | (byteAt(bytes, offset + 1) << 8);
                return static_cast<char16_t>(unit);
            };
            std::size_t index = bytes.starts_with(k_utf16LeBom) ? k_utf16LeBom.size() : 0;
            while (index + 1 < bytes.size())
            {
                const char16_t second = bytes.size() - index >= 4 ? unitAt(index + 2) : 0;
                const WideCharacter character = readUtf16Character(unitAt(index), second);
                appendCharacter(result, character.codePoint, index);
                index += character.length * 2;
            }

            if (index != bytes.size())
                appendCharacter(result, k_replacement, index);

            result.appendEndOffset(bytes.size());
            return result;
        }

        DecodedText utf8(const std::string_view bytes)
        {
            DecodedText result{};
            result.reserve(bytes.size());
            std::size_t index = bytes.size() - utf8Bytes(bytes).body.size();
            while (index != bytes.size())
            {
                const Utf8Character character = readUtf8Character(bytes.substr(index));
                appendCharacter(result, character.codePoint.value_or(k_replacement), index);
                index += character.length;
            }

            result.appendEndOffset(bytes.size());
            return result;
        }

        DecodedText latin1(const std::string_view bytes)
        {
            DecodedText result{};
            result.reserve(bytes.size());
            for (std::size_t index = 0; index != bytes.size(); ++index)
                result.appendUnit(static_cast<wchar_t>(byteAt(bytes, index)), index);

            result.appendEndOffset(bytes.size());
            return result;
        }
    }

    // UTF-16 before UTF-8, because ASCII in sixteen bits is UTF-8 all the way through: a NUL is
    // as valid a byte as any.
    EncodingList defaultEncodings()
    {
        return {
            { L"UTF-16 LE", Decode::utf16Le, MatchesEncoding::utf16Le },
            { L"UTF-8", Decode::utf8, MatchesEncoding::utf8 },
            { L"Latin-1", Decode::latin1, MatchesEncoding::anyBytes },
        };
    }
}
