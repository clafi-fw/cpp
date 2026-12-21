export module ClaFi.Controls.ColorTextFormat;

import ClaFi.Controls.Base.DropdownControlBase;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    // The text format used to display, parse and copy a color. See Controls
    export enum class ColorTextFormat
    {
        HexRgb,       // 5F3929
        HexBgr,       // 29395F - the order a COLORREF is written in
        DecimalRgb,   // 95 57 41
        CssHex,       // #5F3929
        HexRgba,      // 5F392980
        HexArgb,      // 805F3929
        HexBgra,      // 29395F80
        DecimalRgba,  // 95 57 41 128
        CssHexRgba,   // #5F392980
        CppRgb,       // 0x5F3929
        CppArgb,      // 0x805F3929
        DelphiTColor, // $29395F
        DelphiTAlphaColor // $805F3929
    };

    export constexpr auto enumNames(ColorTextFormat)
    {
        return std::array{
            L"HexRgb", L"HexBgr", L"DecimalRgb", L"CssHex", L"HexRgba", L"HexArgb", L"HexBgra",
            L"DecimalRgba", L"CssHexRgba", L"CppRgb", L"CppArgb", L"DelphiTColor", L"DelphiTAlphaColor"
        };
    }

    // Shows a color in the selected text format and opens the formats list. See Controls
    export class ColorTextFormatPicker : public WithTextLayout<DropdownControlBase>
    {
    public:
        ColorTextFormatPicker(const CreateParams&, Color, ColorTextFormat,
            std::function<void(ColorTextFormat)> onPick);
    public:
        void setReadout(Color, ColorTextFormat);
    protected:
        [[nodiscard]] bool openDropdownOnPrimaryClick() const override { return true; }
        void showDropdown(Control&) override;
        void adjustPaint(AdjustPaintEvent&) override;
    private:
        Color m_color;
        ColorTextFormat m_colorTextFormat;
        std::function<void(ColorTextFormat)> m_onPick;
    };

    // Returns the plain text used by Copy.
    export [[nodiscard]] std::wstring formatColor(Color, ColorTextFormat);
    export [[nodiscard]] std::optional<Color> parseColor(std::wstring_view text, ColorTextFormat);
    // Returns the label shown in the format picker.
    export [[nodiscard]] std::wstring_view nameOf(ColorTextFormat);
    // Appends the value with each channel in its own color.
    export void appendFormattedColor(Text&, Color, ColorTextFormat);
    // Uses the code style and font size of the color readout.
    export [[nodiscard]] Text styledColorText(Color, ColorTextFormat);
    export [[nodiscard]] Text colorReadoutText(std::optional<Color>, ColorTextFormat);
    export [[nodiscard]] std::optional<ColorTextFormat> pickColorTextFormat(Control& owner,
        std::optional<Color> color, ColorTextFormat current);
}
