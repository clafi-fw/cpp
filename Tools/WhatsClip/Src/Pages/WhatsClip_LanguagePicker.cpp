module ClaFi.Tools.WhatsClip.LanguagePicker;

import ClaFi.Tools.WhatsClip.AutoPicker;
import ClaFi.Tools.WhatsClip.Languages;

import ClaFi.Core.Syntax.Lexer;
import ClaFi.Core.Foundation;
import ClaFi.StdLib;

namespace ClaFi::Tools::WhatsClip
{
    std::optional<Syntax::Language> LanguagePicker::manualLanguage() const
    {
        return manualEntry(m_languages);
    }

    Syntax::Language LanguagePicker::detect(const std::wstring_view formatName,
        const std::wstring_view text)
    {
        const Syntax::Language language = detectLanguage(m_languages, formatName, text);
        setDetectedName(language.name);
        return language;
    }
}
