module ClaFi.Tools.WhatsClip.Languages;

import ClaFi.StdActions.Transfer;

import ClaFi.Core.Syntax.Languages;
import ClaFi.Core.Syntax.Lexer;
import ClaFi.StdLib;

namespace ClaFi::Tools::WhatsClip
{
    namespace
    {
        // The list's language of that name, if it offers one.
        [[nodiscard]] std::optional<Syntax::Language> findLanguageByName(
            const LanguageList& languages, const std::wstring_view name)
        {
            for (const Syntax::Language& language : languages)
            {
                if (language.name == name)
                    return language;
            }
            return std::nullopt;
        }

        // **What a format's name settles before its bytes are read.** The framework's rich text and
        // the style sheet and the text format beside it are written as ClaFi, whose strings may
        // hold any language's source - a reading of the text would find that language instead. A
        // format named after XML or HTML carries XML under a header no reading of the text sees
        // past.
        [[nodiscard]] std::optional<Syntax::Language> languageForFormat(
            const LanguageList& languages, const std::wstring_view formatName)
        {
            if (formatName == Transfer::ClaFiText::k_name
                || formatName == Transfer::ClaFiStyleSheet::k_name
                || formatName == Transfer::ClaFiTextFormat::k_name)
                return findLanguageByName(languages, Syntax::Languages::ClaFi.name);

            std::wstring upperFormatName{ formatName };
            for (wchar_t& value : upperFormatName)
            {
                value = static_cast<wchar_t>(std::towupper(value));
            }
            if (upperFormatName.find(L"XML") != std::wstring::npos
                || upperFormatName.find(L"HTML") != std::wstring::npos)
                return findLanguageByName(languages, Syntax::Languages::Xml.name);

            return std::nullopt;
        }
    }

    Syntax::Language detectLanguage(const LanguageList& languages,
        const std::wstring_view formatName, const std::wstring_view text)
    {
        const std::optional<Syntax::Language> formatLanguage =
            languageForFormat(languages, formatName);
        if (formatLanguage.has_value())
            return formatLanguage.value();

        return Syntax::detect(languages, text);
    }

    LanguageList defaultLanguages()
    {
        return {
            Syntax::Languages::ClaFi,
            Syntax::Languages::Json,
            Syntax::Languages::Xml,
            Syntax::Languages::Cpp,
            Syntax::Languages::PascalPreview,
            Syntax::Languages::Text,
        };
    }
}
