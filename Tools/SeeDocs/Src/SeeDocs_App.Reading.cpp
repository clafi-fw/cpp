module SeeDocs_App.Reading;

import SeeDocs_App.Notes;
import SeeDocs_App.Surface;

import ClaFi.Core.Syntax.Indent;
import ClaFi.Core.Syntax.Languages;
import ClaFi.Core.Syntax.Lexer;
import ClaFi.Core.Syntax.Types;

import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace SeeDocs_App
{
    namespace Syntax = ::ClaFi::Syntax;

    SourceLineTokens tokensOnLine(const SourceLineTokens tokens,
        const std::span<const std::size_t> firstTokens, const std::size_t line)
    {
        const std::size_t first = firstTokens[line];
        const std::size_t past = line + 1 < firstTokens.size() ? firstTokens[line + 1] : tokens.size();
        return tokens.subspan(first, past - first);
    }

    LineKind sourceLineKind(const SourceLineTokens tokens, const bool insideComment)
    {
        // A blank line inside a block comment keeps the paragraphs in one comment.
        if (tokens.empty())
            return insideComment ? LineKind::CommentOnly : LineKind::Blank;
        const bool commentsOnly = std::ranges::all_of(tokens, [](const SourceToken& token) {
            return token.type == SourceTokenKind::Comment;
        });
        return commentsOnly ? LineKind::CommentOnly : LineKind::Code;
    }

    void addSourceToken(std::vector<SourceToken>& tokens, const SourceTokenKind kind,
        const std::size_t line, const std::size_t start, const std::size_t end)
    {
        if (end > start)
            tokens.push_back({ kind, line, start, end - start });
    }

    namespace
    {
        void takeGap(std::vector<SourceToken>& tokens, const std::size_t index, const std::wstring_view line,
            std::size_t from, const std::size_t to, const bool pascal)
        {
            const Syntax::Language& language = pascal ? Syntax::Languages::Pascal : Syntax::Languages::Cpp;
            while (from < to)
            {
                const wchar_t current = line[from];
                if (ClaFi::isHorizontalBlank(current))
                {
                    ++from;
                    continue;
                }

                const bool escaped = pascal && current == L'&' && from + 1 < to
                    && Syntax::isNameStart(line[from + 1], language);
                const bool name = escaped || Syntax::isNameStart(current, language);
                SourceTokenKind kind = SourceTokenKind::Punctuator;
                std::size_t end = from + 1;
                if (name || std::iswdigit(current) != 0)
                {
                    kind = name ? SourceTokenKind::Name : SourceTokenKind::Number;
                    if (name || pascal)
                    {
                        end = Syntax::endOfName(line.substr(0, to), end, language);
                    }
                    else
                    {
                        while (end < to && (Syntax::isNameChar(line[end], language) || line[end] == L'.'))
                            ++end;
                    }
                }
                else if (!pascal && current == L':' && end < to && line[end] == L':')
                {
                    ++end;
                }
                addSourceToken(tokens, kind, index, from, end);
                from = end;
            }
        }
    }

    bool readSourceTokens(std::vector<SourceToken>& tokens, const std::size_t index, const std::wstring_view line,
        const Syntax::Tokens& lexed, const SourceLanguage language, bool reading,
        const std::function<bool(const SourceToken&)>& readDirective)
    {
        const bool pascal = language == SourceLanguage::Pascal;
        std::size_t cursor = 0;
        for (const Syntax::Token& token : lexed)
        {
            const std::size_t start = token.range.start;
            const std::size_t end = token.range.end();
            if (reading)
                takeGap(tokens, index, line, cursor, start, pascal);
            cursor = end;
            if (token.kind == Syntax::TokenKind::Directive)
            {
                addSourceToken(tokens, SourceTokenKind::Directive, index, start, pascal ? end : line.size());
                if (!pascal)
                    return true;
                reading = readDirective(tokens.back());
                continue;
            }
            if (!reading)
                continue;

            SourceTokenKind kind = SourceTokenKind::Name;
            switch (token.kind)
            {
                case Syntax::TokenKind::Comment:
                    kind = SourceTokenKind::Comment;
                    break;
                case Syntax::TokenKind::String:
                case Syntax::TokenKind::Escape:
                    if (!tokens.empty() && tokens.back().type == SourceTokenKind::Literal
                        && tokens.back().line == index && tokens.back().end() == start)
                    {
                        tokens.back().length = end - tokens.back().start;
                        continue;
                    }
                    kind = SourceTokenKind::Literal;
                    break;
                case Syntax::TokenKind::Number:
                    kind = SourceTokenKind::Number;
                    break;
                case Syntax::TokenKind::Attribute:
                    if (!pascal)
                        kind = SourceTokenKind::Attribute;
                    break;
                case Syntax::TokenKind::Plain:
                    if (!pascal)
                        break;
                    [[fallthrough]];
                case Syntax::TokenKind::Operator:
                case Syntax::TokenKind::Punctuation:
                    takeGap(tokens, index, line, start, end, pascal);
                    continue;
                default:
                    break;
            }
            addSourceToken(tokens, kind, index, start, end);
        }
        if (reading)
            takeGap(tokens, index, line, cursor, line.size(), pascal);
        return false;
    }

    std::wstring declarationSlice(const std::vector<std::wstring>& lines,
        const SourceLineTokens tokens, const std::span<const std::size_t> firstTokens,
        const SourceToken& from, const SourceToken& to, const SourceLanguage language,
        const bool cutDirectives)
    {
        const bool pascal = language == SourceLanguage::Pascal;
        std::wstring result;
        for (std::size_t line = from.line; line <= to.line; ++line)
        {
            const std::wstring_view whole = lines[line];
            std::size_t at = line == from.line ? from.start : 0;
            const std::size_t end = line == to.line ? to.end() : whole.size();
            std::wstring piece;
            for (const SourceToken& token : tokensOnLine(tokens, firstTokens, line))
            {
                if (token.start >= end)
                    break;
                const bool cut = token.type == SourceTokenKind::Comment
                    || (cutDirectives && token.type == SourceTokenKind::Directive);
                if (!cut || token.end() <= at)
                    continue;
                piece += whole.substr(at, std::max(token.start, at) - at);
                if (pascal)
                    piece += L' ';
                at = std::min(token.end(), end);
            }
            piece += whole.substr(at, end - at);
            if (!result.empty())
                result += L' ';
            result += pascal ? std::wstring_view{ piece } : trimmed(piece);
        }
        return pascal ? ClaFi::foldWhitespace(result) : ClaFi::foldWhitespace(result, L" \t");
    }

    CommentLine paragraphBreak(const std::wstring_view lead)
    {
        return {
            .lead = std::wstring{ lead },
            .words = {},
            .tail = {},
            .speaks = false,
            .opensParagraph = true
        };
    }

    std::size_t continuationCount(const std::span<const std::wstring> lines,
        const std::span<const LineKind> kinds, const std::size_t line, const std::size_t start)
    {
        const std::size_t column = Syntax::columnAt(lines[line], start);
        std::size_t next = line + 1;
        while (next < lines.size() && kinds[next] == LineKind::CommentOnly
            && Syntax::indentColumns(lines[next]) == column)
        {
            ++next;
        }
        return next - line - 1;
    }

    namespace
    {
        constexpr std::size_t k_separatorRun = 3;   // the marks in a row a separator takes
        constexpr std::wstring_view k_separatorMarks = L"-=*~#_+";
        constexpr std::wstring_view k_todo = L"TODO";
        constexpr std::wstring_view k_lineComment = L"//";
        constexpr std::wstring_view k_tripleSlash = L"///";
        constexpr std::wstring_view k_cppBlock = L"/*";
        constexpr std::wstring_view k_cppBlockEnd = L"*/";
        constexpr std::wstring_view k_pascalParen = L"(*";
        constexpr std::wstring_view k_pascalParenEnd = L"*)";
        constexpr std::wstring_view k_pascalBrace = L"{";
        constexpr std::wstring_view k_pascalBraceEnd = L"}";
        constexpr std::wstring_view k_summaryOpener = L"<summary>";
        constexpr std::wstring_view k_summaryCloser = L"</summary>";
        constexpr auto k_briefCommands = std::to_array<std::wstring_view>({
            L"@brief", L"\\brief"
        });
        // The tags of a C# or Delphi doc comment, each of which starts a part of the comment.
        constexpr auto k_docTags = std::to_array<std::wstring_view>({
            L"summary", L"remarks", L"returns", L"param", L"typeparam", L"exception", L"example",
            L"code", L"para", L"value", L"see", L"seealso", L"list", L"item", L"note"
        });

        [[nodiscard]] std::wstring_view trimmedText(std::wstring_view text)
        {
            return ClaFi::trimmedView(text, L" \t");
        }

        [[nodiscard]] std::wstring_view rightTrimmed(std::wstring_view text)
        {
            return ClaFi::rightTrimmedView(text, L" \t\r");
        }

        // What a comment opening at a place of a line opens with, and what closes it.
        struct Opener
        {
            std::size_t length{ 0 };      // the marks, those a doc comment adds included
            std::wstring_view closer;     // empty for a comment running to the line's end
            bool counted{ true };         // of a kind the hint format reads
        };

        // The marks a doc comment adds after the opening ones: stars, then ! and <.
        [[nodiscard]] std::size_t docMarksEnd(const std::wstring_view text, std::size_t at,
            const std::wstring_view closer, const wchar_t repeated)
        {
            while (at < text.size() && text[at] == repeated
                && (closer.empty() || !text.substr(at).starts_with(closer)))
            {
                ++at;
            }
            if (at < text.size() && text[at] == L'!')
                ++at;
            if (at < text.size() && text[at] == L'<')
                ++at;
            return at;
        }

        // Three slashes and no fourth: //// and longer runs are no doc comment.
        [[nodiscard]] bool opensTripleSlash(const std::wstring_view rest)
        {
            return rest.starts_with(k_tripleSlash)
                && !rest.substr(k_tripleSlash.size()).starts_with(L'/');
        }

        [[nodiscard]] std::optional<Opener> openerAt(const std::wstring_view line,
            const std::size_t at, const SourceLanguage language, const HintFormat format)
        {
            const std::wstring_view rest = line.substr(std::min(at, line.size()));
            const bool anyCounts = format == HintFormat::AnyComment;
            if (rest.starts_with(k_lineComment))
            {
                return Opener{
                    .length = docMarksEnd(rest, k_lineComment.size(), {}, L'/'),
                    .closer = {},
                    .counted = anyCounts || opensTripleSlash(rest)
                };
            }
            if (language == SourceLanguage::Cpp)
            {
                if (!rest.starts_with(k_cppBlock))
                    return std::nullopt;
                return Opener{
                    .length = docMarksEnd(rest, k_cppBlock.size(), k_cppBlockEnd, L'*'),
                    .closer = k_cppBlockEnd,
                    .counted = anyCounts
                };
            }
            if (rest.starts_with(k_pascalParen))
            {
                return Opener{
                    .length = docMarksEnd(rest, k_pascalParen.size(), k_pascalParenEnd, L'*'),
                    .closer = k_pascalParenEnd,
                    .counted = anyCounts
                };
            }
            if (rest.starts_with(k_pascalBrace))
            {
                return Opener{
                    .length = docMarksEnd(rest, k_pascalBrace.size(), k_pascalBraceEnd, L'*'),
                    .closer = k_pascalBraceEnd,
                    .counted = anyCounts
                };
            }
            return std::nullopt;
        }

        // Where the marks closing a block start in a text: at the closer, or at the stars and the
        // blanks standing right before it - the words end there.
        [[nodiscard]] std::size_t tailStart(const std::wstring_view text, const std::size_t close)
        {
            const std::wstring_view body = ClaFi::rightTrimmedView(text.substr(0, close), L"*");
            return ClaFi::rightTrimmedView(body, L" \t").size();
        }

        // Moves what the words open with into the lead and what they end with into the tail,
        // where those are marks: a brief's command, a summary's tags.
        void takeMarks(CommentLine& line)
        {
            const std::size_t blanks = ClaFi::leadingBlanks(line.words);
            const std::wstring_view words = std::wstring_view{ line.words }.substr(blanks);
            for (const std::wstring_view command : k_briefCommands)
            {
                if (!words.starts_with(command))
                    continue;
                const std::size_t after = command.size();
                if (after != words.size() && !ClaFi::isHorizontalBlank(words[after]))
                    continue;
                const std::size_t cut = blanks + after
                    + ClaFi::leadingBlanks(words.substr(std::min(after, words.size())));
                line.lead += line.words.substr(0, cut);
                line.words.erase(0, cut);
                line.opensParagraph = true;
                return;
            }
            if (ClaFi::startsWithFolded(words, k_summaryOpener))
            {
                const std::size_t cut = blanks + k_summaryOpener.size()
                    + ClaFi::leadingBlanks(words.substr(k_summaryOpener.size()));
                line.lead += line.words.substr(0, cut);
                line.words.erase(0, cut);
                line.opensParagraph = true;
            }
            const std::wstring_view left = rightTrimmed(line.words);
            if (ClaFi::endsWithFolded(left, k_summaryCloser))
            {
                const std::size_t cut = tailStart(left, left.size() - k_summaryCloser.size());
                line.tail.insert(0, line.words.substr(cut));
                line.words.erase(cut);
            }
        }

        // The words a line says, or that it says none. A comment the format does not read says
        // none, and parts the paragraphs of those round it.
        void settleWords(CommentLine& line)
        {
            if (!line.counted)
            {
                line.speaks = false;
                line.opensParagraph = true;
                return;
            }
            if (!line.speaks)
                return;
            const std::wstring_view said = trimmedText(line.words);
            if (said.starts_with(k_todo))
            {
                line.speaks = false;
                line.opensParagraph = false;
                return;
            }
            takeMarks(line);
            std::wstring cleaned = withoutSeparators(line.words);
            const bool separator = trimmedText(cleaned).empty() && !trimmedText(line.words).empty();
            if (separator)
            {
                line.speaks = false;
                line.opensParagraph = true;
                return;
            }
            line.words = std::move(cleaned);
            if (opensPart(trimmedText(line.words)))
                line.opensParagraph = true;
            if (trimmedText(line.words).empty() && !line.tail.empty())
            {
                line.speaks = false;
                line.opensParagraph = true;
            }
        }

        // A block's lines no star dresses are set in by what they share, so code keeps its own.
        void setInBare(CommentLines& lines, const std::span<const std::size_t> bare)
        {
            std::size_t shared = std::wstring::npos;
            for (const std::size_t index : bare)
            {
                const std::wstring& words = lines[index].words;
                if (!trimmedText(words).empty())
                    shared = std::min(shared, ClaFi::leadingBlanks(words));
            }
            if (shared == std::wstring::npos)
                shared = 0;
            for (const std::size_t index : bare)
            {
                CommentLine& line = lines[index];
                const std::size_t cut = std::min(shared, ClaFi::leadingBlanks(line.words));
                line.lead = line.words.substr(0, cut);
                line.words.erase(0, cut);
            }
        }
    }

    // Branches

    void Branches::take(const std::wstring_view word, const std::wstring_view condition)
    {
        const bool zero = condition == L"0";
        if (word == L"if" || word == L"ifdef" || word == L"ifndef")
        {
            const bool outer = reading();
            const bool read = outer && !(word == L"if" && zero);
            m_frames.push_back({ .outerReading = outer, .reading = read, .taken = read });
            return;
        }
        if (m_frames.empty())
            return;
        Frame& frame = m_frames.back();
        if (word == L"elif" || word == L"elifdef" || word == L"elifndef")
        {
            frame.reading = frame.outerReading && !frame.taken && !(word == L"elif" && zero);
            frame.taken = frame.taken || frame.reading;
        }
        else if (word == L"else")
        {
            frame.reading = frame.outerReading && !frame.taken;
            frame.taken = true;
        }
        else if (word == L"endif")
        {
            m_frames.pop_back();
        }
    }

    bool Branches::reading() const
    {
        return m_frames.empty() || m_frames.back().reading;
    }

    // **A comment opens on the first line at the column given**; on the others it opens where the
    // line does, or carries on the block a line before left open. A line comment's marks are its
    // slashes and the ! and the < a doc comment adds; a block's are its opener, the stars after
    // it and those dressing a line inside it, and its closer.
    CommentLines cutComment(const std::span<const std::wstring_view> lines, const std::size_t start,
        const SourceLanguage language, const HintFormat format)
    {
        CommentLines result;
        std::wstring_view closer;          // what closes the block a line ended inside
        bool blockCounted = true;          // whether the format reads that block
        std::vector<std::size_t> bare;     // the lines of the open block no star dresses
        for (std::size_t i = 0; i != lines.size(); ++i)
        {
            const std::wstring_view line = rightTrimmed(lines[i]);
            CommentLine entry;
            if (closer.empty())
            {
                const std::size_t at = i == 0 ? start : ClaFi::leadingBlanks(line);
                const std::optional<Opener> opener = openerAt(line, at, language, format);
                if (!opener)
                {
                    entry.lead = std::wstring{ line };
                    entry.speaks = false;
                    entry.opensParagraph = true;
                    result.push_back(std::move(entry));
                    continue;
                }
                std::size_t wordsAt = std::min(at + opener->length, line.size());
                if (wordsAt < line.size() && ClaFi::isHorizontalBlank(line[wordsAt]))
                    ++wordsAt;
                const std::wstring_view body = line.substr(wordsAt);
                entry.lead = std::wstring{ line.substr(0, wordsAt) };
                entry.words = std::wstring{ body };
                entry.counted = opener->counted;
                if (!opener->closer.empty())
                {
                    entry.opensParagraph = !result.empty();
                    const std::size_t close = body.find(opener->closer);
                    if (close == std::wstring_view::npos)
                    {
                        closer = opener->closer;
                        blockCounted = opener->counted;
                        bare.clear();
                        if (trimmedText(body).empty())
                        {
                            entry.speaks = false;
                            entry.opensParagraph = true;
                        }
                    }
                    else
                    {
                        const std::size_t cut = tailStart(body, close);
                        entry.words = std::wstring{ body.substr(0, cut) };
                        entry.tail = std::wstring{ body.substr(cut) };
                    }
                }
            }
            else
            {
                entry.counted = blockCounted;
                const std::size_t close = line.find(closer);
                const std::size_t end = close == std::wstring_view::npos
                    ? line.size()
                    : tailStart(line, close);
                const std::wstring_view inside = line.substr(0, end);
                const std::size_t at = ClaFi::leadingBlanks(inside);
                if (at < inside.size() && inside[at] == L'*')
                {
                    std::size_t wordsAt = at;
                    while (wordsAt < inside.size() && inside[wordsAt] == L'*')
                        ++wordsAt;
                    if (wordsAt < inside.size() && ClaFi::isHorizontalBlank(inside[wordsAt]))
                        ++wordsAt;
                    entry.lead = std::wstring{ inside.substr(0, wordsAt) };
                    entry.words = std::wstring{ inside.substr(wordsAt) };
                }
                else
                {
                    bare.push_back(result.size());
                    entry.words = std::wstring{ inside };
                }
                entry.tail = std::wstring{ line.substr(end) };
                if (close != std::wstring_view::npos)
                {
                    closer = {};
                    result.push_back(std::move(entry));
                    setInBare(result, bare);
                    bare.clear();
                    continue;
                }
            }
            result.push_back(std::move(entry));
        }
        setInBare(result, bare);
        for (CommentLine& entry : result)
            settleWords(entry);
        // A TODO runs on over the lines under it to the end of its paragraph, or of the block it
        // stands in, saying nothing.
        bool todo = false;
        for (CommentLine& entry : result)
        {
            if (!entry.speaks && !entry.opensParagraph)
            {
                todo = entry.tail.empty();
                continue;
            }
            const bool ends = entry.opensParagraph || !entry.speaks
                || trimmedText(entry.words).empty();
            if (todo && !ends)
            {
                entry.speaks = false;
                todo = entry.tail.empty();
            }
            else
            {
                todo = false;
            }
        }
        return result;
    }

    // A line that says nothing parts paragraphs only where it marks a part: a TODO is skipped.
    // Code - a line set in by four blanks - stands apart from the words round it, as a comment
    // shows it with no blank line between.
    CommentTextLines textLinesOf(const CommentLines& lines)
    {
        CommentTextLines result;
        bool parted = false;
        bool afterCode = false;
        for (std::size_t i = 0; i != lines.size(); ++i)
        {
            const CommentLine& line = lines[i];
            if (!line.speaks || trimmedText(line.words).empty())
            {
                parted = parted || line.speaks || line.opensParagraph;
                continue;
            }
            const bool code = isCodeLine(line.words);
            const bool apart = parted || line.opensParagraph || code != afterCode;
            if (!result.empty() && apart)
                result.push_back({ .words = {}, .line = std::wstring::npos });
            parted = false;
            afterCode = code;
            result.push_back({ .words = line.words, .line = i });
        }
        return result;
    }

    std::wstring commentText(const CommentLines& lines)
    {
        std::wstring result;
        for (const CommentTextLine& line : textLinesOf(lines))
        {
            if (!result.empty() || line.line == std::wstring::npos)
                result += L'\n';
            result += line.words;
        }
        return result;
    }

    // A doc command is @ or \\ and a letter or a brace; a doc tag opens with < and a tag's name,
    // or </ and one.
    bool opensPart(const std::wstring_view words)
    {
        if (words.size() >= 2 && (words.front() == L'@' || words.front() == L'\\'))
        {
            const wchar_t next = words[1];
            if (std::iswalpha(next) != 0 || next == L'{' || next == L'}')
                return true;
        }
        if (!words.starts_with(L'<'))
            return false;
        std::wstring_view tag = words.substr(1);
        if (tag.starts_with(L'/'))
            tag.remove_prefix(1);
        return std::ranges::any_of(k_docTags, [tag](const std::wstring_view name) {
            if (!ClaFi::startsWithFolded(tag, name))
                return false;
            const wchar_t after = tag.size() > name.size() ? tag[name.size()] : L'>';
            return after == L'>' || after == L' ' || after == L'/';
        });
    }

    // The blanks before the mark stay: they part it from the dressing, and so the words from it.
    std::wstring_view leadWithoutBrief(const std::wstring_view lead)
    {
        const std::wstring_view said = rightTrimmed(lead);
        for (const std::wstring_view command : k_briefCommands)
        {
            if (said.ends_with(command))
                return lead.substr(0, said.size() - command.size());
        }
        if (ClaFi::endsWithFolded(said, k_summaryOpener))
            return lead.substr(0, said.size() - k_summaryOpener.size());
        return lead;
    }

    // The blanks around a separator fold into one, which stands only between words.
    std::wstring withoutSeparators(const std::wstring_view words)
    {
        std::wstring result;
        bool cut = false;
        std::size_t i = 0;
        while (i < words.size())
        {
            const wchar_t current = words[i];
            std::size_t end = i + 1;
            while (end < words.size() && words[end] == current)
                ++end;
            const bool separator = end - i >= k_separatorRun
                && k_separatorMarks.find(current) != std::wstring_view::npos;
            if (separator)
            {
                cut = true;
            }
            else if (!cut || !ClaFi::isHorizontalBlank(current))
            {
                if (cut)
                {
                    result.resize(ClaFi::rightTrimmedView(result, L" \t").size());
                    if (!result.empty())
                        result += L' ';
                    cut = false;
                }
                result.append(words.substr(i, end - i));
            }
            i = end;
        }
        result.resize(ClaFi::rightTrimmedView(result, L" \t").size());
        return result;
    }
}
