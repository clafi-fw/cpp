module Themes_App.ThemeToCppCode;

import ClaFi.Application.ThemesManager_Serializers;

import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.AppTheme_Palette;
import ClaFi.Core.AppTheme_Styles;
import ClaFi.Core.AppTheme_Theme;
import ClaFi.Core.System.UiTypes;

import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace Themes_App
{
    using namespace ClaFi;

    namespace
    {
        [[nodiscard]] std::wstring wideLiteral(const std::wstring_view value)
        {
            std::wstring literal{ L"L\"" };
            for (const wchar_t character : value)
            {
                switch (character)
                {
                    case L'\\':
                        literal.append(L"\\\\");
                        break;
                    case L'"':
                        literal.append(L"\\\"");
                        break;
                    case L'\n':
                        literal.append(L"\\n");
                        break;
                    case L'\r':
                        literal.append(L"\\r");
                        break;
                    case L'\t':
                        literal.append(L"\\t");
                        break;
                    default:
                        literal.push_back(character);
                        break;
                }
            }
            literal.push_back(L'"');
            return literal;
        }
    }

    std::wstring themeToModule(const AppTheme& theme, const std::wstring_view name)
    {
        std::wstring moduleName{ L"AppThemes.Theme" };
        bool wordStart = true;
        for (const wchar_t character : name)
        {
            if (asciiLetter(character) || asciiDigit(character))
            {
                if (wordStart)
                {
                    moduleName.push_back(L'_');
                }
                moduleName.push_back(character);
                wordStart = false;
            }
            else
            {
                wordStart = true;
            }
        }

        std::wstring result{ L"export module " };
        result.append(moduleName).append(L";\n\n"
            L"import ClaFi.Core.AppTheme_Theme;\n"
            L"import ClaFi.Core.AppTheme_Colors;\n"
            L"import ClaFi.Core.AppTheme_Metrics;\n"
            L"import ClaFi.Core.AppTheme_Palette;\n"
            L"import ClaFi.Core.AppTheme_Styles;\n"
            L"import ClaFi.Core.System.UiTypes;\n"
            L"\n"
            L"namespace AppThemes\n"
            L"{\n"
            L"    export [[nodiscard]] ClaFi::AppTheme ");
        result.append(moduleName.substr(std::wstring_view{ L"AppThemes." }.size())).append(L"()\n"
            L"    {\n"
            L"        using namespace ClaFi;\n"
            L"        AppTheme theme{};\n"
            L"\n");
        result.append(CppCodeGenerator{ theme }.takeCode());
        return result.append(L"\n        return theme;\n    }\n}\n");
    }

    // literalValue

    float roundedTo(float value, int digits)
    {
        std::array<char, 64ull> buffer{};
        const auto [last, error] = std::to_chars(buffer.data(), buffer.data() + buffer.size(),
            value, std::chars_format::general, digits);
        if (error != std::errc{})
            return value;
        float result = value;
        std::from_chars(buffer.data(), last, result);
        return result;
    }

    float literalValue(const ColorRuleValue& value)
    {
        static constexpr int k_maxDigits = 9;
        for (int digits = 1; digits != k_maxDigits; ++digits)
        {
            const float rounded = roundedTo(value.value(), digits);
            // The conversion the literal will go through is the one that decides, so the
            // candidate is put through it rather than compared against the value.
            if (ColorRuleValue{ value.operation(), rounded }.normalizedValue()
                == value.normalizedValue())
                return rounded;
        }
        return value.value();
    }

    // CppCodeGenerator

    CppCodeGenerator::CppCodeGenerator(const AppTheme& theme)
        :
        m_theme{ theme }
    {
        writeThemeAssignments();
    }

    CppCodeGenerator& CppCodeGenerator::write(std::wstring_view value)
    {
        m_code += value;
        m_outputColumn += value.size();
        return *this;
    }

    CppCodeGenerator& CppCodeGenerator::newLine()
    {
        m_code += L'\n';
        m_outputColumn = 0ull;
        return *this;
    }

    CppCodeGenerator& CppCodeGenerator::indent(std::size_t level)
    {
        return write(k_spaces.substr(0ull, level * k_indentWidth));
    }

    CppCodeGenerator& CppCodeGenerator::padToColumn(std::size_t column)
    {
        if (m_outputColumn >= column)
            return write(L" ");
        return write(k_spaces.substr(0ull, column - m_outputColumn));
    }

    CppCodeGenerator& CppCodeGenerator::enumValue(std::wstring_view enumName, std::wstring_view value)
    {
        return write(enumName).write(L"::").write(value);
    }

    CppCodeGenerator& CppCodeGenerator::floatLiteral(float value)
    {
        std::wstring text = floatToStr(value);
        // A float literal needs a decimal point or an exponent before its suffix, and the
        // shortest round trip form of a whole number carries neither.
        if (text.find(L'.') == std::wstring::npos and text.find(L'e') == std::wstring::npos)
            text += L".0";
        text += L'f';
        return write(text);
    }

    CppCodeGenerator& CppCodeGenerator::endStatement()
    {
        return write(L";").newLine();
    }

    CppCodeGenerator& CppCodeGenerator::colorRuleOp(ColorRuleOp value)
    {
        return enumValue(L"ColorRuleOp", enumName(value));
    }

    CppCodeGenerator& CppCodeGenerator::colorRuleHueOp(ColorRuleHueOp value)
    {
        return enumValue(L"ColorRuleHueOp", enumName(value));
    }

    CppCodeGenerator& CppCodeGenerator::colorRuleValue(const ColorRuleValue& value)
    {
        if (value == ColorRuleValue{})
        {
            return write(L"{}");
        }
        const float literal = literalValue(value);
        // Subtracting the offset's midpoint can discard bits of a slider position.
        if (ColorRuleValue{ value.operation(), literal } != value)
        {
            write(L"ColorRuleValue::FromNormalized(").colorRuleOp(value.operation());
            return write(L", ").floatLiteral(value.normalizedValue()).write(L")");
        }
        write(L"{ ").colorRuleOp(value.operation());
        write(L", ").floatLiteral(literal);
        return write(L" }");
    }

    CppCodeGenerator& CppCodeGenerator::colorRuleHue(const ColorRuleHue& value)
    {
        if (value == ColorRuleHue{})
            return write(L"{}");
        write(L"{ ").colorRuleHueOp(value.operation());
        // The exact value is read only by ExactValue, and carrying it under any other operation
        // keeps the generated rule identical to the one on screen.
        if (value.exactValue() != 0.0f)
            write(L", ").floatLiteral(value.exactValue());
        return write(L" }");
    }

    CppCodeGenerator& CppCodeGenerator::colorEffect(const ColorEffect& value, std::size_t level,
        std::size_t markerColumn)
    {
        if (value == ColorEffect{})
            return write(L"{}");
        write(L"{").newLine();
        if (value.hue != ColorRuleHue{})
        {
            indent(level + 1ull).colorRuleHue(value.hue).write(L",");
            padToColumn(markerColumn).write(L"// H").newLine();
        }
        indent(level + 1ull).colorRuleValue(value.saturation).write(L",");
        padToColumn(markerColumn).write(L"// S").newLine();
        indent(level + 1ull).colorRuleValue(value.elevation);
        padToColumn(markerColumn).write(L"// E").newLine();
        return indent(level).write(L"}");
    }

    CppCodeGenerator& CppCodeGenerator::ruleInputs(std::wstring_view designator,
        const RuleInputs& inputs)
    {
        write(L".").write(designator).write(L"{ ");
        bool first = true;
        forEachRuleInputKey(inputs, [&](const std::wstring_view key) {
            if (!first)
                write(L", ");
            enumValue(L"RuleInput", key);
            first = false;
        });
        return write(L" }");
    }

    CppCodeGenerator& CppCodeGenerator::endInitializerField(std::size_t fieldsLeft)
    {
        if (fieldsLeft != 0ull)
            write(L",");
        return newLine();
    }

    CppCodeGenerator& CppCodeGenerator::colorRule(const ColorRule& rule, std::size_t level,
        std::size_t markerColumn)
    {
        const bool statesInputs = !rule.inputs.empty();
        const bool statesAndInputs = !rule.andInputs.empty();
        const bool statesOutput = rule.output != ColorRule{}.output;
        const bool statesEffect = rule.effect != ColorEffect{};
        std::size_t fieldsLeft = static_cast<std::size_t>(std::ranges::count(
            std::array{ statesInputs, statesAndInputs, statesOutput, statesEffect }, true));
        write(L"ColorRule{");
        if (fieldsLeft == 0ull)
            return write(L"}");
        newLine();
        if (statesInputs)
        {
            --fieldsLeft;
            indent(level + 1ull).ruleInputs(L"inputs", rule.inputs)
                .endInitializerField(fieldsLeft);
        }
        if (statesAndInputs)
        {
            --fieldsLeft;
            indent(level + 1ull).ruleInputs(L"andInputs", rule.andInputs)
                .endInitializerField(fieldsLeft);
        }
        if (statesOutput)
        {
            --fieldsLeft;
            indent(level + 1ull).write(L".output = ");
            enumValue(L"PaintChannel", enumName(rule.output)).endInitializerField(fieldsLeft);
        }
        if (statesEffect)
        {
            --fieldsLeft;
            indent(level + 1ull).write(L".effect");
            colorEffect(rule.effect, level + 1ull, markerColumn).endInitializerField(fieldsLeft);
        }
        return indent(level).write(L"}");
    }

    CppCodeGenerator& CppCodeGenerator::colorRules(const ColorRules& rules, std::size_t level,
        std::size_t markerColumn)
    {
        if (rules.empty())
            return write(L"{}");
        write(L"{").newLine();
        for (std::size_t i = 0ull; i != rules.size(); ++i)
        {
            indent(level + 1ull).colorRule(rules[i], level + 1ull, markerColumn);
            if (i + 1ull != rules.size())
                write(L",");
            newLine();
        }
        return indent(level).write(L"}");
    }

    CppCodeGenerator& CppCodeGenerator::colorsMemberName(std::wstring_view name)
    {
        return write(L"theme.colors.").write(name);
    }

    void CppCodeGenerator::colorMember(const std::wstring_view name, const ColorEffect& effect)
    {
        colorsMemberName(name).write(L" = ColorEffect");
        colorEffect(effect, 0ull, k_channelColumn);
        endStatement().newLine();
    }

    void CppCodeGenerator::floatMember(const std::wstring_view name, const float value)
    {
        colorsMemberName(name).write(L" = ").floatLiteral(value);
        endStatement().newLine();
    }

    void CppCodeGenerator::paletteMembers()
    {
        const ThemeColors& colors = m_theme.colors;
        floatMember(L"anchorHue", colors.anchorHue);
        const std::wstring_view harmonyName = enumName(colors.harmonyKind);
        colorsMemberName(L"harmonyKind").write(L" = ");
        enumValue(L"ColorHarmonyKind", harmonyName);
        endStatement().newLine();
        paletteHuesMember();
    }

    void CppCodeGenerator::paletteHuesMember()
    {
        const ThemeColors& colors = m_theme.colors;
        colorsMemberName(L"paletteHues").write(L" = {").newLine();
        for (std::size_t i = 0ull; i != colors.paletteHues.size(); ++i)
        {
            indent(1ull).floatLiteral(colors.paletteHues[i]);
            if (i + 1ull != colors.paletteHues.size())
            {
                write(L",");
            }
            newLine();
        }
        write(L"}").endStatement().newLine();
    }

    CppCodeGenerator& CppCodeGenerator::ruleSelector(const RuleSelector& selector)
    {
        write(L"RuleSelector{ ");
        if (!selector.inputs.empty())
            ruleInputs(L"inputs", selector.inputs).write(L", ");
        if (!selector.andInputs.empty())
            ruleInputs(L"andInputs", selector.andInputs).write(L", ");
        write(L".output = ");
        enumValue(L"PaintChannel", enumName(selector.output));
        return write(L" }");
    }

    CppCodeGenerator& CppCodeGenerator::ruleSelectors(const RuleSelectors& selectors,
        std::size_t level)
    {
        write(L"{").newLine();
        for (std::size_t i = 0ull; i != selectors.size(); ++i)
        {
            indent(level + 1ull).ruleSelector(selectors[i]);
            if (i + 1ull != selectors.size())
                write(L",");
            newLine();
        }
        return indent(level).write(L"}");
    }

    CppCodeGenerator& CppCodeGenerator::statedSize(const std::wstring_view designator,
        const std::wstring_view typeName, const FloatPoint& value)
    {
        write(L".").write(designator).write(L" = ").write(typeName).write(L"{ ");
        floatLiteral(value.x).write(L", ").floatLiteral(value.y);
        return write(L" }");
    }

    CppCodeGenerator& CppCodeGenerator::statedSize(const std::wstring_view designator,
        const float value)
    {
        return write(L".").write(designator).write(L" = ").floatLiteral(value);
    }

    // The designators stand in StatedMetrics declaration order, which is what a designated
    // initializer list has to keep.
    CppCodeGenerator& CppCodeGenerator::statedMetrics(const StatedMetrics& metrics,
        const std::size_t level)
    {
        write(L"{");
        std::size_t stated = 0ull;
        auto openSize = [this, level, &stated]() {
            if (stated != 0ull)
                write(L",");
            ++stated;
            newLine().indent(level + 1ull);
        };
        if (metrics.border)
        {
            openSize();
            write(L".border = ").enumValue(L"Thickness", enumName(*metrics.border));
        }
        if (metrics.band)
        {
            openSize();
            statedSize(L"band", *metrics.band);
        }
        if (metrics.radius)
        {
            openSize();
            statedSize(L"radius", *metrics.radius);
        }
        if (metrics.padding)
        {
            openSize();
            statedSize(L"padding", L"Padding", *metrics.padding);
        }
        if (metrics.spacing)
        {
            openSize();
            statedSize(L"spacing", L"Spacing", *metrics.spacing);
        }
        if (metrics.minSize)
        {
            openSize();
            statedSize(L"minSize", L"MinSize", *metrics.minSize);
        }
        if (metrics.preferredSize)
        {
            openSize();
            statedSize(L"preferredSize", L"PreferredSize", *metrics.preferredSize);
        }
        if (metrics.restInset)
        {
            openSize();
            statedSize(L"restInset", L"FloatPoint", *metrics.restInset);
        }
        if (metrics.pressInset)
        {
            openSize();
            statedSize(L"pressInset", L"FloatPoint", *metrics.pressInset);
        }
        if (metrics.growIn)
        {
            openSize();
            statedSize(L"growIn", *metrics.growIn);
        }
        if (metrics.shadowBlur)
        {
            openSize();
            statedSize(L"shadowBlur", *metrics.shadowBlur);
        }
        if (metrics.shadowOffset)
        {
            openSize();
            statedSize(L"shadowOffset", L"FloatPoint", *metrics.shadowOffset);
        }
        if (metrics.shadowSpread)
        {
            openSize();
            statedSize(L"shadowSpread", *metrics.shadowSpread);
        }
        if (metrics.shadowOpacity)
        {
            openSize();
            statedSize(L"shadowOpacity", *metrics.shadowOpacity);
        }
        newLine();
        return indent(level).write(L"}");
    }

    CppCodeGenerator& CppCodeGenerator::controlStyle(const ControlStyle& style,
        std::size_t level)
    {
        const bool hasBaseStyle = !style.baseStyle.empty();
        const bool hasBackgroundStyle = !style.backgroundStyle.empty();
        const bool hasSeedPigment = style.seedPigment.has_value();
        const bool hasRules = !style.rules.empty();
        const bool hasRuleExclusions = !style.ruleExclusions.empty();
        const bool hasMetrics = !style.metrics.empty();
        std::size_t fieldsLeft = 1ull + static_cast<std::size_t>(std::ranges::count(
            std::array{ hasBaseStyle, hasBackgroundStyle, hasSeedPigment, hasRules,
                hasRuleExclusions, hasMetrics },
            true));
        write(L"ControlStyle{").newLine();
        --fieldsLeft;
        indent(level + 1ull).write(L".name = ").write(wideLiteral(style.name));
        endInitializerField(fieldsLeft);
        if (hasBaseStyle)
        {
            --fieldsLeft;
            indent(level + 1ull).write(L".baseStyle = ").write(wideLiteral(style.baseStyle));
            endInitializerField(fieldsLeft);
        }
        if (hasBackgroundStyle)
        {
            --fieldsLeft;
            indent(level + 1ull).write(L".backgroundStyle = ")
                .write(wideLiteral(style.backgroundStyle));
            endInitializerField(fieldsLeft);
        }
        if (hasSeedPigment)
        {
            --fieldsLeft;
            const std::wstring_view pigmentName = enumName(k_pigmentKeys, *style.seedPigment);
            indent(level + 1ull).write(L".seedPigment = ").enumValue(L"Pigment", pigmentName);
            endInitializerField(fieldsLeft);
        }
        if (hasRules)
        {
            --fieldsLeft;
            indent(level + 1ull).write(L".rules = ");
            colorRules(style.rules, level + 1ull, ruleMarkerColumn(level + 2ull));
            endInitializerField(fieldsLeft);
        }
        if (hasRuleExclusions)
        {
            --fieldsLeft;
            indent(level + 1ull).write(L".ruleExclusions = ");
            ruleSelectors(style.ruleExclusions, level + 1ull);
            endInitializerField(fieldsLeft);
        }
        if (hasMetrics)
        {
            --fieldsLeft;
            indent(level + 1ull).write(L".metrics = ");
            statedMetrics(style.metrics, level + 1ull);
            endInitializerField(fieldsLeft);
        }
        return indent(level).write(L"}");
    }

    void CppCodeGenerator::themeStyles()
    {
        const ControlStyleList& list = m_theme.styles.list;
        if (list.empty())
        {
            write(L"theme.styles.list = {}").endStatement();
            return;
        }
        write(L"theme.styles.list = {").newLine();
        for (std::size_t i = 0ull; i != list.size(); ++i)
        {
            indent(1ull).controlStyle(list[i], 1ull);
            if (i + 1ull != list.size())
                write(L",");
            newLine();
        }
        write(L"}").endStatement();
    }

    void CppCodeGenerator::writeThemeAssignments()
    {
        write(L"theme.properties.requiredElements = {");
        for (const std::wstring& name : m_theme.properties.requiredElements)
        {
            newLine().indent(1ull).write(wideLiteral(name)).write(L",");
        }
        if (!m_theme.properties.requiredElements.empty())
        {
            newLine();
        }
        write(L"}").endStatement();
        paletteMembers();
        floatMember(L"darkModeFloor", m_theme.colors.darkModeFloor);
        colorMember(L"accent", m_theme.colors.accent);
        colorMember(L"spot", m_theme.colors.spot);
        themeStyles();
        constexpr std::wstring_view indent{ L"        " };
        std::wstring indented;
        forEachLine(std::wstring_view{ m_code },
            [&](const std::wstring_view line, std::wstring_view) {
                if (!line.empty())
                {
                    indented.append(indent);
                    indented.append(line);
                }
                indented.push_back(L'\n');
            }, FinalEmptyLine::Keep, LineBreaks::LfOnly);
        m_code = std::move(indented);
    }

}
