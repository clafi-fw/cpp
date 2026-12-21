export module Themes_App.RuleText;

import ClaFi.Controls.InPlaceEdit;

import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace Themes_App
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;

    export [[nodiscard]] std::wstring_view valueOperationSymbol(ColorRuleOp operation, float value);

    // Fixed values keep hue swatches consistent across themes.
    export constexpr float k_hueSwatchSaturation{ 0.5f };
    export constexpr float k_hueSwatchLightness{ 0.5f };

    // Inherited rules use muted text.
    export enum class RuleTextStyle
    {
        Editor,
        Inherited
    };

    // The word a channel is read by, where a theme file's name for it is the serializer's.
    export [[nodiscard]] std::wstring_view channelLabel(PaintChannel);
    // The word an input is read by.
    export [[nodiscard]] std::wstring_view inputLabel(RuleInput);
    // What a value operation does, as its tooltip names it.
    export [[nodiscard]] std::wstring_view operationName(ColorRuleOp);
    // The channel a rule writes and, under it, the states it reads. A rule at rest keeps a blank
    // second line where asked, so every row of a grid stands at one height.
    export void writeApplyTo(Text&, const ColorRule&, RuleTextStyle, bool reserveConditionLine);
    // The first line of the above: the channel, and the word that leads to the states.
    export void writeApplyToChannel(Text&, const ColorRule&, RuleTextStyle);
    // The second line of the above: the states the rule reads, and nothing at rest.
    export void writeApplyToCondition(Text&, const ColorRule&, RuleTextStyle);
    // No change in words, the way the operation popups write their own No change item.
    export void writeNoChange(Text&, std::wstring_view word);
    // The character a hue operation is marked with: a palette entry's digit, or the mark the
    // value operations give Set for an exact hue.
    export [[nodiscard]] std::wstring_view hueMark(ColorRuleHueOp);
    // The swatch uses the rule's hue at a fixed saturation and lightness.
    export [[nodiscard]] Color hueSwatchColor(const ColorRuleHue&, const ThemeColors&);
    // A value rule as the mark of its operation and its number, or No change in words.
    export void writeValueRule(Text&, const ColorRuleValue&, RuleTextStyle);
    // An operation symbol alone changes the operation and keeps the existing value.
    export [[nodiscard]] std::optional<ColorRuleValue> parseValueRuleEdit(AcceptEditEvent&,
        const ColorRuleValue& current);
}
