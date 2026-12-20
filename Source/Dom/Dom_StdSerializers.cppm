export module ClaFi.Core.Dom_StdSerializers;

import ClaFi.Core.DomEngine;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

// 1. Export concepts and non-specialization interface items
export namespace ClaFi::Dom
{
    template <typename T>
    concept IsStringLike = std::is_convertible_v<std::decay_t<T>, std::wstring_view> &&
        !std::is_same_v<std::decay_t<T>, std::wstring>;

    template <typename T>
    concept IsSerializableEnum = std::is_enum_v<T> && requires(T t)
    {
        { enumNames(t) };
    };
}

// 2. Define specializations in a non-exported block (they inherit export from the primary template)
namespace ClaFi::Dom
{
    // Specialization for std::wstring must be declared first to serve as a valid base class
    template <>
    struct ScalarSerializer<std::wstring>
    {
        [[nodiscard]] static std::wstring toWString(const std::wstring& v);
        [[nodiscard]] static std::wstring toWString(std::wstring&& v);
        static void fromWString(std::wstring_view str, std::wstring& val);
    };

    // Specialization for string-like types inherits from std::wstring
    template <IsStringLike T>
    struct ScalarSerializer<T> : ScalarSerializer<std::wstring>
    {
        using StorageType = std::wstring;
    };

    // Specialization for bool
    template <>
    struct ScalarSerializer<bool>
    {
        [[nodiscard]] static std::wstring toWString(const bool& v);
        [[nodiscard]] static std::optional<bool> parse(std::wstring_view str);
        static void fromWString(std::wstring_view str, bool& val);
    };

    template<typename T>
    concept SerializedNumber = std::same_as<T, int> || std::same_as<T, std::size_t> ||
        std::same_as<T, float> || std::same_as<T, double>;

    template<SerializedNumber T>
    struct ScalarSerializer<T>
    {
        [[nodiscard]] static std::wstring toWString(const T& value)
        {
            return std::format(L"{}", value);
        }

        template<typename Destination>
            requires (std::same_as<Destination, T> || std::same_as<Destination, std::optional<T>>)
        static void fromWString(std::wstring_view text, Destination& value)
        {
            if (const std::optional<T> parsed = parseNumber<T>(text))
                value = *parsed;
        }
    };

    // Specialization for an optional scalar: the value as its own serializer writes it, and
    // nothing where there is none.
    template <typename T>
        requires IsScalarValue<T>
    struct ScalarSerializer<std::optional<T>>
    {
        [[nodiscard]] static std::wstring toWString(const std::optional<T>& val)
        {
            if (!val)
                return {};
            return ScalarSerializer<T>::toWString(*val);
        }

        static void fromWString(std::wstring_view str, std::optional<T>& val)
        {
            if (str.empty())
            {
                val = std::nullopt;
                return;
            }
            if constexpr (SerializedNumber<T>)
                ScalarSerializer<T>::fromWString(str, val);
            else if constexpr (requires { { ScalarSerializer<T>::parse(str) } -> std::same_as<std::optional<T>>; })
            {
                if (const auto parsed = ScalarSerializer<T>::parse(str))
                    val = *parsed;
            }
            else
            {
                T value{};
                ScalarSerializer<T>::fromWString(str, value);
                val = value;
            }
        }
    };

    // Specialization for Enums
    template <IsSerializableEnum T>
    struct ScalarSerializer<T>
    {
        [[nodiscard]] static std::wstring toWString(const T& val)
        {
            return std::wstring{ enumName(val) };
        }

        [[nodiscard]] static std::optional<T> parse(const std::wstring_view str)
        {
            return enumValue<T>(str);
        }

        static void fromWString(const std::wstring_view str, T& val)
        {
            if (const auto parsed = parse(str))
                val = *parsed;
        }

        [[nodiscard]] static constexpr bool verifyCount()
        {
            using Name = std::ranges::range_value_t<decltype(enumNames(T{}))>;
            if constexpr (requires { T::Count; } && !std::same_as<Name, EnumSpelling<T>>)
                return enumNames(T{}).size() == static_cast<std::size_t>(T::Count);
            return true;
        }

        static_assert(verifyCount(), "Enum name count mismatch!");
    };
}

// =========================================================================
// **Implementations**
// =========================================================================

namespace ClaFi::Dom
{
    std::wstring ScalarSerializer<std::wstring>::toWString(const std::wstring& v)
    {
        return v;
    }

    std::wstring ScalarSerializer<std::wstring>::toWString(std::wstring&& v)
    {
        return std::move(v);
    }

    void ScalarSerializer<std::wstring>::fromWString(std::wstring_view str, std::wstring& val)
    {
        val = std::wstring{ str };
    }

    std::wstring ScalarSerializer<bool>::toWString(const bool& v)
    {
        return v ? L"true" : L"false";
    }

    std::optional<bool> ScalarSerializer<bool>::parse(const std::wstring_view str)
    {
        if (str == L"true" || str == L"1" || str == L"yes")
            return true;
        if (str == L"false" || str == L"0" || str == L"no")
            return false;
        return std::nullopt;
    }

    void ScalarSerializer<bool>::fromWString(const std::wstring_view str, bool& val)
    {
        if (const auto parsed = parse(str))
            val = *parsed;
    }
}
