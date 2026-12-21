export module ClaFi.Core.Syntax.Completion;

import ClaFi.Core.Syntax.Lexer;
import ClaFi.Core.Syntax.Types;

import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::Syntax
{
    // The kind's word, lower case - what a list prints beside a name.
    export [[nodiscard]] std::wstring_view completionKindName(CompletionKind);
    // The kind a word names, in any case, or nothing for a word that names none.
    export [[nodiscard]] std::optional<CompletionKind> completionKindOf(std::wstring_view word);

    // The prefix range and member access state at the caret.
    export struct CompletionContext
    {
        std::size_t wordStart{ 0 };   // start of the prefix, or the caret for an empty prefix
        std::size_t caret{ 0 };
        bool isMemberAccess{ false }; // a member access dot precedes the name
        // The name as typed so far, which may be empty.
        [[nodiscard]] std::wstring_view typedPrefix(std::wstring_view line) const;
    };

    // Find the completion prefix and check for member access.
    export [[nodiscard]] CompletionContext completionContextAt(const Language&,
        std::wstring_view line, std::size_t caret);
    // Whether a name begins with what was typed, in the language's case rule.
    export [[nodiscard]] bool matchesCompletionPrefix(const Language&, std::wstring_view name,
        std::wstring_view typed);
    // Whether one name lists before another, in the language's case rule.
    export [[nodiscard]] bool completionNameLess(const Language&, std::wstring_view left,
        std::wstring_view right);
    // Whether two names are one, in the language's case rule.
    export [[nodiscard]] bool completionNamesEqual(const Language&, std::wstring_view left,
        std::wstring_view right);
    // Whether the caret stands in a comment or a string of the line those tokens were read off,
    // where nothing is completed.
    export [[nodiscard]] bool completionBlocked(const Tokens& lineTokens, std::size_t caret);

    // One name in a chain of member accesses.
    export struct CompletionLink
    {
        std::wstring_view name;
        bool calledOrIndexed{ false };   // a call or index follows the name
    };

    export using CompletionSubject = std::vector<CompletionLink>;
    export using CompletionClasses = std::vector<const CompletionEntry*>;

    // What the name before a member's dot is read through, root first.
    export [[nodiscard]] CompletionSubject completionSubject(const Language&,
        std::wstring_view line, const Tokens& lineTokens, const CompletionContext&);
    // The subject's class and its parents - none where its type is not known.
    export [[nodiscard]] CompletionClasses completionMemberClasses(const Language&,
        const CompletionEntries&, const Declarations&, const CompletionSubject&,
        std::size_t caret);

    // The call the caret stands in: what is called, and which argument.
    export struct CompletionCall
    {
        std::size_t openingLineIndex{ 0 };
        std::size_t openingBracketOffset{ 0 };   // relative to the opening line
        std::size_t argumentIndex{ 0 };
        CompletionSubject callee;    // what is called, read the way a member's subject is
    };

    // The innermost call the caret stands in, or nothing where it stands in none: the walk back
    // from the caret, over the lines above, to the bracket left open.
    export [[nodiscard]] std::optional<CompletionCall> enclosingCallAt(const Language&,
        const SourceLines&, std::size_t line, std::size_t caret);
    // The entry a call is to - a routine the text declares, in force at the caret, else one the
    // host offers, a member through its subject's classes - or null where none is known.
    export [[nodiscard]] const CompletionEntry* resolveCallee(const Language&,
        const CompletionEntries&, const Declarations&, const CompletionSubject& callee,
        std::size_t caret);

    export using CompletionNames = std::vector<std::wstring_view>;

    // Ranges in the original source. The line includes its line ending. See Syntax
    export struct TitleEntry
    {
        TextRange line{};
        TextRange key{};
        TextRange value{};
    };

    // The first declared key matching the name under the language's case rules.
    export [[nodiscard]] const TitleKey* titleKeyNamed(const Language&, const TitleBlock&,
        std::wstring_view name);
    export [[nodiscard]] std::wstring_view trimTitleValue(std::wstring_view text);
    export [[nodiscard]] std::vector<TitleEntry> titleEntries(const Language&,
        std::wstring_view source, std::wstring_view prefix);

    // The key or value being completed in a title block.
    export struct TitleCompletionContext
    {
        std::size_t wordStart{ 0 };       // where the key or the value being written starts
        std::size_t caret{ 0 };
        const TitleKey* key{ nullptr };   // the key a value is written for - null for a key
        // Keys on other lines or values in other items of the current list.
        CompletionNames excludedNames;
        // The key or the value as typed so far, which may be empty.
        [[nodiscard]] std::wstring_view typedPrefix(std::wstring_view line) const;
    };

    // Return the completion context for a title key or value at the caret.
    export [[nodiscard]] std::optional<TitleCompletionContext> titleCompletionContextAt(
        const Language&, const TitleBlock&, const SourceLines&, std::size_t line,
        std::size_t caret);
}
