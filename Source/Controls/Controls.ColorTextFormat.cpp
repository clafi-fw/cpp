module ClaFi.Controls.ColorTextFormat;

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

        enum class NumberBase
        {
            Hex,
            Decimal
        };

        struct FormatSpec
        {
            std::wstring_view name;
            std::span<const Channel> channels;
            NumberBase numberBase{ NumberBase::Hex };
            std::wstring_view prefix{};
        };

        [[nodiscard]] FormatSpec formatSpec(const ColorTextFormat format)
        {
            switch (format)
            {
                case ColorTextFormat::HexRgb:
                    return { L"RGB hex", k_rgb };
                case ColorTextFormat::HexRgba:
                    return { L"RGBA hex", k_rgba };
                case ColorTextFormat::HexArgb:
                    return { L"ARGB hex", k_argb };
                case ColorTextFormat::HexBgr:
                    return { L"BGR hex", k_bgr };
                case ColorTextFormat::HexBgra:
                    return { L"BGRA hex", k_bgra };
                case ColorTextFormat::DecimalRgb:
                    return { L"RGB decimal", k_rgb, NumberBase::Decimal };
                case ColorTextFormat::DecimalRgba:
                    return { L"RGBA decimal", k_rgba, NumberBase::Decimal };
                case ColorTextFormat::CssHex:
                    return { L"CSS", k_rgb, NumberBase::Hex, L"#" };
                case ColorTextFormat::CssHexRgba:
                    return { L"CSS with alpha", k_rgba, NumberBase::Hex, L"#" };
                case ColorTextFormat::CppRgb:
                    return { L"C++ RGB", k_rgb, NumberBase::Hex, L"0x" };
                case ColorTextFormat::CppArgb:
                    return { L"C++ ARGB", k_argb, NumberBase::Hex, L"0x" };
                case ColorTextFormat::DelphiTColor:
                    return { L"Delphi TColor", k_bgr, NumberBase::Hex, L"$" };
                case ColorTextFormat::DelphiTAlphaColor:
                    return { L"Delphi TAlphaColor", k_argb, NumberBase::Hex, L"$" };
            }
            noReach("unknown color text format");
        }
    }

    ColorTextFormatPicker::ColorTextFormatPicker(const CreateParams& params, const Color color,
        const ColorTextFormat format, std::function<void(ColorTextFormat)> onPick)
        :
        WithTextLayout<DropdownControlBase>{
            params,
            Elements::Button,
            NavigationReach::Yes,
            MouseFocus::Self,
            ClickTarget::Self,
            FixedWidth{ k_readoutWidth },
            Padding{ 6.0f, 1.0f },
            WordWrap::No,
            TextFormat{ L"Readout" },
            HorizontalTextAnchor::Left,
            VerticalTextAnchor::Center,
            TooltipText{ L"Choose the text format for Copy" }
        },
        m_color{ color },
        m_colorTextFormat{ format },
        m_onPick{ std::move(onPick) }
    {
        text() = colorReadoutText(m_color, m_colorTextFormat);
    }

    void ColorTextFormatPicker::setReadout(const Color color, const ColorTextFormat format)
    {
        if (m_color == color && m_colorTextFormat == format)
        {
            return;
        }
        m_color = color;
        m_colorTextFormat = format;
        setDisplayText(colorReadoutText(color, format), TextRefresh::Paint);
    }

    void ColorTextFormatPicker::showDropdown(Control&)
    {
        const std::optional<ColorTextFormat> picked = pickColorTextFormat(*this, m_color,
            m_colorTextFormat);
        if (!picked || *picked == m_colorTextFormat)
        {
            return;
        }
        setReadout(m_color, *picked);
        if (m_onPick)
        {
            m_onPick(*picked);
        }
    }

    void ColorTextFormatPicker::adjustPaint(AdjustPaintEvent& event)
    {
        WithTextLayout<DropdownControlBase>::adjustPaint(event);
        event.setColorRules(event.indices().button);
    }

    std::wstring formatColor(const Color color, const ColorTextFormat format)
    {
        Text text{};
        appendFormattedColor(text, color, format);
        return text.plainText();
    }

    std::optional<Color> parseColor(std::wstring_view text, const ColorTextFormat format)
    {
        constexpr std::wstring_view whitespace = L" \t\r\n";
        text = trimmedView(text, whitespace);
        if (text.empty())
            return std::nullopt;

        const FormatSpec spec = formatSpec(format);
        if (!text.starts_with(spec.prefix))
        {
            return std::nullopt;
        }
        text.remove_prefix(spec.prefix.size());
        const bool decimal = spec.numberBase == NumberBase::Decimal;
        const unsigned base = decimal ? 10 : 16;
        Color color = { 0, 0, 0, 255 };
        for (const Channel& channel : spec.channels)
        {
            const std::wstring_view digits = text.substr(0, decimal ? text.find_first_of(whitespace) : 2);
            if (!decimal && digits.size() != 2)
                return std::nullopt;
            const auto value = parseUnsigned<ColorByte>(digits, base);
            if (!value)
                return std::nullopt;
            color.*channel.value = *value;
            text.remove_prefix(digits.size());
            if (decimal)
                text = leftTrimmedView(text, whitespace);
        }
        return text.empty() ? std::optional<Color>{ color } : std::nullopt;
    }

    std::wstring_view nameOf(const ColorTextFormat format)
    {
        return formatSpec(format).name;
    }

    void appendFormattedColor(Text& text, const Color color, const ColorTextFormat format)
    {
        const FormatSpec spec = formatSpec(format);
        if (!spec.prefix.empty())
        {
            text << ColoredText{ InkGrade::Muted, spec.prefix };
        }
        bool first = true;
        for (const Channel& channel : spec.channels)
        {
            const ColorByte value = color.*channel.value;
            if (spec.numberBase == NumberBase::Decimal)
            {
                if (!first)
                {
                    text << L' ';
                }
                text << ColoredText{ channel.ink, std::to_wstring(value) };
            }
            else
            {
                text << ColoredText{ channel.ink, toHex(value, false) };
            }
            first = false;
        }
    }

    Text styledColorText(const Color color, const ColorTextFormat format)
    {
        constexpr float k_readoutFontSize = 11.0f;
        Text value{};
        appendFormattedColor(value, color, format);
        return Text{ StyledText{ TextStyles::Code, SizedText{ k_readoutFontSize, value } } };
    }

    Text colorReadoutText(const std::optional<Color> color, const ColorTextFormat format)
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
        text << styledColorText(shown, format);
        return text;
    }

    std::optional<ColorTextFormat> pickColorTextFormat(Control& owner,
        const std::optional<Color> color, const ColorTextFormat current)
    {
        std::optional<ColorTextFormat> picked{};
        Menu menu{ owner };
        const auto addGroup = [&](const std::initializer_list<ColorTextFormat> formats) {
            menu.addSeparator();
            for (const ColorTextFormat format : formats)
            {
                Text line{ nameOf(format) };
                if (color)
                {
                    line << FlexSpace{ 12.0f } << styledColorText(*color, format);
                }
                MenuItem& item = menu.add(
                    line,
                    WordWrap::No,
                    MenuItem::OnClick{ [&picked, format](ClickEvent&) {
                        picked = format;
                    } }
                );
                if (format == current)
                    menu.markCurrent(item);
            }
        };
        addGroup({ ColorTextFormat::CssHex, ColorTextFormat::CssHexRgba });
        addGroup({
            ColorTextFormat::HexRgb, ColorTextFormat::HexRgba, ColorTextFormat::HexArgb,
            ColorTextFormat::HexBgr, ColorTextFormat::HexBgra
        });
        addGroup({ ColorTextFormat::DecimalRgb, ColorTextFormat::DecimalRgba });
        addGroup({
            ColorTextFormat::CppRgb, ColorTextFormat::CppArgb,
            ColorTextFormat::DelphiTColor, ColorTextFormat::DelphiTAlphaColor
        });
        menu.executeUnder(owner);
        return picked;
    }
}
