export module ClaFi.Controls.ColorNotation;

import ClaFi.Controls.Base.DropdownControlBase;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    // The notation used to display, parse and copy a color. See Controls
    export enum class ColorNotation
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

    export constexpr auto enumNames(ColorNotation)
    {
        return std::array{
            L"HexRgb", L"HexBgr", L"DecimalRgb", L"CssHex", L"HexRgba", L"HexArgb", L"HexBgra",
            L"DecimalRgba", L"CssHexRgba", L"CppRgb", L"CppArgb", L"DelphiTColor", L"DelphiTAlphaColor"
        };
    }

    // Shows a color and opens the list of notations. See Controls
    export class ColorNotationPicker : public WithTextLayout<DropdownControlBase>
    {
    public:
        ColorNotationPicker(const CreateParams&, Color, ColorNotation,
            std::function<void(ColorNotation)> onPick);
    public:
        void setReadout(Color, ColorNotation);
    protected:
        [[nodiscard]] bool openDropdownOnPrimaryClick() const override { return true; }
        void showDropdown(Control&) override;
        void adjustPaint(AdjustPaintEvent&) override;
    private:
        Color m_color;
        ColorNotation m_colorNotation;
        std::function<void(ColorNotation)> m_onPick;
    };

    // Returns the plain text used by Copy.
    export [[nodiscard]] std::wstring formatColor(Color, ColorNotation);
    export [[nodiscard]] std::optional<Color> parseColor(std::wstring_view text, ColorNotation);
    // Returns the label shown in the notation picker.
    export [[nodiscard]] std::wstring_view nameOf(ColorNotation);
    // Appends the value with each channel in its own color.
    export void appendFormattedColor(Text&, Color, ColorNotation);
    // Uses the code style and font size of the color readout.
    export [[nodiscard]] Text styledColorText(Color, ColorNotation);
    export [[nodiscard]] Text colorReadoutText(std::optional<Color>, ColorNotation);
    export [[nodiscard]] std::optional<ColorNotation> pickColorNotation(Control& owner,
        std::optional<Color> color, ColorNotation current);
}
