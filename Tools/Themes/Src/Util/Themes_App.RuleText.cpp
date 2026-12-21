module Themes_App.RuleText;

import ClaFi.Controls.InPlaceEdit;

import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.System.InkWell;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;

import ClaFi.StdLib;

namespace Themes_App
{
    [[nodiscard]] std::wstring_view valueOperationSymbol(const ColorRuleOp operation,
        const float value)
    {
        switch (operation)
        {
            case ColorRuleOp::Offset:
                return value < 0.0f ? L"\u2212" : L"+";
            case ColorRuleOp::Scale:
                return L"\u00D7";
            case ColorRuleOp::Set:
                return L"=";
            case ColorRuleOp::NoChange:
                break;
        }
        return {};
    }

    namespace
    {
        constexpr std::array<std::wstring_view, static_cast<std::size_t>(PaintChannel::Count)>
            k_channelLabels{
                L"surface",
                L"stroke",
                L"band",
                L"text",
                L"shadow"
            };

        constexpr std::array<std::wstring_view, static_cast<std::size_t>(RuleInput::Count)>
            k_inputLabels{
                L"hot",
                L"pressed",
                L"focused",
                L"selected",
                L"disabled",
                L"current",
                L"in edit mode",
                L"window focused"
            };

        constexpr std::size_t k_operationCount{ static_cast<std::size_t>(ColorRuleOp::Set) + 1ull };

        constexpr std::array<std::wstring_view, k_operationCount> k_operationNames{
            L"No change",
            L"Add offset",
            L"Scale value",
            L"Set exact value"
        };

        // Shaped with a line's height and no width.
        constexpr wchar_t k_zeroWidthSpace = 0x200B;

        // A word framing a rule rather than naming its parts, gray and small.
        void writeFramingWord(Text& text, const std::wstring_view word)
        {
            text << ColoredText{ InkGrade::Muted, StyledText{ TextStyles::SubBody, word } };
        }

        // A set's inputs joined by a word, in brackets when asked and there is more than one.
        void writeInputs(Text& text, const RuleInputs inputs, const std::wstring_view joiner,
            const bool bracketed)
        {
            Text result{};
            std::size_t count = 0ull;
            for (std::size_t i = 0ull; i != k_inputLabels.size(); ++i)
            {
                if (!inputs.has(static_cast<RuleInput>(i)))
                    continue;
                if (count != 0ull)
                    writeFramingWord(result, joiner);
                result << k_inputLabels[i];
                ++count;
            }
            if (bracketed and count > 1ull)
                text << L'(' << result << L')';
            else
                text << result;
        }

        // When the rule applies: "a or b", "(a or b) and c and d".
        void writeCondition(Text& text, const ColorRule& rule)
        {
            const bool joined = !rule.inputs.empty() and !rule.andInputs.empty();
            if (!rule.inputs.empty())
                writeInputs(text, rule.inputs, L" or ", joined);
            if (joined)
                writeFramingWord(text, L" and ");
            if (!rule.andInputs.empty())
                writeInputs(text, rule.andInputs, L" and ", false);
        }

        // The mark of an operation: bold in the spot ink on an editor, and muted on a row.
        void writeMark(Text& text, const std::wstring_view mark, const RuleTextStyle face)
        {
            if (face == RuleTextStyle::Editor)
                text << ColoredText{ InkWell::spotInk(), BoldText{ mark } };
            else
                text << ColoredText{ InkGrade::Muted, BoldText{ mark } };
        }

        // The operation a mark names: the marks the list shows, and what a keyboard has in their
        // place.
        [[nodiscard]] std::optional<ColorRuleOp> parseValueOperationSymbol(const wchar_t mark)
        {
            switch (mark)
            {
                case L'+':
                case L'-':
                    return ColorRuleOp::Offset;
                case L'\u00D7':
                case L'*':
                case L'x':
                case L'X':
                    return ColorRuleOp::Scale;
                case L'=':
                    return ColorRuleOp::Set;
            }
            return std::nullopt;
        }

        // The values an operation reaches: the slider's two ends, read through the rule's own
        // mapping.
        struct OperationRange
        {
            float low{};
            float high{};
        };

        [[nodiscard]] OperationRange operationRange(const ColorRuleOp operation)
        {
            ColorRuleValue probe{};
            probe.setNormalizedValue(0.0f);
            const float low = probe.value(operation);
            probe.setNormalizedValue(1.0f);
            return { low, probe.value(operation) };
        }
    }

    std::wstring_view channelLabel(const PaintChannel channel)
    {
        return enumName(k_channelLabels, channel);
    }

    std::wstring_view inputLabel(const RuleInput input)
    {
        return enumName(k_inputLabels, input);
    }

    std::wstring_view operationName(const ColorRuleOp operation)
    {
        return enumName(k_operationNames, operation);
    }

    void writeApplyTo(Text& text, const ColorRule& rule, const RuleTextStyle face,
        const bool reserveConditionLine)
    {
        writeApplyToChannel(text, rule, face);
        if (rule.atRest())
        {
            if (reserveConditionLine)
                text << L'\n' << k_zeroWidthSpace;
            return;
        }
        text << L'\n';
        writeApplyToCondition(text, rule, face);
    }

    // The channel in the sub heading style on an editor, and in the muted ink on a row.
    void writeApplyToChannel(Text& text, const ColorRule& rule, const RuleTextStyle face)
    {
        const std::wstring channel = ClaFi::capitalized(channelLabel(rule.output));
        if (face == RuleTextStyle::Editor)
            text << StyledText{ TextStyles::SubHeading, channel };
        else
            text << ColoredText{ InkGrade::Muted, StyledText{ TextStyles::SubHeading, channel } };
        if (!rule.atRest())
            writeFramingWord(text, L", when");
    }

    // One grade down on an editor, and in the muted ink on a row.
    void writeApplyToCondition(Text& text, const ColorRule& rule, const RuleTextStyle face)
    {
        if (rule.atRest())
            return;
        Text condition{};
        writeCondition(condition, rule);
        const InkGrade grade = face == RuleTextStyle::Editor ? InkGrade::Strong : InkGrade::Muted;
        text << ColoredText{ grade, condition };
    }

    void writeNoChange(Text& text, const std::wstring_view word)
    {
        text << ColoredText{ InkGrade::Subtle, StyledText{ TextStyles::SubBody, word } };
    }

    std::wstring_view hueMark(const ColorRuleHueOp operation)
    {
        constexpr std::array<std::wstring_view, 3> digits{ L"1", L"2", L"3" };
        if (operation == ColorRuleHueOp::ExactValue)
            return L"=";
        if (operation >= ColorRuleHueOp::EndPalette)
            return {};
        return digits[static_cast<std::size_t>(operation)];
    }

    // A palette entry reads the theme's palette; an exact hue is the rule's own.
    Color hueSwatchColor(const ColorRuleHue& rule, const ThemeColors& colors)
    {
        const float hue = rule.actualHue(colors, 0.0f);
        const Hsl color = { hue, k_hueSwatchSaturation, k_hueSwatchLightness };
        return color.toColor();
    }

    void writeValueRule(Text& text, const ColorRuleValue& rule, const RuleTextStyle face)
    {
        if (rule.operation() == ColorRuleOp::NoChange)
        {
            writeNoChange(text, operationName(ColorRuleOp::NoChange));
            return;
        }
        const float value = rule.value();
        writeMark(text, valueOperationSymbol(rule.operation(), value), face);
        text << L' ';
        const std::wstring number = std::format(L"{:.2f}", std::abs(value));
        if (face == RuleTextStyle::Editor)
            text << StyledText{ TextStyles::Code, number };
        else
            text << ColoredText{ InkGrade::Muted, StyledText{ TextStyles::Code, number } };
    }

    // A mark and a value, the mark alone, or a value for the operation the rule stands on.
    std::optional<ColorRuleValue> parseValueRuleEdit(AcceptEditEvent& event,
        const ColorRuleValue& current)
    {
        std::wstring_view text = event.text.plainText();
        trim(text);
        if (text.empty())
            return std::nullopt;

        const std::optional<ColorRuleOp> parsedOperation = parseValueOperationSymbol(text.front());
        const bool startsNumber = std::iswdigit(text.front())
            || text.front() == L'.'
            || text.front() == L',';
        if (!parsedOperation.has_value() && !startsNumber)
            return std::nullopt;

        ColorRuleOp operation = current.operation();
        bool negative = false;
        if (parsedOperation.has_value())
        {
            operation = parsedOperation.value();
            negative = text.front() == L'-';
            text.remove_prefix(1);
            trimLeft(text);
            // The mark alone is a pick from the list, and the value stays where it is.
            if (text.empty())
            {
                ColorRuleValue result = current;
                result.setOperation(operation);
                return result;
            }
        }
        if (operation == ColorRuleOp::NoChange)
        {
            event.refuse(L"Type a mark before the value, such as +0.02 or =0.66.");
            return std::nullopt;
        }

        const std::optional<float> number = parseNumber<float>(text, NumberFormat::PointOrComma);
        if (!number.has_value())
        {
            event.refuse(L"Type a number after the mark, such as +0.02 or =0.66.");
            return std::nullopt;
        }
        const float value = negative ? -number.value() : number.value();
        const OperationRange range = operationRange(operation);
        // Written so that a NaN is refused as well.
        if (!(value >= range.low && value <= range.high))
        {
            event.refuse(std::format(L"Type a value from {:.2f} to {:.2f}.",
                range.low, range.high));
            return std::nullopt;
        }
        return ColorRuleValue{ operation, value };
    }
}
