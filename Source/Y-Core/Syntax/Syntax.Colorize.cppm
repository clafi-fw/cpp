export module ClaFi.Core.Syntax.Colorize;

import ClaFi.Core.Syntax.Lexer;
import ClaFi.Core.Syntax.Types;
import ClaFi.Core.TextEngine.Text;
import ClaFi.StdLib;

namespace ClaFi::Syntax
{
    // Appends colored text runs. CodeView and CodeEditor draw colors as an overlay. See Syntax
    export void appendColorized(Text&, std::wstring_view source, const Language&,
        const Inks& = defaultInks());

    export [[nodiscard]] Text colorize(std::wstring_view source, const Language&,
        const Inks& = defaultInks());
}
