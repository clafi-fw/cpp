module ClaFi.Controls.ColorSpelling;

import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.InkWell;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    namespace
    {
        struct Channel
        {
            ColorByte Color::* value;
            Ink ink;
        };

        constexpr Channel k_red{ &Color::red, InkWell::redInk() };
        constexpr Channel k_green{ &Color::green, InkWell::greenInk() };
        constexpr Channel k_blue{ &Color::blue, InkWell::blueInk() };
        constexpr Channel k_alpha{ &Color::alpha, InkWell::textInk(InkGrade::Muted) };
        constexpr Channel k_rgb[]{ k_red, k_green, k_blue };
        constexpr Channel k_bgr[]{ k_blue, k_green, k_red };
        constexpr Channel k_rgba[]{ k_red, k_green, k_blue, k_alpha };
        constexpr Channel k_argb[]{ k_alpha, k_red, k_green, k_blue };
        constexpr Channel k_bgra[]{ k_blue, k_green, k_red, k_alpha };

        enum class Notation
        {
            Hex,
            Decimal
        };

        struct Format
        {
            std::wstring_view name;
            std::span<const Channel> channels;
            Notation notation{ Notation::Hex };
            std::wstring_view prefix{};
        };

        [[nodiscard]] Format formatOf(const ColorSpelling spelling)
        {
            switch (spelling)
            {
                case ColorSpelling::HexRgb:
                    return { L"RGB hex", k_rgb };
                case ColorSpelling::HexRgba:
                    return { L"RGBA hex", k_rgba };
                case ColorSpelling::HexArgb:
                    return { L"ARGB hex", k_argb };
                case ColorSpelling::HexBgr:
                    return { L"BGR hex", k_bgr };
                case ColorSpelling::HexBgra:
                    return { L"BGRA hex", k_bgra };
                case ColorSpelling::DecimalRgb:
                    return { L"RGB decimal", k_rgb, Notation::Decimal };
                case ColorSpelling::DecimalRgba:
                    return { L"RGBA decimal", k_rgba, Notation::Decimal };
                case ColorSpelling::CssHex:
                    return { L"CSS", k_rgb, Notation::Hex, L"#" };
                case ColorSpelling::CssHexRgba:
                    return { L"CSS with alpha", k_rgba, Notation::Hex, L"#" };
                case ColorSpelling::CppRgb:
                    return { L"C++ RGB", k_rgb, Notation::Hex, L"0x" };
                case ColorSpelling::CppArgb:
                    return { L"C++ ARGB", k_argb, Notation::Hex, L"0x" };
                case ColorSpelling::DelphiTColor:
                    return { L"Delphi TColor", k_bgr, Notation::Hex, L"$" };
                case ColorSpelling::DelphiTAlphaColor:
                    return { L"Delphi TAlphaColor", k_argb, Notation::Hex, L"$" };
            }
            noReach("unknown color spelling");
        }
    }

    std::wstring spell(const Color color, const ColorSpelling spelling)
    {
        Text text{};
        appendSpelling(text, color, spelling);
        return text.plainText();
    }

    std::wstring_view nameOf(const ColorSpelling spelling)
    {
        return formatOf(spelling).name;
    }

    void appendSpelling(Text& text, const Color color, const ColorSpelling spelling)
    {
        const Format format = formatOf(spelling);
        if (!format.prefix.empty())
        {
            text << ColoredText{ InkGrade::Muted, format.prefix };
        }
        bool first = true;
        for (const Channel& channel : format.channels)
        {
            const ColorByte value = color.*channel.value;
            if (format.notation == Notation::Decimal)
            {
                if (!first)
                {
                    text << L' ';
                }
                text << ColoredText{ channel.ink, std::to_wstring(value) };
            }
            else
            {
                text << ColoredText{ channel.ink, std::format(L"{:02X}", value) };
            }
            first = false;
        }
    }
}
