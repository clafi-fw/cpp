module ClaFi.Core.Syntax.Colorize;

import ClaFi.Core.Syntax.Lexer;
import ClaFi.Core.Syntax.Types;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::Syntax
{
    void appendColorized(Text& out, const std::wstring_view source, const Language& language,
        const Inks& inks)
    {
        // A kind with no ink of its own is drawn in the text's, and a run in that ink is plain: it
        // states no ink, and most of a source file is that - the names, the punctuation and the
        // blanks between the tokens that mean something.
        const Ink textInk{};

        // Where the plain run waiting to be written begins. Held rather than written per token,
        // so the plain text between two colored runs costs one append instead of one per
        // character.
        std::size_t plainStart = 0;

        // The colored run still open, waiting for the token after it to say whether it goes on:
        // two tokens in one ink standing side by side are one run.
        std::size_t runStart = 0;
        std::size_t runEnd = 0;
        Ink runInk{};
        bool runOpen = false;

        auto closeRun = [&](){
            if (!runOpen)
                return;
            out << source.substr(plainStart, runStart - plainStart);
            out << ColoredText{ runInk, source.substr(runStart, runEnd - runStart) };
            plainStart = runEnd;
            runOpen = false;
        };

        visitTokens(language, source, [&](const Token& token) {
            const Ink& ink = inks[token.kind];
            if (ink == textInk)
                return;

            const std::size_t start = token.range.start;
            const std::size_t end = token.range.end();
            if (runOpen && ink == runInk && start == runEnd)
            {
                runEnd = end;
                return;
            }
            closeRun();
            runStart = start;
            runEnd = end;
            runInk = ink;
            runOpen = true;
        });

        closeRun();
        out << source.substr(plainStart);
    }

    Text colorize(const std::wstring_view source, const Language& language, const Inks& inks)
    {
        Text result;
        appendColorized(result, source, language, inks);
        return result;
    }
}
