export module ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi
{
    // **The one thing Utils used to climb to UiTypes for.** It is declared here instead, so Utils
    // imports nothing but StdLib and UiTypes stands above it rather than beside it - setFlag
    // below is what wanted it, and the enums in UiTypes that spell it as an underlying type
    // reach it from up there.
    export using FlagByte = std::uint8_t;

    export template<typename T> concept IsArithmeticType = std::is_arithmetic_v<T>;

    export constexpr float k_maxFloat = std::numeric_limits<float>::max();
    export constexpr int k_maxInt = std::numeric_limits<int>::max();
    export constexpr std::size_t k_maxSize = std::numeric_limits<std::size_t>::max();
    export constexpr float k_2Pi = std::numbers::pi_v<float> * 2.0f;

    export template<std::random_access_iterator Iterator>
    void moveBefore(Iterator item, Iterator boundary)
    {
        if (item == boundary || item + 1 == boundary)
            return;
        if (item < boundary)
            std::rotate(item, item + 1, boundary);
        else
            std::rotate(boundary, item, item + 1);
    }

    // The position the item will occupy after the move. Both iterators name elements.
    export template<std::random_access_iterator Iterator>
    bool moveToPosition(Iterator item, Iterator destination)
    {
        if (item == destination)
        {
            return false;
        }
        moveBefore(item, item < destination ? destination + 1 : destination);
        return true;
    }

    // The count must be positive.
    export template<std::signed_integral Index, std::signed_integral Count>
    [[nodiscard]] constexpr auto wrappedIndex(const Index index, const Count count)
    {
        const auto remainder = index % count;
        return remainder < 0 ? remainder + count : remainder;
    }

    export template<std::floating_point T>
    [[nodiscard]] constexpr float fractionalPart(const T value)
    {
        return static_cast<float>(value - std::floor(value));
    }

    export [[nodiscard]] constexpr float smoothStep(const float edge0, const float edge1, const float value)
    {
        const float share = std::clamp((value - edge0) / (edge1 - edge0), 0.0f, 1.0f);
        return share * share * (3.0f - 2.0f * share);
    }

    export [[noreturn]] void noReach() { std::terminate(); }
    export [[noreturn]] void noReach(const std::string& errorMessage) { throw std::logic_error{ errorMessage }; }

    export template <typename T>
    struct ScopedPushPop
    {
        ScopedPushPop(T& target, T newValue)
            :
            m_targetVar{ target },
            m_initialValue{ target }
        {
            m_targetVar = newValue;
        }
        ~ScopedPushPop()
        {
            m_targetVar = m_initialValue;
        }
        ScopedPushPop(const ScopedPushPop&) = delete;
        ScopedPushPop& operator=(const ScopedPushPop&) = delete;
    private:
        T& m_targetVar;
        T m_initialValue;
    };

    // An allocator whose construct() skips default construction. See UI-Types#noinitallocator
    export template <typename T>
        requires std::is_trivially_copyable_v<T>
    struct NoInitAllocator
    {
        using value_type = T;

        NoInitAllocator() noexcept = default;
        template <typename U> constexpr NoInitAllocator(const NoInitAllocator<U>&) noexcept {}

        T* allocate(std::size_t n)
        {
            return static_cast<T*>(::operator new(n * sizeof(T)));
        }

        void deallocate(T* p, std::size_t) noexcept
        {
            ::operator delete(p);
        }

        // Default construction: do absolutely nothing!
        // This bypasses default value-initialization (zeroing) for trivial types.
        template <typename U>
        void construct(U*) noexcept(std::is_nothrow_default_constructible_v<U>)
        {
            // No-op
        }

        template <typename U, typename... Args>
        void construct(U* p, Args&&... args)
        {
            ::new(static_cast<void*>(p)) U(std::forward<Args>(args)...);
        }

        template <typename U>
        void destroy(U* p) noexcept(std::is_nothrow_destructible_v<U>)
        {
            p->~U();
        }
    };

    export template <typename T, typename U>
    bool operator==(const NoInitAllocator<T>&, const NoInitAllocator<U>&) noexcept { return true; }

    export using NoAllocFloatVector = std::vector<float, NoInitAllocator<float>>;

    export template <typename T>
        void memzero(T& ref)
    {
        std::memset(&ref, 0, sizeof(T));
    }

    export template <typename T1, typename T2>
        bool inRange(T1 value, T2 low, T2 high)
    {
        return !(value < low || value > high);
    }

    // TODO: move sameFactors out of Utils.
    export bool sameFactors(float alpha, float b);
    bool sameFactors(float alpha, float b)
    {
        constexpr float eps = std::numeric_limits<float>::epsilon();
        return std::fabs(alpha - b) < eps;
    }

    // The case of the letters A through F in hexadecimal output.
    export enum class HexCase
    {
        Lower,
        Upper
    };

    // Writes the requested low digits from left to right with leading zeroes.
    export template<std::invocable<wchar_t> Write>
    constexpr void writeHexDigits(const std::uint64_t value, const int digits,
        const HexCase letterCase, Write write)
    {
        constexpr int k_digits = std::numeric_limits<std::uint64_t>::digits / 4;
        const std::wstring_view alphabet = letterCase == HexCase::Lower
            ? L"0123456789abcdef" : L"0123456789ABCDEF";
        for (int remaining = digits; remaining > 0; --remaining)
        {
            if (remaining > k_digits)
            {
                write(L'0');
                continue;
            }
            const int shift = (remaining - 1) * 4;
            write(alphabet[(value >> shift) & 0xFu]);
        }
    }

    export constexpr void writeHexDigits(const std::uint64_t value, const int digits,
        const HexCase letterCase, std::wstring& text)
    {
        writeHexDigits(value, digits, letterCase, [&](const wchar_t digit) {
            text += digit;
        });
    }

    export template<std::integral T>
    [[nodiscard]] std::wstring toHex(const T value, const bool skipLeadingZeroes = true)
    {
        const std::uint64_t bits = static_cast<std::uint64_t>(value);
        constexpr int k_width = sizeof(T) * 2;
        const int digits = skipLeadingZeroes
            ? std::clamp((static_cast<int>(std::bit_width(bits)) + 3) / 4, 1, k_width) : k_width;
        std::wstring result;
        result.reserve(static_cast<std::size_t>(digits));
        writeHexDigits(bits, digits, HexCase::Upper, result);
        return result;
    }

    export template<typename Char>
    [[nodiscard]] constexpr Char lowerAscii(const Char value)
    {
        return value >= 'A' && value <= 'Z' ? static_cast<Char>(value + ('a' - 'A')) : value;
    }

    export template<typename Char>
    [[nodiscard]] constexpr bool asciiLetter(const Char value)
    {
        const Char lower = lowerAscii(value);
        return lower >= 'a' && lower <= 'z';
    }

    export template<typename Char>
    [[nodiscard]] constexpr bool asciiDigit(const Char value)
    {
        return value >= '0' && value <= '9';
    }

    export template<typename Char>
    [[nodiscard]] constexpr int hexDigit(const Char value)
    {
        if (asciiDigit(value))
            return value - '0';
        const Char lower = lowerAscii(value);
        return lower >= 'a' && lower <= 'f' ? lower - 'a' + 10 : -1;
    }

    export template<std::unsigned_integral T, typename Char>
        requires (!std::same_as<T, bool>)
    [[nodiscard]] constexpr std::optional<T> parseUnsigned(std::basic_string_view<Char> digits,
        const unsigned base = 10)
    {
        if (digits.empty() || (base != 10 && base != 16))
            return std::nullopt;
        constexpr T k_max = std::numeric_limits<T>::max();
        T value = 0;
        for (const Char ch : digits)
        {
            const int digit = hexDigit(ch);
            if (digit < 0 || static_cast<unsigned>(digit) >= base)
                return std::nullopt;
            const unsigned part = static_cast<unsigned>(digit);
            if (value > (k_max - part) / base)
                return std::nullopt;
            value = static_cast<T>(value * base + part);
        }
        return value;
    }

    export template<typename Enum>
    struct EnumSpelling
    {
        std::wstring_view name;
        Enum value;
    };

    export template<typename Enum, typename Name, std::size_t Count>
        requires std::is_enum_v<Enum>
    [[nodiscard]] constexpr std::wstring_view enumName(const std::array<Name, Count>& names,
        const Enum value)
    {
        if constexpr (std::same_as<Name, EnumSpelling<Enum>>)
        {
            for (const auto& entry : names)
            {
                if (entry.value == value)
                    return entry.name;
            }
        }
        else
        {
            const auto index = static_cast<std::size_t>(value);
            if (index < Count)
                return names[index];
        }
        return {};
    }

    export template<typename Enum, typename Name, std::size_t Count, typename Equal = std::equal_to<>>
        requires std::is_enum_v<Enum>
    [[nodiscard]] constexpr std::optional<Enum> enumValue(const std::array<Name, Count>& names,
        const std::wstring_view name, Equal equal = {})
    {
        for (std::size_t i = 0; i < Count; ++i)
        {
            if constexpr (std::same_as<Name, EnumSpelling<Enum>>)
            {
                if (equal(names[i].name, name))
                    return names[i].value;
            }
            else if (equal(names[i], name))
            {
                return static_cast<Enum>(i);
            }
        }
        return std::nullopt;
    }

    namespace detail
    {
        template<typename Enum>
        inline constexpr auto k_enumNames = enumNames(Enum{});
    }

    export template<typename Enum>
        requires std::is_enum_v<Enum>
    [[nodiscard]] constexpr std::wstring_view enumName(const Enum value)
    {
        return enumName(detail::k_enumNames<Enum>, value);
    }

    export template<typename Enum>
        requires std::is_enum_v<Enum>
    [[nodiscard]] constexpr std::optional<Enum> enumValue(const std::wstring_view name)
    {
        return enumValue<Enum>(detail::k_enumNames<Enum>, name);
    }

    export [[nodiscard]] bool equalIgnoringAsciiCase(std::string_view left, std::string_view right);
    export [[nodiscard]] bool equalIgnoringAsciiCase(std::wstring_view left,
        std::wstring_view right);
    export [[nodiscard]] wchar_t lowerUnit(wchar_t value);
    export [[nodiscard]] std::wstring lowered(std::wstring_view text);

    export struct CommandParts
    {
        std::wstring program;
        std::wstring parameters;
    };

    export [[nodiscard]] CommandParts splitCommandLine(std::wstring_view commandLine);
    // On failure the result is the last path examined and error describes that path.
    export [[nodiscard]] std::filesystem::path nearestDirectory(std::filesystem::path path,
        std::error_code& error);
    export [[nodiscard]] std::filesystem::path withoutTrailingSeparator(const std::filesystem::path& path);
    export [[nodiscard]] std::filesystem::path normalizedFolder(const std::filesystem::path& path,
        std::error_code& error);
    export [[nodiscard]] std::wstring errorDescription(const std::system_error& failure);
    export [[nodiscard]] std::wstring errorDescription(const std::error_code&);
    export [[nodiscard]] std::wstring operationError(std::wstring_view operation,
        const std::error_code& error);
#ifdef _WIN32
    export [[nodiscard]] std::error_code windowsError(unsigned long code) noexcept;
    export [[nodiscard]] std::error_code lastWindowsError() noexcept;
    export [[nodiscard]] std::wstring errorDescription(const std::error_code& error,
        const wchar_t* messageModule);
#endif
    export constexpr std::string_view k_utf8Bom = "\xEF\xBB\xBF";

    export struct Utf8Bytes
    {
        std::string_view body;
        bool hasBom;
    };

    export [[nodiscard]] constexpr Utf8Bytes utf8Bytes(const std::string_view bytes)
    {
        const bool marked = bytes.starts_with(k_utf8Bom);
        return { marked ? bytes.substr(k_utf8Bom.size()) : bytes, marked };
    }

    // Whether to visit the empty line after a final separator or in an empty input.
    export enum class FinalEmptyLine { Keep, Omit };

    // StripFinalCr also drops one CR from the last unterminated line.
    export enum class LineBreaks { CrLfOrLf, LfOnly, StripFinalCr };

    export template<typename Char>
    struct LineViews
    {
        std::basic_string_view<Char> text;
        std::basic_string_view<Char> separator;
    };

    // Advance the input view past one line and its separator.
    export template<typename Char>
    [[nodiscard]] LineViews<Char> takeLine(std::basic_string_view<Char>& input,
        const LineBreaks breaks = LineBreaks::CrLfOrLf)
    {
        const std::size_t end = input.find('\n');
        if (end == input.npos)
        {
            auto line = input;
            input.remove_prefix(input.size());
            if (breaks == LineBreaks::StripFinalCr && line.ends_with('\r'))
                line.remove_suffix(1);
            return { line, {} };
        }
        const bool crlf = breaks != LineBreaks::LfOnly && end && input[end - 1] == '\r';
        const std::size_t length = crlf ? end - 1 : end;
        const LineViews<Char> line{ input.substr(0, length), input.substr(length, end + 1 - length) };
        input.remove_prefix(end + 1);
        return line;
    }

    // The visitor receives the line and its separator as views into the input.
    export template<typename Char, typename Visitor>
    void forEachLine(std::basic_string_view<Char> text, Visitor&& visit,
        const FinalEmptyLine last = FinalEmptyLine::Keep,
        const LineBreaks breaks = LineBreaks::CrLfOrLf)
    {
        while (!text.empty() || last == FinalEmptyLine::Keep)
        {
            const auto line = takeLine(text, breaks);
            visit(line.text, line.separator);
            if (line.separator.empty())
                break;
        }
    }

    // Visits the position after each LF, including an LF at the end.
    export template<typename Visitor>
    void forEachLineStartAfterLf(const std::wstring_view text, Visitor&& visit, std::size_t base = 0)
    {
        forEachLine(text, [&](const std::wstring_view line, const std::wstring_view separator) {
            if (!separator.empty())
            {
                base += line.size() + separator.size();
                visit(base);
            }
        }, FinalEmptyLine::Omit, LineBreaks::LfOnly);
    }

    export [[nodiscard]] std::vector<std::wstring> splitLines(std::wstring_view text,
        LineBreaks breaks = LineBreaks::CrLfOrLf);

    export [[nodiscard]] std::wstring withCrLf(std::wstring_view text, LineBreaks breaks);
    export void skipWhitespace(std::wstring_view& text);

    export template<typename Char>
    [[nodiscard]] std::basic_string<Char> normalizedLineEnds(
        const std::basic_string_view<Char> text)
    {
        std::basic_string<Char> result;
        result.reserve(text.size());
        forEachLine(text, [&](const auto line, const auto separator) {
            result += line;
            if (!separator.empty())
                result += '\n';
        });
        return result;
    }

    export [[nodiscard]] std::error_code readFileBytes(const std::filesystem::path&, std::string&);

    export struct Utf8File
    {
        std::wstring text;
        bool hasBom{ false };
        std::string invalidBytes; // the original body for fallback decoding when UTF-8 fails

        [[nodiscard]] bool valid() const { return invalidBytes.empty(); }
    };

    export [[nodiscard]] std::error_code readUtf8File(const std::filesystem::path&, Utf8File&);
    export void writeFileBytesOrThrow(const std::filesystem::path&, std::string_view, std::ios::openmode);
    export [[nodiscard]] std::error_code writeFileBytes(const std::filesystem::path&,
        std::string_view, std::ios::openmode mode = std::ios::binary);

    // A false result from write cancels replacement. Exceptions propagate after cleanup.
    export bool replaceFile(const std::filesystem::path& destination,
        const std::filesystem::path& temporary,
        const std::function<bool(const std::filesystem::path&)>& write);

    // UTC to the second, as 2026-10-04T09:20:34Z.
    export [[nodiscard]] std::wstring formatUtcTimestamp(std::chrono::sys_seconds moment);
    export [[nodiscard]] std::optional<std::chrono::sys_seconds> parseUtcTimestamp(
        std::wstring_view spelling);

    export void writeZerosIntoBinaryStream(std::ofstream& outFile, std::size_t count);
    export void writeString(std::wostream& stream, std::wstring_view value);
    export void writeString(std::wostream& stream, wchar_t value);
    export void writeIndent(std::wostream& stream, wchar_t indentChar, std::size_t level);
    export void setFlag(FlagByte& flags, const FlagByte flag, const bool value);

    // The signs, decimal marks and leading whitespace a complete number accepts.
    export enum class NumberFormat
    {
        Plain,          // decimal point, no leading plus or whitespace
        PointOrComma,   // either decimal mark and an optional leading plus
        CLocale         // leading whitespace and sign, current C decimal mark
    };

    export template<typename T>
    requires (std::integral<T> || std::floating_point<T>) && (!std::same_as<T, bool>)
    [[nodiscard]] std::optional<T> parseNumber(std::wstring_view text,
        const NumberFormat format = NumberFormat::Plain)
    {
        if (format == NumberFormat::CLocale)
        {
            skipWhitespace(text);
            if constexpr (std::floating_point<T>)
            {
                const std::wstring copy{ text };
                wchar_t* end = nullptr;
                T value;
                if constexpr (std::same_as<T, float>)
                    value = std::wcstof(copy.c_str(), &end);
                else if constexpr (std::same_as<T, double>)
                    value = std::wcstod(copy.c_str(), &end);
                else
                    value = std::wcstold(copy.c_str(), &end);
                if (end == copy.data() || end != copy.data() + copy.size())
                    return std::nullopt;
                return value;
            }
        }
        if (format != NumberFormat::Plain && text.starts_with(L'+'))
        {
            text.remove_prefix(1);
            if (text.starts_with(L'-'))
                return std::nullopt;
        }
        if constexpr (std::unsigned_integral<T>)
            return parseUnsigned<T>(text);
        std::string bytes;
        bytes.reserve(text.size());
        for (const wchar_t ch : text)
        {
            if (static_cast<unsigned>(ch) > 127)
                return std::nullopt;
            const bool comma = format == NumberFormat::PointOrComma && ch == L',';
            bytes += comma ? '.' : static_cast<char>(ch);
        }
        T value{};
        const char* end = bytes.data() + bytes.size();
        const auto result = std::from_chars(bytes.data(), end, value);
        if (result.ec != std::errc{} || result.ptr != end)
            return std::nullopt;
        return value;
    }

    export std::wstring floatToStr(float val);
    export [[nodiscard]] constexpr bool isHorizontalBlank(wchar_t value)
    {
        return value == L' ' || value == L'\t';
    }
    export [[nodiscard]] std::size_t countLeadingBlanks(std::wstring_view line);
    export [[nodiscard]] bool isBlankLine(std::wstring_view line);
    export [[nodiscard]] bool hasForbiddenFilenameCharacter(std::wstring_view name);
    export [[nodiscard]] bool hasControlCharacter(std::wstring_view text);
    // Returns an empty string for a valid name. See Documents#portablefilenameerror
    export [[nodiscard]] std::wstring portableFilenameError(std::wstring_view name);
    export void uppercaseFirst(std::wstring& text);
    export void lowercaseFirst(std::wstring& text);
    export [[nodiscard]] std::wstring capitalized(std::wstring_view words);

    export void trimLeft(std::wstring& s);
    export void trimLeft(std::wstring_view& s);
    export void trimRight(std::wstring& s);
    export void trimRight(std::wstring_view& s);
    export void trim(std::wstring& s);
    export void trim(std::wstring_view& s);

    export [[nodiscard]] std::wstring_view trimmedView(std::wstring_view text, std::wstring_view blanks);
    export [[nodiscard]] std::wstring_view leftTrimmedView(std::wstring_view text, std::wstring_view blanks);
    export [[nodiscard]] std::wstring_view rightTrimmedView(std::wstring_view text, std::wstring_view blanks);
    // Trim the ends and replace each run of the given characters with one space.
    export [[nodiscard]] std::wstring trimAndCollapseWhitespace(std::wstring_view text,
        std::wstring_view blanks = L" \t\r\n");
    // Lowers the text's case in the user's locale, a unit for a unit, so a place in it stays put.
    export void foldCase(std::wstring& text);
    // Compare code units using std::towlower in the current C locale.
    export [[nodiscard]] bool equalIgnoringCase(std::wstring_view left, std::wstring_view right);
    export [[nodiscard]] bool lessIgnoringCase(std::wstring_view left, std::wstring_view right);
    export [[nodiscard]] bool startsWithIgnoringCase(std::wstring_view name,
        std::wstring_view typed);
    export [[nodiscard]] bool endsWithIgnoringCase(std::wstring_view text,
        std::wstring_view suffix);
    // How long ago a moment was, in words - just now, 5 minutes ago, 3 days ago.
    export [[nodiscard]] std::wstring formatTimeAgo(std::chrono::sys_seconds moment,
        std::chrono::sys_seconds now);
    // Runs `job` for every index below `count`, spread over the processor's cores. See UI-Types
    export void spreadOverCores(int count, const std::function<void(int)>& job);
    // Caps the thread count for spreadOverCores in this scope. See UI-Types#spreadovercores
    export [[nodiscard]] ScopedPushPop<int> limitSpreadOverCores(int threads);

    // Append a Unicode scalar, replacing an invalid value with U+FFFD.
    export void appendCodePoint(std::wstring&, char32_t codePoint);

    export [[nodiscard]] constexpr bool isHighSurrogate(const char32_t unit)
    {
        return unit >= 0xD800 && unit <= 0xDBFF;
    }

    // Invalid input consumes one unit and yields U+FFFD.
    export struct WideCharacter
    {
        char32_t codePoint{};
        std::size_t length{};   // code units consumed, zero only for empty input
    };

    export [[nodiscard]] WideCharacter readUtf16Character(char16_t first, char16_t second = 0);
    export [[nodiscard]] WideCharacter readWideCharacter(std::wstring_view text);

    // One sequence at the start of a byte string. See UI-Types
    export struct Utf8Character
    {
        std::optional<char32_t> codePoint{};   // empty for malformed or empty input
        std::size_t length{ 0 };   // bytes consumed, zero only for empty input
    };

    export [[nodiscard]] Utf8Character readUtf8Character(std::string_view bytes);
    export [[nodiscard]] bool isValidUtf8(std::string_view bytes);

    // The one translation between the framework's text and a byte stream. wchar_t is UTF-16 on
    // Windows and UTF-32 on Linux, and both spellings arrive here as the same UTF-8, so a file
    // written on either reads back the same on the other.
    //
    // Malformed sequences become U+FFFD. The validity flag distinguishes them from literal U+FFFD.
    export [[nodiscard]] std::string toUtf8(std::wstring_view text);
    export [[nodiscard]] std::wstring fromUtf8(std::string_view bytes);
    export [[nodiscard]] std::wstring fromUtf8(std::string_view bytes, bool& valid);

    namespace detail
    {
        export class WideOutput final : private std::wstreambuf
        {
        public:
            [[nodiscard]] const std::wstring& text() const { return m_text; }
            void clear();
            std::wostream stream{ this };
        private:
            std::streamsize xsputn(const wchar_t* data, std::streamsize count) override;
            int_type overflow(int_type value) override;
        private:
            std::wstring m_text{};
        };
    }
}
