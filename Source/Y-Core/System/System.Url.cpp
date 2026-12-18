module ClaFi.Core.System.Url;

import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi
{
    namespace
    {
        [[nodiscard]] bool validScheme(const std::wstring_view scheme)
        {
            if (scheme.empty() || !asciiLetter(scheme.front()))
                return false;
            return std::ranges::all_of(scheme.substr(1), [](const wchar_t character) {
                return asciiLetter(character) || asciiDigit(character)
                    || character == L'+' || character == L'-' || character == L'.';
            });
        }

        template<typename Char>
        [[nodiscard]] int percentByte(const std::basic_string_view<Char> text)
        {
            if (text.size() < 3 || text.front() != '%')
                return -1;
            const int high = hexDigit(text[1]);
            const int low = hexDigit(text[2]);
            return high < 0 || low < 0 ? -1 : high * 16 + low;
        }

        [[nodiscard]] bool validSpelling(const std::wstring_view spelling)
        {
            for (std::size_t index = 0; index < spelling.size(); ++index)
            {
                const wchar_t character = spelling[index];
                if (character <= L' ' || character == L'\x7f')
                    return false;
                if (character != L'%')
                    continue;
                if (percentByte(spelling.substr(index)) < 0)
                {
                    return false;
                }
                index += 2;
            }
            return true;
        }

        [[nodiscard]] std::wstring decoded(const std::wstring_view spelling)
        {
            if (spelling.find(L'%') == spelling.npos)
                return std::wstring{ spelling };

            std::wstring result;
            result.reserve(spelling.size());
            std::string bytes;
            for (std::size_t index = 0; index < spelling.size();)
            {
                if (spelling[index] != L'%')
                {
                    result.push_back(spelling[index]);
                    ++index;
                    continue;
                }
                bytes.clear();
                do
                {
                    bytes.push_back(static_cast<char>(percentByte(spelling.substr(index))));
                    index += 3;
                } while (index < spelling.size() && spelling[index] == L'%');
                result += fromUtf8(bytes);
            }
            return result;
        }

        void appendEncoded(std::wstring& spelling, const std::wstring_view text,
            const bool path = false, const bool escapeDots = false)
        {
            constexpr std::wstring_view k_hex = L"0123456789ABCDEF";
            constexpr std::string_view k_pathPunctuation = "/!$&'()*+,;=@";
            for (const unsigned char byte : toUtf8(text))
            {
                const bool unreserved = asciiLetter(byte) || asciiDigit(byte)
                    || byte == '-' || (byte == '.' && !escapeDots) || byte == '_' || byte == '~';
                if (unreserved || (path && k_pathPunctuation.find(byte) != k_pathPunctuation.npos))
                {
                    spelling.push_back(byte);
                }
                else
                {
                    spelling.push_back(L'%');
                    spelling.push_back(k_hex[byte >> 4]);
                    spelling.push_back(k_hex[byte & 0x0F]);
                }
            }
        }
    }

    Url::Url(const std::wstring_view path, const std::wstring_view fragment)
        :
        Url{ Build({}, path, fragment) }
    {
    }

    std::optional<Url> Url::Parse(const std::wstring_view spelling)
    {
        if (!validSpelling(spelling))
            return std::nullopt;

        Url url;
        url.m_spelling = spelling;
        std::wstring_view rest = spelling;
        const std::wstring_view scheme = schemeOf(rest);
        if (!scheme.empty())
        {
            std::ranges::transform(scheme, std::back_inserter(url.m_scheme), lowerAscii<wchar_t>);
            rest.remove_prefix(scheme.size() + 1);
        }
        else if (rest.substr(0, rest.find_first_of(L"/?#")).find(L':') != rest.npos)
        {
            return std::nullopt;
        }

        const std::size_t fragmentMark = rest.find(L'#');
        if (fragmentMark != rest.npos)
        {
            url.m_fragment = decoded(rest.substr(fragmentMark + 1));
            rest = rest.substr(0, fragmentMark);
        }

        const std::size_t queryMark = rest.find(L'?');
        if (queryMark != rest.npos)
        {
            std::wstring_view query = rest.substr(queryMark + 1);
            for (;;)
            {
                const std::size_t separator = query.find(L'&');
                const std::wstring_view parameter = query.substr(0, separator);
                const std::size_t equals = parameter.find(L'=');
                url.m_query.push_back({ .name = decoded(parameter.substr(0, equals)) });
                if (equals != parameter.npos)
                    url.m_query.back().value = decoded(parameter.substr(equals + 1));
                if (separator == query.npos)
                    break;
                query.remove_prefix(separator + 1);
            }
            rest = rest.substr(0, queryMark);
        }

        if (rest.starts_with(L"//"))
        {
            rest.remove_prefix(2);
            const std::size_t authorityEnd = rest.find(L'/');
            url.m_authority.emplace(rest.substr(0, authorityEnd));
            rest.remove_prefix(authorityEnd == rest.npos ? rest.size() : authorityEnd);
        }
        url.m_path = decoded(rest);
        return url;
    }

    Url Url::Build(const std::wstring_view scheme, const std::wstring_view path,
        const std::wstring_view fragment, const QueryParameters& query,
        const std::optional<std::wstring_view> authority)
    {
        if (!scheme.empty() && !validScheme(scheme))
            noReach("Invalid URL scheme");
        if (authority && (!validSpelling(*authority)
            || authority->find_first_of(L"/?#") != authority->npos
            || (!path.empty() && !path.starts_with(L'/'))))
        {
            noReach("Invalid URL authority or path");
        }

        Url url;
        std::ranges::transform(scheme, std::back_inserter(url.m_scheme), lowerAscii<wchar_t>);
        std::wstring& spelling = url.m_spelling;
        if (!url.m_scheme.empty())
            spelling.append(url.m_scheme).push_back(L':');
        if (authority)
        {
            url.m_authority.emplace(*authority);
            spelling.append(L"//").append(*authority);
        }

        url.m_path = path;
        if (!authority && path.starts_with(L"//"))
        {
            spelling += L"/%2F";
            appendEncoded(spelling, path.substr(2), true);
        }
        else
        {
            appendEncoded(spelling, path, true);
        }

        url.m_query = query;
        wchar_t separator = L'?';
        for (const UrlParameter& parameter : query)
        {
            spelling.push_back(separator);
            separator = L'&';
            appendEncoded(spelling, parameter.name);
            if (parameter.value)
            {
                spelling.push_back(L'=');
                appendEncoded(spelling, *parameter.value);
            }
        }
        url.m_fragment = fragment;
        if (!fragment.empty())
        {
            spelling.push_back(L'#');
            appendEncoded(spelling, fragment);
        }
        return url;
    }

    std::wstring_view Url::schemeOf(const std::wstring_view spelling)
    {
        const std::size_t colon = spelling.find(L':');
        if (colon == spelling.npos)
            return {};
        const std::wstring_view scheme = spelling.substr(0, colon);
        return validScheme(scheme) ? scheme : std::wstring_view{};
    }

    std::wstring Url::encodeSegment(const std::wstring_view text, const SegmentEncoding encoding)
    {
        std::wstring result;
        if (encoding != SegmentEncoding::SeparatorsOnly)
        {
            appendEncoded(result, text, false, encoding == SegmentEncoding::Utf8EscapeDots);
            return result;
        }
        for (const wchar_t character : text)
        {
            if (character == L'%')
                result += L"%25";
            else if (character == L'/')
                result += L"%2F";
            else
                result += character;
        }
        return result;
    }

    std::optional<std::wstring> Url::decodeSegment(const std::wstring_view spelling,
        const SegmentEncoding encoding)
    {
        if (encoding != SegmentEncoding::SeparatorsOnly)
        {
            if (!validSpelling(spelling))
                return std::nullopt;
            return decoded(spelling);
        }
        std::wstring result;
        for (std::size_t i = 0; i < spelling.size(); ++i)
        {
            const int byte = percentByte(spelling.substr(i));
            if (byte == '/' || byte == '%')
            {
                result += static_cast<wchar_t>(byte);
                i += 2;
            }
            else
                result += spelling[i];
        }
        return result;
    }

    std::string Url::decodePathBytes(const std::string_view spelling)
    {
        std::string result;
        result.reserve(spelling.size());
        for (std::size_t i = 0; i < spelling.size(); ++i)
        {
            const int byte = percentByte(spelling.substr(i));
            if (byte < 0)
                result += spelling[i];
            else
            {
                result += static_cast<char>(byte);
                i += 2;
            }
        }
        return result;
    }
}
