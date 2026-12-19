export module ClaFi.Core.AppTheme_EnumSet;

import ClaFi.StdLib;

namespace ClaFi::detail
{
    export template<typename Enum>
    class EnumSet
    {
    public:
        [[nodiscard]] constexpr bool empty() const { return m_bits == 0; }
        [[nodiscard]] constexpr bool has(Enum value) const { return (m_bits & bit(value)) != 0; }
        constexpr void add(Enum value) { m_bits |= bit(value); }
        constexpr void remove(Enum value) { m_bits &= ~bit(value); }
        [[nodiscard]] constexpr std::size_t count() const
        {
            return static_cast<std::size_t>(std::popcount(m_bits));
        }
        constexpr void addAll()
        {
            m_bits = static_cast<std::uint32_t>((1ull << static_cast<unsigned>(Enum::Count)) - 1);
        }
        bool operator==(const EnumSet&) const = default;
    private:
        [[nodiscard]] static constexpr std::uint32_t bit(Enum value)
        {
            return 1u << static_cast<unsigned>(value);
        }
    private:
        static_assert(static_cast<unsigned>(Enum::Count) <= std::numeric_limits<std::uint32_t>::digits);
        std::uint32_t m_bits{};
    };
}
