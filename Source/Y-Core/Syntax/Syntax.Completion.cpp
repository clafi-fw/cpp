module ClaFi.Core.Syntax.Completion;

import ClaFi.Core.Syntax.Lexer;
import ClaFi.Core.Syntax.Types;

import ClaFi.Core.System.UiTypes;

import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::Syntax
{
    namespace
    {
        // In the enum's order.
        constexpr std::array<std::wstring_view, k_completionKindCount> k_kindNames = {
            L"keyword",
            L"type",
            L"class",
            L"function",
            L"procedure",
            L"property",
            L"field",
            L"constant",
            L"variable",
            L"key",
            L"value"
        };

        // A numeric run has no name. An escape belongs to the name only at its start.
        [[nodiscard]] std::size_t identifierStart(const std::wstring_view line,
            const std::size_t end, const Language& language)
        {
            const std::size_t first = startOfName(line, end, language);
            if (first == end || !isNameStart(line[first], language))
                return end;
            if (language.nameEscape && first && line[first - 1] == language.nameEscape)
                return first - 1;
            return first;
        }

        [[nodiscard]] std::size_t beforeBlanks(const std::wstring_view line, const std::size_t end)
        {
            return rightTrimmedView(line.substr(0, end), L" \t").size();
        }

        // Two adjacent dots delimit a range.
        [[nodiscard]] std::optional<std::size_t> memberDotBefore(const std::wstring_view line,
            const std::size_t start)
        {
            const std::size_t end = beforeBlanks(line, start);
            if (!end || line[end - 1] != L'.' || (end >= 2 && line[end - 2] == L'.'))
                return std::nullopt;
            return end - 1;
        }

        [[nodiscard]] bool memberSubjectBefore(const std::wstring_view line, const std::size_t dot,
            const Language& language)
        {
            const std::size_t end = beforeBlanks(line, dot);
            if (!end)
                return false;
            const wchar_t last = line[end - 1];
            return last == L')' || last == L']' || identifierStart(line, end, language) != end;
        }

        // Whether a character of the line stands in a comment or a string.
        [[nodiscard]] bool literalAt(const Tokens& lineTokens, const std::size_t pos)
        {
            for (const Token& token : lineTokens)
            {
                if (isCommentOrStringPart(token.kind) && token.range.contains(pos))
                    return true;
            }
            return false;
        }

        // Where the bracket at `closer` opens, a bracket inside a literal counting for none -
        // nothing where the line holds no opener for it.
        [[nodiscard]] std::optional<std::size_t> openerOf(const std::wstring_view line,
            const Tokens& lineTokens, const std::size_t closer)
        {
            if (literalAt(lineTokens, closer))
                return std::nullopt;
            std::size_t depth = 0;
            for (std::size_t pos = closer + 1; pos != 0;)
            {
                --pos;
                if (literalAt(lineTokens, pos))
                    continue;
                const wchar_t value = line[pos];
                if (value == L')' || value == L']')
                {
                    ++depth;
                }
                else if (value == L'(' || value == L'[')
                {
                    --depth;
                    if (depth == 0)
                        return pos;
                }
            }
            return std::nullopt;
        }

        // The class of that name, under the language's case rule - none for no name.
        [[nodiscard]] const CompletionEntry* classNamed(const Language& language,
            const CompletionEntries& entries, const std::wstring_view name)
        {
            if (name.empty())
                return nullptr;
            for (const CompletionEntry& entry : entries)
            {
                if (entry.kind == CompletionKind::Class
                    && completionNamesEqual(language, entry.name, name))
                    return &entry;
            }
            return nullptr;
        }

        // The type a link answers. A routine and a property answer theirs whatever brackets
        // follow - a call, an indexed property's element - and anything else only with none,
        // since what indexing it answers is stated nowhere.
        [[nodiscard]] std::wstring_view typeOfLink(const CompletionEntry& entry,
            const bool calledOrIndexed)
        {
            const bool answersType = entry.isRoutine() || entry.kind == CompletionKind::Property;
            if (calledOrIndexed && !answersType)
                return {};
            return entry.type;
        }

        // The class and its parents, the class first and each once.
        [[nodiscard]] CompletionClasses lineageOf(const Language& language,
            const CompletionEntries& entries, const CompletionEntry& type)
        {
            CompletionClasses lineage{ &type };
            while (true)
            {
                const CompletionEntry* parent =
                    classNamed(language, entries, lineage.back()->parent);
                // A class named again would walk the same classes for ever.
                if (!parent || std::ranges::find(lineage, parent) != lineage.end())
                    return lineage;
                lineage.push_back(parent);
            }
        }

        // The member of that name the lineage states nearest its first class.
        [[nodiscard]] const CompletionEntry* memberNamed(const Language& language,
            const CompletionClasses& lineage, const std::wstring_view name)
        {
            for (const CompletionEntry* owner : lineage)
            {
                for (const CompletionEntries* members : { &owner->methods, &owner->properties })
                {
                    for (const CompletionEntry& member : *members)
                    {
                        if (completionNamesEqual(language, member.name, name))
                            return &member;
                    }
                }
            }
            return nullptr;
        }

        // The declaration of that name in force at the caret, the innermost of several.
        [[nodiscard]] const Declaration* declarationNamed(const Language& language,
            const Declarations& declarations, const std::wstring_view name,
            const std::size_t caret)
        {
            const Declaration* found = nullptr;
            for (const Declaration& declaration : declarations)
            {
                if (!declaration.inForceAt(caret) || !completionNamesEqual(language, declaration.entry.name, name))
                    continue;
                if (!found || declaration.depth > found->depth)
                    found = &declaration;
            }
            return found;
        }

        // A link includes any calls and indexes after its name.
        [[nodiscard]] CompletionSubject subjectEndingAt(const Language& language,
            const std::wstring_view line, const Tokens& lineTokens, const std::size_t end)
        {
            CompletionSubject subject;
            std::size_t linkEnd = end;
            while (true)
            {
                // A call's or an index's brackets stand between a link's name and its dot.
                CompletionLink link;
                std::size_t nameEnd = beforeBlanks(line, linkEnd);
                while (nameEnd != 0 && (line[nameEnd - 1] == L')' || line[nameEnd - 1] == L']'))
                {
                    const std::optional<std::size_t> opener =
                        openerOf(line, lineTokens, nameEnd - 1);
                    if (!opener)
                        return {};
                    nameEnd = beforeBlanks(line, *opener);
                    link.calledOrIndexed = true;
                }
                const std::size_t start = identifierStart(line, nameEnd, language);
                if (start == nameEnd)
                    return {};
                link.name = line.substr(start, nameEnd - start);
                subject.push_back(link);
                const std::optional<std::size_t> dot = memberDotBefore(line, start);
                if (!dot)
                    break;
                linkEnd = *dot;
            }
            std::ranges::reverse(subject);
            return subject;
        }

        // Whether the word before the name starting there opens a routine's header, so that
        // the name's brackets open no call.
        [[nodiscard]] bool headerBefore(const Language& language, const std::wstring_view line,
            const std::size_t nameStart)
        {
            const std::size_t end = beforeBlanks(line, nameStart);
            const std::size_t start = identifierStart(line, end, language);
            if (start == end)
                return false;
            return isListed(language, language.routineWords, line.substr(start, end - start));
        }

        // The class the subject's root stands for: a name the text declares, by its type, else
        // one the host offers - a class naming itself, cast or not.
        [[nodiscard]] const CompletionEntry* rootClass(const Language& language,
            const CompletionEntries& entries, const Declarations& declarations,
            const CompletionLink& root, const std::size_t caret)
        {
            const Declaration* declared =
                declarationNamed(language, declarations, root.name, caret);
            if (declared)
                return classNamed(language, entries,
                    typeOfLink(declared->entry, root.calledOrIndexed));
            for (const CompletionEntry& entry : entries)
            {
                if (!completionNamesEqual(language, entry.name, root.name))
                    continue;
                if (entry.kind == CompletionKind::Class)
                    return &entry;
                return classNamed(language, entries, typeOfLink(entry, root.calledOrIndexed));
            }
            return nullptr;
        }

        // What a title line spaces its parts with, a no-break space among them.
        constexpr std::wstring_view k_titleBlanks = L" \t\u00A0";

        [[nodiscard]] std::size_t pastTitleBlanks(const std::wstring_view line,
            const std::size_t start, const std::size_t end)
        {
            if (start >= end)
                return start;
            const std::wstring_view part = line.substr(start, end - start);
            return end - leftTrimmedView(part, k_titleBlanks).size();
        }

        [[nodiscard]] std::size_t beforeTitleBlanks(const std::wstring_view line,
            const std::size_t start, const std::size_t end)
        {
            if (start >= end)
                return end;
            const std::wstring_view part = line.substr(start, end - start);
            return start + rightTrimmedView(part, k_titleBlanks).size();
        }

        // Whether the line holds nothing but comments and blanks, as a title block's lines do.
        [[nodiscard]] bool commentsOnly(const std::wstring_view text, const Tokens& tokens)
        {
            std::size_t pos = 0;
            for (const Token& token : tokens)
            {
                const bool blanksBefore =
                    pastTitleBlanks(text, pos, token.range.start) == token.range.start;
                if (!blanksBefore || token.kind != TokenKind::Comment)
                    return false;
                pos = token.range.end();
            }
            return pastTitleBlanks(text, pos, text.size()) == text.size();
        }

        struct TitleLine
        {
            TextRange key{};
            std::size_t equals{ std::wstring_view::npos };
        };

        // Completion also needs a key still being typed, before the equals sign.
        [[nodiscard]] std::optional<TitleLine> titleLine(const std::wstring_view text,
            const std::wstring_view prefix, const bool continued)
        {
            if (continued || prefix.empty() || !text.starts_with(prefix))
            {
                return std::nullopt;
            }
            const std::size_t equals = text.find(L'=', prefix.size());
            const std::size_t end = std::min(equals, text.size());
            const std::size_t start = pastTitleBlanks(text, prefix.size(), end);
            return TitleLine{ { start, beforeTitleBlanks(text, start, end) - start }, equals };
        }
    }

    const TitleKey* titleKeyNamed(const Language& language,
        const TitleBlock& block, const std::wstring_view name)
    {
        for (const TitleKey& key : block.keys)
        {
            if (completionNamesEqual(language, key.entry.name, name))
                return &key;
        }
        return nullptr;
    }

    std::wstring_view completionKindName(const CompletionKind kind)
    {
        return enumName(k_kindNames, kind);
    }

    std::optional<CompletionKind> completionKindOf(const std::wstring_view word)
    {
        return enumValue<CompletionKind>(k_kindNames, word, equalIgnoringCase);
    }

    std::wstring_view CompletionContext::typedPrefix(const std::wstring_view line) const
    {
        return line.substr(wordStart, caret - wordStart);
    }

    CompletionContext completionContextAt(const Language& language, const std::wstring_view line,
        std::size_t caret)
    {
        caret = std::min(caret, line.size());
        const std::size_t start = identifierStart(line, caret, language);
        CompletionContext place = {
            .wordStart = start,
            .caret = caret,
        };
        const std::optional<std::size_t> dot = memberDotBefore(line, start);
        place.isMemberAccess = dot && memberSubjectBefore(line, *dot, language);
        return place;
    }

    bool matchesCompletionPrefix(const Language& language, const std::wstring_view name,
        const std::wstring_view typed)
    {
        return language.ignoreCase ? startsWithIgnoringCase(name, typed) : name.starts_with(typed);
    }

    bool completionNameLess(const Language& language, const std::wstring_view left,
        const std::wstring_view right)
    {
        return language.ignoreCase ? lessIgnoringCase(left, right) : left < right;
    }

    bool completionNamesEqual(const Language& language, const std::wstring_view left,
        const std::wstring_view right)
    {
        return language.ignoreCase ? equalIgnoringCase(left, right) : left == right;
    }

    bool completionBlocked(const Tokens& lineTokens, const std::size_t caret)
    {
        // A caret right at the end of a string or comment still blocks completion.
        return caret != 0 && literalAt(lineTokens, caret - 1);
    }

    CompletionSubject completionSubject(const Language& language, const std::wstring_view line,
        const Tokens& lineTokens, const CompletionContext& place)
    {
        if (!place.isMemberAccess)
            return {};
        const std::optional<std::size_t> dot = memberDotBefore(line, place.wordStart);
        if (!dot)
            return {};
        return subjectEndingAt(language, line, lineTokens, *dot);
    }

    CompletionClasses completionMemberClasses(const Language& language,
        const CompletionEntries& entries, const Declarations& declarations,
        const CompletionSubject& subject, const std::size_t caret)
    {
        if (subject.empty())
            return {};
        const CompletionEntry* current =
            rootClass(language, entries, declarations, subject.front(), caret);
        // Every link after the root is a member of the class the link before it answers.
        for (const CompletionLink& link : subject | std::views::drop(1))
        {
            if (!current)
                return {};
            const CompletionEntry* member =
                memberNamed(language, lineageOf(language, entries, *current), link.name);
            current = member
                ? classNamed(language, entries, typeOfLink(*member, link.calledOrIndexed))
                : nullptr;
        }
        if (!current)
            return {};
        return lineageOf(language, entries, *current);
    }

    std::optional<CompletionCall> enclosingCallAt(const Language& language,
        const SourceLines& lines, const std::size_t line, const std::size_t caret)
    {
        if (line >= lines.count())
            return std::nullopt;
        std::size_t depth = 0;
        std::size_t commaCount = 0;
        std::size_t lineIndex = line;
        std::wstring_view text = lines.text(lineIndex);
        std::size_t offset = std::min(caret, text.size());
        while (true)
        {
            const Tokens& tokens = lines.tokens(lineIndex);
            while (offset != 0)
            {
                --offset;
                if (literalAt(tokens, offset))
                    continue;
                const wchar_t value = text[offset];
                if (value == L')' || value == L']')
                {
                    ++depth;
                }
                else if (value == L'(' || value == L'[')
                {
                    if (depth != 0)
                    {
                        --depth;
                        continue;
                    }
                    // The bracket left open. A name before it is what is called; anything else
                    // - an operator, a keyword such as if or not - groups an expression, whose
                    // commas are its own and count for nothing.
                    CompletionSubject callee = subjectEndingAt(language, text, tokens, offset);
                    const bool keyword = callee.size() == 1
                        && isListed(language, language.keywords, callee.front().name);
                    if (callee.empty() || keyword)
                    {
                        commaCount = 0;
                        continue;
                    }
                    const std::size_t nameStart =
                        static_cast<std::size_t>(callee.front().name.data() - text.data());
                    if (headerBefore(language, text, nameStart))
                        return std::nullopt;
                    return CompletionCall{
                        .openingLineIndex = lineIndex,
                        .openingBracketOffset = offset,
                        .argumentIndex = commaCount,
                        .callee = std::move(callee),
                    };
                }
                else if (depth == 0 && value == L',')
                {
                    ++commaCount;
                }
                else if (depth == 0 && (value == L';' || value == L'{' || value == L'}'))
                {
                    // The statement's start, with no bracket left open before it.
                    return std::nullopt;
                }
            }
            if (lineIndex == 0)
                return std::nullopt;
            --lineIndex;
            text = lines.text(lineIndex);
            offset = text.size();
        }
    }

    const CompletionEntry* resolveCallee(const Language& language,
        const CompletionEntries& entries, const Declarations& declarations,
        const CompletionSubject& callee, const std::size_t caret)
    {
        if (callee.empty())
            return nullptr;
        const std::wstring_view name = callee.back().name;
        if (callee.size() == 1)
        {
            const Declaration* declared = declarationNamed(language, declarations, name, caret);
            if (declared)
                return &declared->entry;
            for (const CompletionEntry& entry : entries)
            {
                if (completionNamesEqual(language, entry.name, name))
                    return &entry;
            }
            return nullptr;
        }
        // A member: the links before it are its subject, and it is read off those classes.
        const CompletionSubject subject(callee.begin(), callee.end() - 1);
        const CompletionClasses classes =
            completionMemberClasses(language, entries, declarations, subject, caret);
        if (classes.empty())
            return nullptr;
        return memberNamed(language, classes, name);
    }

    std::wstring_view trimTitleValue(const std::wstring_view text)
    {
        const std::wstring_view value = trimmedView(text, k_titleBlanks);
        return value.empty() ? text.substr(text.size()) : value;
    }

    std::vector<TitleEntry> titleEntries(const Language& language, const std::wstring_view source,
        const std::wstring_view prefix)
    {
        std::vector<TitleEntry> entries{};
        if (prefix.empty())
        {
            return entries;
        }
        LineState state{};
        StateStrings strings{};
        Tokens tokens{};
        std::wstring_view rest = source;
        while (!rest.empty())
        {
            const std::size_t start = source.size() - rest.size();
            const std::wstring_view text = takeLine(rest, LineBreaks::StripFinalCr).text;
            const std::size_t next = source.size() - rest.size();
            const bool continued = state.mode != Mode::Normal;
            tokens.clear();
            state = lexLine(language, text, state, strings, &tokens);
            if (!commentsOnly(text, tokens))
            {
                break;
            }
            const std::optional<TitleLine> line = titleLine(text, prefix, continued);
            if (line && line->key.length && line->equals != text.npos)
            {
                const std::size_t value = pastTitleBlanks(text, line->equals + 1, text.size());
                entries.push_back({
                    .line = { start, next - start },
                    .key = { start + line->key.start, line->key.length },
                    .value = { start + value, beforeTitleBlanks(text, value, text.size()) - value }
                });
            }
        }
        return entries;
    }

    std::wstring_view TitleCompletionContext::typedPrefix(const std::wstring_view line) const
    {
        return line.substr(wordStart, caret - wordStart);
    }

    std::optional<TitleCompletionContext> titleCompletionContextAt(const Language& language,
        const TitleBlock& block, const SourceLines& lines, const std::size_t line,
        std::size_t caret)
    {
        if (block.prefix.empty() || line >= lines.count())
            return std::nullopt;
        const std::wstring_view text = lines.text(line);
        caret = std::min(caret, text.size());
        const std::optional<TitleLine> entry = titleLine(text, block.prefix,
            lines.continuesLexerMode(line));
        if (!entry || caret < block.prefix.size())
        {
            return std::nullopt;
        }
        CompletionNames excludedNames{};
        const bool writingKey = caret <= entry->key.end();
        for (std::size_t other = 0; other < lines.count(); ++other)
        {
            const std::wstring_view words = lines.text(other);
            if (!commentsOnly(words, lines.tokens(other)))
            {
                if (other <= line)
                {
                    return std::nullopt;
                }
                break;
            }
            if (writingKey && other != line)
            {
                const std::optional<TitleLine> otherEntry = titleLine(words, block.prefix,
                    lines.continuesLexerMode(other));
                if (otherEntry && otherEntry->key.length)
                {
                    excludedNames.push_back(otherEntry->key.viewOf(words));
                }
            }
        }
        if (writingKey)
        {
            return TitleCompletionContext{
                .wordStart = std::min(entry->key.start, caret),
                .caret = caret,
                .excludedNames = std::move(excludedNames),
            };
        }

        const std::size_t sign = entry->equals;
        if (sign >= caret)
        {
            return std::nullopt;
        }
        const TitleKey* key = titleKeyNamed(language, block, entry->key.viewOf(text));
        if (!key || key->values.empty())
            return std::nullopt;
        // Exclude the other values in the list from completion suggestions.
        std::size_t valueStart = sign + 1;
        if (key->allowsMultipleValues)
        {
            for (std::size_t itemStart = sign + 1; itemStart <= text.size();)
            {
                std::size_t itemEnd = text.find(L',', itemStart);
                if (itemEnd == std::wstring_view::npos)
                    itemEnd = text.size();
                if (inRange(caret, itemStart, itemEnd))
                {
                    valueStart = itemStart;
                }
                else
                {
                    const std::wstring_view value = trimTitleValue(text.substr(itemStart, itemEnd - itemStart));
                    if (!value.empty())
                    {
                        excludedNames.push_back(value);
                    }
                }
                itemStart = itemEnd + 1;
            }
        }
        return TitleCompletionContext{
            .wordStart = pastTitleBlanks(text, valueStart, caret),
            .caret = caret,
            .key = key,
            .excludedNames = std::move(excludedNames),
        };
    }
}
