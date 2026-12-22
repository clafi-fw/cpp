module ClaFi.Controls.ColorNotation;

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

        struct NotationSpec
        {
            std::wstring_view name;
            std::span<const Channel> channels;
            NumberBase numberBase{ NumberBase::Hex };
            std::wstring_view prefix{};
        };

        [[nodiscard]] NotationSpec notationSpec(const ColorNotation notation)
        {
            switch (notation)
            {
                case ColorNotation::HexRgb:
                    return { L"RGB hex", k_rgb };
                case ColorNotation::HexRgba:
                    return { L"RGBA hex", k_rgba };
                case ColorNotation::HexArgb:
                    return { L"ARGB hex", k_argb };
                case ColorNotation::HexBgr:
                    return { L"BGR hex", k_bgr };
                case ColorNotation::HexBgra:
                    return { L"BGRA hex", k_bgra };
                case ColorNotation::DecimalRgb:
                    return { L"RGB decimal", k_rgb, NumberBase::Decimal };
                case ColorNotation::DecimalRgba:
                    return { L"RGBA decimal", k_rgba, NumberBase::Decimal };
                case ColorNotation::CssHex:
                    return { L"CSS", k_rgb, NumberBase::Hex, L"#" };
                case ColorNotation::CssHexRgba:
                    return { L"CSS with alpha", k_rgba, NumberBase::Hex, L"#" };
                case ColorNotation::CppRgb:
                    return { L"C++ RGB", k_rgb, NumberBase::Hex, L"0x" };
                case ColorNotation::CppArgb:
                    return { L"C++ ARGB", k_argb, NumberBase::Hex, L"0x" };
                case ColorNotation::DelphiTColor:
                    return { L"Delphi TColor", k_bgr, NumberBase::Hex, L"$" };
                case ColorNotation::DelphiTAlphaColor:
                    return { L"Delphi TAlphaColor", k_argb, NumberBase::Hex, L"$" };
            }
            noReach("unknown color notation");
        }
    }

    ColorNotationPicker::ColorNotationPicker(const CreateParams& params, const Color color,
        const ColorNotation notation, std::function<void(ColorNotation)> onPick)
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
            TooltipText{ L"Choose the color notation for Copy" }
        },
        m_color{ color },
        m_colorNotation{ notation },
        m_onPick{ std::move(onPick) }
    {
        text() = colorReadoutText(m_color, m_colorNotation);
    }

    void ColorNotationPicker::setReadout(const Color color, const ColorNotation notation)
    {
        if (m_color == color && m_colorNotation == notation)
        {
            return;
        }
        m_color = color;
        m_colorNotation = notation;
        setDisplayText(colorReadoutText(color, notation), InvalidationScope::Paint);
    }

    void ColorNotationPicker::showDropdown(Control&)
    {
        const std::optional<ColorNotation> picked = pickColorNotation(*this, m_color,
            m_colorNotation);
        if (!picked || *picked == m_colorNotation)
        {
            return;
        }
        setReadout(m_color, *picked);
        if (m_onPick)
        {
            m_onPick(*picked);
        }
    }

    void ColorNotationPicker::adjustPaint(AdjustPaintEvent& event)
    {
        WithTextLayout<DropdownControlBase>::adjustPaint(event);
        event.setColorRules(event.indices().button);
    }

    std::wstring formatColor(const Color color, const ColorNotation notation)
    {
        Text text{};
        appendFormattedColor(text, color, notation);
        return text.plainText();
    }

    std::optional<Color> parseColor(std::wstring_view text, const ColorNotation notation)
    {
        constexpr std::wstring_view whitespace = L" \t\r\n";
        text = trimmedView(text, whitespace);
        if (text.empty())
            return std::nullopt;

        const NotationSpec spec = notationSpec(notation);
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

    std::wstring_view nameOf(const ColorNotation notation)
    {
        return notationSpec(notation).name;
    }

    void appendFormattedColor(Text& text, const Color color, const ColorNotation notation)
    {
        const NotationSpec spec = notationSpec(notation);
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

    Text styledColorText(const Color color, const ColorNotation notation)
    {
        constexpr float k_readoutFontSize = 11.0f;
        Text value{};
        appendFormattedColor(value, color, notation);
        return Text{ StyledText{ TextStyles::Code, SizedText{ k_readoutFontSize, value } } };
    }

    Text colorReadoutText(const std::optional<Color> color, const ColorNotation notation)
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
        text << styledColorText(shown, notation);
        return text;
    }

    std::optional<ColorNotation> pickColorNotation(Control& owner,
        const std::optional<Color> color, const ColorNotation current)
    {
        std::optional<ColorNotation> picked{};
        Menu menu{ owner };
        const auto addGroup = [&](const std::initializer_list<ColorNotation> notations) {
            menu.addSeparator();
            for (const ColorNotation notation : notations)
            {
                Text line{ nameOf(notation) };
                if (color)
                {
                    line << FlexSpace{ 12.0f } << styledColorText(*color, notation);
                }
                MenuItem& item = menu.add(
                    line,
                    WordWrap::No,
                    MenuItem::OnClick{ [&picked, notation](ClickEvent&) {
                        picked = notation;
                    } }
                );
                if (notation == current)
                    menu.markCurrent(item);
            }
        };
        addGroup({ ColorNotation::CssHex, ColorNotation::CssHexRgba });
        addGroup({
            ColorNotation::HexRgb, ColorNotation::HexRgba, ColorNotation::HexArgb,
            ColorNotation::HexBgr, ColorNotation::HexBgra
        });
        addGroup({ ColorNotation::DecimalRgb, ColorNotation::DecimalRgba });
        addGroup({
            ColorNotation::CppRgb, ColorNotation::CppArgb,
            ColorNotation::DelphiTColor, ColorNotation::DelphiTAlphaColor
        });
        menu.executeUnder(owner);
        return picked;
    }
}
