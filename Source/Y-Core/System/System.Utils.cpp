module;
#include <cerrno>
#include <cstdio>
#ifdef _WIN32
#include <cstdlib>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

module ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi
{
    namespace
    {
        thread_local int g_threadLimit{ std::numeric_limits<int>::max() };

        // The device names Windows keeps, which no file takes, with an extension after them or not.
        constexpr std::array<std::wstring_view, 30> k_deviceNames{
            L"con", L"prn", L"aux", L"nul",
            L"com0", L"com1", L"com2", L"com3", L"com4",
            L"com5", L"com6", L"com7", L"com8", L"com9",
            L"com\u00B9", L"com\u00B2", L"com\u00B3",
            L"lpt0", L"lpt1", L"lpt2", L"lpt3", L"lpt4",
            L"lpt5", L"lpt6", L"lpt7", L"lpt8", L"lpt9",
            L"lpt\u00B9", L"lpt\u00B2", L"lpt\u00B3"
        };

        void clearFileError()
        {
            errno = 0;
#ifdef _WIN32
            ::_set_doserrno(0);
#endif
        }

        [[nodiscard]] std::error_code fileError()
        {
            const int saved = errno;
#ifdef _WIN32
            unsigned long native = 0;
            ::_get_doserrno(&native);
            if (native != 0)
                return windowsError(native);
#endif
            return saved ? std::error_code{ saved, std::generic_category() }
                : std::make_error_code(std::errc::io_error);
        }
    }

    bool equalIgnoringAsciiCase(const std::string_view left, const std::string_view right)
    {
        return std::ranges::equal(left, right, std::ranges::equal_to{},
            lowerAscii<char>, lowerAscii<char>);
    }

    bool equalIgnoringAsciiCase(const std::wstring_view left, const std::wstring_view right)
    {
        return std::ranges::equal(left, right, std::ranges::equal_to{},
            lowerAscii<wchar_t>, lowerAscii<wchar_t>);
    }

    CommandParts splitCommandLine(const std::wstring_view commandLine)
    {
        constexpr std::wstring_view k_spaces{ L" \t" };
        const std::size_t start = commandLine.find_first_not_of(k_spaces);
        if (start == std::wstring_view::npos)
            return {};
        const bool quoted = commandLine[start] == L'"';
        const std::size_t first = quoted ? start + 1 : start;
        const std::size_t last = std::min(
            quoted ? commandLine.find(L'"', first) : commandLine.find_first_of(k_spaces, first),
            commandLine.size()
        );
        const std::size_t past = quoted ? std::min(last + 1, commandLine.size()) : last;
        const std::size_t parameters = commandLine.find_first_not_of(k_spaces, past);
        CommandParts result{};
        result.program = std::wstring{ commandLine.substr(first, last - first) };
        if (parameters != std::wstring_view::npos)
            result.parameters = std::wstring{ commandLine.substr(parameters) };
        return result;
    }

    std::filesystem::path nearestDirectory(std::filesystem::path path, std::error_code& error)
    {
        for (;;)
        {
            if (std::filesystem::is_directory(path, error))
                return path;
            std::filesystem::path parent = path.parent_path();
            if (parent == path)
            {
                if (!error)
                    error = std::make_error_code(std::errc::not_a_directory);
                return path;
            }
            path = std::move(parent);
        }
    }

    std::filesystem::path withoutTrailingSeparator(const std::filesystem::path& path)
    {
        return !path.has_filename() && path != path.root_path() ? path.parent_path() : path;
    }

    std::filesystem::path normalizedFolder(const std::filesystem::path& path,
        std::error_code& error)
    {
        std::filesystem::path result = std::filesystem::absolute(path, error);
        if (error)
            result = path;
        return withoutTrailingSeparator(result.lexically_normal());
    }

    static std::wstring describeError(const std::wstring_view words, const std::error_code& error)
    {
        return std::format(L"{} ({} {})", words, fromUtf8(error.category().name()), error.value());
    }

    std::wstring errorDescription(const std::system_error& failure)
    {
        return describeError(fromUtf8(failure.what()), failure.code());
    }

#ifdef _WIN32
    std::error_code windowsError(const unsigned long code) noexcept
    {
        return { static_cast<int>(code), std::system_category() };
    }

    std::error_code lastWindowsError() noexcept
    {
        const DWORD code = ::GetLastError();
        return windowsError(code);
    }

    static std::wstring windowsMessage(const int code, const HMODULE module)
    {
        wchar_t* message = nullptr;
        const DWORD flags = FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_IGNORE_INSERTS
            | (module ? FORMAT_MESSAGE_FROM_HMODULE : FORMAT_MESSAGE_FROM_SYSTEM);
        const DWORD length = ::FormatMessageW(flags, module, static_cast<DWORD>(code), 0,
            reinterpret_cast<wchar_t*>(&message), 0, nullptr);
        if (!length)
            return {};

        const std::unique_ptr<wchar_t, decltype(&::LocalFree)> buffer{ message, &::LocalFree };
        std::wstring words{ buffer.get(), length };
        while (!words.empty() && std::iswspace(words.back()))
            words.pop_back();
        return words;
    }

    std::wstring errorDescription(const std::error_code& error, const wchar_t* messageModule)
    {
        if (!error)
            return {};
        std::wstring words;
        if (error.category() == std::system_category())
        {
            if (messageModule)
            {
                if (const HMODULE module = ::GetModuleHandleW(messageModule))
                    words = windowsMessage(error.value(), module);
            }
            if (words.empty())
                words = windowsMessage(error.value(), nullptr);
        }
        if (words.empty())
            words = fromUtf8(error.message());
        return describeError(words, error);
    }
#endif

    std::wstring errorDescription(const std::error_code& error)
    {
#ifdef _WIN32
        return errorDescription(error, nullptr);
#else
        if (!error)
            return {};
        return describeError(fromUtf8(error.message()), error);
#endif
    }

    std::wstring operationError(const std::wstring_view operation, const std::error_code& error)
    {
        if (!error)
            return std::wstring{ operation };
        return std::format(L"{} {}", operation, errorDescription(error));
    }

    std::vector<std::wstring> splitLines(const std::wstring_view text, const LineBreaks breaks)
    {
        std::vector<std::wstring> lines;
        const LineBreaks mode = breaks == LineBreaks::CrLfOrLf ? LineBreaks::StripFinalCr : breaks;
        forEachLine(text, [&](std::wstring_view line, std::wstring_view) {
            lines.emplace_back(line);
        }, FinalEmptyLine::Keep, mode);
        return lines;
    }

    std::wstring withCrLf(const std::wstring_view text, const LineBreaks breaks)
    {
        std::wstring result;
        result.reserve(text.size());
        forEachLine(text, [&](const std::wstring_view line, const std::wstring_view separator) {
            result.append(line);
            if (!separator.empty())
                result.append(L"\r\n");
        }, FinalEmptyLine::Omit, breaks);
        return result;
    }

    void skipWhitespace(std::wstring_view& text)
    {
        while (!text.empty() && std::iswspace(text.front()))
            text.remove_prefix(1);
    }

    std::size_t countLeadingBlanks(const std::wstring_view line)
    {
        std::size_t count = 0;
        while (count < line.size() && isHorizontalBlank(line[count]))
            ++count;
        return count;
    }

    bool isBlankLine(const std::wstring_view line)
    {
        return countLeadingBlanks(line) == line.size();
    }

    bool hasForbiddenFilenameCharacter(const std::wstring_view name)
    {
        return name.find_first_of(L"\\/:*?\"<>|") != name.npos;
    }

    bool hasControlCharacter(const std::wstring_view text)
    {
        return std::ranges::any_of(text, [](const wchar_t character) {
            return character < L' ';
        });
    }

    std::wstring portableFilenameError(const std::wstring_view name)
    {
        if (name.empty())
        {
            return L"The name is empty.";
        }
        if (name == L"." || name == L"..")
        {
            return L"Choose a name other than . or ..";
        }
        if (hasForbiddenFilenameCharacter(name))
        {
            return L"A name cannot contain any of / \\ : * ? \" < > |.";
        }
        if (hasControlCharacter(name))
        {
            return L"A name cannot contain a tab or another control character.";
        }
        if (name.back() == L'.' || name.back() == L' ')
        {
            return L"A name cannot end in a dot or a space.";
        }
        const std::wstring_view stem = rightTrimmedView(name.substr(0, name.find(L'.')), L" ");
        if (std::ranges::any_of(k_deviceNames, [stem](const std::wstring_view device) {
            return equalIgnoringCase(stem, device);
        }))
        {
            return std::format(L"Windows reserves the name {} for a device.", stem);
        }
        return {};
    }

    void uppercaseFirst(std::wstring& text)
    {
        if (!text.empty())
            text.front() = static_cast<wchar_t>(std::towupper(text.front()));
    }

    void lowercaseFirst(std::wstring& text)
    {
        if (!text.empty())
            text.front() = lowerUnit(text.front());
    }

    std::wstring capitalized(const std::wstring_view words)
    {
        std::wstring result{ words };
        uppercaseFirst(result);
        return result;
    }

    std::wstring_view leftTrimmedView(const std::wstring_view text, const std::wstring_view blanks)
    {
        const std::size_t first = text.find_first_not_of(blanks);
        return first == text.npos ? std::wstring_view{} : text.substr(first);
    }

    std::wstring_view rightTrimmedView(const std::wstring_view text, const std::wstring_view blanks)
    {
        const std::size_t last = text.find_last_not_of(blanks);
        return last == text.npos ? std::wstring_view{} : text.substr(0, last + 1);
    }

    std::wstring_view trimmedView(const std::wstring_view text, const std::wstring_view blanks)
    {
        return rightTrimmedView(leftTrimmedView(text, blanks), blanks);
    }

    std::error_code readFileBytes(const std::filesystem::path& path, std::string& bytes)
    {
        clearFileError();
#ifdef _WIN32
        std::FILE* opened = ::_wfopen(path.c_str(), L"rb");
#else
        std::FILE* opened = std::fopen(path.c_str(), "rb");
#endif
        if (!opened)
            return fileError();
        const std::unique_ptr<std::FILE, decltype(&std::fclose)> file{ opened, &std::fclose };
        std::string result;
        std::array<char, 8192> buffer{};
        for (;;)
        {
            clearFileError();
            const std::size_t count = std::fread(buffer.data(), 1, buffer.size(), file.get());
            if (std::ferror(file.get()))
                return fileError();
            result.append(buffer.data(), count);
            if (count < buffer.size())
                break;
        }
        bytes = std::move(result);
        return {};
    }

    std::error_code readUtf8File(const std::filesystem::path& path, Utf8File& file)
    {
        std::string bytes;
        if (const std::error_code error = readFileBytes(path, bytes))
            return error;

        const auto [body, marked] = utf8Bytes(bytes);
        bool valid = false;
        file.text = fromUtf8(body, valid);
        file.hasBom = marked;
        file.invalidBytes.clear();
        if (!valid)
            file.invalidBytes = body;
        return {};
    }

    std::error_code writeFileBytes(const std::filesystem::path& path, const std::string_view bytes,
        const std::ios::openmode mode)
    {
        try
        {
            writeFileBytesOrThrow(path, bytes, mode);
            return {};
        }
        catch (const std::ios_base::failure& failure)
        {
            return failure.code();
        }
    }

    void writeFileBytesOrThrow(const std::filesystem::path& path, const std::string_view bytes,
        const std::ios::openmode mode)
    {
        clearFileError();
        std::ofstream file{ path, mode | std::ios::trunc };
        if (!file)
            throw std::ios_base::failure("Could not open the file for writing", fileError());
        clearFileError();
        file.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        if (!file)
            throw std::ios_base::failure("Could not write the file", fileError());
        clearFileError();
        file.close();
        if (!file)
            throw std::ios_base::failure("Could not finish writing the file", fileError());
    }

    bool replaceFile(const std::filesystem::path& destination,
        const std::filesystem::path& temporary,
        const std::function<bool(const std::filesystem::path&)>& write)
    {
        std::error_code lookup;
        if (destination.lexically_normal() == temporary.lexically_normal()
            || std::filesystem::equivalent(destination, temporary, lookup))
            throw std::invalid_argument{ "The temporary file must have a separate name." };

        const auto discard = [&temporary] {
            std::error_code error;
            if (std::filesystem::is_regular_file(std::filesystem::symlink_status(temporary, error)))
                std::filesystem::remove(temporary, error);
        };
        try
        {
            if (!write(temporary))
            {
                discard();
                return false;
            }
            std::filesystem::rename(temporary, destination);
            return true;
        }
        catch (...)
        {
            discard();
            throw;
        }
    }

    void writeZerosIntoBinaryStream(std::ofstream& outFile, std::size_t count)
    {
        if (!(count && outFile.is_open()))
            return;
        static std::vector<char> buffer;
        if (count > buffer.size())
            buffer.resize(count, 0x00);
        outFile.write(buffer.data(), count);
    }
    void writeString(std::wostream& stream, std::wstring_view value)
    {
        stream.write(value.data(), value.size());
    }
    void writeString(std::wostream& stream, wchar_t value)
    {
        stream.write(&value, 1);
    }
    void writeIndent(std::wostream& stream, wchar_t indentChar, std::size_t level)
    {
        std::size_t i = level;
        while (i)
        {
            stream.write(&indentChar, 1);
            --i;
        }
    }
    void setFlag(FlagByte& flags, const FlagByte flag, const bool value)
    {
        if (value)
            flags |= flag;
        else
            flags &= ~flag;
    }

    std::wstring floatToStr(float val)
    {
        std::array<char, 64> buffer;
        auto [ptr, ec] = std::to_chars(buffer.data(), buffer.data() + buffer.size(), val);
        if (ec == std::errc())
            return std::wstring(buffer.data(), ptr);
        return L"";
    }
    void trimLeft(std::wstring& s)
    {
        std::wstring_view view = s;
        trimLeft(view);
        s.erase(0, s.size() - view.size());
    }
    void trimLeft(std::wstring_view& s)
    {
        std::size_t l = s.size();
        std::size_t i = 0;
        while (i < l && static_cast<std::wint_t>(std::iswblank(s[i])))
            ++i;
        s = s.substr(i, l - i);
    }
    void trimRight(std::wstring& s)
    {
        std::wstring_view view = s;
        trimRight(view);
        s.resize(view.size());
    }
    void trimRight(std::wstring_view& s)
    {
        if (s.empty())
            return;
        std::size_t l = s.size();
        std::size_t i = l;
        while (i && static_cast<std::wint_t>(std::iswblank(s[i - 1])))
            --i;
        if (i < l)
            s = s.substr(0, i);
    }
    void trim(std::wstring& s)
    {
        trimLeft(s);
        trimRight(s);
    }
    void trim(std::wstring_view& s)
    {
        trimLeft(s);
        trimRight(s);
    }

    std::wstring trimAndCollapseWhitespace(const std::wstring_view text,
        const std::wstring_view blanks)
    {
        std::wstring result;
        bool blank = false;
        for (const wchar_t current : text)
        {
            if (blanks.find(current) != std::wstring_view::npos)
            {
                blank = true;
                continue;
            }
            if (blank && !result.empty())
                result += L' ';
            blank = false;
            result += current;
        }
        return result;
    }

    namespace
    {
        [[nodiscard]] const std::ctype<wchar_t>& userCharacterFacet()
        {
            try
            {
#ifdef _WIN32
                // A full locale links unused facets from the static MSVC runtime.
                class WideCharacterFacet final : public std::ctype_byname<wchar_t>
                {
                public:
                    using std::ctype_byname<wchar_t>::ctype_byname;
                };
                static const WideCharacterFacet characters{ "" };
                return characters;
#else
                static const std::locale locale{ "" };
                return std::use_facet<std::ctype<wchar_t>>(locale);
#endif
            }
            catch (const std::runtime_error&)
            {
                return std::use_facet<std::ctype<wchar_t>>(std::locale::classic());
            }
        }
    }

    void foldCase(std::wstring& text)
    {
        static const std::ctype<wchar_t>& characters = userCharacterFacet();
        characters.tolower(text.data(), text.data() + text.size());
    }

    wchar_t lowerUnit(const wchar_t value)
    {
        return static_cast<wchar_t>(std::towlower(value));
    }

    std::wstring lowered(const std::wstring_view text)
    {
        std::wstring result{ text };
        std::ranges::transform(result, result.begin(), lowerUnit);
        return result;
    }

    bool equalIgnoringCase(const std::wstring_view left, const std::wstring_view right)
    {
        return std::ranges::equal(left, right, std::ranges::equal_to{}, lowerUnit, lowerUnit);
    }

    bool lessIgnoringCase(const std::wstring_view left, const std::wstring_view right)
    {
        return std::ranges::lexicographical_compare(left, right, std::ranges::less{},
            lowerUnit, lowerUnit);
    }

    bool startsWithIgnoringCase(const std::wstring_view name, const std::wstring_view typed)
    {
        return equalIgnoringCase(name.substr(0, typed.size()), typed);
    }

    bool endsWithIgnoringCase(const std::wstring_view text, const std::wstring_view suffix)
    {
        return text.size() >= suffix.size()
            && equalIgnoringCase(text.substr(text.size() - suffix.size()), suffix);
    }

    std::wstring formatUtcTimestamp(const std::chrono::sys_seconds moment)
    {
        const std::chrono::sys_days day = std::chrono::floor<std::chrono::days>(moment);
        const std::chrono::year_month_day date{ day };
        const std::chrono::hh_mm_ss<std::chrono::seconds> time{ moment - day };
        return std::format(L"{:04}-{:02}-{:02}T{:02}:{:02}:{:02}Z",
            static_cast<int>(date.year()),
            static_cast<unsigned>(date.month()),
            static_cast<unsigned>(date.day()),
            time.hours().count(),
            time.minutes().count(),
            time.seconds().count());
    }

    std::optional<std::chrono::sys_seconds> parseUtcTimestamp(const std::wstring_view spelling)
    {
        constexpr std::wstring_view k_shape = L"0000-00-00T00:00:00Z";
        if (spelling.size() != k_shape.size())
            return std::nullopt;
        for (std::size_t i = 0; i < k_shape.size(); ++i)
        {
            const bool digit = asciiDigit(spelling[i]);
            const bool fits = k_shape[i] == L'0' ? digit : spelling[i] == k_shape[i];
            if (!fits)
                return std::nullopt;
        }
        const auto number = [spelling](const std::size_t start, const std::size_t length) {
            return parseNumber<unsigned>(spelling.substr(start, length)).value();
        };
        const std::chrono::year_month_day date{
            std::chrono::year{ static_cast<int>(number(0, 4)) },
            std::chrono::month{ number(5, 2) },
            std::chrono::day{ number(8, 2) }
        };
        const unsigned hours = number(11, 2);
        const unsigned minutes = number(14, 2);
        const unsigned seconds = number(17, 2);
        if (!date.ok() || hours > 23u || minutes > 59u || seconds > 59u)
            return std::nullopt;
        return std::chrono::sys_days{ date }
            + std::chrono::hours{ hours }
            + std::chrono::minutes{ minutes }
            + std::chrono::seconds{ seconds };
    }

    // A count of a unit, plural where it is not one, and how long ago.
    static std::wstring formatUnitsAgo(const std::int64_t count, const std::wstring_view unit)
    {
        std::wstring spelling = std::format(L"{} {}", count, unit);
        if (count != 1)
            spelling += L's';
        spelling += L" ago";
        return spelling;
    }

    // A moment ahead of now - the clock was set back since - reads as just now.
    std::wstring formatTimeAgo(const std::chrono::sys_seconds moment,
        const std::chrono::sys_seconds now)
    {
        const std::chrono::minutes minutes =
            std::chrono::floor<std::chrono::minutes>(now - moment);
        if (minutes < std::chrono::minutes{ 1 })
            return L"just now";
        if (minutes < std::chrono::hours{ 1 })
            return formatUnitsAgo(minutes.count(), L"minute");
        const std::chrono::hours hours = std::chrono::floor<std::chrono::hours>(minutes);
        if (hours < std::chrono::days{ 1 })
            return formatUnitsAgo(hours.count(), L"hour");
        return formatUnitsAgo(std::chrono::floor<std::chrono::days>(hours).count(), L"day");
    }

    //-------------------------------------------------------------------------
    // UTF-8

    static constexpr char32_t k_replacement = 0xFFFD;

    [[nodiscard]] static bool isUnicodeScalar(const char32_t value)
    {
        return value <= 0x10FFFF && !inRange(value, 0xD800u, 0xDFFFu);
    }

    static void appendUtf8(std::string& out, char32_t codePoint)
    {
        if (codePoint < 0x80)
        {
            out.push_back(static_cast<char>(codePoint));
        }
        else if (codePoint < 0x800)
        {
            out.push_back(static_cast<char>(0xC0 | (codePoint >> 6)));
            out.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
        }
        else if (codePoint < 0x10000)
        {
            out.push_back(static_cast<char>(0xE0 | (codePoint >> 12)));
            out.push_back(static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
        }
        else
        {
            out.push_back(static_cast<char>(0xF0 | (codePoint >> 18)));
            out.push_back(static_cast<char>(0x80 | ((codePoint >> 12) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
        }
    }

    // A code point above the basic plane needs a surrogate pair where wchar_t is 16 bits and
    // fits a single unit where it is 32.
    void appendCodePoint(std::wstring& out, char32_t codePoint)
    {
        if (!isUnicodeScalar(codePoint))
        {
            codePoint = k_replacement;
        }
        if constexpr (sizeof(wchar_t) == 2)
        {
            if (codePoint >= 0x10000)
            {
                codePoint -= 0x10000;
                out.push_back(static_cast<wchar_t>(0xD800 + (codePoint >> 10)));
                out.push_back(static_cast<wchar_t>(0xDC00 + (codePoint & 0x3FF)));
                return;
            }
        }
        out.push_back(static_cast<wchar_t>(codePoint));
    }

    // wchar_t is signed where it is an int, so a unit is widened through its unsigned form.
    // Sign extension would otherwise carry a unit past 0x10FFFF and every one of them would
    // read as malformed.
    static char32_t unitAt(std::wstring_view text, std::size_t i)
    {
        return static_cast<char32_t>(static_cast<std::make_unsigned_t<wchar_t>>(text[i]));
    }

    WideCharacter readUtf16Character(const char16_t first, const char16_t second)
    {
        if (isHighSurrogate(first) && inRange(second, 0xDC00, 0xDFFF))
            return { 0x10000u + ((first - 0xD800u) << 10) + (second - 0xDC00u), 2 };
        return { isUnicodeScalar(first) ? static_cast<char32_t>(first) : k_replacement, 1 };
    }

    WideCharacter readWideCharacter(const std::wstring_view text)
    {
        if (text.empty())
            return {};
        const char32_t first = unitAt(text, 0);
        if constexpr (sizeof(wchar_t) == 2)
        {
            const char16_t second = text.size() > 1 ? static_cast<char16_t>(unitAt(text, 1)) : 0;
            return readUtf16Character(static_cast<char16_t>(first), second);
        }
        else
            return { isUnicodeScalar(first) ? first : k_replacement, 1 };
    }

    Utf8Character readUtf8Character(const std::string_view bytes)
    {
        if (bytes.empty())
        {
            return {};
        }
        const unsigned char lead = static_cast<unsigned char>(bytes.front());
        if (lead < 0x80)
        {
            return { lead, 1 };
        }

        char32_t codePoint{};
        char32_t minimum{};
        std::size_t length{};
        if ((lead & 0xE0) == 0xC0)
        {
            codePoint = lead & 0x1Fu;
            minimum = 0x80;
            length = 2;
        }
        else if ((lead & 0xF0) == 0xE0)
        {
            codePoint = lead & 0x0Fu;
            minimum = 0x800;
            length = 3;
        }
        else if ((lead & 0xF8) == 0xF0)
        {
            codePoint = lead & 0x07u;
            minimum = 0x10000;
            length = 4;
        }
        else
        {
            return { std::nullopt, 1 };
        }

        // The byte that interrupts a sequence starts the next character.
        for (std::size_t i = 1; i < length; ++i)
        {
            if (i == bytes.size())
            {
                return { std::nullopt, i };
            }
            const unsigned char next = static_cast<unsigned char>(bytes[i]);
            if ((next & 0xC0) != 0x80)
            {
                return { std::nullopt, i };
            }
            codePoint = (codePoint << 6) | (next & 0x3Fu);
        }
        if (codePoint < minimum || !isUnicodeScalar(codePoint))
        {
            return { std::nullopt, length };
        }
        return { codePoint, length };
    }

    bool isValidUtf8(std::string_view bytes)
    {
        while (!bytes.empty())
        {
            const Utf8Character character = readUtf8Character(bytes);
            if (!character.codePoint)
            {
                return false;
            }
            bytes.remove_prefix(character.length);
        }
        return true;
    }

    std::string toUtf8(std::wstring_view text)
    {
        std::string result;
        result.reserve(text.size());
        while (!text.empty())
        {
            const WideCharacter character = readWideCharacter(text);
            appendUtf8(result, character.codePoint);
            text.remove_prefix(character.length);
        }
        return result;
    }

    std::wstring fromUtf8(const std::string_view bytes)
    {
        bool valid{};
        return fromUtf8(bytes, valid);
    }

    std::wstring fromUtf8(std::string_view bytes, bool& valid)
    {
        valid = true;
        std::wstring result{};
        result.reserve(bytes.size());
        while (!bytes.empty())
        {
            const Utf8Character character = readUtf8Character(bytes);
            valid = valid && character.codePoint.has_value();
            appendCodePoint(result, character.codePoint.value_or(k_replacement));
            bytes.remove_prefix(character.length);
        }
        return result;
    }

    ScopedPushPop<int> limitSpreadOverCores(const int threads)
    {
        return { g_threadLimit, std::clamp(threads, 1, g_threadLimit) };
    }

    // The calling thread takes indices as well, so a count of 1 runs on it alone.
    void spreadOverCores(const int count, const std::function<void(int)>& job)
    {
        std::atomic<int> nextIndex{ 0 };
        const auto work = [&]() {
            for (int index = nextIndex++; index < count; index = nextIndex++)
                job(index);
        };
        const int cores = static_cast<int>(std::thread::hardware_concurrency());
        const int helperCount = std::min({ count, cores, g_threadLimit }) - 1;
        std::vector<std::future<void>> helpers;
        for (int helper = 0; helper < helperCount; ++helper)
            helpers.push_back(std::async(std::launch::async, work));
        work();
        for (std::future<void>& helper : helpers)
            helper.get();
    }

    void detail::WideOutput::clear()
    {
        m_text.clear();
        stream.clear();
    }

    // On Windows U+FFFF has the same value as wide EOF. Append each string by count so a
    // character at a buffer boundary never passes through overflow as an EOF marker.
    std::streamsize detail::WideOutput::xsputn(const wchar_t* data, const std::streamsize count)
    {
        if (count > 0)
            m_text.append(data, static_cast<std::size_t>(count));
        return count;
    }

    std::wstreambuf::int_type detail::WideOutput::overflow(const int_type value)
    {
        if (!traits_type::eq_int_type(value, traits_type::eof()))
            m_text.push_back(traits_type::to_char_type(value));
        return traits_type::not_eof(value);
    }
}
