module ClaFi.Tools.WhatsClip.LanguagePick;

import ClaFi.Tools.WhatsClip.AutoPick;
import ClaFi.Tools.WhatsClip.Languages;

import ClaFi.Core.Syntax.Lexer;
import ClaFi.Core.Foundation;
import ClaFi.StdLib;

namespace ClaFi::Tools::WhatsClip
{
    std::optional<Syntax::Language> LanguagePick::pickedLanguage() const
    {
        return pickedEntry(m_languages);
    }

    Syntax::Language LanguagePick::detect(const std::wstring_view formatName,
        const std::wstring_view text)
    {
        const Syntax::Language language = detectLanguage(m_languages, formatName, text);
        setDetectedName(language.name);
        return language;
    }
}
