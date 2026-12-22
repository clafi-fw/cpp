module SeeDocs_App.Reading;

import SeeDocs_App.Notes;
import SeeDocs_App.Surface;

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
        void takePunctuation(std::vector<SourceToken>& tokens, const std::size_t index,
            const std::wstring_view line, std::size_t from, const std::size_t to, const bool pascal)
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

                SourceTokenKind kind = SourceTokenKind::Punctuator;
                std::size_t end = from + 1;
                if (std::iswdigit(current) != 0)
                {
                    kind = SourceTokenKind::Number;
                    if (pascal)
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
                takePunctuation(tokens, index, line, cursor, start, pascal);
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
                case Syntax::TokenKind::Operator:
                case Syntax::TokenKind::Punctuation:
                    takePunctuation(tokens, index, line, start, end, pascal);
                    continue;
                default:
                    break;
            }
            addSourceToken(tokens, kind, index, start, end);
        }
        if (reading)
            takePunctuation(tokens, index, line, cursor, line.size(), pascal);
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
                piece += L' ';
                at = std::min(token.end(), end);
            }
            piece += whole.substr(at, end - at);
            if (!result.empty())
                result += L' ';
            result += pascal ? std::wstring_view{ piece } : trimmed(piece);
        }
        return pascal ? ClaFi::trimAndCollapseWhitespace(result)
            : ClaFi::trimAndCollapseWhitespace(result, L" \t");
    }

    CommentLine paragraphBreak(const std::wstring_view lead)
    {
        return {
            .lead = std::wstring{ lead },
            .words = {},
            .tail = {},
            .includedInHint = false,
            .opensParagraph = true
        };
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

        // The marks a doc comment adds after the opening ones: stars, then ! and <.
        [[nodiscard]] std::size_t commentOpenerEnd(const std::wstring_view text, std::size_t at,
            const std::wstring_view closingDelimiter, const wchar_t repeated)
        {
            while (at < text.size() && text[at] == repeated
                && (closingDelimiter.empty() || !text.substr(at).starts_with(closingDelimiter)))
            {
                ++at;
            }
            if (at < text.size() && text[at] == L'!')
                ++at;
            if (at < text.size() && text[at] == L'<')
                ++at;
            return at;
        }

        [[nodiscard]] bool startsWithExactlyThreeSlashes(const std::wstring_view rest)
        {
            return rest.starts_with(k_tripleSlash)
                && !rest.substr(k_tripleSlash.size()).starts_with(L'/');
        }

        // Where the marks closing a block start in a text: at the closer, or at the stars and the
        // blanks standing right before it - the words end there.
        [[nodiscard]] std::size_t commentSuffixStart(const std::wstring_view text,
            const std::size_t close)
        {
            const std::wstring_view body = ClaFi::rightTrimmedView(text.substr(0, close), L"*");
            return ClaFi::rightTrimmedView(body, L" \t").size();
        }

        // Moves what the words open with into the lead and what they end with into the tail,
        // where those are marks: a brief's command, a summary's tags.
        void extractBriefAndSummaryMarkers(CommentLine& line)
        {
            const std::size_t blanks = ClaFi::countLeadingBlanks(line.words);
            const std::wstring_view words = std::wstring_view{ line.words }.substr(blanks);
            for (const std::wstring_view command : k_briefCommands)
            {
                if (!words.starts_with(command))
                    continue;
                const std::size_t after = command.size();
                if (after != words.size() && !ClaFi::isHorizontalBlank(words[after]))
                    continue;
                const std::size_t cut = blanks + after
                    + ClaFi::countLeadingBlanks(words.substr(std::min(after, words.size())));
                line.lead += line.words.substr(0, cut);
                line.words.erase(0, cut);
                line.opensParagraph = true;
                return;
            }
            if (ClaFi::startsWithIgnoringCase(words, k_summaryOpener))
            {
                const std::size_t cut = blanks + k_summaryOpener.size()
                    + ClaFi::countLeadingBlanks(words.substr(k_summaryOpener.size()));
                line.lead += line.words.substr(0, cut);
                line.words.erase(0, cut);
                line.opensParagraph = true;
            }
            const std::wstring_view left = rightTrimmed(line.words);
            if (ClaFi::endsWithIgnoringCase(left, k_summaryCloser))
            {
                const std::size_t cut =
                    commentSuffixStart(left, left.size() - k_summaryCloser.size());
                line.tail.insert(0, line.words.substr(cut));
                line.words.erase(cut);
            }
        }

        // A comment excluded by the hint format still separates paragraphs.
        void prepareHintLine(CommentLine& line)
        {
            if (!line.matchesHintFormat)
            {
                line.includedInHint = false;
                line.opensParagraph = true;
                return;
            }
            if (!line.includedInHint)
                return;
            const std::wstring_view trimmedWords = trimmedText(line.words);
            if (trimmedWords.starts_with(k_todo))
            {
                line.includedInHint = false;
                line.opensParagraph = false;
                return;
            }
            extractBriefAndSummaryMarkers(line);
            std::wstring cleaned = removeCommentSeparators(line.words);
            const bool separator = trimmedText(cleaned).empty() && !trimmedText(line.words).empty();
            if (separator)
            {
                line.includedInHint = false;
                line.opensParagraph = true;
                return;
            }
            line.words = std::move(cleaned);
            if (startsWithDocCommandOrTag(trimmedText(line.words)))
                line.opensParagraph = true;
            if (trimmedText(line.words).empty() && !line.tail.empty())
            {
                line.includedInHint = false;
                line.opensParagraph = true;
            }
        }

        // Keep relative indentation in code samples inside block comments.
        void extractCommonIndent(CommentLines& lines,
            const std::span<const std::size_t> unstarredLineIndices)
        {
            std::size_t commonIndent = std::wstring::npos;
            for (const std::size_t index : unstarredLineIndices)
            {
                const std::wstring& words = lines[index].words;
                if (!trimmedText(words).empty())
                    commonIndent = std::min(commonIndent, ClaFi::countLeadingBlanks(words));
            }
            if (commonIndent == std::wstring::npos)
                commonIndent = 0;
            for (const std::size_t index : unstarredLineIndices)
            {
                CommentLine& line = lines[index];
                const std::size_t cut =
                    std::min(commonIndent, ClaFi::countLeadingBlanks(line.words));
                line.lead = line.words.substr(0, cut);
                line.words.erase(0, cut);
            }
        }
    }

    std::optional<CommentOpener> commentOpenerAt(const std::wstring_view text,
        const std::size_t at, const std::optional<SourceLanguage> language)
    {
        if (at >= text.size())
            return std::nullopt;
        const std::wstring_view rest = text.substr(at);
        const auto marks = [&](const std::wstring_view opener,
            const std::wstring_view closingDelimiter, const wchar_t repeated) {
            return CommentOpener{
                at,
                commentOpenerEnd(text, at + opener.size(), closingDelimiter, repeated),
                closingDelimiter
            };
        };
        if (rest.starts_with(k_lineComment))
            return marks(k_lineComment, {}, L'/');
        if (language != SourceLanguage::Pascal && rest.starts_with(k_cppBlock))
            return marks(k_cppBlock, k_cppBlockEnd, L'*');
        if (language != SourceLanguage::Cpp)
        {
            if (rest.starts_with(k_pascalParen))
                return marks(k_pascalParen, k_pascalParenEnd, L'*');
            if (rest.starts_with(k_pascalBrace))
                return marks(k_pascalBrace, k_pascalBraceEnd, L'*');
        }
        return std::nullopt;
    }

    // ConditionalBranchStack

    void ConditionalBranchStack::processDirective(const std::wstring_view word,
        const std::wstring_view condition)
    {
        const bool zero = condition == L"0";
        if (word == L"if" || word == L"ifdef" || word == L"ifndef")
        {
            const bool outer = isBranchActive();
            const bool read = outer && !(word == L"if" && zero);
            m_frames.push_back({ .parentActive = outer, .active = read, .branchSelected = read });
            return;
        }
        if (m_frames.empty())
            return;
        ConditionalState& frame = m_frames.back();
        if (word == L"elif" || word == L"elifdef" || word == L"elifndef")
        {
            frame.active = frame.parentActive && !frame.branchSelected
                && !(word == L"elif" && zero);
            frame.branchSelected = frame.branchSelected || frame.active;
        }
        else if (word == L"else")
        {
            frame.active = frame.parentActive && !frame.branchSelected;
            frame.branchSelected = true;
        }
        else if (word == L"endif")
        {
            m_frames.pop_back();
        }
    }

    bool ConditionalBranchStack::isBranchActive() const
    {
        return m_frames.empty() || m_frames.back().active;
    }

    // **A comment opens on the first line at the column given**; on the others it opens where the
    // line does, or carries on the block a line before left open. A line comment's marks are its
    // slashes and the ! and the < a doc comment adds; a block's are its opener, the stars after
    // it and those dressing a line inside it, and its closer.
    CommentLines parseCommentLines(const std::span<const std::wstring_view> lines,
        const std::size_t start, const SourceLanguage language, const HintFormat format)
    {
        CommentLines result;
        std::wstring_view closingDelimiter;   // Empty outside a block comment.
        bool blockMatchesHintFormat = true;
        std::vector<std::size_t> unstarredLineIndices;
        for (std::size_t i = 0; i != lines.size(); ++i)
        {
            const std::wstring_view line = rightTrimmed(lines[i]);
            CommentLine entry;
            if (closingDelimiter.empty())
            {
                const std::size_t at = i == 0 ? start : ClaFi::countLeadingBlanks(line);
                const auto opener = commentOpenerAt(line, at, language);
                if (!opener)
                {
                    entry.lead = std::wstring{ line };
                    entry.includedInHint = false;
                    entry.opensParagraph = true;
                    result.push_back(std::move(entry));
                    continue;
                }
                std::size_t commentTextStart = opener->end;
                if (commentTextStart < line.size()
                    && ClaFi::isHorizontalBlank(line[commentTextStart]))
                    ++commentTextStart;
                const std::wstring_view body = line.substr(commentTextStart);
                entry.lead = std::wstring{ line.substr(0, commentTextStart) };
                entry.words = std::wstring{ body };
                entry.matchesHintFormat = format == HintFormat::AnyComment
                    || startsWithExactlyThreeSlashes(line.substr(at));
                if (!opener->closingDelimiter.empty())
                {
                    entry.opensParagraph = !result.empty();
                    const std::size_t close = body.find(opener->closingDelimiter);
                    if (close == std::wstring_view::npos)
                    {
                        closingDelimiter = opener->closingDelimiter;
                        blockMatchesHintFormat = entry.matchesHintFormat;
                        unstarredLineIndices.clear();
                        if (trimmedText(body).empty())
                        {
                            entry.includedInHint = false;
                            entry.opensParagraph = true;
                        }
                    }
                    else
                    {
                        const std::size_t cut = commentSuffixStart(body, close);
                        entry.words = std::wstring{ body.substr(0, cut) };
                        entry.tail = std::wstring{ body.substr(cut) };
                    }
                }
            }
            else
            {
                entry.matchesHintFormat = blockMatchesHintFormat;
                const std::size_t close = line.find(closingDelimiter);
                const std::size_t end = close == std::wstring_view::npos
                    ? line.size()
                    : commentSuffixStart(line, close);
                const std::wstring_view inside = line.substr(0, end);
                const std::size_t at = ClaFi::countLeadingBlanks(inside);
                if (at < inside.size() && inside[at] == L'*')
                {
                    std::size_t commentTextStart = at;
                    while (commentTextStart < inside.size() && inside[commentTextStart] == L'*')
                        ++commentTextStart;
                    if (commentTextStart < inside.size()
                        && ClaFi::isHorizontalBlank(inside[commentTextStart]))
                        ++commentTextStart;
                    entry.lead = std::wstring{ inside.substr(0, commentTextStart) };
                    entry.words = std::wstring{ inside.substr(commentTextStart) };
                }
                else
                {
                    unstarredLineIndices.push_back(result.size());
                    entry.words = std::wstring{ inside };
                }
                entry.tail = std::wstring{ line.substr(end) };
                if (close != std::wstring_view::npos)
                {
                    closingDelimiter = {};
                    result.push_back(std::move(entry));
                    extractCommonIndent(result, unstarredLineIndices);
                    unstarredLineIndices.clear();
                    continue;
                }
            }
            result.push_back(std::move(entry));
        }
        extractCommonIndent(result, unstarredLineIndices);
        for (CommentLine& entry : result)
            prepareHintLine(entry);
        // Skip TODO lines until the paragraph or comment block ends.
        bool todo = false;
        for (CommentLine& entry : result)
        {
            if (!entry.includedInHint && !entry.opensParagraph)
            {
                todo = entry.tail.empty();
                continue;
            }
            const bool ends = entry.opensParagraph || !entry.includedInHint
                || trimmedText(entry.words).empty();
            if (todo && !ends)
            {
                entry.includedInHint = false;
                todo = entry.tail.empty();
            }
            else
            {
                todo = false;
            }
        }
        return result;
    }

    // Skip TODOs and separate code from prose even without an intervening blank line.
    CommentTextLines extractHintLines(const CommentLines& lines)
    {
        CommentTextLines result;
        bool parted = false;
        bool afterCode = false;
        for (std::size_t i = 0; i != lines.size(); ++i)
        {
            const CommentLine& line = lines[i];
            if (!line.includedInHint || trimmedText(line.words).empty())
            {
                parted = parted || line.includedInHint || line.opensParagraph;
                continue;
            }
            const bool code = isCodeLine(line.words);
            const bool apart = parted || line.opensParagraph || code != afterCode;
            if (!result.empty() && apart)
                result.push_back({ .words = {}, .commentLineIndex = std::wstring::npos });
            parted = false;
            afterCode = code;
            result.push_back({ .words = line.words, .commentLineIndex = i });
        }
        return result;
    }

    std::wstring commentText(const CommentLines& lines)
    {
        std::wstring result;
        for (const CommentTextLine& line : extractHintLines(lines))
        {
            if (!result.empty() || line.commentLineIndex == std::wstring::npos)
                result += L'\n';
            result += line.words;
        }
        return result;
    }

    // A doc command is @ or \\ and a letter or a brace; a doc tag opens with < and a tag's name,
    // or </ and one.
    bool startsWithDocCommandOrTag(const std::wstring_view words)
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
            if (!ClaFi::startsWithIgnoringCase(tag, name))
                return false;
            const wchar_t after = tag.size() > name.size() ? tag[name.size()] : L'>';
            return after == L'>' || after == L' ' || after == L'/';
        });
    }

    // The blanks before the mark stay: they part it from the dressing, and so the words from it.
    std::wstring_view leadWithoutBrief(const std::wstring_view lead)
    {
        const std::wstring_view trimmedLead = rightTrimmed(lead);
        for (const std::wstring_view command : k_briefCommands)
        {
            if (trimmedLead.ends_with(command))
                return lead.substr(0, trimmedLead.size() - command.size());
        }
        if (ClaFi::endsWithIgnoringCase(trimmedLead, k_summaryOpener))
            return lead.substr(0, trimmedLead.size() - k_summaryOpener.size());
        return lead;
    }

    // The blanks around a separator fold into one, which stands only between words.
    std::wstring removeCommentSeparators(const std::wstring_view words)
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
