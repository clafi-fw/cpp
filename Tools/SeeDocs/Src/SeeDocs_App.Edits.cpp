module SeeDocs_App.Edits;

import SeeDocs_App.Notes;
import SeeDocs_App.Reading;
import SeeDocs_App.Surface;

import ClaFi.Core.Syntax.Indent;
import ClaFi.Core.Syntax.Languages;
import ClaFi.Core.Syntax.Lexer;
import ClaFi.Core.Syntax.Types;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace SeeDocs_App
{
    using namespace ClaFi;

    namespace
    {
        constexpr std::wstring_view k_noteExtension = L".md";
        constexpr std::wstring_view k_lineComment = L"//";
        constexpr std::wstring_view k_newMarks = L"///";   // what a comment written new opens with
        constexpr std::wstring_view k_blockComment = L"/*";
        constexpr std::wstring_view k_seeWord = L"See";
        constexpr std::wstring_view k_todo = L"TODO";
        constexpr std::wstring_view k_templateWord = L"template";
        constexpr std::size_t k_nameReach = 3;      // the lines a declaration's name is looked on
        constexpr std::size_t k_prefixReach = 12;   // the lines a template head is looked up over
        constexpr std::size_t k_footnoteLevel = 2;  // the level a new footnote's heading takes
        constexpr wchar_t k_noteJoin = L'-';        // between the words of a note's stem

        // Files

        // One line of a text file and the end it had.
        struct FileLine
        {
            std::wstring text;
            bool carriageReturn{ false };   // ended in CR LF rather than LF
        };

        // A text file as its lines, with the byte order mark it opened with.
        struct FileLines
        {
            std::vector<FileLine> lines;
            bool byteOrderMark{ false };
            bool endsWithLineEnd{ true };
            bool utf8{ true };   // the bytes read as UTF-8, so writing them gives them back
        };

        [[nodiscard]] std::optional<FileLines> readLines(const std::filesystem::path& path,
            std::error_code& error)
        {
            Utf8File input;
            error = readUtf8File(path, input);
            if (error)
                return std::nullopt;
            FileLines result;
            result.byteOrderMark = input.hasBom;
            result.utf8 = input.valid();
            forEachLine(std::wstring_view{ input.text }, [&](const std::wstring_view line,
                const std::wstring_view separator) {
                result.lines.push_back({ std::wstring{ line }, separator.size() == 2 });
                result.endsWithLineEnd = !separator.empty();
            }, FinalEmptyLine::Omit);
            return result;
        }

        [[nodiscard]] std::error_code writeLines(const std::filesystem::path& path, const FileLines& file)
        {
            if (!file.utf8)
                return std::make_error_code(std::errc::illegal_byte_sequence);
            std::wstring text;
            for (std::size_t i = 0; i != file.lines.size(); ++i)
            {
                text += file.lines[i].text;
                const bool last = i + 1 == file.lines.size();
                if (last && !file.endsWithLineEnd)
                    break;
                if (file.lines[i].carriageReturn)
                    text += L'\r';
                text += L'\n';
            }
            std::string bytes = toUtf8(text);
            if (file.byteOrderMark)
                bytes.insert(0, k_utf8Bom);
            return writeFileBytes(path, bytes);
        }

        // A line put in beside another takes that line's end.
        [[nodiscard]] FileLine lineBeside(const FileLines& file, const std::size_t index,
            std::wstring text)
        {
            bool carriageReturn = false;
            if (!file.lines.empty())
                carriageReturn = file.lines[std::min(index, file.lines.size() - 1)].carriageReturn;
            return { .text = std::move(text), .carriageReturn = carriageReturn };
        }

        [[nodiscard]] std::wstring indentText(const std::wstring_view line)
        {
            return std::wstring{ line.substr(0, ClaFi::countLeadingBlanks(line)) };
        }

        [[nodiscard]] std::wstring withoutTrailingBlanks(std::wstring_view text)
        {
            return std::wstring{ ClaFi::rightTrimmedView(text, L" \t") };
        }

        [[nodiscard]] Lines textsOf(const std::vector<FileLine>& lines, const std::size_t start,
            const std::size_t end)
        {
            Lines texts;
            for (std::size_t i = start; i < end; ++i)
                texts.push_back(lines[i].text);
            return texts;
        }

        // Footnotes

        // Whether a word opening a line would read as markup there - a bullet's dash, a heading's
        // marks, a TODO, a doc command or tag.
        [[nodiscard]] bool opensMarkup(const std::wstring_view word)
        {
            if (word == L"-" || word.starts_with(k_todo) || startsWithDocCommandOrTag(word))
                return true;
            return !word.empty() && word.find_first_not_of(L'#') == std::wstring_view::npos;
        }

        // The words broken into lines no wider than the line width, the first line opening with
        // its prefix and every other with the rest prefix. A word that would open a line as
        // markup goes down with the word before it.
        [[nodiscard]] Lines wrapped(const std::wstring_view words, const std::wstring_view first,
            const std::wstring_view rest)
        {
            std::vector<std::wstring_view> pieces;
            std::size_t start = 0;
            while (start < words.size())
            {
                const std::size_t space = words.find(L' ', start);
                const std::size_t end = space == std::wstring_view::npos ? words.size() : space;
                if (end != start)
                    pieces.push_back(words.substr(start, end - start));
                start = end + 1;
            }
            // A See ending the words is one piece: a reference stands on one line.
            if (pieces.size() >= 2 && pieces[pieces.size() - 2] == k_seeWord)
            {
                const std::wstring_view see = pieces[pieces.size() - 2];
                const std::wstring_view stem = pieces.back();
                pieces.pop_back();
                pieces.back() = std::wstring_view{ see.data(),
                    static_cast<std::size_t>(stem.data() + stem.size() - see.data()) };
            }

            Lines result;
            std::vector<std::wstring_view> line;
            const auto columnsWith = [&](const std::wstring_view word) {
                const std::wstring_view prefix = result.empty() ? first : rest;
                constexpr auto tabs = Syntax::TabWidth::Fixed;
                std::size_t columns = Syntax::columnAt(prefix, prefix.size(), tabs);
                for (const std::wstring_view piece : line)
                    columns = Syntax::columnAt(piece, piece.size(), tabs, columns) + 1;
                return Syntax::columnAt(word, word.size(), tabs, columns);
            };
            const auto flush = [&]() {
                std::wstring text{ result.empty() ? first : rest };
                for (std::size_t i = 0; i != line.size(); ++i)
                {
                    if (i != 0)
                        text += L' ';
                    text += line[i];
                }
                result.push_back(std::move(text));
                line.clear();
            };
            for (const std::wstring_view piece : pieces)
            {
                if (line.empty() || columnsWith(piece) <= k_lineColumns)
                {
                    line.push_back(piece);
                    continue;
                }
                if (opensMarkup(piece) && line.size() > 1)
                {
                    const std::wstring_view carried = line.back();
                    line.pop_back();
                    flush();
                    line.push_back(carried);
                }
                else
                    flush();
                line.push_back(piece);
            }
            if (!line.empty())
                flush();
            return result;
        }

        void appendBlock(Lines& lines, const NoteBlock& block, const std::wstring_view first,
            const std::wstring_view rest, const std::wstring_view blank)
        {
            switch (block.kind)
            {
                case NoteBlockKind::Blank:
                    lines.emplace_back(blank);
                    break;
                case NoteBlockKind::Heading:
                case NoteBlockKind::Code:
                    lines.push_back(withoutTrailingBlanks(std::wstring{ first } + block.flowed));
                    break;
                case NoteBlockKind::Bullet:
                {
                    const std::wstring_view words =
                        std::wstring_view{ block.flowed }.substr(k_bulletMark.size());
                    const std::wstring bulletFirst = std::wstring{ first } + std::wstring{ k_bulletMark };
                    const std::wstring bulletRest = std::wstring{ rest } + std::wstring{ k_bulletFollow };
                    for (std::wstring& line : wrapped(words, bulletFirst, bulletRest))
                        lines.push_back(std::move(line));
                    break;
                }
                case NoteBlockKind::Paragraph:
                    for (std::wstring& line : wrapped(block.flowed, first, rest))
                        lines.push_back(std::move(line));
                    break;
            }
        }

        // The edited words as a section's body. A paragraph or a bullet that reads as one of the
        // original's did takes that one's lines; any other is wrapped.
        [[nodiscard]] Lines bodyLines(const std::wstring_view flowed, const Lines& original)
        {
            std::map<std::wstring, std::deque<Lines>> kept;
            for (const NoteBlock& block : noteBlocks(original))
            {
                if (block.kind == NoteBlockKind::Paragraph || block.kind == NoteBlockKind::Bullet)
                {
                    const auto lines = std::span{ original }.subspan(block.first,
                        block.end - block.first);
                    kept[block.flowed].emplace_back(lines.begin(), lines.end());
                }
            }
            Lines result;
            for (const NoteBlock& block : noteBlocks(splitLines(flowed)))
            {
                if (block.kind == NoteBlockKind::Paragraph || block.kind == NoteBlockKind::Bullet)
                {
                    const auto found = kept.find(block.flowed);
                    if (found != kept.end() && !found->second.empty())
                    {
                        for (std::wstring& line : found->second.front())
                            result.push_back(std::move(line));
                        found->second.pop_front();
                        continue;
                    }
                }
                appendBlock(result, block, {}, {}, {});
            }
            trimBlankLines(result);
            return result;
        }

        // Refuses a body a page could not read back as one section of that level.
        [[nodiscard]] Refusal checkBody(const Lines& body, const std::size_t level)
        {
            if (body.empty())
                return L"A footnote holds words. Write some, or press Escape to leave it.";
            for (const std::wstring& line : body)
            {
                const std::size_t inner = headingLevel(line);
                if (inner != 0 && inner <= level)
                {
                    return L"A heading of " + std::wstring(inner, L'#')
                        + L" would end the footnote. Headings inside it take "
                        + std::wstring(level + 1, L'#') + L" or more.";
                }
            }
            return {};
        }

        [[nodiscard]] std::optional<SectionRange> sectionRange(const FileLines& file,
            const std::wstring_view anchor, const std::size_t endLevel = 0)
        {
            return nextSection(0, file.lines.size(), [&file](std::size_t i) -> std::wstring_view {
                return file.lines[i].text;
            }, anchor, endLevel);
        }

        [[nodiscard]] std::filesystem::path notePath(const Notes& notes,
            const std::wstring_view note)
        {
            return notes.folder() / (std::wstring{ note } + std::wstring{ k_noteExtension });
        }

        // A note's lines before any section: its title and the blank under it.
        [[nodiscard]] FileLines newNote(Notes& notes, const std::wstring_view note)
        {
            bool carriageReturn = false;
            if (!notes.stems().empty())
            {
                std::error_code error;
                const std::optional<FileLines> first = readLines(notePath(notes,
                    notes.stems().front()), error);
                carriageReturn = first && !first->lines.empty()
                    && first->lines.front().carriageReturn;
            }
            std::wstring title{ note };
            std::ranges::replace(title, k_noteJoin, L' ');
            FileLines file;
            file.lines.push_back({ .text = L"# " + title, .carriageReturn = carriageReturn });
            file.lines.push_back({ .text = {}, .carriageReturn = carriageReturn });
            return file;
        }

        // Comments in a source file

        // What a line of a source file is to a reader of its comments.
        struct SourceLine
        {
            LineKind kind{ LineKind::Blank };
            std::size_t trailingCommentStart{ std::wstring::npos };
            bool isDirective{ false };
            bool startsInsideBlockComment{ false };
            int parenthesisBalance{};
        };

        using SourceLines = std::vector<SourceLine>;

        [[nodiscard]] SourceLine sourceLineOf(const SourceLineTokens tokens, const bool insideComment,
            const std::wstring_view text)
        {
            SourceLine line{
                .kind = sourceLineKind(tokens, insideComment),
                .startsInsideBlockComment = insideComment
            };
            if (line.kind != LineKind::Code)
            {
                return line;
            }
            line.isDirective = std::ranges::all_of(tokens, [](const SourceToken& token) {
                return token.type == SourceTokenKind::Directive || token.type == SourceTokenKind::Comment;
            });
            for (const SourceToken& token : tokens)
            {
                if (token.type != SourceTokenKind::Punctuator)
                    continue;
                if (text[token.start] == L'(')
                    ++line.parenthesisBalance;
                else if (text[token.start] == L')')
                    --line.parenthesisBalance;
            }
            if (tokens.back().type == SourceTokenKind::Comment)
            {
                line.trailingCommentStart = tokens.back().start;
            }
            return line;
        }

        [[nodiscard]] SourceLines sourceLinesOf(const FileLines& file,
            const SourceLanguage language)
        {
            const Syntax::Language& syntax = language == SourceLanguage::Pascal
                ? Syntax::Languages::Pascal
                : Syntax::Languages::Cpp;
            Syntax::LineState state{};
            Syntax::StateStrings strings;
            Syntax::Tokens lexed;
            std::vector<SourceToken> tokens;
            SourceLines result;
            result.reserve(file.lines.size());
            for (const FileLine& fileLine : file.lines)
            {
                const bool insideComment = state.mode == Syntax::Mode::BlockComment;
                lexed.clear();
                tokens.clear();
                state = Syntax::lexLine(syntax, fileLine.text, state, strings, &lexed,
                    Syntax::TokenMode::WithIdentifiers);
                // Editing needs the original positions in every branch.
                readSourceTokens(tokens, result.size(), fileLine.text, lexed, language, true,
                    [](const SourceToken&) {
                        return true;
                    });
                result.push_back(sourceLineOf(tokens, insideComment, fileLine.text));
            }
            return result;
        }

        // The comment lines under a line that carry on the comment ending it: those opening in its
        // column.
        [[nodiscard]] std::size_t trailingCommentContinuationCount(const FileLines& file,
            const SourceLines& lines, const std::size_t line)
        {
            if (lines[line].trailingCommentStart == std::wstring::npos)
                return 0;
            return continuationCount(line, lines[line].trailingCommentStart, lines.size(),
                [&](const std::size_t at) -> std::wstring_view { return file.lines[at].text; },
                [&](const std::size_t at) { return lines[at].kind == LineKind::CommentOnly; });
        }

        // The first of the comment lines touching the line from above that are its own, the
        // lines carrying on a comment that ends a line above them passed over - and the rest of a
        // block a line of code opened; the line where none.
        [[nodiscard]] std::size_t leadingCommentStartLine(const FileLines& file,
            const SourceLines& lines, const std::size_t line)
        {
            std::size_t first = commentStartAbove(line,
                [&lines](std::size_t at) { return lines[at].kind == LineKind::CommentOnly; },
                [&file, &lines](std::size_t at) {
                    return trailingCommentContinuationCount(file, lines, at);
                });
            while (first != line && lines[first].startsInsideBlockComment)
                ++first;
            return first;
        }

        // Whether a line opens a template head, after the words export or a macro sets before it.
        [[nodiscard]] bool opensTemplateHead(const std::wstring_view line)
        {
            std::wstring_view words = trimmed(line);
            while (!words.empty())
            {
                if (words.starts_with(k_templateWord))
                {
                    const std::wstring_view rest = trimmed(words.substr(k_templateWord.size()));
                    if (rest.starts_with(L'<'))
                        return true;
                }
                const std::size_t end = Syntax::endOfName(words, 0, Syntax::Languages::Cpp);
                if (end == 0)
                    return false;
                words = trimmed(words.substr(end));
            }
            return false;
        }

        // Whether a line can stand in a declaration's prefix above it - a template head, its
        // requires clause, a head running on - rather than end a statement of its own.
        [[nodiscard]] bool continuesPrefix(const std::wstring_view line)
        {
            const std::wstring_view words = trimmed(line);
            return !words.empty() && !words.starts_with(k_lineComment) && !words.ends_with(L';')
                && !words.ends_with(L'{') && !words.ends_with(L'}');
        }

        // The line a declaration's template head opens on, the head and its requires clause
        // running down to the declaration; the declaration's own line where it has none.
        [[nodiscard]] std::size_t templateHeadStartLine(const FileLines& file,
            const std::size_t line)
        {
            std::size_t at = line;
            while (at != 0 && line - at < k_prefixReach
                && continuesPrefix(file.lines[at - 1].text))
            {
                --at;
                if (opensTemplateHead(file.lines[at].text))
                    return at;
            }
            return line;
        }

        // A line holding a Delphi attribute alone - [Weak], [Ref] - which a declaration under it
        // reads its comments from.
        [[nodiscard]] bool isAttributeLine(const FileLines& file, const SourceLines& lines,
            const std::size_t line)
        {
            const std::wstring_view text = file.lines[line].text;
            const std::wstring_view words =
                trimmed(text.substr(0, lines[line].trailingCommentStart));
            return words.starts_with(L'[') && words.ends_with(L']');
        }

        // Whether the name stands in the text, blanks aside - operator == is operator==.
        [[nodiscard]] bool containsNameIgnoringBlanks(const std::wstring_view text,
            const std::wstring_view name)
        {
            std::wstring packed;
            for (const wchar_t current : text)
            {
                if (!ClaFi::isHorizontalBlank(current))
                    packed += current;
            }
            std::wstring packedName;
            for (const wchar_t current : name)
            {
                if (!ClaFi::isHorizontalBlank(current))
                    packedName += current;
            }
            return packed.find(packedName) != std::wstring::npos;
        }

        // Where a comment the hint is read from stands to its declaration.
        enum class CommentPlace
        {
            None,       // the declaration has none
            Trailing,   // on the declaration's line, with the lines carrying it on
            Above,      // the comment lines touching the declaration from above
            Body        // under a Delphi routine's header in the implementation
        };

        // A comment as the file holds it: where it stands, its lines cut, and all it says.
        struct FoundComment
        {
            CommentPlace place{ CommentPlace::None };
            std::size_t first{ 0 };   // the file's line it starts on
            CommentLines lines;
            std::wstring words;       // every word, a See included
        };

        [[nodiscard]] FoundComment parseSourceComment(const FileLines& file,
            const CommentPlace place, const std::size_t first, const std::size_t end,
            const std::size_t start, const SourceLanguage language, const HintFormat format)
        {
            std::vector<std::wstring_view> views;
            for (std::size_t i = first; i != end; ++i)
                views.push_back(file.lines[i].text);
            FoundComment found{ .place = place, .first = first };
            found.lines = parseCommentLines(views, start, language, format);
            found.words = commentText(found.lines);
            return found;
        }

        // **A Delphi routine's body comment** runs from its first comment line down over blank
        // lines and directives to its last comment line; those lines part its paragraphs.
        [[nodiscard]] std::optional<FoundComment> bodyComment(const FileLines& file,
            const SourceLines& lines, const std::size_t from, const HintFormat format)
        {
            if (from >= lines.size() || lines[from].kind != LineKind::CommentOnly)
                return std::nullopt;
            std::size_t last = from;
            for (std::size_t i = from; i < lines.size(); ++i)
            {
                const SourceLine& line = lines[i];
                if (line.kind == LineKind::CommentOnly)
                    last = i;
                else if (line.kind != LineKind::Blank && !line.isDirective)
                    break;
            }
            FoundComment found{ .place = CommentPlace::Body, .first = from };
            std::size_t at = from;
            while (at <= last)
            {
                if (lines[at].kind != LineKind::CommentOnly)
                {
                    found.lines.push_back(paragraphBreak(file.lines[at].text));
                    ++at;
                    continue;
                }
                std::size_t end = at;
                while (end <= last && lines[end].kind == LineKind::CommentOnly)
                    ++end;
                const FoundComment run = parseSourceComment(file, CommentPlace::Body, at, end,
                    ClaFi::countLeadingBlanks(file.lines[at].text), SourceLanguage::Pascal, format);
                found.lines.insert(found.lines.end(), run.lines.begin(), run.lines.end());
                at = end;
            }
            found.words = commentText(found.lines);
            return found;
        }

        // A declaration as the file holds it, read the way the readers read it.
        struct FoundDeclaration
        {
            std::size_t line{ 0 };      // where its comment on the line is read - its attributes'
            std::size_t head{ 0 };      // the line a comment above it stands over
            std::wstring code;          // the line's code, the comment and the blanks before it off
            FoundComment comment;       // the one the hint is read from
            bool aboveTaken{ false };   // a comment above it says other words than the hint
            bool attributed{ false };   // Delphi attributes stand on the lines over it
        };

        // **The comment above comes before the one on the line** when it says any words, as the
        // readers take them; a comment on the line that says none is no place for words. A C++
        // declaration with no comment right above it reads the one above its template head.
        [[nodiscard]] std::optional<FoundDeclaration> locateDeclaration(const FileLines& file,
            const SourceLines& lines, const CommentSite& site, const SourceLanguage language,
            const HintRules rules)
        {
            if (site.place.line == 0 || site.place.line > file.lines.size())
                return std::nullopt;
            const std::size_t declared = site.place.line - 1;
            const std::wstring name = withoutArguments(bareName(site.name));
            const std::size_t reach = std::min(declared + k_nameReach, file.lines.size());
            bool named = false;
            for (std::size_t i = declared; i < reach && !named; ++i)
                named = containsNameIgnoringBlanks(file.lines[i].text, name);
            if (!named)
                return std::nullopt;

            FoundDeclaration found;
            std::size_t line = declared;
            if (language == SourceLanguage::Pascal)
            {
                while (line != 0 && isAttributeLine(file, lines, line - 1))
                    --line;
            }
            found.line = line;
            found.head = line;
            found.attributed = line != declared;
            const std::wstring& text = file.lines[line].text;
            std::optional<FoundComment> trailing;
            if (const std::size_t start = lines[line].trailingCommentStart;
                start != std::wstring::npos)
            {
                found.code = withoutTrailingBlanks(std::wstring_view{ text }.substr(0, start));
                const std::size_t end =
                    line + 1 + trailingCommentContinuationCount(file, lines, line);
                trailing = parseSourceComment(file, CommentPlace::Trailing, line, end, start,
                    language, rules.format);
            }
            else
            {
                found.code = withoutTrailingBlanks(text);
            }
            if (site.comment && site.comment->readAt != 0)
            {
                const std::optional<FoundComment> body = bodyComment(file, lines,
                    site.comment->readAt - 1, rules.format);
                if (!body)
                    return std::nullopt;
                found.comment = *body;
                return found;
            }

            std::optional<FoundComment> above;
            if (site.readsAbove)
            {
                std::size_t end = line;
                std::size_t first = leadingCommentStartLine(file, lines, line);
                if (first == line && language == SourceLanguage::Cpp)
                {
                    found.head = templateHeadStartLine(file, line);
                    end = found.head;
                    first = leadingCommentStartLine(file, lines, found.head);
                }
                if (first != end)
                {
                    above = parseSourceComment(file, CommentPlace::Above, first, end,
                        ClaFi::countLeadingBlanks(file.lines[first].text), language, rules.format);
                }
            }
            const auto says = [](const std::optional<FoundComment>& comment) {
                return comment && !comment->words.empty();
            };
            const bool fromLine = !says(above) && says(trailing);
            if (fromLine)
            {
                found.comment = *trailing;
                found.aboveTaken = above.has_value();
            }
            else if (above)
            {
                found.comment = *above;
            }
            return found;
        }

        // What a reader takes from a comment: the hint, and the See cut off it in the SeeLinks
        // syntax.
        struct ParsedHint
        {
            std::wstring text;
            std::optional<Reference> reference;
            std::wstring seeClause;
        };

        // Words that only name the declaration are a label, which says nothing.
        [[nodiscard]] ParsedHint parseHint(const FoundComment& comment,
            const std::wstring_view name, const SourceLanguage language, const HintRules rules)
        {
            ParsedHint parsedHint{ .text = comment.words };
            if (comment.place == CommentPlace::None || comment.place == CommentPlace::Body)
                return parsedHint;
            if (rules.seeLinks)
            {
                parsedHint.reference = cutReference(parsedHint.text, name);
                if (parsedHint.reference)
                    parsedHint.seeClause = trimAndCollapseWhitespace(
                        std::wstring_view{ comment.words }.substr(parsedHint.text.size()),
                        L" \t\n");
            }
            const std::wstring_view bare = bareName(name);
            const bool label = language == SourceLanguage::Pascal
                ? equalIgnoringCase(parsedHint.text, bare)
                : parsedHint.text == bare;
            if (label)
                parsedHint.text.clear();
            return parsedHint;
        }

        // The words as blocks of a note, the blank ones left out and the blanks inside a paragraph
        // or a bullet folded, as a rewrap leaves them: what two texts are compared by.
        [[nodiscard]] Lines blockWords(const std::wstring_view text)
        {
            Lines result;
            for (const NoteBlock& block : noteBlocks(splitLines(text)))
            {
                const bool flows = block.kind == NoteBlockKind::Paragraph
                    || block.kind == NoteBlockKind::Bullet;
                if (block.kind != NoteBlockKind::Blank)
                    result.push_back(flows
                        ? trimAndCollapseWhitespace(block.flowed, L" \t\n") : block.flowed);
            }
            return result;
        }

        // The words ending with the See: on the last paragraph's end, or as a paragraph of its own
        // after a bullet or code.
        [[nodiscard]] std::wstring withSee(const std::wstring& words, const std::wstring& seeClause)
        {
            if (seeClause.empty())
                return words;
            if (words.empty())
                return seeClause;
            const NoteBlocks blocks = noteBlocks(splitLines(words));
            const bool paragraph = !blocks.empty()
                && blocks.back().kind == NoteBlockKind::Paragraph;
            return words + (paragraph ? L" " : L"\n\n") + seeClause;
        }

        // The words broken into lines under the leads given, each paragraph and bullet at the line
        // width, code as written, a paragraph's end the blank lead.
        [[nodiscard]] Lines wordLines(const std::wstring_view words, const std::wstring_view first,
            const std::wstring_view rest, const std::wstring_view blank)
        {
            Lines result;
            for (const NoteBlock& block : noteBlocks(splitLines(words)))
            {
                if (block.kind == NoteBlockKind::Blank && result.empty())
                    continue;
                appendBlock(result, block, result.empty() ? first : rest, rest, blank);
            }
            while (!result.empty() && result.back() == blank)
                result.pop_back();
            return result;
        }

        // A run of a comment's lines in one shape: lines of one line comment's marks, or one
        // block from its opener to its closer.
        struct CommentSegment
        {
            std::size_t first{ 0 };
            std::size_t end{ 0 };
            bool isBlockComment{ false };
            std::wstring firstLinePrefix;
            std::wstring continuationPrefix;
            std::wstring blankLinePrefix;
            std::wstring lastHintLineSuffix;
            bool firstHintLineHasOpener{ false };
        };

        using CommentSegments = std::vector<CommentSegment>;

        // The marks a lead opens a comment with past its indent; none for a line inside a block.
        [[nodiscard]] std::optional<CommentOpener> commentOpenerAfterIndent(
            const std::wstring_view lead)
        {
            return commentOpenerAt(lead, ClaFi::countLeadingBlanks(lead));
        }

        [[nodiscard]] bool hasHintText(const CommentLine& line)
        {
            return line.includedInHint && !isBlank(line.words);
        }

        // The lead a line inside a segment takes where no later line of it shows one, made after
        // its first line's: the slashes again, a block's dressing star, or blanks setting the
        // words in under the first line's.
        [[nodiscard]] std::wstring inferContinuationPrefix(const std::wstring_view lead)
        {
            const std::optional<CommentOpener> marks = commentOpenerAfterIndent(lead);
            if (!marks)
                return std::wstring{ lead };
            const std::wstring_view opener = lead.substr(marks->start, marks->end - marks->start);
            const std::wstring before{ lead.substr(0, marks->start) };
            if (marks->closingDelimiter.empty())
                return before + std::wstring{ opener } + L" ";
            if (opener.starts_with(L"/**") || opener.starts_with(L"/*!"))
                return before + L" * ";
            return before + std::wstring(opener.size() + 1, L' ');
        }

        // The comment's lines cut into segments, and the segment each line is in.
        [[nodiscard]] CommentSegments splitCommentIntoSegments(const CommentLines& lines,
            std::vector<std::size_t>& segmentIndexByLine)
        {
            CommentSegments segments;
            segmentIndexByLine.assign(lines.size(), 0);
            bool insideBlock = false;
            std::wstring lineMarks;   // the marks of the line comment the last segment is made of
            for (std::size_t i = 0; i != lines.size(); ++i)
            {
                const CommentLine& line = lines[i];
                const std::optional<CommentOpener> marks = insideBlock
                    ? std::nullopt
                    : commentOpenerAfterIndent(line.lead);
                bool opens = !insideBlock;
                if (marks && marks->closingDelimiter.empty())
                {
                    const std::wstring own = line.lead.substr(marks->start,
                        marks->end - marks->start);
                    opens = segments.empty() || segments.back().isBlockComment || own != lineMarks;
                    lineMarks = own;
                }
                else if (!insideBlock)
                {
                    lineMarks.clear();
                }
                if (opens)
                {
                    const bool block = marks && !marks->closingDelimiter.empty();
                    segments.push_back({ .first = i, .end = i, .isBlockComment = block });
                }
                segments.back().end = i + 1;
                segmentIndexByLine[i] = segments.size() - 1;
                if (marks && !marks->closingDelimiter.empty())
                    insideBlock = line.tail.empty();
                else if (insideBlock && !line.tail.empty())
                    insideBlock = false;
            }
            for (CommentSegment& segment : segments)
            {
                // Prefer a hint line's prefix. Fall back to a TODO line or the opening line.
                segment.firstLinePrefix = lines[segment.first].lead;
                segment.continuationPrefix = inferContinuationPrefix(segment.firstLinePrefix);
                std::optional<std::size_t> inner;
                for (std::size_t i = segment.first + 1; i < segment.end; ++i)
                {
                    const bool opener = commentOpenerAfterIndent(lines[i].lead).has_value()
                        && segment.isBlockComment;
                    if (opener || isBlank(lines[i].words))
                        continue;
                    if (hasHintText(lines[i]))
                    {
                        inner = i;
                        break;
                    }
                    if (!inner)
                        inner = i;
                }
                if (inner)
                    segment.continuationPrefix = leadWithoutBrief(lines[*inner].lead);
                segment.firstHintLineHasOpener = hasHintText(lines[segment.first])
                    && segment.firstLinePrefix != segment.continuationPrefix;
                segment.blankLinePrefix = withoutTrailingBlanks(segment.continuationPrefix);
                for (std::size_t i = segment.first; i < segment.end; ++i)
                {
                    const CommentLine& line = lines[i];
                    const bool blank = line.includedInHint && isBlank(line.words)
                        && line.tail.empty() && leadWithoutBrief(line.lead) == line.lead;
                    if (blank)
                    {
                        segment.blankLinePrefix = withoutTrailingBlanks(line.lead);
                        break;
                    }
                }
                for (std::size_t i = segment.end; i-- > segment.first;)
                {
                    if (hasHintText(lines[i]))
                    {
                        segment.lastHintLineSuffix = lines[i].tail;
                        break;
                    }
                }
            }
            return segments;
        }

        // A comment line written again: its lead, words and tail, or the line as it stands.
        struct WrittenLine
        {
            std::wstring lead;
            std::wstring words;
            std::wstring tail;
            std::wstring originalText;
            std::size_t originalLineIndex{ std::wstring::npos };   // npos for an inserted line
            std::size_t segment{ 0 };
            bool hasHintText{ false };
            bool isRebuilt{ false };
        };

        using WrittenLines = std::vector<WrittenLine>;

        // One step of the old blocks set against the new ones.
        struct BlockStep
        {
            std::size_t originalBlockIndex{ std::wstring::npos };   // npos for an insertion
            std::size_t editedBlockIndex{ std::wstring::npos };     // npos for a deletion
        };

        // The longest run of blocks the two texts share, in order, and the steps between them.
        [[nodiscard]] std::vector<BlockStep> alignBlocks(const Lines& before, const Lines& after)
        {
            const std::size_t rows = before.size();
            const std::size_t columns = after.size();
            std::vector<std::size_t> lengths((rows + 1) * (columns + 1), 0);
            const auto at = [columns](const std::size_t row, const std::size_t column) {
                return row * (columns + 1) + column;
            };
            for (std::size_t row = rows; row-- != 0;)
            {
                for (std::size_t column = columns; column-- != 0;)
                {
                    lengths[at(row, column)] = before[row] == after[column]
                        ? lengths[at(row + 1, column + 1)] + 1
                        : std::max(lengths[at(row + 1, column)], lengths[at(row, column + 1)]);
                }
            }
            std::vector<BlockStep> steps;
            std::size_t row = 0;
            std::size_t column = 0;
            while (row < rows || column < columns)
            {
                if (row < rows && column < columns && before[row] == after[column])
                {
                    steps.push_back({ .originalBlockIndex = row++, .editedBlockIndex = column++ });
                    continue;
                }
                const bool takeOut = column == columns
                    || (row < rows && lengths[at(row + 1, column)] >= lengths[at(row, column + 1)]);
                if (takeOut)
                    steps.push_back({
                        .originalBlockIndex = row++,
                        .editedBlockIndex = std::wstring::npos
                    });
                else
                    steps.push_back({
                        .originalBlockIndex = std::wstring::npos,
                        .editedBlockIndex = column++
                    });
            }
            // Blocks taken out where others are put in are those blocks changed, in their places
            // and in order; what is left of either run follows them.
            std::vector<BlockStep> merged;
            std::size_t run = 0;
            while (run != steps.size())
            {
                std::size_t takenEnd = run;
                while (takenEnd != steps.size()
                    && steps[takenEnd].editedBlockIndex == std::wstring::npos)
                    ++takenEnd;
                std::size_t putEnd = takenEnd;
                while (putEnd != steps.size()
                    && steps[putEnd].originalBlockIndex == std::wstring::npos)
                    ++putEnd;
                if (takenEnd == run && putEnd == takenEnd)
                {
                    merged.push_back(steps[run++]);
                    continue;
                }
                const std::size_t taken = takenEnd - run;
                const std::size_t put = putEnd - takenEnd;
                const std::size_t paired = std::min(taken, put);
                for (std::size_t i = 0; i != paired; ++i)
                {
                    merged.push_back({
                        .originalBlockIndex = steps[run + i].originalBlockIndex,
                        .editedBlockIndex = steps[takenEnd + i].editedBlockIndex
                    });
                }
                for (std::size_t i = paired; i < taken; ++i)
                    merged.push_back(steps[run + i]);
                for (std::size_t i = paired; i < put; ++i)
                    merged.push_back(steps[takenEnd + i]);
                run = putEnd;
            }
            return merged;
        }

        // A block of a comment's words and the comment lines it stands on.
        struct OriginalCommentBlock
        {
            std::wstring flowed;
            std::size_t first{ 0 };
            std::size_t end{ 0 };
        };

        // Preserve unchanged blocks and the lines between them. Rewrap changed blocks using
        // their original comment delimiters and indentation.
        [[nodiscard]] Lines rebuiltComment(const FoundComment& comment, const FileLines& file,
            const std::wstring_view words, const std::wstring_view indent)
        {
            const CommentLines& lines = comment.lines;
            std::vector<std::size_t> segmentIndexByLine;
            CommentSegments segments = splitCommentIntoSegments(lines, segmentIndexByLine);
            const CommentTextLines text = extractHintLines(lines);
            Lines oldWords;
            for (const CommentTextLine& line : text)
                oldWords.push_back(line.words);
            std::vector<OriginalCommentBlock> before;
            for (const NoteBlock& block : noteBlocks(oldWords))
            {
                if (block.kind == NoteBlockKind::Blank)
                    continue;
                const std::size_t last = text[block.end - 1].commentLineIndex;
                before.push_back({
                    .flowed = block.flowed,
                    .first = text[block.first].commentLineIndex,
                    .end = last + 1
                });
            }
            NoteBlocks after;
            std::vector<bool> parted;
            for (const NoteBlock& block : noteBlocks(splitLines(words)))
            {
                if (block.kind == NoteBlockKind::Blank)
                {
                    if (!parted.empty())
                        parted.back() = true;
                    continue;
                }
                after.push_back(block);
                parted.push_back(false);
            }

            const auto kept = [&](const std::size_t index) {
                const CommentLine& line = lines[index];
                return WrittenLine{
                    .lead = line.lead,
                    .words = line.words,
                    .tail = line.tail,
                    .originalText = file.lines[comment.first + index].text,
                    .originalLineIndex = index,
                    .segment = segmentIndexByLine[index],
                    .hasHintText = hasHintText(line)
                };
            };
            WrittenLines written;
            WrittenLines pending;
            const auto preserveExcludedLines = [&](const std::size_t first, const std::size_t end) {
                for (std::size_t i = first; i < end; ++i)
                {
                    if (!lines[i].includedInHint)
                        pending.push_back(kept(i));
                }
            };
            const auto lastHintSegment = [&]() -> std::optional<std::size_t> {
                for (std::size_t i = written.size(); i-- != 0;)
                {
                    if (written[i].hasHintText)
                        return written[i].segment;
                }
                return std::nullopt;
            };
            const auto openBlock = [&](const std::size_t newBlock, const std::size_t segment) {
                const bool hasExcludedLines = !pending.empty();
                for (WrittenLine& line : pending)
                    written.push_back(std::move(line));
                pending.clear();
                const bool split = newBlock == 0 || parted[newBlock - 1];
                if (!hasExcludedLines && split && lastHintSegment())
                {
                    written.push_back({
                        .segment = segment,
                        .isRebuilt = true
                    });
                }
            };
            // A block written in place of an old one keeps the brief's command or the summary's
            // tag the old one opened with.
            const auto newLines = [&](const std::size_t newBlock, const std::size_t segment,
                const std::size_t oldFirst = std::wstring::npos) {
                const CommentSegment& part = segments[segment];
                const bool firstInPart = std::ranges::none_of(written,
                    [segment](const WrittenLine& line) {
                        return line.hasHintText && line.segment == segment;
                    });
                bool briefed = false;
                if (oldFirst != std::wstring::npos)
                {
                    const std::wstring_view old = lines[oldFirst].lead;
                    const std::optional<CommentOpener> marks = commentOpenerAfterIndent(old);
                    briefed = leadWithoutBrief(old).size() != old.size()
                        && (!marks || marks->closingDelimiter.empty());
                }
                std::wstring lead = part.continuationPrefix;
                if (firstInPart && part.firstHintLineHasOpener)
                    lead = part.firstLinePrefix;
                else if (briefed)
                    lead = lines[oldFirst].lead;
                const Lines made = wordLines(after[newBlock].flowed, lead, part.continuationPrefix,
                    part.blankLinePrefix);
                for (std::size_t i = 0; i != made.size(); ++i)
                {
                    const std::wstring& prefix = i == 0 ? lead : part.continuationPrefix;
                    const std::size_t cut = made[i].starts_with(prefix) ? prefix.size() : 0;
                    written.push_back({
                        .lead = made[i].substr(0, cut),
                        .words = made[i].substr(cut),
                        .segment = segment,
                        .hasHintText = true,
                        .isRebuilt = true
                    });
                }
            };

            // Insert a new hint before any TODO so the reader does not skip it with the TODO.
            const std::size_t prefixEnd = before.empty() ? 0 : before.front().first;
            const std::size_t firstSegment = before.empty()
                ? segments.size()
                : segmentIndexByLine[prefixEnd];
            if (before.empty())
            {
                const std::wstring marks = std::wstring{ indent } + std::wstring{ k_newMarks };
                segments.push_back({
                    .first = 0,
                    .end = 0,
                    .firstLinePrefix = marks + L" ",
                    .continuationPrefix = marks + L" ",
                    .blankLinePrefix = marks
                });
            }
            for (std::size_t i = 0; i != prefixEnd; ++i)
                written.push_back(kept(i));

            // The old block written last with nothing put in after it: the lines between it and
            // the next old block stand as they did.
            std::size_t lastOld = std::wstring::npos;
            Lines beforeFlowed;
            for (const OriginalCommentBlock& block : before)
                beforeFlowed.push_back(block.flowed);
            Lines afterFlowed;
            for (const NoteBlock& block : after)
                afterFlowed.push_back(block.flowed);
            for (const BlockStep& step : alignBlocks(beforeFlowed, afterFlowed))
            {
                if (step.originalBlockIndex == std::wstring::npos)
                {
                    const std::size_t segment = lastHintSegment().value_or(firstSegment);
                    openBlock(step.editedBlockIndex, segment);
                    newLines(step.editedBlockIndex, segment);
                    lastOld = std::wstring::npos;
                    continue;
                }
                const std::size_t index = step.originalBlockIndex;
                const std::size_t segment = segmentIndexByLine[before[index].first];
                const bool follows = index != 0 && lastOld == index - 1
                    && step.editedBlockIndex != std::wstring::npos;
                if (index != 0)
                {
                    const std::size_t gapFirst = before[index - 1].end;
                    const std::size_t gapEnd = before[index].first;
                    if (follows)
                    {
                        for (std::size_t i = gapFirst; i < gapEnd; ++i)
                            written.push_back(kept(i));
                    }
                    else
                    {
                        preserveExcludedLines(gapFirst, gapEnd);
                    }
                }
                if (step.editedBlockIndex == std::wstring::npos)
                {
                    preserveExcludedLines(before[index].first, before[index].end);
                    lastOld = std::wstring::npos;
                    continue;
                }
                if (!follows)
                    openBlock(step.editedBlockIndex, segment);
                if (before[index].flowed == after[step.editedBlockIndex].flowed)
                {
                    for (std::size_t i = before[index].first; i < before[index].end; ++i)
                        written.push_back(kept(i));
                }
                else
                {
                    newLines(step.editedBlockIndex, segment, before[index].first);
                    preserveExcludedLines(before[index].first, before[index].end);
                }
                lastOld = index;
            }
            for (WrittenLine& line : pending)
                written.push_back(std::move(line));
            const std::size_t suffixStart = before.empty() ? prefixEnd : before.back().end;
            for (std::size_t i = suffixStart; i < lines.size(); ++i)
                written.push_back(kept(i));

            // Move the delimiters with the first and last hint lines in each segment.
            // Remove an entire block comment if the edit deleted all its hint text.
            std::vector<bool> dropped(written.size(), false);
            for (std::size_t segment = 0; segment != segments.size(); ++segment)
            {
                const CommentSegment& part = segments[segment];
                std::vector<std::size_t> hintLineIndices;
                for (std::size_t i = 0; i != written.size(); ++i)
                {
                    if (written[i].hasHintText && written[i].segment == segment)
                        hintLineIndices.push_back(i);
                }
                if (hintLineIndices.empty())
                {
                    const bool hadHintText = std::ranges::any_of(
                        std::span{ lines }.subspan(part.first, part.end - part.first), hasHintText);
                    if (!part.isBlockComment || !hadHintText)
                        continue;
                    for (std::size_t i = 0; i != written.size(); ++i)
                        dropped[i] = dropped[i] || written[i].segment == segment;
                    continue;
                }
                for (std::size_t n = 0; n != hintLineIndices.size(); ++n)
                {
                    WrittenLine& line = written[hintLineIndices[n]];
                    const bool first = n == 0;
                    const bool last = n + 1 == hintLineIndices.size();
                    const bool leadWrong = part.firstHintLineHasOpener
                        && (line.lead == part.firstLinePrefix) != first;
                    if (leadWrong)
                    {
                        line.lead = first ? part.firstLinePrefix : part.continuationPrefix;
                        line.isRebuilt = true;
                    }
                    const bool tailWrong = !part.lastHintLineSuffix.empty()
                        && (line.tail == part.lastHintLineSuffix) != last;
                    if (tailWrong)
                    {
                        line.tail = last ? part.lastHintLineSuffix : std::wstring{};
                        line.isRebuilt = true;
                    }
                }
            }
            Lines result;
            for (std::size_t i = 0; i != written.size(); ++i)
            {
                const WrittenLine& line = written[i];
                if (dropped[i])
                    continue;
                if (!line.isRebuilt)
                    result.push_back(line.originalText);
                else if (!line.hasHintText && line.originalLineIndex == std::wstring::npos)
                    result.push_back(segments[line.segment].blankLinePrefix);
                else
                    result.push_back(withoutTrailingBlanks(line.lead + line.words + line.tail));
            }
            return result;
        }

        // Lines of a file taken out and put in at a line, all in the file's lines as they were.
        struct Replacement
        {
            std::size_t at{ 0 };
            std::size_t count{ 0 };
            Lines lines;
        };

        using Replacements = std::vector<Replacement>;

        // The nearest line of code over or under a line, comment lines passed over; npos for none.
        [[nodiscard]] std::size_t codeLineBeside(const SourceLines& lines, std::size_t line,
            const bool under)
        {
            while (under ? line + 1 < lines.size() : line != 0)
            {
                line = under ? line + 1 : line - 1;
                if (lines[line].kind != LineKind::CommentOnly)
                    return line;
            }
            return std::wstring_view::npos;
        }

        // The gap that puts a comment on the line under the comments of the lines of code round
        // it, where one of them carries one past the code; a blank otherwise.
        [[nodiscard]] std::wstring alignedGap(const SourceLines& lines, const std::size_t line,
            const std::wstring_view code)
        {
            for (const bool under : { false, true })
            {
                const std::size_t neighbor = codeLineBeside(lines, line, under);
                if (neighbor == std::wstring_view::npos)
                    continue;
                const std::size_t column = lines[neighbor].trailingCommentStart;
                if (column != std::wstring::npos && column > code.size())
                    return std::wstring(column - code.size(), L' ');
            }
            return L" ";
        }

        // The words on the declaration's line after the code and the gap, in the marks given; the
        // gap one blank where the one asked for would run the line past the width. Nothing where
        // even that does.
        [[nodiscard]] std::optional<std::wstring> tryFormatTrailingComment(
            const std::wstring_view code, const std::wstring_view gap,
            const std::wstring_view marks, const std::wstring_view words,
            const std::wstring_view tail)
        {
            for (const std::wstring_view spacing : { gap, std::wstring_view{ L" " } })
            {
                const std::wstring line = std::wstring{ code } + std::wstring{ spacing }
                    + std::wstring{ marks } + L" " + std::wstring{ words } + std::wstring{ tail };
                if (Syntax::columnAt(line, line.size(), Syntax::TabWidth::Fixed) <= k_lineColumns)
                    return line;
            }
            return std::nullopt;
        }

        // The marks a comment above a declaration takes after the one on its line: a doc
        // comment's < goes, the comment no longer pointing back.
        [[nodiscard]] std::wstring leadingCommentOpener(std::wstring_view marks)
        {
            if (marks.ends_with(L'<'))
                marks.remove_suffix(1);
            return std::wstring{ marks };
        }

        // The marks a comment on a declaration's line takes after the one above it: a C++ doc
        // comment points back to the declaration with a <.
        [[nodiscard]] std::wstring trailingCommentOpener(const std::wstring_view marks,
            const SourceLanguage language)
        {
            const bool doc = marks == L"///" || marks == L"//!";
            if (doc && language == SourceLanguage::Cpp)
                return std::wstring{ marks } + L"<";
            return std::wstring{ marks };
        }

        // **A comment written new above a declaration**, in the marks given: a line comment's
        // marks on every line, a C++ block's opener and closer on lines of their own with a star
        // dressing the lines between, and a Delphi block's words set in under its opener with the
        // closer after the last of them.
        [[nodiscard]] Lines newComment(const std::wstring& indent, const std::wstring_view marks,
            const std::wstring_view closingDelimiter, const std::wstring_view words)
        {
            const std::wstring opener = indent + std::wstring{ marks };
            if (closingDelimiter.empty())
                return wordLines(words, opener + L" ", opener + L" ", opener);
            if (marks.starts_with(k_blockComment))
            {
                Lines result{ opener };
                const std::wstring dressed = indent + L" * ";
                for (std::wstring& line : wordLines(words, dressed, dressed, indent + L" *"))
                    result.push_back(std::move(line));
                result.push_back(indent + L" " + std::wstring{ closingDelimiter });
                return result;
            }
            const std::wstring setIn = indent + std::wstring(marks.size() + 1, L' ');
            Lines result = wordLines(words, opener + L" ", setIn, {});
            result.back() += L" " + std::wstring{ closingDelimiter };
            return result;
        }

        // A plain comment can move onto the declaration line without losing other content.
        [[nodiscard]] bool isPlainLineComment(const FoundComment& comment)
        {
            std::optional<std::wstring> shared;
            for (const CommentLine& line : comment.lines)
            {
                if (!line.includedInHint || !line.tail.empty())
                    return false;
                const std::optional<CommentOpener> marks = commentOpenerAfterIndent(line.lead);
                if (!marks || !marks->closingDelimiter.empty())
                    return false;
                const std::wstring own = line.lead.substr(marks->start, marks->end - marks->start);
                if (shared && *shared != own)
                    return false;
                shared = own;
            }
            return shared.has_value();
        }

        // Keep comments outside the hint format and TODOs in line comments.
        [[nodiscard]] Lines linesAfterHintRemoval(const FoundComment& comment,
            const FileLines& file)
        {
            Lines result;
            for (std::size_t i = 0; i != comment.lines.size(); ++i)
            {
                const CommentLine& line = comment.lines[i];
                if (!line.matchesHintFormat)
                {
                    result.push_back(file.lines[comment.first + i].text);
                    continue;
                }
                const std::optional<CommentOpener> marks = commentOpenerAfterIndent(line.lead);
                const bool lineComment = marks && marks->closingDelimiter.empty()
                    && line.tail.empty();
                if (!lineComment && comment.place != CommentPlace::Body)
                    return {};
                const bool todo = !line.includedInHint && !line.opensParagraph;
                const bool noComment = comment.place == CommentPlace::Body && !marks
                    && line.lead == file.lines[comment.first + i].text;
                if (todo || noComment)
                    result.push_back(file.lines[comment.first + i].text);
            }
            return result;
        }

        // **Where the words go**: words that fit one line stand on the declaration's line while the
        // whole line fits the width - never a type opening a scope, nor a comment above that says
        // more than the words, such as a TODO, nor a line that ends in a comment already - and any
        // others stand above it. A comment under a Delphi routine's header keeps its place.
        [[nodiscard]] std::optional<Replacements> placeWords(const FileLines& file,
            const SourceLines& lines, const FoundDeclaration& found, const CommentSite& site,
            const std::wstring& words, const SourceLanguage language, Refusal& refusal)
        {
            const FoundComment& comment = found.comment;
            const std::size_t line = found.line;
            const bool oneLine = words.find(L'\n') == std::wstring::npos;
            const bool mayRide = !site.opensScope && !found.attributed
                && lines[line].parenthesisBalance <= 0;
            const std::wstring indent = indentText(file.lines[found.head].text);
            const auto rideRefusal = [&refusal]() {
                refusal = L"This declaration shares its line with the one above it, so its "
                    L"comment rides the line - and these words would not fit on it.";
            };
            Replacements result;
            switch (comment.place)
            {
                case CommentPlace::Body:
                {
                    Lines remade = words.empty()
                        ? linesAfterHintRemoval(comment, file)
                        : rebuiltComment(comment, file, words,
                            indentText(file.lines[comment.first].text));
                    result.push_back({ comment.first, comment.lines.size(), std::move(remade) });
                    return result;
                }
                case CommentPlace::Trailing:
                {
                    const CommentLine& first = comment.lines.front();
                    const std::size_t start = lines[line].trailingCommentStart;
                    const std::optional<CommentOpener> marks =
                        commentOpenerAt(file.lines[line].text, start);
                    const std::wstring own = marks
                        ? file.lines[line].text.substr(start, marks->end - start)
                        : std::wstring{ k_lineComment };
                    const std::wstring_view text = file.lines[line].text;
                    const std::wstring gap{ text.substr(found.code.size(),
                        start - found.code.size()) };
                    const Replacement onLine = { line, comment.lines.size(), { found.code } };
                    if (words.empty())
                    {
                        result.push_back(onLine);
                        return result;
                    }
                    if (oneLine && !found.attributed)
                    {
                        if (const std::optional<std::wstring> riding =
                            tryFormatTrailingComment(found.code, gap, own, words, first.tail))
                        {
                            result.push_back({ line, comment.lines.size(), { *riding } });
                            return result;
                        }
                    }
                    if (!site.readsAbove)
                    {
                        rideRefusal();
                        return std::nullopt;
                    }
                    if (found.aboveTaken)
                    {
                        refusal = L"A comment stands above this declaration besides the one on "
                            L"its line, so words that take more than its line would run into it.";
                        return std::nullopt;
                    }
                    const std::wstring_view closingDelimiter =
                        marks ? marks->closingDelimiter : std::wstring_view{};
                    result.push_back(onLine);
                    result.push_back({ found.head, 0,
                        newComment(indent, leadingCommentOpener(own), closingDelimiter, words) });
                    return result;
                }
                case CommentPlace::Above:
                {
                    const std::size_t count = comment.lines.size();
                    if (words.empty())
                    {
                        result.push_back({ comment.first, count,
                            linesAfterHintRemoval(comment, file) });
                        return result;
                    }
                    const bool free = lines[line].trailingCommentStart == std::wstring::npos;
                    if (oneLine && mayRide && free && isPlainLineComment(comment))
                    {
                        const std::wstring_view lead = comment.lines.front().lead;
                        const std::optional<CommentOpener> marks = commentOpenerAfterIndent(lead);
                        const std::wstring own{ lead.substr(marks->start, marks->end - marks->start) };
                        const std::optional<std::wstring> riding = tryFormatTrailingComment(
                            found.code, alignedGap(lines, line, found.code),
                            trailingCommentOpener(own, language), words, {});
                        if (riding)
                        {
                            result.push_back({ line, 1, { *riding } });
                            result.push_back({ comment.first, count, {} });
                            return result;
                        }
                    }
                    result.push_back({ comment.first, count,
                        rebuiltComment(comment, file, words, indent) });
                    return result;
                }
                case CommentPlace::None:
                {
                    if (words.empty())
                        return result;
                    const bool free = lines[line].trailingCommentStart == std::wstring::npos;
                    if (oneLine && mayRide && free)
                    {
                        const std::optional<std::wstring> riding = tryFormatTrailingComment(
                            found.code, alignedGap(lines, line, found.code),
                            trailingCommentOpener(k_newMarks, language), words, {});
                        if (riding)
                        {
                            result.push_back({ line, 1, { *riding } });
                            return result;
                        }
                    }
                    if (!site.readsAbove)
                    {
                        rideRefusal();
                        return std::nullopt;
                    }
                    result.push_back({ found.head, 0, newComment(indent, k_newMarks, {}, words) });
                    return result;
                }
            }
            return result;
        }

        // A declaration's file read, and the declaration found in it as the surface last read it.
        struct SiteInFile
        {
            std::filesystem::path path;
            FileLines file;
            SourceLines lines;
            SourceLanguage language{ SourceLanguage::Cpp };
            HintRules rules{};
            FoundDeclaration declaration;
            ParsedHint parsedHint;
        };

        // The comment is found again by reading the file the way the scan did. A file changed
        // since reads otherwise, and so does a declaration shaped past what the writer follows.
        [[nodiscard]] Refusal readOtherwise()
        {
            return L"SeeDocs can't save this hint because the surrounding source is too complex or needs a rescan.";
        }

        // A comment the declaration borrows from a base is none of its own, so the file shows none.
        [[nodiscard]] std::optional<SiteInFile> readSite(const Surface& surface,
            const SourceRoots& roots, const CommentSite& site, Refusal& refusal)
        {
            if (!site.comment || site.place.file >= surface.files().size())
            {
                refusal = L"The surface holds no comment for this.";
                return std::nullopt;
            }
            const SourceFile& source = surface.files()[site.place.file];
            std::optional<std::filesystem::path> path = sourcePath(roots, source);
            if (!path)
            {
                refusal = L"The project no longer reads this source folder.";
                return std::nullopt;
            }
            SiteInFile siteInFile;
            siteInFile.path = std::move(*path);
            std::error_code error;
            std::optional<FileLines> file = readLines(siteInFile.path, error);
            if (!file)
            {
                refusal = operationError(L"Could not read the source.", error);
                return std::nullopt;
            }
            if (!file->utf8)
            {
                refusal = L"The source is not UTF-8, and writing it would change the "
                    L"characters it holds past ASCII, so nothing was written to it.";
                return std::nullopt;
            }
            siteInFile.file = std::move(*file);
            siteInFile.language = surface.languageOf(source.module);
            siteInFile.rules = surface.hintRules();
            siteInFile.lines = sourceLinesOf(siteInFile.file, siteInFile.language);
            std::optional<FoundDeclaration> found = locateDeclaration(siteInFile.file,
                siteInFile.lines, site, siteInFile.language, siteInFile.rules);
            if (!found)
            {
                refusal = readOtherwise();
                return std::nullopt;
            }
            siteInFile.parsedHint = parseHint(found->comment, site.name,
                siteInFile.language, siteInFile.rules);
            const std::wstring expected = site.comment->borrowed
                ? std::wstring{}
                : site.comment->text;
            if (siteInFile.parsedHint.text != expected)
            {
                refusal = readOtherwise();
                return std::nullopt;
            }
            siteInFile.declaration = std::move(*found);
            return siteInFile;
        }

        // The words with the blank lines round them and the blanks ending each line taken off.
        [[nodiscard]] std::wstring trimmedWords(const std::wstring_view text)
        {
            Lines lines = splitLines(text);
            for (std::wstring& line : lines)
                line = withoutTrailingBlanks(line);
            trimBlankLines(lines);
            return joinedLines(lines);
        }

        // **The words are written into the comment**, ending with the See it ends with, and the
        // record and the places under it are brought in line with what a read of the file now
        // gives.
        [[nodiscard]] Refusal writeComment(Surface& surface, const SourceRoots& roots,
            const CommentSite& site, const std::wstring& words)
        {
            Refusal refusal;
            std::optional<SiteInFile> siteInFile = readSite(surface, roots, site, refusal);
            if (!siteInFile)
                return refusal;
            Comment* record = surface.writableComment(*site.comment);
            if (!record)
                return L"The surface holds no comment for this.";
            const FoundDeclaration& found = siteInFile->declaration;
            const std::wstring body = withSee(words, siteInFile->parsedHint.seeClause);
            if (blockWords(body) == blockWords(found.comment.words))
                return {};
            std::optional<Replacements> placed = placeWords(siteInFile->file, siteInFile->lines,
                found, site, body, siteInFile->language, refusal);
            if (!placed)
                return refusal;
            std::ranges::sort(*placed, [](const Replacement& left, const Replacement& right) {
                return left.at > right.at;
            });
            std::ptrdiff_t declarationShift = 0;
            for (const Replacement& replacement : *placed)
            {
                const std::size_t at = replacement.at;
                const auto begin = siteInFile->file.lines.begin() + static_cast<std::ptrdiff_t>(at);
                std::vector<FileLine> put;
                for (const std::wstring& line : replacement.lines)
                    put.push_back(lineBeside(siteInFile->file, at, line));
                const auto end = begin + static_cast<std::ptrdiff_t>(replacement.count);
                siteInFile->file.lines.erase(begin, end);
                siteInFile->file.lines.insert(
                    siteInFile->file.lines.begin() + static_cast<std::ptrdiff_t>(at),
                    put.begin(), put.end());
                const std::ptrdiff_t delta = static_cast<std::ptrdiff_t>(replacement.lines.size())
                    - static_cast<std::ptrdiff_t>(replacement.count);
                if (at + replacement.count < site.place.line)
                    declarationShift += delta;
            }

            // **The file is written only where a read of it gives the words back**, with the See
            // they ended with and no other.
            CommentSite moved = site;
            moved.place.line = static_cast<std::size_t>(
                static_cast<std::ptrdiff_t>(site.place.line) + declarationShift);
            const SourceLines lines = sourceLinesOf(siteInFile->file, siteInFile->language);
            const std::optional<FoundDeclaration> now = locateDeclaration(siteInFile->file,
                lines, moved, siteInFile->language, siteInFile->rules);
            const ParsedHint reread = now
                ? parseHint(now->comment, site.name, siteInFile->language, siteInFile->rules)
                : ParsedHint{};
            if (reread.seeClause != siteInFile->parsedHint.seeClause)
            {
                return L"A hint is words alone. The See that reaches a footnote comes with the "
                    L"footnote.";
            }
            // A body comment taken out leaves no comment for the declaration to read.
            const bool givenBack = now
                ? blockWords(reread.text) == blockWords(words)
                : words.empty();
            if (!givenBack)
                return L"These words would not read back as written, so nothing was written.";
            if (const std::error_code error = writeLines(siteInFile->path, siteInFile->file))
                return operationError(L"Could not write the source.", error);
            for (const Replacement& replacement : *placed)
            {
                const std::ptrdiff_t delta = static_cast<std::ptrdiff_t>(replacement.lines.size())
                    - static_cast<std::ptrdiff_t>(replacement.count);
                const std::size_t after = replacement.at + replacement.count + 1;
                if (delta != 0)
                    surface.shiftLines(site.place.file, after, delta);
            }

            // The record, as the read of the file gives it.
            record->borrowed = false;
            record->trailing.reset();
            record->above.clear();
            record->text = reread.text;
            record->reference = reread.reference;
            if (!now)
                record->readAt = 0;
            if (now && now->comment.place == CommentPlace::Trailing)
                record->trailing = reread.text;
            else if (now && now->comment.place == CommentPlace::Above)
                record->above = splitLines(reread.text);
            return {};
        }
    }

    Refusal writeHint(Surface& surface, const SourceRoots& roots, const CommentSite& site,
        const std::wstring_view hint)
    {
        // Words left as they were are no edit, whatever they hold.
        if (!changesHint(site, hint))
            return {};
        return writeComment(surface, roots, site, trimmedWords(hint));
    }

    // **Words are compared block by block**, the blank lines between them aside, so an editor
    // showing a paragraph on one line changes nothing by being left.
    bool changesHint(const CommentSite& site, const std::wstring_view hint)
    {
        return !site.comment || blockWords(hint) != blockWords(site.comment->text);
    }

    std::wstring hintSource(const Comment& comment)
    {
        return flowedText(splitLines(comment.text));
    }

    std::wstring flowedText(const Lines& lines)
    {
        const NoteBlocks blocks = noteBlocks(lines);
        std::wstring result;
        for (std::size_t i = 0; i != blocks.size(); ++i)
        {
            if (i != 0)
                result += L'\n';
            result += blocks[i].flowed;
        }
        return result;
    }

    std::size_t referencesTo(const Surface& surface, const Reference& reference)
    {
        std::size_t count = 0;
        surface.forEachComment([&](const Comment& comment) {
            if (comment.reference && comment.reference->note == reference.note
                && comment.reference->anchor == reference.anchor)
            {
                ++count;
            }
        });
        return count;
    }

    // **The section is compared with what was shown** before anything is written: the editor opened
    // on the notes as last read, and a file changed under it since would lose the change.
    Refusal writeFootnote(Notes& notes, const Reference& reference, const std::wstring_view flowed)
    {
        std::error_code error;
        const NoteSection* shown = notes.findSection(reference.note, reference.anchor, error);
        if (!shown)
            return error ? operationError(L"Could not read the footnote.", error)
                : L"The note no longer holds this section.";
        const Lines shownLines = shown->lines;
        const std::size_t level = shown->level;
        const Lines body = bodyLines(flowed, shownLines);
        if (Refusal refusal = checkBody(body, level); !refusal.empty())
            return refusal;

        const std::filesystem::path path = notePath(notes, reference.note);
        std::optional<FileLines> file = readLines(path, error);
        if (!file)
            return operationError(L"Could not read the footnote.", error);
        const std::optional<SectionRange> range = sectionRange(*file, reference.anchor);
        Lines onDisk = range
            ? textsOf(file->lines, range->heading + 1, range->end)
            : Lines{};
        trimBlankLines(onDisk);
        if (!range || onDisk != shownLines)
        {
            notes.invalidateNote(reference.note);
            return L"The note has changed since it was read. It is read again now - open the "
                L"footnote again to edit what it holds.";
        }

        // The blank lines round the body stay as they were; a section with no body yet takes
        // one under its heading and one before the heading that follows.
        std::size_t lead = range->heading + 1;
        while (lead < range->end && isBlank(file->lines[lead].text))
            ++lead;
        std::size_t trail = range->end;
        while (trail > lead && isBlank(file->lines[trail - 1].text))
            --trail;
        const bool hadBody = lead != range->end;
        if (!hadBody)
        {
            lead = range->heading + 1;
            trail = lead;
        }
        std::vector<FileLine> lines;
        if (!hadBody)
            lines.push_back(lineBeside(*file, range->heading, {}));
        for (const std::wstring& line : body)
            lines.push_back(lineBeside(*file, range->heading, line));
        if (!hadBody && range->end != file->lines.size())
            lines.push_back(lineBeside(*file, range->heading, {}));
        file->lines.erase(file->lines.begin() + static_cast<std::ptrdiff_t>(lead),
            file->lines.begin() + static_cast<std::ptrdiff_t>(trail));
        file->lines.insert(file->lines.begin() + static_cast<std::ptrdiff_t>(lead),
            lines.begin(), lines.end());
        if (const std::error_code writeError = writeLines(path, *file))
            return operationError(L"Could not write the footnote.", writeError);
        notes.invalidateNote(reference.note);
        return {};
    }

    // **A note not made yet takes a footnote all the same**, made when the footnote is written.
    std::optional<NewFootnote> placeFootnote(Notes& notes, const CommentSite& site,
        const std::wstring_view note, const std::wstring_view after,
        const std::wstring_view owner, Refusal& refusal)
    {
        if (note.empty())
        {
            refusal = L"No note takes the footnotes of this folder.";
            return std::nullopt;
        }
        const std::wstring heading = footnoteHeading(owner, bareName(site.name));
        const std::wstring anchor = slug(heading);
        if (notes.hasSection(note, anchor))
        {
            refusal = L"The note already holds a section reached as #" + anchor + L".";
            return std::nullopt;
        }
        return NewFootnote{
            .reference = { .note = std::wstring{ note }, .anchor = anchor },
            .after = std::wstring{ after },
            .heading = heading
        };
    }

    // **A note made new** opens with its title - its stem, a blank for each hyphen - and ends its
    // lines the way the folder's first note does.
    Refusal addFootnote(Notes& notes, const NewFootnote& placed, const std::wstring_view flowed)
    {
        const Lines body = bodyLines(flowed, {});
        if (Refusal refusal = checkBody(body, k_footnoteLevel); !refusal.empty())
            return refusal;

        const std::filesystem::path path = notePath(notes, placed.reference.note);
        std::optional<FileLines> file;
        std::error_code error;
        if (std::filesystem::exists(path, error))
        {
            file = readLines(path, error);
            if (!file)
                return operationError(L"Could not read the footnote.", error);
        }
        else
        {
            if (error)
                return operationError(L"Could not inspect the footnote.", error);
            std::filesystem::create_directories(notes.folder(), error);
            if (error)
                return operationError(L"Could not create the footnotes folder.", error);
            file = newNote(notes, placed.reference.note);
        }
        // After the section named, past whatever it holds, and never inside the section of a
        // level above that holds it.
        std::size_t at = file->lines.size();
        if (!placed.after.empty())
        {
            if (const std::optional<SectionRange> range =
                sectionRange(*file, placed.after, k_footnoteLevel))
            {
                at = range->end;
            }
        }
        std::vector<FileLine> lines;
        if (at != 0 && !isBlank(file->lines[at - 1].text))
            lines.push_back(lineBeside(*file, at - 1, {}));
        lines.push_back(lineBeside(*file, at,
            std::wstring(k_footnoteLevel, L'#') + L" " + placed.heading));
        lines.push_back(lineBeside(*file, at, {}));
        for (const std::wstring& line : body)
            lines.push_back(lineBeside(*file, at, line));
        if (at != file->lines.size())
            lines.push_back(lineBeside(*file, at, {}));
        file->lines.insert(file->lines.begin() + static_cast<std::ptrdiff_t>(at), lines.begin(),
            lines.end());
        if (const std::error_code writeError = writeLines(path, *file))
            return operationError(L"Could not write the footnote.", writeError);
        notes.invalidateNote(placed.reference.note);
        return {};
    }
}
