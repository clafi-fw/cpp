export module ClaFi.Tools.WhatsClip.Encodings;

import ClaFi.StdLib;

namespace ClaFi::Tools::WhatsClip
{
    // The byte each unit of a reading starts at, and then the byte the reading ends at.
    export using ByteOffsets = std::vector<std::uint32_t>;

    // Bytes read as text. A character's units all start at its first byte; offsets are 32 bits.
    export struct DecodedText
    {
        std::wstring text{};
        ByteOffsets byteOffsets{};   // one per unit of the text, then the end of the bytes read

        void reserve(std::size_t units);
        // One unit of the text, out of a character that starts at that byte.
        void appendCodeUnit(wchar_t unit, std::size_t byteStart);
        // Where the reading ends, stated once its last unit is in.
        void appendFinalByteOffset(std::size_t byteEnd);
    };

    // The decoder substitutes replacement characters for invalid input.
    export using EncodingDecoder = DecodedText (*)(std::string_view bytes);

    // Tests whether Auto should use this encoding for the named format and its bytes.
    export using EncodingMatcher = bool (*)(std::wstring_view formatName, std::string_view bytes);

    export struct EncodingEntry
    {
        std::wstring_view name;
        EncodingDecoder decode{ nullptr };
        EncodingMatcher matches{ nullptr };   // null for a manual choice
    };

    export using EncodingList = std::vector<EncodingEntry>;

    // Auto uses the first match in list order and skips entries without a matcher.
    export [[nodiscard]] std::optional<EncodingEntry> detectEncoding(const EncodingList&,
        std::wstring_view formatName, std::string_view bytes);

    export namespace MatchesEncoding
    {
        // A byte order mark, a name ending in W, or a control byte in the high half of most
        // units - which is what Latin and Cyrillic text look like in sixteen bits.
        [[nodiscard]] bool utf16Le(std::wstring_view formatName, std::string_view bytes);
        // A byte order mark, or bytes that are UTF-8 all the way through.
        [[nodiscard]] bool utf8(std::wstring_view formatName, std::string_view bytes);
        // Matches any bytes. Place this fallback last.
        [[nodiscard]] bool anyBytes(std::wstring_view formatName, std::string_view bytes);
    }

    // The readings the viewer does itself. Each skips its own byte order mark.
    export namespace Decode
    {
        [[nodiscard]] DecodedText utf16Le(std::string_view bytes);
        [[nodiscard]] DecodedText utf8(std::string_view bytes);
        // Byte for code point: the reading that cannot fail.
        [[nodiscard]] DecodedText latin1(std::string_view bytes);
    }

    // Auto tries UTF-16 LE, then UTF-8, then Latin-1.
    export [[nodiscard]] EncodingList defaultEncodings();
}
