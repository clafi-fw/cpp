export module ClaFi.Core.System.Csv;

import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi
{
    export class CsvBuilder
    {
    public:
        CsvBuilder() = default;
        void Reset();
        [[nodiscard]] std::wstring str() const { return m_output.text(); }
        template <typename T>
        CsvBuilder& operator<<(const T& value)
        {
            if (!m_empty)
                m_output.stream << L",";
            if constexpr (std::same_as<T, wchar_t>)
                m_output.stream.write(&value, 1);
            else
                m_output.stream << value;
            m_empty = false;
            return *this;
        }
    private:
        detail::WideOutput m_output{};
        bool m_empty{ true };
    };

    export class CsvParser
    {
    public:
        template<typename T>
        [[nodiscard]] static std::vector<T> parse(std::wstring_view text);
    private:
        template<typename T>
        [[nodiscard]] static std::optional<T> number(std::wstring_view field);
    };

    template<typename T>
    std::vector<T> CsvParser::parse(std::wstring_view text)
    {
        std::vector<T> results;
        while (!text.empty())
        {
            const std::size_t comma = text.find(L',');
            const std::wstring_view field = text.substr(0, comma);
            if constexpr (std::same_as<T, std::wstring>)
                results.emplace_back(field);
            else
            {
                static_assert(std::is_arithmetic_v<T>);
                if (const std::optional<T> value = number<T>(field))
                    results.push_back(*value);
                else
                    std::wcerr << L"Invalid CSV number '" << field << L"'.\n";
            }
            if (comma == text.npos)
                break;
            text.remove_prefix(comma + 1);
        }
        return results;
    }

    template<typename T>
    std::optional<T> CsvParser::number(std::wstring_view field)
    {
        trim(field);
        if constexpr (std::same_as<T, bool>)
        {
            if (field == L"0")
                return false;
            if (field == L"1")
                return true;
            return std::nullopt;
        }
        else if constexpr (std::integral<T>)
        {
            // from_chars takes the ordinary integer type of the character's width.
            using Integer = std::conditional_t<std::is_signed_v<T>,
                std::make_signed_t<T>, std::make_unsigned_t<T>>;
            return parseNumber<Integer>(field, NumberFormat::PointOrComma);
        }
        else
            return parseNumber<T>(field, NumberFormat::PointOrComma);
    }

    void CsvBuilder::Reset()
    {
        m_output.clear();
        m_empty = true;
    }
}
