export module ClaFi.Core.Syntax.Languages;

import ClaFi.Core.Syntax.Lexer;
import ClaFi.Core.Syntax.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::Syntax
{
    // Returns the position after the matching ')' or npos for an invalid or unclosed '('.
    export [[nodiscard]] std::size_t pastMatchingParenthesis(std::wstring_view text,
        std::size_t open);

    // The position past a quoted Pascal string, or the end of the text if unclosed.
    export [[nodiscard]] std::size_t pascalStringEnd(std::wstring_view text, std::size_t at);

    export struct PascalParameterGroup
    {
        TextRange range{};
        TextRange modifier{ 0, 0 };
        std::vector<TextRange> names{};
        TextRange type{ 0, 0 };
    };

    export using PascalParameterGroups = std::vector<PascalParameterGroup>;

    // Ranges in the text between the parameter list's brackets. See Syntax
    export [[nodiscard]] PascalParameterGroups pascalParameterGroups(std::wstring_view parameters);

    // Ranges in a signature. The opening bracket defaults to the end of the signature. See Syntax
    export [[nodiscard]] PascalParameterGroups pascalSignatureGroups(std::wstring_view signature,
        std::size_t* openingBracketOffset = nullptr);

    // The modifiers a parameter group opens with. Sorted, and lower case.
    export constexpr auto k_pascalParameterModifiers = std::to_array<std::wstring_view>({
        L"const", L"constref", L"out", L"var"
    });
    static_assert(std::ranges::is_sorted(k_pascalParameterModifiers));

    // Directives following the semicolon of a routine header. See Syntax
    export constexpr auto k_pascalRoutineDirectives = std::to_array<std::wstring_view>({
        L"abstract", L"assembler", L"cdecl", L"delayed", L"deprecated", L"dispid", L"dynamic",
        L"experimental", L"export", L"external", L"far", L"final", L"forward", L"inline",
        L"library", L"message", L"near", L"overload", L"override", L"pascal", L"platform",
        L"register", L"reintroduce", L"safecall", L"static", L"stdcall", L"unsafe",
        L"varargs", L"virtual", L"winapi"
    });
    static_assert(std::ranges::is_sorted(k_pascalRoutineDirectives));

    // Either directive ends the declaration without a body. See Syntax
    export constexpr auto k_pascalBodylessDirectives = std::to_array<std::wstring_view>({
        L"external", L"forward"
    });
    static_assert(std::ranges::is_sorted(k_pascalBodylessDirectives));

    // What the language files share, defined in Languages.cpp.
    [[nodiscard]] std::wstring codeOnly(const Language&, std::wstring_view text);
    // The text without the blanks at either end.
    [[nodiscard]] std::wstring_view trimmed(std::wstring_view text);
    // Whether the text opens with one of the words whole, whatever the case it is spelled in.
    [[nodiscard]] bool opensWithAnyWordNoCase(std::wstring_view text, Words lowerWords);

    // The rules a table cannot state, one hook per language that has any. Defined in
    // Languages.cpp, Pascal's in Languages.Pascal.cpp; a language names its hook here, which is
    // what lets the language stand as a constant.
    bool cppHook(Scan&);
    bool pascalHook(Scan&);
    bool claFiHook(Scan&);
    bool xmlHook(Scan&);

    // How each language tells a text as its own, defined beside its hook.
    Claim cppDetector(std::wstring_view text);
    Claim pascalDetector(std::wstring_view text);
    Claim jsonDetector(std::wstring_view text);
    Claim xmlDetector(std::wstring_view text);
    Claim claFiDetector(std::wstring_view text);
    Claim textDetector(std::wstring_view text);

    // The names a Pascal text declares, defined beside its hook. See Syntax#declarationreader
    [[nodiscard]] Declarations pascalDeclarations(std::wstring_view text);
    // The parameters a Pascal signature spells, defined beside its hook. See Syntax#parameterreader
    [[nodiscard]] SignatureParameters pascalParameters(std::wstring_view signature);
    // Where a line of a Pascal text stands, defined beside its hook. See Syntax#indentrule
    [[nodiscard]] LineIndent pascalIndent(const SourceLines&, std::size_t line, std::size_t width);
    // The blocks a Pascal text opens and closes, defined beside its hook. See Syntax#blockreader
    [[nodiscard]] SourceBlocks pascalBlocks(const SourceLines&);
    [[nodiscard]] SourceBlocks xmlBlocks(const SourceLines&);

    // Every table is written in code unit order, which is what a bisection reads it in, and the
    // assertion beside it is what catches a word put in out of place.
    namespace CppTables
    {
        constexpr auto Keywords = std::to_array<std::wstring_view>({
            L"alignas", L"alignof", L"and", L"and_eq", L"asm", L"auto", L"bitand", L"bitor",
            L"break", L"case", L"catch", L"class", L"co_await", L"co_return", L"co_yield",
            L"compl", L"concept", L"const", L"const_cast", L"consteval", L"constexpr",
            L"constinit", L"continue", L"decltype", L"default", L"delete", L"do",
            L"dynamic_cast", L"else", L"enum", L"explicit", L"export", L"extern", L"final",
            L"for", L"friend", L"goto", L"if", L"import", L"inline", L"module", L"mutable",
            L"namespace", L"new", L"noexcept", L"not", L"not_eq", L"operator", L"or", L"or_eq",
            L"override", L"private", L"protected", L"public", L"register", L"reinterpret_cast",
            L"requires", L"return", L"sizeof", L"static", L"static_assert", L"static_cast",
            L"struct", L"switch", L"template", L"this", L"thread_local", L"throw", L"try",
            L"typedef", L"typeid", L"typename", L"union", L"using", L"virtual", L"volatile",
            L"while", L"xor", L"xor_eq"
        });
        static_assert(std::ranges::is_sorted(Keywords));

        constexpr auto Types = std::to_array<std::wstring_view>({
            L"bool", L"char", L"char16_t", L"char32_t", L"char8_t", L"double", L"float", L"int",
            L"int16_t", L"int32_t", L"int64_t", L"int8_t", L"intptr_t", L"long", L"ptrdiff_t",
            L"short", L"signed", L"size_t", L"uint16_t", L"uint32_t", L"uint64_t", L"uint8_t",
            L"uintptr_t", L"unsigned", L"void", L"wchar_t"
        });
        static_assert(std::ranges::is_sorted(Types));

        constexpr auto Constants = std::to_array<std::wstring_view>({
            L"false", L"nullptr", L"true"
        });
        static_assert(std::ranges::is_sorted(Constants));

        constexpr auto Comments = std::to_array<CommentRule>({
            { L"//", L"" },
            { L"/*", L"*/" }
        });

        constexpr auto Strings = std::to_array<StringRule>({
            { L'"', L'"', L'\\' },
            { L'\'', L'\'', L'\\' }
        });
    }

    // Written in lower case, since the language reads a word in any case. The directives that
    // are also everyday names - read, write, index, name - are the hook's, and stand in its own
    // table.
    namespace PascalTables
    {
        constexpr auto Keywords = std::to_array<std::wstring_view>({
            L"absolute", L"abstract", L"and", L"array", L"as", L"asm", L"assembler", L"begin",
            L"case", L"cdecl", L"class", L"const", L"constructor", L"delayed", L"deprecated",
            L"destructor", L"dispinterface", L"div", L"do", L"downto", L"dynamic", L"else", L"end",
            L"except", L"experimental", L"export", L"exports", L"external", L"file", L"final",
            L"finalization", L"finally", L"for", L"forward", L"function", L"goto", L"helper", L"if",
            L"implementation", L"in", L"inherited", L"initialization", L"inline", L"interface",
            L"is", L"label", L"library", L"mod", L"not", L"object", L"of", L"operator", L"or",
            L"out", L"overload", L"override", L"package", L"packed", L"pascal", L"private",
            L"procedure", L"program", L"property", L"protected", L"public", L"published", L"raise",
            L"readonly", L"record", L"reference", L"register", L"reintroduce", L"repeat",
            L"requires", L"resourcestring", L"safecall", L"sealed", L"self", L"set", L"shl", L"shr",
            L"static", L"stdcall", L"strict", L"then", L"threadvar", L"to", L"try", L"type",
            L"unit", L"unsafe", L"until", L"uses", L"var", L"varargs", L"virtual", L"while",
            L"winapi", L"with", L"writeonly", L"xor"
        });
        static_assert(std::ranges::is_sorted(Keywords));

        constexpr auto Types = std::to_array<std::wstring_view>({
            L"ansichar", L"ansistring", L"boolean", L"byte", L"bytebool", L"cardinal", L"char",
            L"comp", L"currency", L"double", L"extended", L"int16", L"int32", L"int64", L"int8",
            L"integer", L"longbool", L"longint", L"longword", L"nativeint", L"nativeuint",
            L"olevariant", L"pansichar", L"pansistring", L"pbyte", L"pchar", L"pinteger",
            L"pointer", L"pwidechar", L"rawbytestring", L"real", L"real48", L"shortint",
            L"shortstring", L"single", L"smallint", L"string", L"textfile", L"uint16", L"uint32",
            L"uint64", L"uint8", L"unicodestring", L"utf8string", L"variant", L"widechar",
            L"widestring", L"word", L"wordbool"
        });
        static_assert(std::ranges::is_sorted(Types));

        constexpr auto Constants = std::to_array<std::wstring_view>({
            L"false", L"nil", L"true"
        });
        static_assert(std::ranges::is_sorted(Constants));

        // The words that open a routine's header, which the reader of declarations walks by.
        constexpr auto RoutineWords = std::to_array<std::wstring_view>({
            L"constructor", L"destructor", L"function", L"operator", L"procedure"
        });
        static_assert(std::ranges::is_sorted(RoutineWords));

        constexpr auto Comments = std::to_array<CommentRule>({
            { L"//", L"" },
            { L"{", L"}" },
            { L"(*", L"*)" }
        });
    }

    namespace JsonTables
    {
        constexpr auto Constants = std::to_array<std::wstring_view>({
            L"false", L"null", L"true"
        });
        static_assert(std::ranges::is_sorted(Constants));

        constexpr auto Strings = std::to_array<StringRule>({
            { L'"', L'"', L'\\' }
        });
    }

    namespace XmlTables
    {
        constexpr auto Comments = std::to_array<CommentRule>({
            { L"<!--", L"-->" }
        });
    }

    // The languages the framework colors. Each is a constant: a caller passes one by value and
    // keeps nothing alive for it.
    export namespace Languages
    {
        constexpr Language Cpp{
            .name = L"C++",
            .keywords = CppTables::Keywords,
            .types = CppTables::Types,
            .constants = CppTables::Constants,
            .comments = CppTables::Comments,
            .strings = CppTables::Strings,
            .operators = L"!%&*+-./:<=>?^|~",
            .punctuation = L"(){}[],;",
            .numbers = true,
            .typeRule = TypeRule::LeadingCapital,
            .callIsFunction = true,
            .hook = cppHook,
            .detect = cppDetector,
        };

        // Delphi's Object Pascal, and the scripts written in its subset. The tables state no
        // string: its escape is a doubled quote, which is the hook's to read, as are the compiler
        // directives inside a comment's brackets and the numbers spelled with $ and %.
        constexpr Language PascalPreview{
            .name = L"Pascal",
            .keywords = PascalTables::Keywords,
            .types = PascalTables::Types,
            .constants = PascalTables::Constants,
            .routineWords = PascalTables::RoutineWords,
            .comments = PascalTables::Comments,
            .operators = L"*+-./:<=>@^",
            .punctuation = L"()[],;",
            .nameEscape = L'&',
            .numbers = true,
            .ignoreCase = true,
            .typeRule = TypeRule::PrefixedCapital,
            .callIsFunction = true,
            .hook = pascalHook,
            .detect = pascalDetector,
            .blocks = pascalBlocks,
        };

        // Editing also needs declarations, parameter lists and indentation rules.
        constexpr Language Pascal = [] {
            Language language = PascalPreview;
            language.declarations = pascalDeclarations;
            language.parameters = pascalParameters;
            language.indent = pascalIndent;
            return language;
        }();

        // Comments as well, since the files that hold settings carry them. Strict JSON has none,
        // and a document with none is read the same.
        constexpr Language Json{
            .name = L"JSON",
            .constants = JsonTables::Constants,
            .comments = CppTables::Comments,
            .strings = JsonTables::Strings,
            .punctuation = L"{}[],:",
            .numbers = true,
            .keyBeforeColon = true,
            .detect = jsonDetector,
        };

        // Text between the tags is plain, so the tables say nothing and the hook says the rest:
        // a name is a tag or an attribute by where it stands, not by what it spells.
        constexpr Language Xml{
            .name = L"XML",
            .comments = XmlTables::Comments,
            .nameChars = L"-.:",
            .numbers = false,
            .hook = xmlHook,
            .detect = xmlDetector,
            .blocks = xmlBlocks,
        };

        // A line's first character says what the line is, so the hook takes every line whole and
        // the tables stay empty.
        constexpr Language ClaFi{
            .name = L"ClaFi",
            .hook = claFiHook,
            .detect = claFiDetector,
        };

        // Text read as text: no rule, every run plain, any text Possible - the name a list answers
        // for whatever nothing else claims.
        constexpr Language Text{
            .name = L"Text",
            .detect = textDetector,
        };
    }
}
