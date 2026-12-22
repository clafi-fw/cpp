module SeeDocs_App.Scanner;

import SeeDocs_App.ScanCache;
import SeeDocs_App.PascalReader;
import SeeDocs_App.Reading;
import SeeDocs_App.Surface;

import ClaFi.Documents.TextFile;

import ClaFi.Core.Syntax.Indent;
import ClaFi.Core.Syntax.Languages;
import ClaFi.Core.Syntax.Lexer;
import ClaFi.Core.Syntax.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.Core.TextEngine.Types;

import ClaFi.StdLib;

namespace SeeDocs_App
{
    using namespace ClaFi;
    using Syntax::Languages::Cpp;

    namespace
    {
        constexpr std::wstring_view k_interfaceExtension = L".cppm";
        constexpr std::wstring_view k_implementationExtension = L".cpp";
        // What a read of any C++ takes for a module interface and for a header, in lower case.
        constexpr auto k_moduleExtensions = std::to_array<std::wstring_view>({
            L".c++m", L".ccm", L".cppm", L".cxxm", L".ixx", L".mpp"
        });
        static_assert(std::ranges::is_sorted(k_moduleExtensions));
        constexpr auto k_headerExtensions = std::to_array<std::wstring_view>({
            L".h", L".h++", L".hh", L".hpp", L".hxx", L".inl", L".ipp", L".tcc", L".tpp"
        });
        static_assert(std::ranges::is_sorted(k_headerExtensions));
        constexpr auto k_pascalExtensions = std::to_array<std::wstring_view>({
            L".pas", L".pp"
        });
        static_assert(std::ranges::is_sorted(k_pascalExtensions));
        constexpr std::wstring_view k_pascalInclude = L".inc";   // read for its symbols only
        constexpr wchar_t k_hiddenPrefix = L'.';   // a folder so named is not read
        constexpr std::wstring_view k_scope = L"::";
        constexpr std::wstring_view k_lineComment = L"//";
        constexpr std::wstring_view k_blockComment = L"/*";
        constexpr std::wstring_view k_blockCommentEnd = L"*/";
        constexpr std::wstring_view k_todo = L"TODO";
        constexpr std::wstring_view k_textMacro = L"DERIVED_TEXT_CLASS";
        constexpr std::wstring_view k_textBase = L"Text";
        constexpr std::wstring_view k_memberPrefix = L"m_";
        constexpr std::wstring_view k_ellipsis = L"...";   // ends the pack handed on to a base

        using TokenType = SourceTokenKind;
        using Token = SourceToken;

        using TokenList = std::vector<Token>;

        [[nodiscard]] std::wstring_view rightTrimmed(std::wstring_view text)
        {
            return ClaFi::rightTrimmedView(text, L" \t");
        }

        using TextRanges = std::vector<TextRange>;

        // The string and character literals of a macro's body, which its expansion leaves alone.
        [[nodiscard]] TextRanges literalRuns(const std::wstring_view text)
        {
            TextRanges runs;
            Syntax::visitTokens(Cpp, text, [&](const Syntax::Token& token) {
                if (Syntax::isCommentOrStringPart(token.kind))
                {
                    runs.push_back(token.range);
                }
            });
            return runs;
        }

        [[nodiscard]] std::wstring withoutComments(const std::wstring_view text,
            const Syntax::Tokens& tokens)
        {
            std::wstring result;
            std::size_t start = 0;
            for (const Syntax::Token& token : tokens)
            {
                if (token.kind == Syntax::TokenKind::Comment)
                {
                    result.append(text.substr(start, token.range.start - start));
                    result += L' ';
                    start = token.range.end();
                }
            }
            result.append(text.substr(start));
            return result;
        }

        // A directive's word and what follows it: if and its condition, define and its macro.
        struct Directive
        {
            std::wstring_view word;
            std::wstring_view rest;
        };

        [[nodiscard]] Directive directiveOf(const std::wstring_view text)
        {
            std::wstring_view rest = trimmed(text);
            if (rest.starts_with(L'#'))
                rest = trimmed(rest.substr(1));
            const std::size_t end = Syntax::endOfName(rest, 0, Cpp);
            return { rest.substr(0, end), trimmed(rest.substr(end)) };
        }

        // The macro a define or an undef names, or nothing.
        [[nodiscard]] std::wstring_view macroName(const std::wstring_view rest)
        {
            return rest.substr(0, Syntax::endOfIdentifier(rest, 0, Cpp));
        }

        // A macro the tree defines.
        struct Macro
        {
            std::wstring body;             // comments taken out, its lines joined
            TextRanges literals;           // in the body
            bool takesArguments{ false };
        };

        using MacroTable = std::unordered_map<std::wstring, Macro>;
        using ActiveMacros = std::vector<std::wstring_view>;

        [[nodiscard]] Macro macroOf(const MacroDefinition& definition)
        {
            return {
                .body = definition.body,
                .literals = literalRuns(definition.body),
                .takesArguments = definition.takesArguments
            };
        }

        // The table's definitions by name, the way a cache keeps them.
        [[nodiscard]] MacroDefinitions definitionsOf(const MacroTable& table)
        {
            MacroDefinitions result;
            result.reserve(table.size());
            for (const auto& [name, macro] : table)
            {
                result.push_back({
                    .name = name,
                    .body = macro.body,
                    .takesArguments = macro.takesArguments
                });
            }
            std::ranges::sort(result, {}, &MacroDefinition::name);
            return result;
        }

        [[nodiscard]] bool sameTable(const MacroTable& left, const MacroTable& right)
        {
            if (left.size() != right.size())
                return false;
            for (const auto& [name, macro] : left)
            {
                const auto found = right.find(name);
                if (found == right.end() || found->second.body != macro.body
                    || found->second.takesArguments != macro.takesArguments)
                {
                    return false;
                }
            }
            return true;
        }

        // An expanded line, and where each of its characters stands in the line as written.
        struct Expansion
        {
            std::wstring text;
            TextRanges origins;   // each character maps to itself or to the full macro name
            void append(std::wstring_view piece, std::size_t at, std::optional<TextRange> origin);
        };

        // A piece found at a place in the text, or made by the macro whose name is the origin.
        void Expansion::append(const std::wstring_view piece, const std::size_t at,
            const std::optional<TextRange> origin)
        {
            text += piece;
            for (std::size_t i = 0; i != piece.size(); ++i)
                origins.push_back(origin.value_or(TextRange{ at + i, 1 }));
        }

        // **The tree's own macros**, expanded where their names stand in code read as any C++. An
        // object-like macro is replaced by its body, expanded in turn; a function-like one is
        // dropped with its arguments, since what it makes of them takes a preprocessor to know.
        // The first definition met in a branch that is read stands, and a name defined only in
        // branches that are not read takes the first of those. A file's definitions join the
        // tree's when the file ends, less those it undefines again: a macro a file takes back is
        // its own, like a word a header renames around one include. The compilers' own spellings
        // of an attribute and a pragma - __declspec(...), __attribute__((...)), _Pragma(...),
        // __pragma(...) - are dropped the same way.
        class Macros
        {
        public:
            Macros();
            void define(std::wstring_view directive, bool read);
            void undefine(std::wstring_view directive, bool read);
            FileMacros endFile();   // the file's definitions join the tree's, and are answered
            void mergeFileMacros(const FileMacros&);
            [[nodiscard]] bool sameDefinitions(const Macros&) const;
            // The line with its code expanded, the kept runs - its comments and literals - left
            // as they stand. A dropped call's arguments may run on into the lines after it, and
            // the depth carries that from one line to the next.
            [[nodiscard]] Expansion expanded(std::wstring_view line,
                std::span<const TextRange> kept, int& dropDepth) const;
        private:
            [[nodiscard]] const Macro* find(std::wstring_view name) const;
            void expandInto(Expansion& result, std::wstring_view text,
                std::span<const TextRange> kept, int& dropDepth, ActiveMacros& active,
                std::optional<TextRange> origin) const;
        private:
            MacroTable m_read;
            MacroTable m_unread;
            MacroTable m_fileRead;     // of the file being gathered, until it ends
            MacroTable m_fileUnread;   // of the file being gathered, until it ends
        };

        Macros::Macros()
        {
            for (const std::wstring_view name : { L"__declspec", L"__attribute__", L"_Pragma",
                L"__pragma" })
            {
                m_read.emplace(std::wstring{ name }, Macro{ .takesArguments = true });
            }
        }

        void Macros::define(const std::wstring_view directive, const bool read)
        {
            const std::wstring_view rest = directiveOf(directive).rest;
            const std::wstring_view name = macroName(rest);
            if (name.empty())
                return;

            Macro macro;
            std::wstring_view body = rest.substr(name.size());
            if (body.starts_with(L'('))
            {
                macro.takesArguments = true;
                const std::size_t close = body.find(L')');
                body = close == std::wstring_view::npos
                    ? std::wstring_view{}
                    : body.substr(close + 1);
            }
            macro.body = trimmed(body);
            macro.literals = literalRuns(macro.body);
            MacroTable& table = read ? m_fileRead : m_fileUnread;
            table.try_emplace(std::wstring{ name }, std::move(macro));
        }

        // An undef in a branch that is read takes back the name's definitions in every branch.
        void Macros::undefine(const std::wstring_view directive, const bool read)
        {
            const std::wstring name{ macroName(directiveOf(directive).rest) };
            m_fileUnread.erase(name);
            if (read)
                m_fileRead.erase(name);
        }

        // A name the tree holds keeps its definition: merge moves only the names it lacks.
        FileMacros Macros::endFile()
        {
            FileMacros given{
                .read = definitionsOf(m_fileRead),
                .unread = definitionsOf(m_fileUnread)
            };
            m_read.merge(m_fileRead);
            m_unread.merge(m_fileUnread);
            m_fileRead.clear();
            m_fileUnread.clear();
            return given;
        }

        void Macros::mergeFileMacros(const FileMacros& given)
        {
            for (const MacroDefinition& definition : given.read)
                m_fileRead.try_emplace(definition.name, macroOf(definition));
            for (const MacroDefinition& definition : given.unread)
                m_fileUnread.try_emplace(definition.name, macroOf(definition));
            endFile();
        }

        bool Macros::sameDefinitions(const Macros& other) const
        {
            return sameTable(m_read, other.m_read) && sameTable(m_unread, other.m_unread);
        }

        Expansion Macros::expanded(const std::wstring_view line,
            const std::span<const TextRange> kept, int& dropDepth) const
        {
            Expansion result;
            ActiveMacros active;
            expandInto(result, line, kept, dropDepth, active, std::nullopt);
            return result;
        }

        const Macro* Macros::find(const std::wstring_view name) const
        {
            const std::wstring key{ name };
            if (const auto read = m_read.find(key); read != m_read.end())
                return &read->second;
            if (const auto unread = m_unread.find(key); unread != m_unread.end())
                return &unread->second;
            return nullptr;
        }

        // A name being expanded is not expanded again inside itself, as C++ has it.
        void Macros::expandInto(Expansion& result, const std::wstring_view text,
            const std::span<const TextRange> kept, int& dropDepth, ActiveMacros& active,
            const std::optional<TextRange> origin) const
        {
            std::size_t keptAt = 0;
            std::size_t i = 0;
            while (i < text.size())
            {
                ClaFi::advanceSpanCursor(kept, keptAt, i);
                if (keptAt < kept.size() && kept[keptAt].start <= i)
                {
                    if (dropDepth == 0)
                        result.append(text.substr(i, kept[keptAt].end() - i), i, origin);
                    i = kept[keptAt].end();
                    continue;
                }
                const wchar_t current = text[i];
                if (dropDepth > 0)
                {
                    if (current == L'(')
                        ++dropDepth;
                    else if (current == L')')
                        --dropDepth;
                    ++i;
                    continue;
                }
                if (!Syntax::isNameChar(current, Cpp))
                {
                    result.append(text.substr(i, 1), i, origin);
                    ++i;
                    continue;
                }

                const std::size_t end = Syntax::endOfName(text, i + 1, Cpp);
                const std::wstring_view word = text.substr(i, end - i);
                const Macro* macro = Syntax::isNameStart(current, Cpp) ? find(word) : nullptr;
                if (!macro || std::ranges::find(active, word) != active.end())
                {
                    result.append(word, i, origin);
                    i = end;
                    continue;
                }
                if (macro->takesArguments)
                {
                    const std::size_t open = end + ClaFi::countLeadingBlanks(text.substr(end));
                    if (open == text.size() || text[open] != L'(')
                    {
                        result.append(word, i, origin);
                        i = end;
                        continue;
                    }
                    dropDepth = 1;
                    i = open + 1;
                    continue;
                }
                const TextRange written = origin.value_or(TextRange{ i, end - i });
                active.push_back(word);
                int bodyDepth = 0;
                result.append(L" ", i, written);
                expandInto(result, macro->body, macro->literals, bodyDepth, active, written);
                result.append(L" ", i, written);
                active.pop_back();
                i = end;
            }
        }

        // An include in a branch read: its line, and what it names, as spelled between the brackets
        // or the quotes.
        struct Include
        {
            std::size_t line{ 0 };
            std::wstring name;
        };

        using Includes = std::vector<Include>;
        using Lines = std::vector<std::wstring>;

        // How a file is lexed: as written, or as any C++ is read - its conditionals read
        // down their first branch, and the tree's macros gathered from it or expanded in it.
        enum class Preprocess
        {
            None,
            Gather,
            Expand
        };

        // A file as lines and tokens, lexed line by line with the framework's C++ lexer and cut
        // once more where that lexer, built for coloring, leaves a plain name without a token.
        // Preprocessed, a line in a branch left out stands blank, and a line of code holds its
        // macros expanded; the lines keep their count, so every place is the file's own, and the
        // lines as written stay beside them.
        class SourceText
        {
        public:
            explicit SourceText(std::wstring_view text, Preprocess = Preprocess::None,
                Macros* macros = nullptr);
            [[nodiscard]] const TokenList& tokens() const { return m_tokens; }
            [[nodiscard]] bool preprocessed() const { return m_preprocess != Preprocess::None; }
            // What the branches read include.
            [[nodiscard]] const Includes& includes() const { return m_includes; }
            [[nodiscard]] std::wstring_view tokenText(const Token&) const;
            [[nodiscard]] std::size_t lineCount() const { return m_lines.size(); }
            [[nodiscard]] LineKind lineKind(const std::size_t line) const
            {
                return m_lineKinds[line];
            }
            [[nodiscard]] std::wstring_view line(const std::size_t index) const
            {
                return m_lines[index];
            }
            // The line's width with its trailing blanks taken off.
            [[nodiscard]] std::size_t lineWidthWithoutTrailingSpace(std::size_t line) const;
            // The comment ending a line of code, or nothing.
            [[nodiscard]] const Token* trailingCommentToken(std::size_t line) const;
            // The text from one token to another, both included, comments cut out and lines joined
            // with one blank.
            [[nodiscard]] std::wstring declarationText(const Token& from, const Token& to) const;
            // The text from one token to another, both included, as the file has it: its lines
            // and comments kept, each line after the first set back by the first one's indent.
            [[nodiscard]] std::wstring originalDeclarationText(const Token& from,
                const Token& to) const;
        private:
            void tokenizeLine(std::size_t index, Syntax::LineState&, Syntax::StateStrings&);
            void preprocessLine(std::size_t index, Syntax::LineState&, Syntax::StateStrings&);
            void readDirective(std::size_t index, Syntax::LineState&, Syntax::StateStrings&);
            void expandLine(std::size_t index, const Syntax::LineState&,
                const Syntax::StateStrings&);
            [[nodiscard]] std::wstring_view originalLine(std::size_t index) const;
            // Where a character of a line as read stands in the line as written.
            [[nodiscard]] TextRange originalColumnRange(std::size_t line, std::size_t column) const;
        private:
            Lines m_lines;
            Lines m_originalLines; // saved before macro expansion
            std::vector<TextRanges> m_originalColumnRanges; // source columns by expanded position
            TokenList m_tokens;
            std::vector<LineKind> m_lineKinds;
            std::vector<std::size_t> m_firstTokenIndexByLine;
            Preprocess m_preprocess{ Preprocess::None };
            Macros* m_macros{ nullptr };
            ConditionalBranchStack m_conditionalBranches;
            Includes m_includes;
            bool m_directiveContinues{ false };   // the line ended a directive with a backslash
            int m_dropDepth{ 0 };                 // brackets a dropped macro call still holds open
        };

        // A directive continues past the last nonblank character when it is a backslash.
        [[nodiscard]] bool continuesDirective(const std::wstring_view line)
        {
            return rightTrimmed(line).ends_with(L'\\');
        }

        SourceText::SourceText(const std::wstring_view text, const Preprocess preprocess,
            Macros* macros)
            :
            m_preprocess{ preprocess },
            m_macros{ macros }
        {
            m_lines = splitLines(text, LineBreaks::LfOnly);
            if (preprocessed())
            {
                m_originalLines = m_lines;
                m_originalColumnRanges.resize(m_lines.size());
            }

            Syntax::LineState state{};
            Syntax::StateStrings strings;
            for (std::size_t i = 0; i != m_lines.size(); ++i)
            {
                m_firstTokenIndexByLine.push_back(m_tokens.size());
                const bool insideComment = state.mode == Syntax::Mode::BlockComment
                    && m_conditionalBranches.isBranchActive();
                if (m_directiveContinues)
                {
                    addSourceToken(m_tokens, TokenType::Directive, i, 0, m_lines[i].size());
                    m_directiveContinues = continuesDirective(m_lines[i]);
                }
                else if (preprocessed())
                    preprocessLine(i, state, strings);
                else
                    tokenizeLine(i, state, strings);
                const SourceLineTokens tokens = tokensOnLine(m_tokens, m_firstTokenIndexByLine, i);
                m_lineKinds.push_back(sourceLineKind(tokens, insideComment));
            }
        }

        std::wstring_view SourceText::tokenText(const Token& token) const
        {
            return token.viewOf(m_lines);
        }

        std::size_t SourceText::lineWidthWithoutTrailingSpace(const std::size_t line) const
        {
            return rightTrimmed(m_lines[line]).size();
        }

        std::wstring SourceText::declarationText(const Token& from, const Token& to) const
        {
            return declarationSlice(m_lines, m_tokens, m_firstTokenIndexByLine, from, to,
                SourceLanguage::Cpp, preprocessed());
        }

        std::wstring SourceText::originalDeclarationText(const Token& from, const Token& to) const
        {
            const std::size_t start = originalColumnRange(from.line, from.start).start;
            const std::size_t end = originalColumnRange(to.line, to.end() - 1).end();
            return writtenDeclaration([this](const std::size_t line) {
                return originalLine(line);
            }, from.line, to.line, start, end);
        }

        void SourceText::tokenizeLine(const std::size_t index, Syntax::LineState& state,
            Syntax::StateStrings& strings)
        {
            const std::wstring_view line = m_lines[index];
            Syntax::Tokens lexed;
            state = Syntax::lexLine(Cpp, line, state, strings, &lexed, Syntax::TokenMode::WithIdentifiers);
            if (readSourceTokens(m_tokens, index, line, lexed, SourceLanguage::Cpp) && !preprocessed())
                m_directiveContinues = continuesDirective(line);
        }

        void SourceText::preprocessLine(const std::size_t index, Syntax::LineState& state,
            Syntax::StateStrings& strings)
        {
            std::wstring& line = m_lines[index];
            if (state.mode == Syntax::Mode::Normal && trimmed(line).starts_with(L'#'))
            {
                readDirective(index, state, strings);
                addSourceToken(m_tokens, TokenType::Directive, index,
                    ClaFi::countLeadingBlanks(line), line.size());
                m_directiveContinues = continuesDirective(line);
                return;
            }
            if (!m_conditionalBranches.isBranchActive())
            {
                // A raw string or comment can hide a directive even in a skipped branch.
                state = Syntax::lexLine(Cpp, line, state, strings, nullptr);
                line.clear();
                return;
            }
            if (m_preprocess == Preprocess::Expand && m_macros)
                expandLine(index, state, strings);
            tokenizeLine(index, state, strings);
        }

        // The directive's lines joined, its comments out: a conditional steers the branches, a
        // define or undef is gathered, and an include in a branch read is one of the includes.
        void SourceText::readDirective(const std::size_t index, Syntax::LineState& state,
            Syntax::StateStrings& strings)
        {
            std::wstring joined;
            for (std::size_t i = index; i != m_lines.size(); ++i)
            {
                const std::wstring_view piece = rightTrimmed(m_lines[i]);
                if (!continuesDirective(piece))
                {
                    joined += piece;
                    break;
                }
                joined += piece.substr(0, piece.size() - 1);
                joined += L' ';
            }
            Syntax::Tokens lexed;
            state = Syntax::lexLine(Cpp, joined, state, strings, &lexed);
            const std::wstring clean = withoutComments(joined, lexed);
            const Directive directive = directiveOf(clean);
            if (directive.word == L"define")
            {
                if (m_preprocess == Preprocess::Gather && m_macros)
                    m_macros->define(clean, m_conditionalBranches.isBranchActive());
                return;
            }
            if (directive.word == L"undef")
            {
                if (m_preprocess == Preprocess::Gather && m_macros)
                    m_macros->undefine(clean, m_conditionalBranches.isBranchActive());
                return;
            }
            if (directive.word == L"include")
            {
                const std::wstring_view named = directive.rest;
                const bool quoted = named.starts_with(L'"') || named.starts_with(L'<');
                const std::size_t close = named.find_first_of(L"\">", 1);
                if (m_conditionalBranches.isBranchActive() && quoted
                    && close != std::wstring_view::npos)
                {
                    m_includes.push_back({
                        .line = index,
                        .name = std::wstring{ named.substr(1, close - 1) }
                    });
                }
                return;
            }
            m_conditionalBranches.processDirective(directive.word, directive.rest);
        }

        // The line is lexed once to find what expansion leaves alone - comments and literals -
        // from a copy of the state, since the line is lexed again as it stands afterwards.
        void SourceText::expandLine(const std::size_t index, const Syntax::LineState& state,
            const Syntax::StateStrings& strings)
        {
            std::wstring& line = m_lines[index];
            Syntax::StateStrings scratch = strings;
            Syntax::Tokens lexed;
            std::ignore = Syntax::lexLine(Cpp, line, state, scratch, &lexed);
            TextRanges kept;
            for (const Syntax::Token& token : lexed)
            {
                if (Syntax::isCommentOrStringPart(token.kind))
                    kept.push_back(token.range);
                else if (token.kind == Syntax::TokenKind::Directive)
                    kept.push_back({ token.range.start, line.size() - token.range.start });
            }
            Expansion expansion = m_macros->expanded(line, kept, m_dropDepth);
            if (expansion.text == line)
                return;
            line = std::move(expansion.text);
            m_originalColumnRanges[index] = std::move(expansion.origins);
        }

        const Token* SourceText::trailingCommentToken(const std::size_t line) const
        {
            if (m_lineKinds[line] != LineKind::Code)
                return nullptr;
            const SourceLineTokens tokens = tokensOnLine(m_tokens, m_firstTokenIndexByLine, line);
            if (tokens.size() < 2)
                return nullptr;
            const Token& tail = tokens.back();
            if (tail.type != TokenType::Comment)
                return nullptr;
            const std::wstring_view comment = tokenText(tail);
            if (!comment.starts_with(k_lineComment) && !comment.starts_with(k_blockComment))
                return nullptr;
            return &tail;
        }

        std::wstring_view SourceText::originalLine(const std::size_t index) const
        {
            return m_originalLines.empty() ? m_lines[index] : m_originalLines[index];
        }

        TextRange SourceText::originalColumnRange(const std::size_t line,
            const std::size_t column) const
        {
            if (m_originalColumnRanges.empty() || m_originalColumnRanges[line].empty())
                return { column, 1 };
            return m_originalColumnRanges[line][column];
        }

        // The words the reader takes as declaration keywords, and the macros of the routine.
        namespace Words
        {
            constexpr std::wstring_view Exported = L"export";
            constexpr std::wstring_view Module = L"module";
            constexpr std::wstring_view Import = L"import";
            constexpr std::wstring_view NameSpace = L"namespace";
            constexpr std::wstring_view TemplateWord = L"template";
            constexpr std::wstring_view RequiresWord = L"requires";
            constexpr std::wstring_view FriendWord = L"friend";
            constexpr std::wstring_view TypedefWord = L"typedef";
            constexpr std::wstring_view StaticAssert = L"static_assert";
            constexpr std::wstring_view UsingWord = L"using";
            constexpr std::wstring_view TypenameWord = L"typename";
            constexpr std::wstring_view ConceptWord = L"concept";
            constexpr std::wstring_view ClassWord = L"class";
            constexpr std::wstring_view StructWord = L"struct";
            constexpr std::wstring_view UnionWord = L"union";
            constexpr std::wstring_view EnumWord = L"enum";
            constexpr std::wstring_view PublicWord = L"public";
            constexpr std::wstring_view ProtectedWord = L"protected";
            constexpr std::wstring_view PrivateWord = L"private";
            constexpr std::wstring_view VirtualWord = L"virtual";
            constexpr std::wstring_view FinalWord = L"final";
            constexpr std::wstring_view OverrideWord = L"override";
            constexpr std::wstring_view OperatorWord = L"operator";
            constexpr std::wstring_view AlignasWord = L"alignas";
            constexpr std::wstring_view DeleteWord = L"delete";
            constexpr std::wstring_view StaticWord = L"static";
            constexpr std::wstring_view ConstexprWord = L"constexpr";
            constexpr std::wstring_view ConstevalWord = L"consteval";
            constexpr std::wstring_view ConstinitWord = L"constinit";
            constexpr std::wstring_view InlineWord = L"inline";
            constexpr std::wstring_view ExplicitWord = L"explicit";
            constexpr std::wstring_view ExternWord = L"extern";
            constexpr std::wstring_view MutableWord = L"mutable";
            constexpr std::wstring_view ThreadLocal = L"thread_local";
            constexpr std::wstring_view ConstWord = L"const";
            constexpr std::wstring_view Props = L"Props";
            constexpr std::wstring_view Get = L"get";
            constexpr std::wstring_view Find = L"find";
            constexpr std::wstring_view DeclareEvent = L"DECLARE_EVENT";
        }

        // A value handed to a base that is of no property type.
        constexpr auto k_valueWords = std::to_array<std::wstring_view>({
            L"false", L"nullptr", L"this", L"true"
        });
        static_assert(std::ranges::is_sorted(k_valueWords));

        // The name a property takes from its type: the type's own spelling stripped of
        // qualifiers and what wraps it, so a BrowserTab* is the property BrowserTab.
        [[nodiscard]] std::wstring propertyNameOf(const std::wstring_view type)
        {
            return std::wstring{ bareName(plainType(type)) };
        }

        using ParameterParts = std::vector<std::wstring_view>;

        // Each bracketed list stays together, so its names belong to that list alone.
        [[nodiscard]] ParameterParts parameterParts(const std::wstring_view parameter)
        {
            Syntax::StateStrings strings;
            Syntax::Tokens lexed;
            std::ignore = Syntax::lexLine(Cpp, parameter, {}, strings, &lexed,
                Syntax::TokenMode::WithIdentifiers);
            TokenList tokens;
            readSourceTokens(tokens, 0, parameter, lexed, SourceLanguage::Cpp);

            ParameterParts parts;
            CppNesting nesting;
            std::size_t start = 0;
            for (const Token& token : tokens)
            {
                if (token.type == TokenType::Attribute || token.type == TokenType::Comment)
                    continue;
                if (nesting.outside())
                    start = token.start;
                if (token.type == TokenType::Punctuator)
                    nesting.take(parameter, token.start);
                if (nesting.outside())
                    parts.push_back(parameter.substr(start, token.end() - start));
            }
            if (!nesting.outside())
                parts.push_back(parameter.substr(start));
            return parts;
        }

        void appendTypePart(std::wstring& key, const std::wstring_view part)
        {
            bool space = true;
            for (const wchar_t unit : part)
            {
                if (isHorizontalBlank(unit))
                {
                    space = true;
                    continue;
                }
                if (space && !key.empty() && Syntax::isNameChar(key.back(), Cpp)
                    && Syntax::isNameChar(unit, Cpp))
                    key += L' ';
                key += unit;
                space = false;
            }
        }

        struct ConstructorParameters
        {
            Names names;
            bool packed{ false };
        };

        [[nodiscard]] std::wstring overloadKey(std::wstring_view name, const Names& arguments,
            ConstructorParameters*, std::size_t depth = 0);

        struct Parameter
        {
            std::wstring type;
            std::wstring_view name;
            bool packed{};
        };

        [[nodiscard]] Parameter readParameter(const std::wstring_view parameter,
            const std::size_t depth)
        {
            // Keep the remaining spelling intact for deeply nested function types.
            constexpr std::size_t k_maxDeclaratorDepth{ 64 };
            if (depth >= k_maxDeclaratorDepth)
                return { .type = std::wstring{ parameter } };
            Parameter result;
            const ParameterParts parts = parameterParts(parameter);
            bool hasType = false;
            bool grouped = false;
            bool isConst = false;
            bool isVolatile = false;
            const auto keepQualifiers = [&]() {
                if (isConst)
                    appendTypePart(result.type, L"const");
                if (isVolatile)
                    appendTypePart(result.type, L"volatile");
                isConst = false;
                isVolatile = false;
            };

            for (std::size_t i = 0; i != parts.size(); ++i)
            {
                const std::wstring_view part = parts[i];
                const std::wstring_view previous = i ? parts[i - 1] : std::wstring_view{};
                const std::wstring_view next = i + 1 < parts.size()
                    ? parts[i + 1]
                    : std::wstring_view{};
                if (part == Words::ConstWord)
                {
                    isConst = true;
                    continue;
                }
                if (part == L"volatile")
                {
                    isVolatile = true;
                    continue;
                }
                if (part == L"typename" || part == L"class" || part == L"struct"
                    || part == L"enum" || part == L"union" || part == L"template")
                    continue;

                // Only qualifiers on the outermost by-value parameter disappear.
                if (part == L"*" || part == L"&")
                {
                    keepQualifiers();
                    hasType = true;
                }
                else if (part.starts_with(L'['))
                {
                    // The outer array bound disappears on adjustment to a pointer. A reference
                    // to an array keeps every bound.
                    if (!grouped)
                    {
                        keepQualifiers();
                        result.type += next.starts_with(L'[') ? L"(*)" : L"*";
                        grouped = true;
                        continue;
                    }
                }
                else if (part.starts_with(L'(') && part.ends_with(L')')
                    && previous != L"decltype" && previous != L"noexcept")
                {
                    const std::wstring_view inner = trimmed(part.substr(1, part.size() - 2));
                    keepQualifiers();
                    if (!grouped && result.name.empty() && (inner.starts_with(L'*')
                        || inner.starts_with(L'&') || inner.find(L"::*") != inner.npos))
                    {
                        const Parameter declarator = readParameter(inner, depth + 1);
                        result.type += L"(" + declarator.type + L")";
                        result.name = declarator.name;
                        result.packed = declarator.packed;
                    }
                    else
                    {
                        if (!grouped)
                            result.type += L"(*)";
                        result.type += overloadKey({}, splitArguments(inner), nullptr, depth + 1);
                    }
                    grouped = true;
                    continue;
                }
                else if (Syntax::isNameStart(part.front(), Cpp))
                {
                    const bool atName = next.empty() || next.starts_with(L'[')
                        || next.starts_with(L'(');
                    if (hasType && !grouped && previous != L"::" && atName
                        && !Syntax::isListed(Cpp.types, part)
                        && !Syntax::isListed(Cpp.keywords, part))
                    {
                        result.name = part;
                        continue;
                    }
                    hasType = true;
                }
                else if (part == L"." && parameter != k_ellipsis
                    && previous == L"." && next == L".")
                {
                    result.packed = true;
                }
                appendTypePart(result.type, part);
            }
            if (grouped)
                keepQualifiers();
            return result;
        }

        std::wstring overloadKey(const std::wstring_view name, const Names& arguments,
            ConstructorParameters* constructor, const std::size_t depth)
        {
            std::wstring key{ name };
            key += L'(';
            for (const std::wstring& argument : arguments)
            {
                const std::wstring_view parameter = withoutDefault(argument);
                if (arguments.size() == 1 && parameter == L"void")
                    break;
                const Parameter declaration = readParameter(parameter, depth);
                key += declaration.type;
                key += L';';
                if (constructor)
                {
                    if (!declaration.name.empty())
                        constructor->names.emplace_back(declaration.name);
                    if (declaration.packed)
                        constructor->packed = true;
                }
            }
            return key + L')';
        }

        // A macro of the routine, and what it declares.
        struct MacroForm
        {
            std::wstring_view name;
            PropertyForm form;
        };

        constexpr auto k_propertyMacros = std::to_array<MacroForm>({
            { L"DECLARE_PROPERTY", PropertyForm::Declared },
            { L"DECLARE_WRITABLE_PROPERTY", PropertyForm::Writable },
            { L"DECLARE_REF_PROPERTY", PropertyForm::ByReference },
            { L"DECLARE_PROPERTY_STORAGE", PropertyForm::Storage },
            { L"BIND_PROPERTY_MEMBER", PropertyForm::BoundMember },
            { L"BIND_PROPERTY_CALL", PropertyForm::BoundCall },
            { L"BIND_PROPERTY_VALUE", PropertyForm::BoundValue },
            { L"BIND_PROPERTY_ACTION", PropertyForm::BoundAction },
            { L"READ_PROPERTY", PropertyForm::Read },
            { L"REQUIRE_PROPERTY", PropertyForm::Required }
        });

        // The binds a constructor writes, by the name each starts with.
        constexpr auto k_bindMacros = std::to_array<std::wstring_view>({
            L"BIND_ACTION", L"BIND_CALL", L"BIND_CALL_VALUE", L"BIND_MEMBER", L"INIT_PROPERTY"
        });
        static_assert(std::ranges::is_sorted(k_bindMacros));

        constexpr auto k_specifiers = std::to_array<std::wstring_view>({
            Words::ConstevalWord, Words::ConstexprWord, Words::ConstinitWord, Words::ExplicitWord,
            Words::ExternWord, Words::FriendWord, Words::InlineWord, Words::MutableWord,
            Words::StaticWord, Words::ThreadLocal, Words::VirtualWord
        });
        static_assert(std::ranges::is_sorted(k_specifiers));

        constexpr auto k_baseWords = std::to_array<std::wstring_view>({
            Words::PublicWord, Words::ProtectedWord, Words::PrivateWord, Words::VirtualWord
        });

        [[nodiscard]] std::optional<PropertyForm> propertyMacro(const std::wstring_view word)
        {
            for (const MacroForm& macro : k_propertyMacros)
            {
                if (macro.name == word)
                    return macro.form;
            }
            return std::nullopt;
        }

        // A doc comment's words, whichever way it is written - ///, //!, /** */, /*! */, the *
        // leading a line inside a block, the < turning one to the member before it.
        [[nodiscard]] std::wstring_view docCommentBody(std::wstring_view comment)
        {
            comment = trimmed(comment);
            if (comment.ends_with(k_blockCommentEnd))
            {
                comment.remove_suffix(k_blockCommentEnd.size());
                comment = ClaFi::rightTrimmedView(comment, L"*");
            }
            comment = ClaFi::leftTrimmedView(comment, L"/*");
            if (comment.starts_with(L'!'))
                comment.remove_prefix(1);
            if (comment.starts_with(L'<'))
                comment.remove_prefix(1);
            return trimmed(comment);
        }

        // Name(...) -> Name<...>: a function with no return type ahead of its name and one after.
        [[nodiscard]] bool isDeductionGuide(const Function& function)
        {
            return function.returnType.empty()
                && function.signature.find(L"->") != std::wstring::npos;
        }

        // What a declaration gathers ahead of its keyword: export, a template head, attributes.
        struct Prefix
        {
            bool exported{ false };
            std::wstring templateParameters;
            std::optional<std::size_t> templateLine;
            const Token* first{ nullptr };   // the first token the declaration's text starts at
        };

        // A namespace or a type being read, with what everything inside it inherits.
        struct Scope
        {
            enum class Kind
            {
                Namespace,
                Type
            };
            Kind kind{ Kind::Namespace };
            std::wstring name;             // the qualified namespace, or the qualified type
            bool exported{ false };        // a namespace: export namespace, or an export block
            bool anonymous{ false };
            std::unique_ptr<Type> type;    // a type: the one being filled
            Access access{ Access::Public };
        };

        // What a file's read found of the classes read before it, and what it added to theirs.
        struct FileTrace
        {
            OwnerLookups lookups;
            AddedMembersList added;

            [[nodiscard]] AddedMembers& addedTo(const Type& owner);
        };

        AddedMembers& FileTrace::addedTo(const Type& owner)
        {
            for (AddedMembers& members : added)
            {
                if (members.owner == owner.qualifiedName)
                    return members;
            }
            return added.emplace_back(AddedMembers{ .owner = owner.qualifiedName });
        }

        // Reads one file's tokens into the surface. A read of any C++ takes none of the routine's
        // macros; in a header it takes what stands at namespace scope for exported, the header
        // for a module, and a using-declaration there for a re-publication.
        class FileReader
        {
        public:
            FileReader(Surface&, std::size_t file, const SourceText&, std::wstring folder,
                ScanMode, HintRules, bool header, FileTrace&);
            void read();
        private:
            struct Specifiers
            {
                std::size_t typeStart{};
                bool isStatic{};
                bool isVirtual{};
                bool isConstant{};
            };
            enum class StatementPart
            {
                Declaration,
                TypeTarget,
                Initializer
            };
        private:
            [[nodiscard]] const Token* peek(std::size_t ahead = 0) const;
            [[nodiscard]] std::wstring_view tokenText(const Token& token) const
            {
                return m_sourceText.tokenText(token);
            }
            [[nodiscard]] bool isPunctuator(const Token*, std::wstring_view) const;
            [[nodiscard]] bool isName(const Token*, std::wstring_view) const;
            void advance() { ++m_tokenIndex; }
            [[nodiscard]] Place placeOf(const Token&) const;
            [[nodiscard]] std::wstring currentNamespace() const;
            [[nodiscard]] bool isScopeExported() const;
            [[nodiscard]] Scope* currentTypeScope();
            [[nodiscard]] Type* resolveOwnerType(std::wstring_view qualifier);

            void readDeclarations();
            [[nodiscard]] std::wstring readModuleName();
            void readModuleLine(bool exported);
            void readImport(bool exported);
            void readNamespace(bool exported, bool inlined);
            [[nodiscard]] std::wstring readNamespaceName();
            void readBlock(bool exported);
            void noteInclude(const Token& directive);
            void readTemplateHead(const Token& keyword, Prefix&);
            void skipRequiresClause();
            [[nodiscard]] Type declaredType(const Token& keyword, const Prefix&, TypeKind,
                std::wstring_view name);
            void readType(TypeKind, const Prefix&);
            void readEnum(const Prefix&);
            void readUsing(const Prefix&);
            void readUsingDeclaration(const Token& keyword);
            void readTypedef(const Prefix&);
            void addAlias(const Token& keyword, const Prefix&, const Token& name,
                std::wstring target, std::wstring_view parameters = {});
            void readConcept(const Prefix&);
            void readMacro(const Token& name, Type* owner, Access);
            void readDeclarator(const Prefix&);
            [[nodiscard]] Specifiers leadingSpecifiers(std::size_t nameAt) const;
            void readFunction(const Prefix&, const Token& start, std::size_t nameAt,
                std::wstring name, std::size_t parenAt);
            void readVariable(const Prefix&, const Token& start, std::size_t nameAt,
                std::size_t end);
            // The parameters are a constructor's, whose initializer list is read for what it
            // hands the bases; null for any other body.
            void skipBody(Type* owner, Access, bool initializers, const ConstructorParameters*);
            // Where the current token opens an initializer naming a base of the owner, what it
            // hands the base goes to the owner's restatements, argument by argument. See README
            void readBaseInitializer(Type& owner, const ConstructorParameters&);
            // The restatement an argument spells, from its first token to its last: a construction,
            // a qualified name, or a bare constant. Nothing for the caller's own values, a literal
            // or an expression.
            [[nodiscard]] std::optional<Restatement> restatementOf(std::size_t first,
                std::size_t last, const Names& parameters) const;
            // The index past the bracket matching the one at the index - a round, square or curly
            // one - and past the angle matching the < there; the end where none matches.
            [[nodiscard]] std::size_t indexAfterMatchingBracket(std::size_t open) const;
            [[nodiscard]] std::size_t indexAfterAngleBrackets(std::size_t open) const;
            void skipBalanced(std::wstring_view open, std::wstring_view close);
            void skipAngles();
            void skipDeclaration();
            void skipToSemicolon(StatementPart part);
            void skipThroughSemicolon();
            [[nodiscard]] std::wstring readQualifiedName();
            [[nodiscard]] std::wstring declarationTextBetween(std::size_t first,
                std::size_t last) const;
            [[nodiscard]] Comment commentAt(std::size_t line, std::optional<std::size_t> fallback,
                std::wstring_view name, bool aboveCounts = true) const;
        private:
            Surface& m_surface;
            std::size_t m_fileIndex;
            const SourceText& m_sourceText;
            std::wstring m_relativeFolder;
            bool m_anyCpp{ false };
            HintRules m_hintRules;
            bool m_isHeader{ false };
            std::size_t m_tokenIndex{ 0 };
            std::vector<Scope> m_scopes;
            std::optional<Module> m_module;
            // The file's own constants by name, which type a bare one handed to a base.
            std::unordered_map<std::wstring, std::wstring> m_fileScopeVariableTypes;
            FileTrace& m_trace;
        };

        FileReader::FileReader(Surface& surface, const std::size_t file, const SourceText& text,
            std::wstring folder, const ScanMode mode, const HintRules rules, const bool header,
            FileTrace& trace)
            :
            m_surface{ surface },
            m_fileIndex{ file },
            m_sourceText{ text },
            m_relativeFolder{ std::move(folder) },
            m_anyCpp{ mode == ScanMode::AnyCppAndDelphi },
            m_hintRules{ rules },
            m_isHeader{ header },
            m_trace{ trace }
        {
        }

        void FileReader::read()
        {
            if (m_isHeader)
            {
                Module module{
                    .name = m_surface.files()[m_fileIndex].relative,
                    .file = m_fileIndex,
                    .isInterface = true,
                    .isHeader = true
                };
                for (const Include& include : m_sourceText.includes())
                    module.imports.push_back({ .name = include.name, .exported = false });
                m_module = std::move(module);
            }
            readDeclarations();
            // A stray closing brace ends a read early; whatever follows is read on its own.
            while (peek())
            {
                advance();
                readDeclarations();
            }
            if (m_module)
                m_surface.addModule(std::move(*m_module));
        }

        const Token* FileReader::peek(const std::size_t ahead) const
        {
            const TokenList& tokens = m_sourceText.tokens();
            if (m_tokenIndex + ahead >= tokens.size())
                return nullptr;
            return &tokens[m_tokenIndex + ahead];
        }

        bool FileReader::isPunctuator(const Token* token, const std::wstring_view value) const
        {
            return token && token->type == TokenType::Punctuator && tokenText(*token) == value;
        }

        bool FileReader::isName(const Token* token, const std::wstring_view value) const
        {
            return token && token->type == TokenType::Name && tokenText(*token) == value;
        }

        Place FileReader::placeOf(const Token& token) const
        {
            return { m_fileIndex, token.line + 1 };
        }

        std::wstring FileReader::currentNamespace() const
        {
            for (auto scope = m_scopes.rbegin(); scope != m_scopes.rend(); ++scope)
            {
                if (scope->kind == Scope::Kind::Namespace)
                    return scope->name;
            }
            return {};
        }

        // A header exports what it declares anywhere but in an anonymous namespace.
        bool FileReader::isScopeExported() const
        {
            for (auto scope = m_scopes.rbegin(); scope != m_scopes.rend(); ++scope)
            {
                if (scope->anonymous)
                    return false;
                if (scope->kind == Scope::Kind::Namespace && !m_isHeader)
                    return scope->exported;
            }
            return m_isHeader;
        }

        Scope* FileReader::currentTypeScope()
        {
            if (m_scopes.empty() || m_scopes.back().kind != Scope::Kind::Type)
                return nullptr;
            return &m_scopes.back();
        }

        // The class a qualified definition belongs to, read before it; the trace keeps the find.
        Type* FileReader::resolveOwnerType(const std::wstring_view qualifier)
        {
            OwnerLookup lookup{ .spelled = std::wstring{ qualifier }, .scope = currentNamespace() };
            const Type* found = m_surface.resolve(lookup.spelled, lookup.scope);
            Type* owner = found ? m_surface.typeNamed(found->qualifiedName) : nullptr;
            if (owner)
            {
                lookup.found = owner->qualifiedName;
                lookup.name = owner->name;
                lookup.bases = owner->bases;
            }
            m_trace.lookups.push_back(std::move(lookup));
            return owner;
        }

        void FileReader::readDeclarations()
        {
            Prefix prefix;
            while (const Token* token = peek())
            {
                switch (token->type)
                {
                    case TokenType::Comment:
                        advance();
                        continue;
                    case TokenType::Directive:
                        if (m_isHeader)
                            noteInclude(*token);
                        advance();
                        continue;
                    case TokenType::Attribute:
                        if (!prefix.first)
                            prefix.first = token;
                        advance();
                        continue;
                    case TokenType::Literal:
                    case TokenType::Number:
                        advance();
                        continue;
                    case TokenType::Punctuator:
                        if (tokenText(*token) == L"}")
                            return;
                        if (tokenText(*token) == L"~" && peek(1)
                            && peek(1)->type == TokenType::Name)
                        {
                            readDeclarator(prefix);
                            prefix = {};
                            continue;
                        }
                        if (tokenText(*token) == L"{")
                            skipBalanced(L"{", L"}");
                        else
                            advance();
                        prefix = {};
                        continue;
                    case TokenType::Name:
                        break;
                }

                const std::wstring_view word = tokenText(*token);
                if (word == Words::Exported)
                {
                    advance();
                    if (isPunctuator(peek(), L"{"))
                        readBlock(true);
                    else if (isName(peek(), Words::Module))
                        readModuleLine(true);
                    else if (isName(peek(), Words::Import))
                        readImport(true);
                    else
                    {
                        prefix.exported = true;
                        continue;
                    }
                    prefix = {};
                    continue;
                }
                if (word == Words::Module)
                    readModuleLine(false);
                else if (word == Words::Import)
                    readImport(false);
                else if (word == Words::NameSpace)
                    readNamespace(prefix.exported, false);
                else if (word == Words::InlineWord && isName(peek(1), Words::NameSpace))
                {
                    advance();
                    readNamespace(prefix.exported, true);
                }
                else if (word == Words::ExternWord && peek(1)
                    && peek(1)->type == TokenType::Literal && isPunctuator(peek(2), L"{"))
                {
                    advance();
                    advance();
                    readBlock(prefix.exported || isScopeExported());
                }
                else if (word == Words::TemplateWord)
                {
                    advance();
                    readTemplateHead(*token, prefix);
                    continue;
                }
                else if (word == Words::RequiresWord)
                {
                    advance();
                    skipRequiresClause();
                    continue;
                }
                else if (word == Words::TypedefWord && m_anyCpp)
                    readTypedef(prefix);
                else if (word == Words::FriendWord || word == Words::TypedefWord
                    || word == Words::StaticAssert)
                {
                    skipDeclaration();
                }
                else if (word == Words::UsingWord)
                    readUsing(prefix);
                else if (word == Words::ConceptWord)
                    readConcept(prefix);
                else if (word == Words::ClassWord)
                    readType(TypeKind::Class, prefix);
                else if (word == Words::StructWord)
                    readType(TypeKind::Struct, prefix);
                else if (word == Words::UnionWord)
                    readType(TypeKind::Union, prefix);
                else if (word == Words::EnumWord)
                    readEnum(prefix);
                else if (currentTypeScope() && isPunctuator(peek(1), L":")
                    && (word == Words::PublicWord || word == Words::ProtectedWord
                        || word == Words::PrivateWord))
                {
                    Scope& scope = *currentTypeScope();
                    if (word == Words::PublicWord)
                        scope.access = Access::Public;
                    else if (word == Words::ProtectedWord)
                        scope.access = Access::Protected;
                    else
                        scope.access = Access::Private;
                    advance();
                    advance();
                }
                else if (!m_anyCpp && (propertyMacro(word) || word == Words::DeclareEvent))
                {
                    Scope* scope = currentTypeScope();
                    readMacro(*token, scope ? scope->type.get() : nullptr,
                        scope ? scope->access : Access::Public);
                }
                else
                    readDeclarator(prefix);
                prefix = {};
            }
        }

        std::wstring FileReader::readModuleName()
        {
            advance();
            std::wstring name;
            while (const Token* token = peek())
            {
                if (isPunctuator(token, L";"))
                    break;
                if (token->type == TokenType::Name || token->type == TokenType::Punctuator)
                    name += tokenText(*token);
                advance();
            }
            advance();
            return name;
        }

        // module X; export module X :Part; module; module :private;
        void FileReader::readModuleLine(const bool exported)
        {
            const std::wstring name = readModuleName();
            if (name.empty() || name.starts_with(L':'))
                return;
            Module module;
            module.name = name;
            module.file = m_fileIndex;
            module.isInterface = exported;
            m_module = std::move(module);
        }

        void FileReader::readImport(const bool exported)
        {
            const std::wstring name = readModuleName();
            if (!m_module)
            {
                Module module;
                module.file = m_fileIndex;
                m_module = std::move(module);
            }
            m_module->imports.push_back({ .name = name, .exported = exported });
        }

        // An inline namespace adds nothing to a name - the namespace enclosing it is where its
        // declarations are named from - whatever name it has, a dropped macro call's included.
        void FileReader::readNamespace(const bool exported, const bool inlined)
        {
            advance();
            Scope scope;
            scope.kind = Scope::Kind::Namespace;
            if (inlined)
            {
                while (peek() && !isPunctuator(peek(), L"{") && !isPunctuator(peek(), L";"))
                    advance();
                scope.name = currentNamespace();
                scope.exported = exported || isScopeExported();
            }
            else if (isPunctuator(peek(), L"{"))
            {
                scope.name = currentNamespace();
                scope.anonymous = true;
            }
            else
            {
                const std::wstring name = readNamespaceName();
                if (isPunctuator(peek(), L"="))
                {
                    skipThroughSemicolon();
                    return;
                }
                const std::wstring enclosing = currentNamespace();
                if (name.empty())
                    scope.name = enclosing;
                else if (enclosing.empty())
                    scope.name = name;
                else
                    scope.name = enclosing + std::wstring{ k_scope } + name;
                scope.exported = exported || isScopeExported();
            }
            if (!isPunctuator(peek(), L"{"))
            {
                skipThroughSemicolon();
                return;
            }
            advance();
            m_scopes.push_back(std::move(scope));
            readDeclarations();
            m_scopes.pop_back();
            if (isPunctuator(peek(), L"}"))
                advance();
        }

        // An include standing outside any type - see Surface::encloseIncludes.
        void FileReader::noteInclude(const Token& directive)
        {
            if (currentTypeScope())
                return;
            const std::wstring nameSpace = currentNamespace();
            for (const Include& include : m_sourceText.includes())
            {
                if (include.line != directive.line)
                    continue;
                m_surface.addEnclosedInclude({
                    .file = m_fileIndex,
                    .included = include.name,
                    .nameSpace = nameSpace
                });
            }
        }

        // a::b::c, where a component written inline - a::inline b - adds nothing.
        std::wstring FileReader::readNamespaceName()
        {
            std::wstring name;
            while (const Token* token = peek())
            {
                if (isName(token, Words::InlineWord))
                {
                    advance();
                    if (peek() && peek()->type == TokenType::Name)
                        advance();
                }
                else if (token->type == TokenType::Name)
                {
                    if (!name.empty())
                        name += k_scope;
                    name += tokenText(*token);
                    advance();
                }
                else
                {
                    break;
                }
                if (!isPunctuator(peek(), L"::"))
                    break;
                advance();
            }
            return name;
        }

        // export { ... } and extern "C" { ... } - a namespace scope in all but name, adding nothing
        // to the names it holds.
        void FileReader::readBlock(const bool exported)
        {
            advance();
            Scope scope;
            scope.kind = Scope::Kind::Namespace;
            scope.name = currentNamespace();
            scope.exported = exported;
            m_scopes.push_back(std::move(scope));
            readDeclarations();
            m_scopes.pop_back();
            if (isPunctuator(peek(), L"}"))
                advance();
        }

        void FileReader::readTemplateHead(const Token& keyword, Prefix& prefix)
        {
            if (!isPunctuator(peek(), L"<"))
                return;
            const std::size_t open = m_tokenIndex;
            skipAngles();
            if (m_tokenIndex - open > 2)
                prefix.templateParameters = declarationTextBetween(open + 1, m_tokenIndex - 2);
            prefix.templateLine = keyword.line;
        }

        // A requires clause between a template head and its declaration: a bracketed expression,
        // or constraints joined with && and ||, each a name with its arguments.
        void FileReader::skipRequiresClause()
        {
            while (const Token* token = peek())
            {
                if (isPunctuator(token, L"("))
                {
                    skipBalanced(L"(", L")");
                }
                else if (isPunctuator(token, L"!"))
                {
                    advance();
                    continue;
                }
                else
                {
                    while (peek() && (peek()->type == TokenType::Name
                        || isPunctuator(peek(), L"::")))
                    {
                        advance();
                    }
                    if (isPunctuator(peek(), L"<"))
                        skipAngles();
                }
                const bool joinsAnd = isPunctuator(peek(), L"&") && isPunctuator(peek(1), L"&");
                const bool joinsOr = isPunctuator(peek(), L"|") && isPunctuator(peek(1), L"|");
                if (!joinsAnd && !joinsOr)
                    return;
                advance();
                advance();
            }
        }

        Type FileReader::declaredType(const Token& keyword, const Prefix& prefix,
            const TypeKind kind, const std::wstring_view name)
        {
            const Scope* outer = kind == TypeKind::Concept ? nullptr : currentTypeScope();
            Type type;
            if (outer)
                type.name = outer->type->name + std::wstring{ k_scope };
            type.name += name;
            type.nameSpace = currentNamespace();
            type.updateQualifiedName();
            type.kind = kind;
            type.module = m_module ? m_module->name : std::wstring{};
            type.exported = outer ? outer->type->exported : (prefix.exported || isScopeExported());
            type.access = outer ? outer->access : Access::Public;
            type.folder = m_relativeFolder;
            type.place = placeOf(keyword);
            type.comment = commentAt(keyword.line, prefix.templateLine, name);
            return type;
        }

        // class X : public Y { ... }; - and the forward declaration, the specialization, the
        // DERIVED_TEXT_CLASS body the TextEngine writes as a macro.
        void FileReader::readType(const TypeKind kind, const Prefix& prefix)
        {
            const Token& keyword = *peek();
            advance();
            while (peek() && peek()->type == TokenType::Attribute)
                advance();
            if (isName(peek(), Words::AlignasWord))
            {
                advance();
                skipBalanced(L"(", L")");
            }
            std::wstring name = readQualifiedName();
            if (!name.empty() && isPunctuator(peek(), L"<"))
            {
                const std::size_t open = m_tokenIndex;
                skipAngles();
                name += L"<" + declarationTextBetween(open + 1, m_tokenIndex - 2) + L">";
            }
            // template<...> class Outer<...>::Inner { ... } defines a class declared in Outer.
            if (isPunctuator(peek(), L"::"))
            {
                skipThroughSemicolon();
                return;
            }
            if (isName(peek(), Words::FinalWord))
                advance();
            while (peek() && peek()->type == TokenType::Comment)
                advance();

            if (name.empty())
            {
                if (isPunctuator(peek(), L"{"))
                    skipBalanced(L"{", L"}");
                skipThroughSemicolon();
                return;
            }
            if (isPunctuator(peek(), L";"))
            {
                advance();
                return;
            }

            Type type = declaredType(keyword, prefix, kind, name);
            type.templateParameters = prefix.templateParameters;

            bool bodyless = false;
            if (isPunctuator(peek(), L":"))
            {
                advance();
                const std::size_t first = m_tokenIndex;
                std::size_t last = m_tokenIndex;
                while (const Token* token = peek())
                {
                    if (isPunctuator(token, L"{") || isPunctuator(token, L";"))
                        break;
                    if (isName(token, k_textMacro))
                    {
                        type.bases.emplace_back(k_textBase);
                        advance();
                        bodyless = true;
                        break;
                    }
                    if (isPunctuator(token, L"<"))
                    {
                        skipAngles();
                        last = m_tokenIndex - 1;
                        continue;
                    }
                    if (isPunctuator(token, L"("))
                    {
                        skipBalanced(L"(", L")");
                        last = m_tokenIndex - 1;
                        continue;
                    }
                    last = m_tokenIndex;
                    advance();
                }
                if (!bodyless && last >= first)
                {
                    for (std::wstring& base : splitArguments(declarationTextBetween(first, last)))
                    {
                        std::wstring_view spelled = base;
                        bool stripped = true;
                        while (stripped)
                        {
                            stripped = false;
                            for (const std::wstring_view word : k_baseWords)
                            {
                                if (spelled.starts_with(word) && spelled.size() > word.size()
                                    && ClaFi::isHorizontalBlank(spelled[word.size()]))
                                {
                                    spelled = trimmed(spelled.substr(word.size()));
                                    stripped = true;
                                }
                            }
                        }
                        if (!spelled.empty())
                            type.bases.emplace_back(spelled);
                    }
                }
            }

            if (bodyless || !isPunctuator(peek(), L"{"))
            {
                if (isPunctuator(peek(), L";"))
                    advance();
                m_surface.addType(std::move(type));
                return;
            }

            advance();
            Scope scope;
            scope.kind = Scope::Kind::Type;
            scope.name = type.qualifiedName;
            scope.access = kind == TypeKind::Class ? Access::Private : Access::Public;
            scope.type = std::make_unique<Type>(std::move(type));
            m_scopes.push_back(std::move(scope));
            readDeclarations();
            std::unique_ptr<Type> read = std::move(m_scopes.back().type);
            m_scopes.pop_back();
            if (isPunctuator(peek(), L"}"))
                advance();
            // A declarator after the body - `} instance;` - belongs to no surface.
            skipThroughSemicolon();
            m_surface.addType(std::move(*read));
        }

        void FileReader::readEnum(const Prefix& prefix)
        {
            const Token& keyword = *peek();
            advance();
            const bool scoped = isName(peek(), Words::ClassWord)
                || isName(peek(), Words::StructWord);
            if (scoped)
                advance();
            const std::wstring name = readQualifiedName();
            std::wstring base;
            if (isPunctuator(peek(), L":"))
            {
                advance();
                const std::size_t first = m_tokenIndex;
                while (peek() && !isPunctuator(peek(), L"{") && !isPunctuator(peek(), L";"))
                    advance();
                if (m_tokenIndex > first)
                    base = declarationTextBetween(first, m_tokenIndex - 1);
            }
            if (name.empty() || !isPunctuator(peek(), L"{"))
            {
                if (isPunctuator(peek(), L"{"))
                    skipBalanced(L"{", L"}");
                skipThroughSemicolon();
                return;
            }

            Type type = declaredType(keyword, prefix, TypeKind::Enum, name);
            type.target = base;
            type.scoped = scoped;

            advance();
            while (const Token* token = peek())
            {
                if (isPunctuator(token, L"}"))
                    break;
                if (token->type != TokenType::Name)
                {
                    advance();
                    continue;
                }
                EnumMember member;
                member.name = tokenText(*token);
                member.place = placeOf(*token);
                // A member on the enum's own line has only the comment on that line; the one
                // above is the enum's.
                member.comment = commentAt(token->line, std::nullopt,
                    name + std::wstring{ k_scope } + member.name, token->line != keyword.line);
                advance();
                member.value = enumInitializer(m_sourceText, m_tokenIndex, SourceLanguage::Cpp,
                    [this]() {
                        return peek();
                    });
                type.members.push_back(std::move(member));
                if (isPunctuator(peek(), L","))
                    advance();
            }
            if (isPunctuator(peek(), L"}"))
                advance();
            skipThroughSemicolon();
            m_surface.addType(std::move(type));
        }

        // using X = ...; is an alias and is read; using Base::name; is a using-declaration and is
        // read inside a type; a using-directive is passed over.
        void FileReader::readUsing(const Prefix& prefix)
        {
            const Token& keyword = *peek();
            advance();
            if (isName(peek(), Words::NameSpace) || isName(peek(), Words::EnumWord))
            {
                skipThroughSemicolon();
                return;
            }
            const Token* nameToken = peek();
            if (!nameToken || nameToken->type != TokenType::Name || !isPunctuator(peek(1), L"="))
            {
                readUsingDeclaration(keyword);
                return;
            }
            advance();
            advance();
            const std::size_t first = m_tokenIndex;
            skipToSemicolon(StatementPart::TypeTarget);
            addAlias(keyword, prefix, *nameToken,
                m_tokenIndex > first
                    ? declarationTextBetween(first, m_tokenIndex - 1) : std::wstring{},
                prefix.templateParameters);
            if (isPunctuator(peek(), L";"))
                advance();
        }

        // Inside a type, using Base::Base takes the base's constructors and using Base::name
        // republishes a member under the label the line stands in. At a header's namespace scope
        // it re-publishes a declaration into the namespace - see Surface::republish - and at a
        // module's it is passed over.
        void FileReader::readUsingDeclaration(const Token& keyword)
        {
            const TokenList& tokens = m_sourceText.tokens();
            Scope* scope = currentTypeScope();
            std::size_t first = m_tokenIndex;
            if (isName(peek(), Words::TypenameWord))
                ++first;
            std::size_t last = m_tokenIndex;
            while (peek() && !isPunctuator(peek(), L";"))
            {
                last = m_tokenIndex;
                advance();
            }
            if (isPunctuator(peek(), L";"))
                advance();
            const bool qualified = last >= first + 2 && tokens[last].type == TokenType::Name
                && isPunctuator(&tokens[last - 1], L"::");
            if (!scope && qualified && m_isHeader && isScopeExported())
            {
                m_surface.addRepublication({
                    .file = m_fileIndex,
                    .nameSpace = currentNamespace(),
                    .named = declarationTextBetween(first, last)
                });
                return;
            }
            if (!scope || !qualified)
                return;
            Using declaration;
            declaration.base = declarationTextBetween(first, last - 2);
            declaration.name = std::wstring{ tokenText(tokens[last]) };
            declaration.access = scope->access;
            declaration.place = placeOf(keyword);
            declaration.comment = commentAt(keyword.line, std::nullopt, declaration.name);
            scope->type->usings.push_back(std::move(declaration));
        }

        // typedef X Y; as the alias using Y = X; states. A typedef naming a function's type, an
        // array's or a type it defines on the spot is passed over.
        void FileReader::readTypedef(const Prefix& prefix)
        {
            const TokenList& tokens = m_sourceText.tokens();
            const Token& keyword = *peek();
            advance();
            const std::size_t first = m_tokenIndex;
            std::size_t last = m_tokenIndex;
            bool plain = true;
            while (const Token* token = peek())
            {
                if (isPunctuator(token, L";"))
                    break;
                if (isPunctuator(token, L"(") || isPunctuator(token, L"[")
                    || isPunctuator(token, L"{"))
                {
                    plain = false;
                    break;
                }
                last = m_tokenIndex;
                advance();
            }
            if (!plain)
            {
                skipThroughSemicolon();
                return;
            }
            if (isPunctuator(peek(), L";"))
                advance();
            if (last <= first || tokens[last].type != TokenType::Name)
                return;
            addAlias(keyword, prefix, tokens[last], declarationTextBetween(first, last - 1));
        }

        void FileReader::addAlias(const Token& keyword, const Prefix& prefix,
            const Token& nameToken, std::wstring target, const std::wstring_view parameters)
        {
            Type type = declaredType(keyword, prefix, TypeKind::Alias, tokenText(nameToken));
            type.templateParameters = parameters;
            type.target = std::move(target);
            m_surface.addType(std::move(type));
        }

        void FileReader::readConcept(const Prefix& prefix)
        {
            const Token& keyword = *peek();
            advance();
            const Token* nameToken = peek();
            if (!nameToken || nameToken->type != TokenType::Name || !isPunctuator(peek(1), L"="))
            {
                skipThroughSemicolon();
                return;
            }
            advance();
            advance();
            const std::size_t first = m_tokenIndex;
            skipToSemicolon(StatementPart::TypeTarget);
            Type type = declaredType(keyword, prefix, TypeKind::Concept, tokenText(*nameToken));
            type.templateParameters = prefix.templateParameters;
            if (m_tokenIndex > first)
                type.target = declarationTextBetween(first, m_tokenIndex - 1);
            if (isPunctuator(peek(), L";"))
                advance();
            m_surface.addType(std::move(type));
        }

        // DECLARE_PROPERTY and its kind, BIND_PROPERTY_*, READ_PROPERTY and REQUIRE_PROPERTY,
        // DECLARE_EVENT.
        void FileReader::readMacro(const Token& name, Type* owner, const Access access)
        {
            const std::wstring_view word = tokenText(name);
            advance();
            Names arguments;
            if (isPunctuator(peek(), L"("))
            {
                const std::size_t open = m_tokenIndex;
                skipBalanced(L"(", L")");
                if (m_tokenIndex - open > 2)
                    arguments = splitArguments(declarationTextBetween(open + 1, m_tokenIndex - 2));
            }
            if (isPunctuator(peek(), L";"))
                advance();
            const Place place = placeOf(name);

            if (word == Words::DeclareEvent)
            {
                if (arguments.size() < 3)
                {
                    m_surface.addProblem({ true, place,
                        L"DECLARE_EVENT takes an event type, a handler alias and a method" });
                    return;
                }
                if (!owner)
                {
                    m_surface.addProblem({ true, place,
                        L"event " + arguments[0] + L" declared outside a class" });
                    return;
                }
                Event event;
                event.type = arguments[0];
                event.alias = arguments[1];
                event.method = arguments[2];
                event.access = access;
                event.place = place;
                event.comment = commentAt(name.line, std::nullopt, event.type);
                if (owner->place.file != m_fileIndex)
                    m_trace.addedTo(*owner).events.push_back(event);
                owner->events.push_back(std::move(event));
                return;
            }

            const std::optional<PropertyForm> form = propertyMacro(word);
            if (!form)
                return;
            Property property;
            property.form = *form;
            property.access = access;
            property.place = place;
            std::size_t defaultStart = arguments.size();
            if (declaresStorage(*form))
            {
                const bool writable = *form == PropertyForm::Writable;
                const std::size_t wanted = writable ? 4 : 3;
                if (arguments.size() < wanted)
                {
                    m_surface.addProblem({ true, place, writable
                        ? L"property declaration takes a type, a name, a setter and a default"
                        : L"property declaration takes a type, a name and a default" });
                    return;
                }
                property.type = arguments[0];
                property.name = arguments[1];
                if (writable)
                    property.setter = arguments[2];
                defaultStart = wanted - 1;
                property.target = std::wstring{ k_memberPrefix } + property.name;
            }
            else if (*form == PropertyForm::Read)
            {
                if (arguments.size() < 2)
                {
                    m_surface.addProblem({ true, place,
                        L"READ_PROPERTY takes a type and a default" });
                    return;
                }
                property.type = arguments[0];
                property.name = arguments[0];
                defaultStart = 1;
                property.target = property.name;
            }
            else if (*form == PropertyForm::Required)
            {
                if (arguments.empty())
                {
                    m_surface.addProblem({ true, place, L"REQUIRE_PROPERTY takes a type" });
                    return;
                }
                property.type = arguments[0];
                property.name = propertyNameOf(arguments[0]);
                property.target = property.name;
            }
            else
            {
                if (arguments.empty())
                {
                    m_surface.addProblem({ true, place, L"a property binding takes a type first" });
                    return;
                }
                property.type = arguments[0];
                property.name = propertyNameOf(arguments[0]);
                if (arguments.size() > 1)
                {
                    property.target = withoutDefault(arguments[1]);
                }
            }
            if (!owner)
            {
                m_surface.addProblem({ true, place,
                    L"property " + property.name + L" declared outside a class" });
                return;
            }
            for (std::size_t i = defaultStart; i != arguments.size(); ++i)
            {
                if (!property.defaultValue.empty())
                    property.defaultValue += L", ";
                property.defaultValue += arguments[i];
            }
            property.comment = commentAt(name.line, std::nullopt, property.name);
            if (owner->place.file != m_fileIndex)
                m_trace.addedTo(*owner).properties.push_back(property);
            owner->properties.push_back(std::move(property));
        }

        // Anything else: a function or a variable, declared or defined, member or free.
        void FileReader::readDeclarator(const Prefix& prefix)
        {
            const TokenList& tokens = m_sourceText.tokens();
            const Token& start = prefix.first ? *prefix.first : *peek();
            std::size_t i = m_tokenIndex;
            CppNesting nesting;
            std::size_t nameAt = tokens.size();
            std::wstring name;
            std::size_t parenAt = tokens.size();
            const Token* previous = nullptr;
            while (i != tokens.size())
            {
                const Token& token = tokens[i];
                if (token.type == TokenType::Comment || token.type == TokenType::Directive)
                {
                    ++i;
                    continue;
                }
                if (token.type == TokenType::Name)
                {
                    const std::wstring_view word = tokenText(token);
                    if (word == Words::OperatorWord && nesting.outside())
                    {
                        // operator==, operator(), operator bool: the name runs to the parameters.
                        nameAt = i;
                        name = std::wstring{ word };
                        ++i;
                        if (i < tokens.size() && isPunctuator(&tokens[i], L"(")
                            && i + 1 < tokens.size() && isPunctuator(&tokens[i + 1], L")"))
                        {
                            name += L"()";
                            i += 2;
                        }
                        while (i != tokens.size() && !isPunctuator(&tokens[i], L"("))
                        {
                            if (tokens[i].type == TokenType::Name && !name.ends_with(L' ')
                                && Syntax::isNameChar(name.back(), Cpp))
                            {
                                name += L' ';
                            }
                            name += tokenText(tokens[i]);
                            ++i;
                        }
                        if (i != tokens.size())
                            parenAt = i;
                        break;
                    }
                    if (nesting.outside())
                    {
                        nameAt = i;
                        name = previous && isPunctuator(previous, L"~")
                            ? L"~" + std::wstring{ word }
                            : std::wstring{ word };
                    }
                    previous = &token;
                    ++i;
                    continue;
                }
                if (token.type != TokenType::Punctuator)
                {
                    previous = &token;
                    ++i;
                    continue;
                }
                const std::wstring_view mark = tokenText(token);
                if (mark == L"(" && nesting.outside())
                {
                    parenAt = i;
                    break;
                }
                if (nesting.outside()
                    && (mark == L";" || mark == L"{" || mark == L"=" || mark == L":"))
                {
                    break;
                }
                nesting.take(m_sourceText.line(token.line), token.start);
                previous = &token;
                ++i;
            }

            if (parenAt != tokens.size() && nameAt != tokens.size())
            {
                readFunction(prefix, start, nameAt, std::move(name), parenAt);
                return;
            }
            if (nameAt == tokens.size())
            {
                m_tokenIndex = i;
                skipThroughSemicolon();
                return;
            }
            readVariable(prefix, start, nameAt, i);
        }

        FileReader::Specifiers FileReader::leadingSpecifiers(const std::size_t nameAt) const
        {
            Specifiers result{ .typeStart = m_tokenIndex };
            while (result.typeStart < nameAt)
            {
                const Token& token = m_sourceText.tokens()[result.typeStart];
                if (token.type == TokenType::Name
                    && Syntax::isListed(k_specifiers, tokenText(token)))
                {
                    const std::wstring_view word = tokenText(token);
                    if (word == Words::StaticWord)
                    {
                        result.isStatic = true;
                    }
                    else if (word == Words::VirtualWord)
                    {
                        result.isVirtual = true;
                    }
                    else if (word == Words::ConstexprWord || word == Words::ConstinitWord)
                    {
                        result.isConstant = true;
                    }
                }
                else if (token.type != TokenType::Attribute)
                {
                    break;
                }
                ++result.typeStart;
            }
            return result;
        }

        void FileReader::readFunction(const Prefix& prefix, const Token& start,
            const std::size_t nameAt, std::wstring name, const std::size_t parenAt)
        {
            const TokenList& tokens = m_sourceText.tokens();

            // A name qualified by a type is a definition of a member declared elsewhere.
            std::size_t qualifierStart = nameAt;
            while (qualifierStart >= m_tokenIndex + 2
                && isPunctuator(&tokens[qualifierStart - 1], L"::"))
            {
                std::size_t before = qualifierStart - 2;
                if (isPunctuator(&tokens[before], L">"))
                {
                    CppNesting nesting;
                    for (std::size_t i = m_tokenIndex; i < qualifierStart - 1; ++i)
                    {
                        const Token& token = tokens[i];
                        if (token.type == TokenType::Punctuator)
                        {
                            if (nesting.outside() && tokenText(token) == L"<" && i > m_tokenIndex)
                            {
                                before = i - 1;
                            }
                            nesting.take(m_sourceText.line(token.line), token.start);
                        }
                    }
                }
                if (tokens[before].type != TokenType::Name)
                    break;
                qualifierStart = before;
            }
            const bool qualified = qualifierStart != nameAt;
            const std::size_t qualifierEnd = qualified ? nameAt - 2 : nameAt;

            Function function;
            function.name = std::move(name);
            function.templateParameters = prefix.templateParameters;
            function.place = placeOf(start);

            const Specifiers specifiers = leadingSpecifiers(nameAt);
            function.isStatic = specifiers.isStatic;
            function.isVirtual = specifiers.isVirtual;
            const std::size_t typeStart = specifiers.typeStart;
            const std::size_t typeEnd = qualified ? qualifierStart : nameAt;
            const bool hasTilde = typeEnd > typeStart && isPunctuator(&tokens[typeEnd - 1], L"~");
            if (typeEnd > typeStart + (hasTilde ? 1 : 0))
                function.returnType = declarationTextBetween(typeStart,
                    typeEnd - 1 - (hasTilde ? 1 : 0));

            // The parameters, then the tail up to the body, the initializer list or the end.
            m_tokenIndex = parenAt;
            skipBalanced(L"(", L")");
            Scope* scope = currentTypeScope();
            Type* owner = nullptr;
            if (qualified)
                owner = resolveOwnerType(declarationTextBetween(qualifierStart, qualifierEnd));
            else if (scope)
                owner = scope->type.get();

            // A constructor's initializer list is read for what it hands the bases.
            const bool constructs = owner && !function.name.starts_with(L'~')
                && function.name == bareName(owner->name);
            ConstructorParameters parameters;
            const Names arguments = splitArguments(
                declarationTextBetween(parenAt + 1, m_tokenIndex - 2));
            function.overloadKey = overloadKey(function.name, arguments,
                constructs ? &parameters : nullptr);
            CppNesting nesting;
            bool readingQualifiers = true;
            std::size_t signatureEnd = m_tokenIndex - 1;
            bool opensBody = false;
            while (const Token* token = peek())
            {
                if (token->type == TokenType::Comment)
                {
                    advance();
                    continue;
                }
                if (readingQualifiers && token->type != TokenType::Attribute)
                {
                    const std::wstring_view word = tokenText(*token);
                    if (word == Words::ConstWord || word == L"volatile" || word == L"&" || word == L"&&")
                    {
                        function.overloadKey += word;
                    }
                    else
                    {
                        readingQualifiers = false;
                    }
                }
                if (token->type == TokenType::Name)
                {
                    const std::wstring_view word = tokenText(*token);
                    if (word == Words::OverrideWord || word == Words::FinalWord)
                        function.isVirtual = true;
                    if (word == Words::DeleteWord)
                        function.isDeleted = true;
                    if (word == Words::RequiresWord)
                    {
                        signatureEnd = m_tokenIndex;
                        advance();
                        skipRequiresClause();
                        signatureEnd = m_tokenIndex - 1;
                        continue;
                    }
                }
                if (nesting.outside() && isPunctuator(token, L";"))
                {
                    advance();
                    break;
                }
                if (nesting.outside() && (isPunctuator(token, L"{") || isPunctuator(token, L":")))
                {
                    opensBody = true;
                    function.hasBody = true;
                    break;
                }
                if (token->type == TokenType::Punctuator)
                {
                    nesting.take(m_sourceText.line(token->line), token->start);
                }
                signatureEnd = m_tokenIndex;
                advance();
            }
            if (tokenText(tokens[signatureEnd]) == L"0")
                function.isVirtual = true;
            function.signature = m_sourceText.declarationText(start, tokens[signatureEnd]);

            if (!qualified)
            {
                if (scope)
                {
                    const std::wstring_view ownerBare = bareName(scope->type->name);
                    if (function.name.starts_with(L'~'))
                        function.kind = FunctionKind::Destructor;
                    else if (function.name == ownerBare)
                        function.kind = FunctionKind::Constructor;
                    function.access = scope->access;
                    function.comment = commentAt(start.line, prefix.templateLine, function.name);
                    scope->type->functions.push_back(std::move(function));
                }
                else if ((prefix.exported || isScopeExported())
                    && !(m_anyCpp && isDeductionGuide(function)))
                {
                    function.comment = commentAt(start.line, prefix.templateLine, function.name);
                    FreeFunction free;
                    free.nameSpace = currentNamespace();
                    free.module = m_module ? m_module->name : std::wstring{};
                    free.exported = true;
                    free.function = std::move(function);
                    m_surface.addFunction(std::move(free));
                }
            }
            if (opensBody)
            {
                skipBody(owner, scope ? scope->access : Access::Public, isPunctuator(peek(), L":"),
                    constructs ? &parameters : nullptr);
            }
        }

        void FileReader::readVariable(const Prefix& prefix, const Token& start,
            const std::size_t nameAt, const std::size_t end)
        {
            const TokenList& tokens = m_sourceText.tokens();
            // A qualified name defines a variable declared elsewhere - a class's static member.
            if (nameAt > m_tokenIndex && isPunctuator(&tokens[nameAt - 1], L"::"))
            {
                m_tokenIndex = end;
                skipThroughSemicolon();
                return;
            }
            Field field;
            field.name = std::wstring{ tokenText(tokens[nameAt]) };
            field.place = placeOf(start);

            const Specifiers specifiers = leadingSpecifiers(nameAt);
            field.isStatic = specifiers.isStatic;
            field.isConstant = specifiers.isConstant;
            const std::size_t typeStart = specifiers.typeStart;
            if (nameAt > typeStart)
                field.type = declarationTextBetween(typeStart, nameAt - 1);
            if (field.isStatic && field.type.starts_with(Words::ConstWord))
                field.isConstant = true;

            // The initializer: what follows = up to the end, or the braces themselves.
            m_tokenIndex = end;
            if (isPunctuator(peek(), L"="))
            {
                advance();
                const std::size_t first = m_tokenIndex;
                skipToSemicolon(StatementPart::Initializer);
                if (m_tokenIndex > first)
                    field.value = declarationTextBetween(first, m_tokenIndex - 1);
            }
            else if (isPunctuator(peek(), L"{"))
            {
                const std::size_t first = m_tokenIndex;
                skipBalanced(L"{", L"}");
                field.value = declarationTextBetween(first, m_tokenIndex - 1);
            }
            skipThroughSemicolon();
            const Token& last = tokens[m_tokenIndex - 1];

            Scope* scope = currentTypeScope();
            if (!scope)
                m_fileScopeVariableTypes[field.name] = std::wstring{ plainType(field.type) };
            if (scope)
            {
                field.access = scope->access;
                field.comment = commentAt(start.line, prefix.templateLine, field.name);
                scope->type->fields.push_back(std::move(field));
            }
            else if (prefix.exported || isScopeExported())
            {
                field.comment = commentAt(start.line, prefix.templateLine, field.name);
                Variable variable;
                variable.nameSpace = currentNamespace();
                variable.module = m_module ? m_module->name : std::wstring{};
                variable.declaration = m_sourceText.originalDeclarationText(start, last);
                variable.exported = true;
                variable.field = std::move(field);
                m_surface.addVariable(std::move(variable));
            }
        }

        // A body, from the initializer list or the opening brace to the closing one, read for the
        // binds written in it: the property binds and reads go to the owner, the constructor's
        // initializers and hand-written Props::get calls to the surface, and what a constructor
        // hands a base to the owner's restatements. In an initializer list a brace after a name is
        // an initializer; the body's brace follows a bracket or a brace.
        void FileReader::skipBody(Type* owner, const Access access, const bool initializers,
            const ConstructorParameters* parameters)
        {
            const TokenList& tokens = m_sourceText.tokens();
            int depth = 0;
            bool inBody = !initializers;
            const Token* previous = nullptr;
            while (const Token* token = peek())
            {
                if (isPunctuator(token, L"{"))
                {
                    if (!inBody && depth == 0)
                    {
                        const bool initializer = previous
                            && (previous->type == TokenType::Name || isPunctuator(previous, L">"));
                        if (!initializer)
                            inBody = true;
                    }
                    ++depth;
                }
                else if (isPunctuator(token, L"}"))
                {
                    --depth;
                    if (inBody && depth <= 0)
                    {
                        advance();
                        return;
                    }
                }
                else if (!inBody && depth == 0 && isPunctuator(token, L";"))
                {
                    advance();
                    return;
                }
                else if (token->type == TokenType::Name && !m_anyCpp)
                {
                    const std::wstring_view word = tokenText(*token);
                    if (propertyMacro(word))
                    {
                        readMacro(*token, owner, access);
                        previous = &tokens[m_tokenIndex - 1];
                        continue;
                    }
                    if (Syntax::isListed(k_bindMacros, word) && isPunctuator(peek(1), L"("))
                    {
                        const Place place = placeOf(*token);
                        advance();
                        const std::size_t open = m_tokenIndex;
                        skipBalanced(L"(", L")");
                        if (m_tokenIndex - open > 2)
                        {
                            const Names arguments = splitArguments(
                                declarationTextBetween(open + 1, m_tokenIndex - 2));
                            if (!arguments.empty())
                                m_surface.addBinding({ .name = arguments[0], .place = place });
                        }
                        previous = &tokens[m_tokenIndex - 1];
                        continue;
                    }
                    if (word == Words::Props && isPunctuator(peek(1), L"::")
                        && (isName(peek(2), Words::Get) || isName(peek(2), Words::Find))
                        && (isPunctuator(peek(3), L"(") || isPunctuator(peek(3), L"<")))
                    {
                        m_surface.addPropsRead(placeOf(*token));
                    }
                    // A qualified base is read once, from its first name.
                    const bool heads = !inBody && depth == 0 && !isPunctuator(previous, L"::");
                    if (parameters && owner && heads)
                        readBaseInitializer(*owner, *parameters);
                }
                previous = token;
                advance();
            }
        }

        void FileReader::readBaseInitializer(Type& owner, const ConstructorParameters& parameters)
        {
            const TokenList& tokens = m_sourceText.tokens();
            std::size_t nameEnd = m_tokenIndex;
            while (nameEnd + 2 < tokens.size() && isPunctuator(&tokens[nameEnd + 1], L"::")
                && tokens[nameEnd + 2].type == TokenType::Name)
            {
                nameEnd += 2;
            }
            std::size_t open = nameEnd + 1;
            if (open < tokens.size() && isPunctuator(&tokens[open], L"<"))
                open = indexAfterAngleBrackets(open);
            if (open >= tokens.size())
                return;
            if (!isPunctuator(&tokens[open], L"{") && !isPunctuator(&tokens[open], L"("))
                return;
            const std::wstring_view spelled = tokenText(tokens[nameEnd]);
            const bool base = std::ranges::any_of(owner.bases, [&](const std::wstring& candidate) {
                return bareName(withoutArguments(candidate)) == spelled;
            });
            if (!base)
                return;

            // The arguments, cut at the commas of the initializer's own level. Past the pack, a
            // value stands after the caller's and wins over them; a constructor taking no pack
            // leaves the caller no say at all.
            std::size_t first = open + 1;
            std::size_t lastCode = open;
            CppNesting nesting;
            bool fixed = !parameters.packed;
            for (std::size_t i = open + 1; i < tokens.size(); ++i)
            {
                const Token& token = tokens[i];
                if (token.type == TokenType::Comment)
                    continue;
                bool closes = false;
                bool parts = false;
                if (token.type == TokenType::Punctuator)
                {
                    const std::wstring_view mark = tokenText(token);
                    closes = nesting.brackets == 0 && (mark == L")" || mark == L"]" || mark == L"}");
                    parts = mark == L"," && nesting.outside();
                    nesting.take(m_sourceText.line(token.line), token.start);
                }
                if (closes || parts)
                {
                    if (lastCode >= first)
                    {
                        std::optional<Restatement> restatement;
                        if (declarationTextBetween(first, lastCode).ends_with(k_ellipsis))
                            fixed = true;
                        else
                            restatement = restatementOf(first, lastCode, parameters.names);
                        if (restatement)
                        {
                            restatement->fixed = fixed;
                            restatement->place = placeOf(tokens[first]);
                            if (owner.place.file != m_fileIndex)
                                m_trace.addedTo(owner).restatements.push_back(*restatement);
                            owner.restatements.push_back(std::move(*restatement));
                        }
                    }
                    if (closes)
                        return;
                    first = i + 1;
                }
                lastCode = i;
            }
        }

        std::optional<Restatement> FileReader::restatementOf(const std::size_t first,
            const std::size_t last, const Names& parameters) const
        {
            const TokenList& tokens = m_sourceText.tokens();
            const Token& head = tokens[first];
            if (head.type != TokenType::Name)
                return std::nullopt;
            const std::wstring_view word = tokenText(head);
            const bool callers = std::ranges::any_of(parameters, [&](const std::wstring& name) {
                return name == word;
            });
            if (callers || Syntax::isListed(k_valueWords, word))
                return std::nullopt;

            std::size_t nameEnd = first;
            while (nameEnd + 2 <= last && isPunctuator(&tokens[nameEnd + 1], L"::")
                && tokens[nameEnd + 2].type == TokenType::Name)
            {
                nameEnd += 2;
            }
            std::size_t next = nameEnd + 1;
            if (next <= last && isPunctuator(&tokens[next], L"<"))
                next = indexAfterAngleBrackets(next);
            Restatement restatement{ .value = declarationTextBetween(first, last) };
            const std::wstring name = declarationTextBetween(first, nameEnd);
            if (next > last)
            {
                const std::size_t scope = name.rfind(k_scope);
                if (scope != std::wstring::npos)
                    restatement.type = name.substr(0, scope);
                else if (const auto local = m_fileScopeVariableTypes.find(name);
                    local != m_fileScopeVariableTypes.end())
                    restatement.type = local->second;
                return restatement;
            }
            const bool opens = isPunctuator(&tokens[next], L"{")
                || isPunctuator(&tokens[next], L"(");
            if (!opens || indexAfterMatchingBracket(next) != last + 1)
                return std::nullopt;
            restatement.type = name;
            return restatement;
        }

        std::size_t FileReader::indexAfterMatchingBracket(const std::size_t open) const
        {
            const TokenList& tokens = m_sourceText.tokens();
            int depth = 0;
            for (std::size_t i = open; i < tokens.size(); ++i)
            {
                const Token& token = tokens[i];
                if (token.type != TokenType::Punctuator)
                    continue;
                const std::wstring_view mark = tokenText(token);
                if (mark == L"(" || mark == L"[" || mark == L"{")
                    ++depth;
                if (mark == L")" || mark == L"]" || mark == L"}")
                    --depth;
                if (depth <= 0)
                    return i + 1;
            }
            return tokens.size();
        }

        std::size_t FileReader::indexAfterAngleBrackets(const std::size_t open) const
        {
            const TokenList& tokens = m_sourceText.tokens();
            CppNesting nesting;
            for (std::size_t i = open; i < tokens.size(); ++i)
            {
                const Token& token = tokens[i];
                if (token.type == TokenType::Punctuator)
                {
                    nesting.take(m_sourceText.line(token.line), token.start);
                    if (nesting.outside())
                    {
                        return i + 1;
                    }
                }
            }
            return tokens.size();
        }

        // From the opening bracket at the current token to past its match.
        void FileReader::skipBalanced(const std::wstring_view open, const std::wstring_view close)
        {
            int depth = 0;
            while (const Token* token = peek())
            {
                if (isPunctuator(token, open))
                    ++depth;
                else if (isPunctuator(token, close))
                {
                    --depth;
                    if (depth <= 0)
                    {
                        advance();
                        return;
                    }
                }
                advance();
            }
        }

        void FileReader::skipAngles()
        {
            m_tokenIndex = indexAfterAngleBrackets(m_tokenIndex);
        }

        // To past the end of a declaration: its terminator, or the body it opens.
        void FileReader::skipDeclaration()
        {
            int depth = 0;
            while (const Token* token = peek())
            {
                if (depth == 0 && isPunctuator(token, L"{"))
                {
                    skipBalanced(L"{", L"}");
                    if (isPunctuator(peek(), L";"))
                        advance();
                    return;
                }
                if (isPunctuator(token, L"(") || isPunctuator(token, L"["))
                    ++depth;
                if (isPunctuator(token, L")") || isPunctuator(token, L"]"))
                    --depth;
                if (depth <= 0 && isPunctuator(token, L";"))
                {
                    advance();
                    return;
                }
                if (isPunctuator(token, L"}"))
                    return;
                advance();
            }
        }

        void FileReader::skipToSemicolon(const StatementPart part)
        {
            const bool brackets = part != StatementPart::TypeTarget;
            int depth = 0;
            while (const Token* token = peek())
            {
                if (isPunctuator(token, L"(") || isPunctuator(token, L"{")
                    || (brackets && isPunctuator(token, L"[")))
                {
                    ++depth;
                }
                else if (isPunctuator(token, L")") || isPunctuator(token, L"}")
                    || (brackets && isPunctuator(token, L"]")))
                {
                    --depth;
                    if (depth < 0 && part == StatementPart::Declaration)
                    {
                        return;
                    }
                }
                else if (depth <= 0 && isPunctuator(token, L";"))
                {
                    return;
                }
                advance();
            }
        }

        void FileReader::skipThroughSemicolon()
        {
            skipToSemicolon(StatementPart::Declaration);
            if (isPunctuator(peek(), L";"))
            {
                advance();
            }
        }

        std::wstring FileReader::readQualifiedName()
        {
            std::wstring name;
            if (isPunctuator(peek(), L"::"))
                advance();
            while (peek() && peek()->type == TokenType::Name)
            {
                name += tokenText(*peek());
                advance();
                if (!isPunctuator(peek(), L"::") || !peek(1) || peek(1)->type != TokenType::Name)
                    break;
                name += k_scope;
                advance();
            }
            return name;
        }

        std::wstring FileReader::declarationTextBetween(const std::size_t first,
            const std::size_t last) const
        {
            const TokenList& tokens = m_sourceText.tokens();
            if (first > last || last >= tokens.size())
                return {};
            return m_sourceText.declarationText(tokens[first], tokens[last]);
        }

        Comment FileReader::commentAt(const std::size_t line,
            const std::optional<std::size_t> fallback, const std::wstring_view name,
            const bool aboveCounts) const
        {
            Comment comment = declarationComment(m_sourceText, line, name, SourceLanguage::Cpp,
                m_hintRules, docCommentBody, [this](Comment& result, std::size_t i) {
                    result.aboveWidth = std::max(result.aboveWidth,
                        m_sourceText.lineWidthWithoutTrailingSpace(i));
                    const std::wstring_view written = trimmed(m_sourceText.line(i));
                    if (!result.above.empty() && written.starts_with(k_blockComment))
                        result.above.emplace_back();
                    const std::wstring body = removeCommentSeparators(docCommentBody(written));
                    if (!body.starts_with(k_todo))
                        result.above.push_back(body);
                }, aboveCounts, fallback);
            if (comment.text == bareName(name))
                comment.text.clear();
            return comment;
        }

        [[nodiscard]] std::wstring posixRelative(const std::filesystem::path& file,
            const std::filesystem::path& root)
        {
            std::error_code error;
            const std::filesystem::path relative = std::filesystem::relative(file, root, error);
            std::wstring text = (error ? file : relative).generic_wstring();
            return text;
        }

        // The steps of a scan, as its times name them.
        namespace Steps
        {
            constexpr std::wstring_view ListFiles = L"list files";
            constexpr std::wstring_view ReadFiles = L"read files";
            constexpr std::wstring_view LexSources = L"lex sources";
            constexpr std::wstring_view GatherMacros = L"gather macros";
            constexpr std::wstring_view GatherSymbols = L"gather symbols";
            constexpr std::wstring_view ExpandSources = L"expand sources";
            constexpr std::wstring_view ReadSources = L"read sources";
            constexpr std::wstring_view ReadUnits = L"read units";
            constexpr std::wstring_view MergeUnits = L"merge units";
            constexpr std::wstring_view EncloseIncludes = L"enclose includes";
            constexpr std::wstring_view Republish = L"republish";
            constexpr std::wstring_view DropRedeclarations = L"drop redeclarations";
            constexpr std::wstring_view SettlePascal = L"settle pascal";
            constexpr std::wstring_view ResolveAll = L"resolve all";
            constexpr std::wstring_view TakeCached = L"take cached";
        }

        // What a file of the tree is to a read.
        enum class FileRole
        {
            Module,
            Header,
            PascalUnit,
            PascalInclude
        };

        struct ScanFile
        {
            std::filesystem::path path;
            FileRole role{ FileRole::Module };
            std::size_t sourceRootIndex{ 0 };
            std::optional<FileStamp> stamp;
        };

        using ScanFileList = std::vector<ScanFile>;

        // Collects unique files from source folders and groups them by scan order.
        class SourceFileCollector
        {
        public:
            explicit SourceFileCollector(ScanMode);
            // Include subfolders when requested and skip paths already collected.
            void collectFolder(const SourceFolder&, std::size_t root);
            [[nodiscard]] ScanFileList takeFilesInScanOrder();
        private:
            void considerFile(const std::filesystem::directory_entry&, std::size_t root);
            [[nodiscard]] static bool precedesInScanOrder(const ScanFile&, const ScanFile&);
        private:
            ScanMode m_mode;
            ScanFileList m_moduleInterfaces{};
            ScanFileList m_headersOrImplementations{};
            ScanFileList m_pascalUnits{};
            ScanFileList m_pascalIncludes{};
            std::set<std::filesystem::path> m_seenPaths{};
        };

        SourceFileCollector::SourceFileCollector(const ScanMode mode)
            :
            m_mode{ mode }
        {
        }

        // A folder whose name starts with a dot - .git, .vs - is left out with everything under it,
        // which is what the recursion has to be told before the step that would enter it.
        void SourceFileCollector::collectFolder(const SourceFolder& folder, const std::size_t root)
        {
            std::error_code error;
            if (!folder.subfolders)
            {
                for (const std::filesystem::directory_entry& entry :
                    std::filesystem::directory_iterator{ folder.path, error })
                {
                    if (entry.is_regular_file(error))
                        considerFile(entry, root);
                }
                return;
            }
            std::filesystem::recursive_directory_iterator walk{
                folder.path,
                std::filesystem::directory_options::skip_permission_denied,
                error
            };
            const std::filesystem::recursive_directory_iterator end{};
            while (walk != end)
            {
                const std::filesystem::directory_entry& entry = *walk;
                if (entry.is_directory(error))
                {
                    if (entry.path().filename().wstring().starts_with(k_hiddenPrefix))
                        walk.disable_recursion_pending();
                }
                else if (entry.is_regular_file(error))
                {
                    considerFile(entry, root);
                }
                walk.increment(error);
                if (error)
                    break;
            }
        }

        // The stamp comes with the listing - on Windows the entry holds it already.
        void SourceFileCollector::considerFile(const std::filesystem::directory_entry& entry,
            const std::size_t root)
        {
            const std::filesystem::path& path = entry.path();
            ScanFileList* list = nullptr;
            FileRole role = FileRole::Module;
            const std::wstring extension = path.extension().wstring();
            if (m_mode == ScanMode::ClaFiModules)
            {
                if (extension == k_interfaceExtension)
                    list = &m_moduleInterfaces;
                else if (extension == k_implementationExtension)
                    list = &m_headersOrImplementations;
            }
            else if (Syntax::isListedNoCase(k_moduleExtensions, extension))
            {
                list = &m_moduleInterfaces;
            }
            else if (Syntax::isListedNoCase(k_headerExtensions, extension))
            {
                list = &m_headersOrImplementations;
                role = FileRole::Header;
            }
            else if (Syntax::isListedNoCase(k_pascalExtensions, extension))
            {
                list = &m_pascalUnits;
                role = FileRole::PascalUnit;
            }
            else if (equalIgnoringCase(k_pascalInclude, extension))
            {
                list = &m_pascalIncludes;
                role = FileRole::PascalInclude;
            }
            if (!list || !m_seenPaths.insert(path.lexically_normal()).second)
                return;
            std::optional<FileStamp> stamp;
            std::error_code sizeError;
            std::error_code timeError;
            const std::uintmax_t size = entry.file_size(sizeError);
            const std::filesystem::file_time_type written = entry.last_write_time(timeError);
            if (!sizeError && !timeError)
            {
                stamp = FileStamp{
                    .size = size,
                    .written = static_cast<std::int64_t>(written.time_since_epoch().count())
                };
            }
            list->push_back({
                .path = path, .role = role, .sourceRootIndex = root, .stamp = stamp
            });
        }

        // Move the files out in scan order and reset the collector. Module interfaces come
        // first, then implementation files or headers, Pascal units and Pascal include files.
        // Sort each group by source folder and then by path.
        ScanFileList SourceFileCollector::takeFilesInScanOrder()
        {
            ScanFileList result;
            for (ScanFileList* list : { &m_moduleInterfaces, &m_headersOrImplementations,
                &m_pascalUnits, &m_pascalIncludes })
            {
                std::ranges::sort(*list, precedesInScanOrder);
                result.insert(result.end(), std::make_move_iterator(list->begin()),
                    std::make_move_iterator(list->end()));
                list->clear();
            }
            m_seenPaths.clear();
            return result;
        }

        bool SourceFileCollector::precedesInScanOrder(const ScanFile& left, const ScanFile& right)
        {
            if (left.sourceRootIndex != right.sourceRootIndex)
                return left.sourceRootIndex < right.sourceRootIndex;
            return left.path < right.path;
        }

        [[nodiscard]] ScanFileList collectScanFiles(const SourceFolders& sources,
            const ScanMode mode)
        {
            SourceFileCollector gathering{ mode };
            for (std::size_t root = 0; root != sources.size(); ++root)
                gathering.collectFolder(sources[root], root);
            return gathering.takeFilesInScanOrder();
        }

        // Where a file stands in the surface: its record's index, and the folder it is read as.
        struct FilePlace
        {
            std::size_t file{ 0 };
            std::wstring folder;
        };

        // The file's record in the surface, and the folder it stands in, as a path under its
        // source's root - so that folders of one name under two sources are one.
        [[nodiscard]] FilePlace addSourceFile(Surface& surface, const SourceFolders& sources,
            const ScanFile& file)
        {
            const std::filesystem::path& root = sources[file.sourceRootIndex].path;
            SourceFile record;
            record.path = file.path;
            record.relative = posixRelative(file.path, root);
            record.root = file.sourceRootIndex;
            std::wstring folder = posixRelative(file.path.parent_path(), root);
            if (folder == L".")
                folder.clear();
            return { .file = surface.addFile(std::move(record)), .folder = std::move(folder) };
        }

        using PathKey = std::filesystem::path::string_type;

        [[nodiscard]] PathKey normalizedPathKey(const std::filesystem::path& path)
        {
            return path.lexically_normal().native();
        }

        // Reuses unchanged files and stages the next scan cache. See README#scan-cache
        class ScanCacheUpdate
        {
        public:
            ScanCacheUpdate(ScanCache*, ScanMode, HintRules);
            [[nodiscard]] bool isEnabled() const { return m_cache != nullptr; }
            // Returns the cached file if its stamp matches.
            [[nodiscard]] CachedFile* findUnchangedFile(const ScanFile&);
            [[nodiscard]] const CachedFiles& previousFiles() const { return m_previous; }
            [[nodiscard]] const PascalSymbols& previousSymbols() const { return m_previousSymbols; }
            void stageFile(CachedFile);
            void commit(PascalSymbols);   // stores the staged files in scan order
        private:
            ScanCache* m_cache;
            ScanMode m_mode;
            HintRules m_rules;
            CachedFiles m_previous;
            PascalSymbols m_previousSymbols;
            std::unordered_map<PathKey, std::size_t> m_previousIndexByPath;
            CachedFiles m_stagedFiles;
        };

        ScanCacheUpdate::ScanCacheUpdate(ScanCache* cache, const ScanMode mode,
            const HintRules rules)
            :
            m_cache{ cache },
            m_mode{ mode },
            m_rules{ rules }
        {
            if (!m_cache || m_cache->mode != mode || m_cache->hints != rules)
                return;
            m_previous = std::move(m_cache->files);
            m_previousSymbols = std::move(m_cache->symbols);
            for (std::size_t i = 0; i != m_previous.size(); ++i)
                m_previousIndexByPath.emplace(normalizedPathKey(m_previous[i].path), i);
        }

        CachedFile* ScanCacheUpdate::findUnchangedFile(const ScanFile& file)
        {
            if (!file.stamp)
                return nullptr;
            const auto found = m_previousIndexByPath.find(normalizedPathKey(file.path));
            if (found == m_previousIndexByPath.end())
                return nullptr;
            CachedFile& cached = m_previous[found->second];
            return cached.stamp == *file.stamp ? &cached : nullptr;
        }

        void ScanCacheUpdate::stageFile(CachedFile file)
        {
            if (m_cache)
                m_stagedFiles.push_back(std::move(file));
        }

        void ScanCacheUpdate::commit(PascalSymbols symbols)
        {
            if (!m_cache)
                return;
            m_cache->mode = m_mode;
            m_cache->hints = m_rules;
            m_cache->symbols = std::move(symbols);
            m_cache->files = std::move(m_stagedFiles);
        }

        // Reads the file into the surface, and answers what the scan after it takes of the file.
        [[nodiscard]] CachedFile readSource(Surface& surface, const FilePlace& place,
            const ScanFile& file, const SourceText& source, const ScanMode mode,
            const HintRules rules, const ScanCacheUpdate& cache)
        {
            const bool header = file.role == FileRole::Header;
            const RecordCounts counts = surface.recordCounts();
            FileTrace trace;
            FileReader reader{
                surface, place.file, source, place.folder, mode, rules, header, trace
            };
            reader.read();
            if (!cache.isEnabled())
                return {};
            return {
                .path = file.path,
                .stamp = file.stamp.value_or(FileStamp{}),
                .records = surface.recordsSince(counts),
                .lookups = std::move(trace.lookups),
                .added = std::move(trace.added)
            };
        }

        // Whether each class the file was read against is found again, alike in name and bases.
        [[nodiscard]] bool ownerLookupsMatch(const Surface& surface, const OwnerLookups& lookups)
        {
            for (const OwnerLookup& lookup : lookups)
            {
                const Type* found = surface.resolve(lookup.spelled, lookup.scope);
                const Type* owner = found ? surface.typeNamed(found->qualifiedName) : nullptr;
                if (!owner)
                {
                    if (!lookup.found.empty())
                        return false;
                    continue;
                }
                if (owner->qualifiedName != lookup.found || owner->name != lookup.name
                    || owner->bases != lookup.bases)
                {
                    return false;
                }
            }
            return true;
        }

        void restoreCachedMembers(Surface& surface, const AddedMembersList& added,
            const std::size_t file)
        {
            for (const AddedMembers& members : added)
            {
                Type* owner = surface.typeNamed(members.owner);
                if (!owner)
                    continue;
                for (Property property : members.properties)
                {
                    property.place.file = file;
                    owner->properties.push_back(std::move(property));
                }
                for (Event event : members.events)
                {
                    event.place.file = file;
                    owner->events.push_back(std::move(event));
                }
                for (Restatement restatement : members.restatements)
                {
                    restatement.place.file = file;
                    owner->restatements.push_back(std::move(restatement));
                }
            }
        }

        // Restore the previous record counts if a cached owner lookup has changed.
        [[nodiscard]] bool tryReuseCachedFile(Surface& surface, const CachedFile& cached,
            const std::size_t file)
        {
            const RecordCounts counts = surface.recordCounts();
            surface.addRecords(cached.records, file);
            if (!ownerLookupsMatch(surface, cached.lookups))
            {
                surface.dropRecordsSince(counts);
                return false;
            }
            restoreCachedMembers(surface, cached.added, file);
            return true;
        }

        // A file that cannot be read is left out.
        void readClaFiModules(Surface& surface, const SourceFolders& sources,
            const ScanFileList& files, const HintRules rules, ScanCacheUpdate& cache,
            StepClock& clock)
        {
            for (const ScanFile& file : files)
            {
                std::optional<FilePlace> place;
                if (CachedFile* cached = cache.findUnchangedFile(file))
                {
                    place = addSourceFile(surface, sources, file);
                    const bool reused = tryReuseCachedFile(surface, *cached, place->file);
                    clock.lap(Steps::TakeCached);
                    if (reused)
                    {
                        cache.stageFile(std::move(*cached));
                        continue;
                    }
                }
                const std::optional<std::wstring> text = Documents::readTextFile(file.path);
                clock.lap(Steps::ReadFiles);
                if (!text)
                    continue;
                const SourceText source{ *text };
                clock.lap(Steps::LexSources);
                if (!place)
                    place = addSourceFile(surface, sources, file);
                cache.stageFile(readSource(surface, *place, file, source, ScanMode::ClaFiModules,
                    rules, cache));
                clock.lap(Steps::ReadSources);
            }
        }

        [[nodiscard]] bool isPascal(const ScanFile& file)
        {
            return file.role == FileRole::PascalUnit || file.role == FileRole::PascalInclude;
        }

        using SourceTextsByFile = std::vector<std::optional<std::wstring>>;
        using CachedFilesByIndex = std::vector<CachedFile*>;

        // Whether the tree's macros come out as they did for the scan before.
        [[nodiscard]] bool matchesPreviousMacros(const Macros& macros, const CachedFiles& previous)
        {
            Macros before;
            for (const CachedFile& file : previous)
                before.mergeFileMacros(file.macros);
            return macros.sameDefinitions(before);
        }

        // **Every file is gathered from before any is read**, a macro being used far from the
        // header that defines it and a Delphi symbol far from the unit testing it; each is read
        // from disk once, for both passes. A Delphi include file is gathered from only. The units
        // are read on every thread the hardware has, each into a surface of its own, and taken
        // into the one surface in file order, so its records stand as one thread would put them.
        [[nodiscard]] PascalSymbols readAnyCppAndDelphi(Surface& surface,
            const SourceFolders& sources, const ScanFileList& files, const HintRules rules,
            ScanCacheUpdate& cache, StepClock& clock)
        {
            const std::size_t count = files.size();
            if (!std::in_range<int>(count))
                throw std::length_error{ "Too many source files" };
            const int jobs = static_cast<int>(count);
            CachedFilesByIndex cached(count);
            for (std::size_t i = 0; i != count; ++i)
                cached[i] = cache.findUnchangedFile(files[i]);
            SourceTextsByFile texts(count);
            const auto readUncachedSources = [&]() {
                spreadOverCores(jobs, [&](const std::size_t i) {
                    if (!cached[i] && !texts[i])
                        texts[i] = Documents::readTextFile(files[i].path);
                });
            };
            readUncachedSources();
            clock.lap(Steps::ReadFiles);

            Macros macros;
            std::vector<FileMacros> macrosByFile(count);
            for (std::size_t i = 0; i != count; ++i)
            {
                if (isPascal(files[i]))
                    continue;
                if (cached[i])
                {
                    macrosByFile[i] = cached[i]->macros;
                    macros.mergeFileMacros(macrosByFile[i]);
                }
                else if (texts[i])
                {
                    const SourceText gathered{ *texts[i], Preprocess::Gather, &macros };
                    macrosByFile[i] = macros.endFile();
                }
            }
            if (!matchesPreviousMacros(macros, cache.previousFiles()))
            {
                for (std::size_t i = 0; i != count; ++i)
                {
                    if (!isPascal(files[i]))
                        cached[i] = nullptr;
                }
                readUncachedSources();
            }
            clock.lap(Steps::GatherMacros);

            std::unordered_set<PathKey> unchangedPaths;
            bool needsPascalSymbolScan = false;
            for (std::size_t i = 0; i != count; ++i)
            {
                if (cached[i])
                    unchangedPaths.insert(normalizedPathKey(files[i].path));
                else if (isPascal(files[i]) && texts[i] && definesSymbols(*texts[i]))
                    needsPascalSymbolScan = true;
            }
            for (const CachedFile& file : cache.previousFiles())
            {
                if (file.definesSymbols && !unchangedPaths.contains(normalizedPathKey(file.path)))
                    needsPascalSymbolScan = true;
            }
            PascalSymbols symbols = cache.previousSymbols();
            if (needsPascalSymbolScan)
            {
                std::vector<std::wstring_view> symbolDefiningTexts;
                for (std::size_t i = 0; i != count; ++i)
                {
                    if (!isPascal(files[i]))
                        continue;
                    if (cached[i] && cached[i]->definesSymbols && !texts[i])
                        texts[i] = Documents::readTextFile(files[i].path);
                    if (texts[i] && definesSymbols(*texts[i]))
                        symbolDefiningTexts.emplace_back(*texts[i]);
                }
                symbols = pascalSymbolsOf(symbolDefiningTexts);
                if (symbols != cache.previousSymbols())
                {
                    for (std::size_t i = 0; i != count; ++i)
                    {
                        if (files[i].role == FileRole::PascalUnit)
                            cached[i] = nullptr;
                    }
                    readUncachedSources();
                }
            }
            clock.lap(Steps::GatherSymbols);

            // The records come first, so that a unit read on a worker knows its file's index.
            std::vector<std::optional<FilePlace>> places(count);
            for (std::size_t i = 0; i != count; ++i)
            {
                if ((cached[i] || texts[i]) && files[i].role != FileRole::PascalInclude)
                    places[i] = addSourceFile(surface, sources, files[i]);
            }
            std::vector<Surface> fragments(count);
            spreadOverCores(jobs, [&](const std::size_t i) {
                if (!places[i] || cached[i] || files[i].role != FileRole::PascalUnit)
                    return;
                readPascalUnit(fragments[i], places[i]->file, *texts[i], places[i]->folder,
                    symbols, rules);
            });
            clock.lap(Steps::ReadUnits);

            for (std::size_t i = 0; i != count; ++i)
            {
                const ScanFile& file = files[i];
                if (file.role == FileRole::PascalInclude)
                {
                    if (cached[i])
                    {
                        cache.stageFile(std::move(*cached[i]));
                    }
                    else if (texts[i])
                    {
                        cache.stageFile({
                            .path = file.path,
                            .stamp = file.stamp.value_or(FileStamp{}),
                            .definesSymbols = definesSymbols(*texts[i])
                        });
                    }
                    continue;
                }
                if (!places[i])
                    continue;
                if (file.role == FileRole::PascalUnit)
                {
                    if (cached[i])
                    {
                        surface.addRecords(cached[i]->records, places[i]->file);
                        cache.stageFile(std::move(*cached[i]));
                        clock.lap(Steps::TakeCached);
                        continue;
                    }
                    CachedFile read{
                        .path = file.path,
                        .stamp = file.stamp.value_or(FileStamp{}),
                        .records = cache.isEnabled()
                            ? fragments[i].recordsSince({}) : FileRecords{},
                        .definesSymbols = definesSymbols(*texts[i])
                    };
                    surface.append(std::move(fragments[i]));
                    cache.stageFile(std::move(read));
                    clock.lap(Steps::MergeUnits);
                    continue;
                }
                if (cached[i])
                {
                    const bool reused = tryReuseCachedFile(surface, *cached[i], places[i]->file);
                    clock.lap(Steps::TakeCached);
                    if (reused)
                    {
                        cache.stageFile(std::move(*cached[i]));
                        continue;
                    }
                    if (!texts[i])
                        texts[i] = Documents::readTextFile(file.path);
                    if (!texts[i])
                        continue;
                }
                const SourceText source{ *texts[i], Preprocess::Expand, &macros };
                clock.lap(Steps::ExpandSources);
                CachedFile read = readSource(surface, *places[i], file, source,
                    ScanMode::AnyCppAndDelphi, rules, cache);
                read.macros = std::move(macrosByFile[i]);
                cache.stageFile(std::move(read));
                clock.lap(Steps::ReadSources);
            }
            surface.encloseIncludes();
            clock.lap(Steps::EncloseIncludes);
            surface.republish();
            clock.lap(Steps::Republish);
            surface.dropRedeclarations();
            clock.lap(Steps::DropRedeclarations);
            settlePascal(surface);
            clock.lap(Steps::SettlePascal);
            return symbols;
        }

        [[nodiscard]] Surface scanWith(const SourceFolders& sources, const ScanMode mode,
            const HintRules rules, ScanCache* cache, ScanSteps* steps)
        {
            StepClock clock{ steps };
            Surface surface;
            surface.setMode(mode);
            surface.setHintRules(rules);
            const ScanFileList files = collectScanFiles(sources, mode);
            clock.lap(Steps::ListFiles);
            ScanCacheUpdate use{ cache, mode, rules };
            PascalSymbols symbols;
            if (mode == ScanMode::AnyCppAndDelphi)
                symbols = readAnyCppAndDelphi(surface, sources, files, rules, use, clock);
            else
                readClaFiModules(surface, sources, files, rules, use, clock);
            use.commit(std::move(symbols));
            surface.resolveAll();
            clock.lap(Steps::ResolveAll);
            surface.setScanned(std::chrono::floor<std::chrono::seconds>(
                std::chrono::system_clock::now()));
            return surface;
        }
    }

    Surface scanSources(const SourceFolders& sources, const ScanMode mode, const HintRules rules,
        ScanSteps* steps)
    {
        return scanWith(sources, mode, rules, nullptr, steps);
    }

    Surface scanSources(const SourceFolders& sources, const ScanMode mode, const HintRules rules,
        ScanCache& cache, ScanSteps* steps)
    {
        return scanWith(sources, mode, rules, &cache, steps);
    }
}
