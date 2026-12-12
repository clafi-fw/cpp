module ClaFi.Controls.ColorSpelling;

import ClaFi.Controls.Menu;
import ClaFi.Controls.Base.ButtonBase;
import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.Foundation;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.InkWell;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    namespace
    {
        constexpr float k_readoutWidth = 176.0f;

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

    ColorSpellingPicker::ColorSpellingPicker(const CreateParams& params, const Color color,
        const ColorSpelling spelling, std::function<void(ColorSpelling)> onPick)
        :
        WithTextLayout<DropdownControlBase>{
            params,
            Elements::Button,
            NavigationReach::Yes,
            MouseFocus::Self,
            ClickTarget::Self,
            MinSize{ k_readoutWidth, 0.0f },
            MaxSize{ k_readoutWidth, k_maxFloat },
            Padding{ 6.0f, 1.0f },
            WordWrap::No,
            TextFormat{ L"Readout" },
            HorizontalTextAnchor::Left,
            VerticalTextAnchor::Center,
            TooltipText{ L"Choose the text format for Copy" }
        },
        m_color{ color },
        m_spelling{ spelling },
        m_onPick{ std::move(onPick) }
    {
        text() = colorReadoutText(m_color, m_spelling);
    }

    void ColorSpellingPicker::setReadout(const Color color, const ColorSpelling spelling)
    {
        if (m_color == color && m_spelling == spelling)
        {
            return;
        }
        m_color = color;
        m_spelling = spelling;
        text() = colorReadoutText(color, spelling);
        invalidate();
    }

    void ColorSpellingPicker::showDropdown(Control&)
    {
        const std::optional<ColorSpelling> picked = pickColorSpelling(*this, m_color, m_spelling);
        if (!picked || *picked == m_spelling)
        {
            return;
        }
        setReadout(m_color, *picked);
        if (m_onPick)
        {
            m_onPick(*picked);
        }
    }

    void ColorSpellingPicker::adjustPaint(AdjustPaintEvent& event)
    {
        WithTextLayout<DropdownControlBase>::adjustPaint(event);
        event.setColorRules(event.indices().button);
    }

    std::wstring spell(const Color color, const ColorSpelling spelling)
    {
        Text text{};
        appendSpelling(text, color, spelling);
        return text.plainText();
    }

    std::optional<Color> parseColor(std::wstring_view text, const ColorSpelling spelling)
    {
        constexpr std::wstring_view whitespace = L" \t\r\n";
        const std::size_t first = text.find_first_not_of(whitespace);
        if (first == std::wstring_view::npos)
        {
            return std::nullopt;
        }
        text = text.substr(first, text.find_last_not_of(whitespace) - first + 1);

        const Format format = formatOf(spelling);
        if (!text.starts_with(format.prefix))
        {
            return std::nullopt;
        }
        text.remove_prefix(format.prefix.size());
        const bool decimal = format.notation == Notation::Decimal;
        const unsigned base = decimal ? 10 : 16;
        Color color = { 0, 0, 0, 255 };
        for (const Channel& channel : format.channels)
        {
            const std::wstring_view digits = text.substr(0, decimal ? text.find_first_of(whitespace) : 2);
            if (digits.empty() || (!decimal && digits.size() != 2))
            {
                return std::nullopt;
            }
            unsigned value = 0;
            for (const wchar_t digit : digits)
            {
                constexpr std::wstring_view alphabet = L"0123456789abcdef";
                const std::size_t number = alphabet.find(static_cast<wchar_t>(std::towlower(digit)));
                if (number >= base)
                {
                    return std::nullopt;
                }
                value = value * base + static_cast<unsigned>(number);
                if (value > 255)
                {
                    return std::nullopt;
                }
            }
            color.*channel.value = static_cast<ColorByte>(value);
            text.remove_prefix(digits.size());
            if (decimal)
            {
                const std::size_t next = text.find_first_not_of(whitespace);
                text.remove_prefix(next == std::wstring_view::npos ? text.size() : next);
            }
        }
        return text.empty() ? std::optional<Color>{ color } : std::nullopt;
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

    Text colorSpellingText(const Color color, const ColorSpelling spelling)
    {
        constexpr float k_readoutFontSize = 11.0f;
        Text value{};
        appendSpelling(value, color, spelling);
        return Text{ StyledText{ TextStyles::Code, SizedText{ k_readoutFontSize, value } } };
    }

    Text colorReadoutText(const std::optional<Color> color, const ColorSpelling spelling)
    {
        Text text{};
        if (!color)
        {
            text << ColoredText{ InkGrade::Muted, L"No pixel" };
            return text;
        }

        constexpr float k_swatchSize = 12.0f;
        constexpr float k_swatchGap = 6.0f;
        const Color shown = *color;
        text << InTextIcon{ k_swatchSize, [shown](DrawIconEvent& event) {
            const float radius = event.iconWidth() / 2.0f;
            event.canvas().fillCircle(event.iconCenter(), radius, shown);
            event.canvas().drawCircle(event.iconCenter(), radius, event.textRgb(InkGrade::Muted),
                event.scaledStrokeWidth(Thickness::Thin));
        } };
        text << Space{ k_swatchGap };
        text << colorSpellingText(shown, spelling);
        return text;
    }

    std::optional<ColorSpelling> pickColorSpelling(Control& owner, const std::optional<Color> color,
        const ColorSpelling current)
    {
        std::optional<ColorSpelling> picked{};
        Menu menu{ owner };
        const auto addGroup = [&](const std::initializer_list<ColorSpelling> spellings) {
            menu.addSeparator();
            for (const ColorSpelling spelling : spellings)
            {
                Text line{ nameOf(spelling) };
                if (color)
                {
                    line << FlexSpace{ 12.0f } << colorSpellingText(*color, spelling);
                }
                MenuItem& item = menu.add(
                    line,
                    WordWrap::No,
                    MenuItem::OnClick{ [&picked, spelling](ClickEvent&) {
                        picked = spelling;
                    } }
                );
                if (spelling == current)
                {
                    item.onGetState([](GetStateEvent& event) {
                        event.state.selected = true;
                    });
                    item.makeCurrentItem();
                }
            }
        };
        addGroup({ ColorSpelling::CssHex, ColorSpelling::CssHexRgba });
        addGroup({
            ColorSpelling::HexRgb, ColorSpelling::HexRgba, ColorSpelling::HexArgb,
            ColorSpelling::HexBgr, ColorSpelling::HexBgra
        });
        addGroup({ ColorSpelling::DecimalRgb, ColorSpelling::DecimalRgba });
        addGroup({
            ColorSpelling::CppRgb, ColorSpelling::CppArgb,
            ColorSpelling::DelphiTColor, ColorSpelling::DelphiTAlphaColor
        });
        menu.executeUnder(owner);
        return picked;
    }
}
