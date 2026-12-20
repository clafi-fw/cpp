export module SeeDocs_App.Reading;

import SeeDocs_App.Surface;

import ClaFi.Core.Syntax.Indent;
import ClaFi.Core.Syntax.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

// **What every reader of a tree shares**, whatever the language: which branch of a conditional it
// reads, and the words a comment gives the declaration it stands by.
namespace SeeDocs_App
{
    export enum class LineKind { Blank, CommentOnly, Code };

    export enum class SourceTokenKind
    {
        Name,
        Number,
        Literal,
        Punctuator,
        Comment,
        Directive,
        Attribute
    };

    export struct SourceToken
    {
        SourceTokenKind type{ SourceTokenKind::Name };
        std::size_t line{ 0 };
        std::size_t start{ 0 };
        std::size_t length{ 0 };

        [[nodiscard]] constexpr std::size_t end() const { return start + length; }
        [[nodiscard]] constexpr std::wstring_view viewOf(const std::vector<std::wstring>& lines) const
        {
            return ClaFi::TextRange{ start, length }.viewOf(lines[line]);
        }
    };

    export using SourceLineTokens = std::span<const SourceToken>;
    export [[nodiscard]] SourceLineTokens tokensOnLine(SourceLineTokens tokens,
        std::span<const std::size_t> firstTokens, std::size_t line);
    export [[nodiscard]] LineKind sourceLineKind(SourceLineTokens tokens, bool insideComment);

    export void addSourceToken(std::vector<SourceToken>&, SourceTokenKind, std::size_t line,
        std::size_t start, std::size_t end);

    // The lexer supplies name ranges in TokenMode::WithIdentifiers.
    export bool readSourceTokens(std::vector<SourceToken>&, std::size_t index, std::wstring_view line,
        const ClaFi::Syntax::Tokens&, SourceLanguage, bool reading = true,
        const std::function<bool(const SourceToken&)>& readDirective = {});

    export template<typename Source, typename Peek>
    [[nodiscard]] std::wstring enumInitializer(const Source& source, std::size_t& at, SourceLanguage language, Peek peek)
    {
        const auto mark = [&](const SourceToken* token) -> std::wstring_view {
            if (token && token->type == SourceTokenKind::Punctuator)
                return source.text(*token);
            return {};
        };
        if (mark(peek()) != L"=")
            return {};
        ++at;
        const SourceToken* first = peek();
        const SourceToken* last = nullptr;
        const bool braces = language == SourceLanguage::Cpp;
        int depth = 0;
        while (const SourceToken* token = peek())
        {
            const std::wstring_view value = mark(token);
            if (value == L"(" || (braces && value == L"{"))
                ++depth;
            if (value == L")" || (braces && value == L"}"))
                --depth;
            if (depth < 0 || (depth == 0 && value == L","))
                break;
            last = token;
            ++at;
        }
        return last ? source.slice(*first, *last) : std::wstring{};
    }

    export template<typename ReadLine, typename IsComment>
    [[nodiscard]] std::size_t continuationCount(const std::size_t line, const std::size_t start,
        const std::size_t lineCount, ReadLine readLine, IsComment isComment)
    {
        const std::size_t column = ClaFi::Syntax::columnAt(readLine(line), start);
        std::size_t next = line + 1;
        while (next < lineCount && isComment(next)
            && ClaFi::Syntax::indentColumns(readLine(next)) == column)
        {
            ++next;
        }
        return next - line - 1;
    }

    export template<typename Source>
    [[nodiscard]] std::size_t continuationCount(const Source& source, const SourceToken& tail)
    {
        return continuationCount(tail.line, tail.start, source.lineCount(),
            [&](const std::size_t at) { return source.line(at); },
            [&](const std::size_t at) { return source.kindOf(at) == LineKind::CommentOnly; });
    }

    export template<typename IsComment, typename Continuations>
    [[nodiscard]] std::size_t commentStartAbove(const std::size_t line, IsComment isComment,
        Continuations continuations)
    {
        std::size_t first = line;
        while (first != 0 && isComment(first - 1))
            --first;
        if (first != 0 && first != line)
            first = std::min(line, first + continuations(first - 1));
        return first;
    }

    export template<typename Source>
    [[nodiscard]] std::size_t commentStartAbove(const Source& source, const std::size_t line)
    {
        return commentStartAbove(line,
            [&source](std::size_t at) { return source.kindOf(at) == LineKind::CommentOnly; },
            [&source](const std::size_t at) -> std::size_t {
                const SourceToken* tail = source.trailingToken(at);
                return tail ? continuationCount(source, *tail) : 0;
            });
    }

    export [[nodiscard]] std::wstring declarationSlice(const std::vector<std::wstring>& lines,
        SourceLineTokens tokens, std::span<const std::size_t> firstTokens,
        const SourceToken& from, const SourceToken& to, SourceLanguage language, bool cutDirectives);

    export template<typename ReadLine>
    [[nodiscard]] std::wstring writtenDeclaration(ReadLine readLine, const std::size_t firstLine,
        const std::size_t lastLine, const std::size_t start, const std::size_t end)
    {
        const std::size_t indent = ClaFi::leadingBlanks(readLine(firstLine));
        std::wstring result;
        for (std::size_t line = firstLine; line <= lastLine; ++line)
        {
            std::wstring_view piece = readLine(line);
            if (line == lastLine)
                piece = piece.substr(0, end);
            if (line == firstLine)
                piece.remove_prefix(start);
            else
            {
                piece.remove_prefix(ClaFi::leadingBlanks(piece.substr(0, indent)));
                result += L'\n';
            }
            result += ClaFi::rightTrimmedView(piece, L" \t");
        }
        return result;
    }

    // **The first branch of a conditional is read**, and one whose condition is a plain 0 gives way
    // to the next; the branches after the one read are left out. A library declares the same
    // things in every branch as a rule, and reading one keeps the brackets the branches open
    // balanced.
    export class Branches
    {
    public:
        // A conditional's word - if, ifdef, ifndef, elif, elifdef, elifndef, else, endif - and
        // its condition; any other word is no conditional.
        void take(std::wstring_view word, std::wstring_view condition);
        [[nodiscard]] bool reading() const;
    private:
        struct Frame
        {
            bool outerReading{ true };
            bool reading{ true };
            bool taken{ false };
        };
    private:
        std::vector<Frame> m_frames;
    };

    export struct CommentMarks
    {
        std::size_t start;
        std::size_t end;
        std::wstring_view closer;
    };

    export [[nodiscard]] std::optional<CommentMarks> commentMarksAt(std::wstring_view text,
        std::size_t at, std::optional<SourceLanguage> language = std::nullopt);

    // One line of a comment cut in three: what stands before its words, the words, what after.
    export struct CommentLine
    {
        std::wstring lead;              // the code a trailing comment ends, the indent, the marks
        std::wstring words;
        std::wstring tail;              // the marks closing a block, and the blanks before them
        bool speaks{ true };            // false for a TODO, a separator, a mark standing alone
        bool opensParagraph{ false };   // the words start a paragraph of their own
        bool counted{ true };           // its comment is of a kind the hint format reads
    };

    export using CommentLines = std::vector<CommentLine>;
    export [[nodiscard]] CommentLine paragraphBreak(std::wstring_view lead);

    // One line of a comment's words, and the line of the comment it stands for.
    export struct CommentTextLine
    {
        std::wstring words;
        std::size_t line{ 0 };   // npos for the empty line ending a paragraph
    };

    export using CommentTextLines = std::vector<CommentTextLine>;

    // A comment's lines as the file holds them, cut into what each says. The comment opens at the
    // column given on the first line, and on every other line it is the line's whole. See README
    export [[nodiscard]] CommentLines cutComment(std::span<const std::wstring_view> lines,
        std::size_t start, SourceLanguage, HintFormat);
    // The words of the lines that speak, a line apiece, one empty line between two paragraphs.
    export [[nodiscard]] CommentTextLines textLinesOf(const CommentLines&);
    // The words of the lines that speak, a line apiece, a blank line between two paragraphs.
    export [[nodiscard]] std::wstring commentText(const CommentLines&);

    export template<typename Source>
    [[nodiscard]] std::wstring commentWords(const Source& source, const std::size_t first,
        const std::size_t end, const std::size_t start, const SourceLanguage language, const HintFormat format)
    {
        std::vector<std::wstring_view> lines;
        for (std::size_t i = first; i != end; ++i)
            lines.push_back(source.line(i));
        return commentText(cutComment(lines, start, language, format));
    }

    // Whether words opening a line of a comment start a part of it of their own: a doc command
    // such as @param, or a doc tag such as <summary>.
    export [[nodiscard]] bool opensPart(std::wstring_view words);
    // A comment line's lead without the brief's command or the summary's tag it may end with.
    export [[nodiscard]] std::wstring_view leadWithoutBrief(std::wstring_view lead);

    // A comment line's words with its separators taken out: a run of three or more of one mark
    // - ---, ===, ***, ~~~, ###, ___, +++ - draws a line and says nothing.
    export [[nodiscard]] std::wstring withoutSeparators(std::wstring_view words);

    export template<typename Source, typename Body, typename AppendLine>
    [[nodiscard]] Comment declarationComment(const Source& source, const std::size_t line,
        const std::wstring_view name, const SourceLanguage language, const HintRules& rules,
        Body body, AppendLine appendLine, const bool aboveCounts = true,
        const std::optional<std::size_t> fallback = {})
    {
        Comment comment;
        std::wstring trailingWords;
        if (const SourceToken* tail = source.trailingToken(line))
        {
            comment.trailing = withoutSeparators(body(source.text(*tail)));
            const std::size_t end = line + 1 + continuationCount(source, *tail);
            trailingWords = commentWords(source, line, end, tail->start, language, rules.format);
        }

        if (aboveCounts)
        {
            const auto gatherAbove = [&](const std::size_t end) {
                const std::size_t first = commentStartAbove(source, end);
                if (first != end)
                {
                    comment.aboveLine = first + 1;
                    for (std::size_t i = first; i != end; ++i)
                        appendLine(comment, i);
                }
                return first;
            };
            std::size_t end = line;
            std::size_t first = gatherAbove(end);
            if (comment.above.empty() && fallback && *fallback != line)
            {
                end = *fallback;
                first = gatherAbove(end);
            }
            if (first != end)
            {
                comment.text = commentWords(source, first, end, ClaFi::leadingBlanks(source.line(first)),
                    language, rules.format);
            }
        }
        if (comment.text.empty())
            comment.text = std::move(trailingWords);
        if (rules.seeLinks)
            comment.reference = cutReference(comment.text, name);
        return comment;
    }
}
