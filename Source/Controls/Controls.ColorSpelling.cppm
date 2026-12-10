export module ClaFi.Controls.ColorSpelling;

import ClaFi.Controls.Base.DropdownControlBase;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    // How a color is written for the user - on screen and in a copy. See Controls
    export enum class ColorSpelling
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

    export constexpr auto enumNames(ColorSpelling)
    {
        return std::array{
            L"HexRgb", L"HexBgr", L"DecimalRgb", L"CssHex", L"HexRgba", L"HexArgb", L"HexBgra",
            L"DecimalRgba", L"CssHexRgba", L"CppRgb", L"CppArgb", L"DelphiTColor", L"DelphiTAlphaColor"
        };
    }

    // Shows a color in the selected text format and opens the formats list. See Controls
    export class ColorSpellingPicker : public WithTextLayout<DropdownControlBase>
    {
    public:
        ColorSpellingPicker(const CreateParams&, Color, ColorSpelling,
            std::function<void(ColorSpelling)> onPick);
    public:
        void setReadout(Color, ColorSpelling);
    protected:
        [[nodiscard]] bool dropOnPrimaryPress() const override { return true; }
        void showDropdown(Control&) override;
        void adjustPaint(AdjustPaintEvent&) override;
    private:
        Color m_color;
        ColorSpelling m_spelling;
        std::function<void(ColorSpelling)> m_onPick;
    };

    // The color as plain text, the way a copy hands it to another application.
    export [[nodiscard]] std::wstring spell(Color, ColorSpelling);
    export [[nodiscard]] std::optional<Color> parseColor(std::wstring_view text, ColorSpelling);
    // What a picker lists the spelling as.
    export [[nodiscard]] std::wstring_view nameOf(ColorSpelling);
    // The same digits into a text, each channel's run in that channel's pigment.
    export void appendSpelling(Text&, Color, ColorSpelling);
    export [[nodiscard]] Text colorSpellingText(Color, ColorSpelling);
    export [[nodiscard]] Text colorReadoutText(std::optional<Color>, ColorSpelling);
    export [[nodiscard]] std::optional<ColorSpelling> pickColorSpelling(Control& owner,
        std::optional<Color> color, ColorSpelling current);
}
