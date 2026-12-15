module PascalScripts_App.Scripts;

import PascalScripts_App.AppIcon;
import PascalScripts_App.Language;

import ClaFi.Documents.Folder;
import ClaFi.Documents.TextFile;

import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.DomEngine;
// The std::wstring serializer: without it the node's set and get read a string as a sequence.
import ClaFi.Core.Dom_StdSerializers;
import ClaFi.Core.Syntax.Completion;
import ClaFi.Core.Syntax.Languages;
import ClaFi.Core.Syntax.Lexer;
import ClaFi.Core.Syntax.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace PascalScripts_App
{
    using namespace ::ClaFi;

    namespace
    {
        constexpr std::wstring_view k_blanks = L" \t\u00A0";

        [[nodiscard]] bool commentsOnly(const std::wstring_view line, const Syntax::Tokens& tokens)
        {
            std::size_t pos = 0;
            for (const Syntax::Token& token : tokens)
            {
                if (token.kind != Syntax::TokenKind::Comment
                    || line.find_first_not_of(k_blanks, pos) < token.range.start)
                {
                    return false;
                }
                pos = token.range.end();
            }
            return line.find_first_not_of(k_blanks, pos) == line.npos;
        }

#ifdef _WIN32
        constexpr auto k_legacyMacroEncoding = Documents::TextFileFallback::WindowsAnsi;
#else
        // GrandSmeta ships legacy Cyrillic macros alongside its UTF-8 files.
        constexpr auto k_legacyMacroEncoding = Documents::TextFileFallback::Windows1251;
#endif

        [[nodiscard]] bool isGrandSmetaMacro(const std::filesystem::path& path)
        {
            std::wstring extension = path.extension().wstring();
            foldCase(extension);
            return extension == L".gsps";
        }
    }

    ScriptsFolder::ScriptsFolder(const std::filesystem::path& directory, const Language& language)
        :
        DocumentsFolder{ directory, language.kind() },
        m_language{ language }
    {
        using TextNode = Dom::Value<std::wstring>;
        for (const ScriptTemplate& scriptTemplate : language.templates())
        {
            templates().push_back({
                .name = scriptTemplate.name,
                .newStem = scriptTemplate.newStem,
                .document = std::make_unique<TextNode>(nullptr, scriptTemplate.text)
            });
        }
    }

    std::optional<std::wstring> readScriptText(const std::filesystem::path& path)
    {
        std::error_code error;
        return readScriptText(path, error);
    }

    std::optional<std::wstring> readScriptText(const std::filesystem::path& path,
        std::error_code& error)
    {
        const Documents::TextFileFallback fallback = isGrandSmetaMacro(path)
            ? k_legacyMacroEncoding : Documents::TextFileFallback::None;
        return Documents::readTextFile(path, fallback, error);
    }

    std::wstring_view trimTitleValue(const std::wstring_view text)
    {
        const std::size_t start = text.find_first_not_of(k_blanks);
        if (start == text.npos)
        {
            return text.substr(text.size());
        }
        return text.substr(start, text.find_last_not_of(k_blanks) + 1 - start);
    }

    std::vector<ScriptTitleEntry> scriptTitleEntries(const std::wstring_view script,
        const std::wstring_view prefix)
    {
        std::vector<ScriptTitleEntry> entries;
        Syntax::LineState state{};
        Syntax::StateStrings strings;
        Syntax::Tokens tokens;
        std::size_t pos = 0;
        while (pos < script.size())
        {
            const std::size_t end = script.find(L'\n', pos);
            const std::wstring_view line = script.substr(pos, end - pos);
            const std::size_t next = end == script.npos ? script.size() : end + 1;
            const bool inComment = state.mode != 0;
            tokens.clear();
            state = Syntax::lexLine(Syntax::Languages::Pascal, line, state, strings, &tokens);
            if (!commentsOnly(line, tokens))
            {
                break;
            }
            if (!inComment && line.starts_with(prefix))
            {
                const std::size_t equals = line.find(L'=', prefix.size());
                if (equals != line.npos)
                {
                    entries.push_back({
                        trimTitleValue(line.substr(prefix.size(), equals - prefix.size())),
                        trimTitleValue(line.substr(equals + 1)),
                        { pos, next - pos }
                    });
                }
            }
            pos = next;
        }
        return entries;
    }

    Documents::DocumentDescriptionReader ScriptsFolder::descriptionReader() const
    {
        const Syntax::TitleBlock& block = m_language.titleBlock();
        if (block.prefix.empty() || !std::ranges::any_of(block.keys, [](const Syntax::TitleKey& key) {
            return Syntax::completionNamesEqual(Syntax::Languages::Pascal, key.entry.name, L"Description");
        }))
        {
            return {};
        }
        return [prefix = block.prefix](const std::filesystem::path& path, std::error_code& error) {
            if (const std::optional<std::wstring> script = readScriptText(path, error))
            {
                for (const ScriptTitleEntry& entry : scriptTitleEntries(*script, prefix))
                {
                    if (Syntax::completionNamesEqual(Syntax::Languages::Pascal, entry.name, L"Description"))
                    {
                        return std::wstring{ entry.value };
                    }
                }
            }
            return std::wstring{};
        };
    }

    bool ScriptsFolder::readDocument(const std::filesystem::path& path,
        Dom::DomNodeBase& into) const
    {
        std::optional<std::wstring> text = readScriptText(path);
        const bool read = text.has_value();
        // A file that could not be read leaves the empty script, as the contract says.
        into.set(std::move(text).value_or(std::wstring{}));
        return read;
    }

    bool ScriptsFolder::writeDocument(const Dom::DomNodeBase& node,
        const std::filesystem::path& path) const
    {
        std::error_code error;
        return writeDocument(node, path, error);
    }

    bool ScriptsFolder::writeDocument(const Dom::DomNodeBase& node,
        const std::filesystem::path& path, std::error_code& error) const
    {
        const Documents::Utf8Bom bom = isGrandSmetaMacro(path)
            ? Documents::Utf8Bom::Write : Documents::Utf8Bom::Omit;
        return Documents::writeTextFile(path, node.get<std::wstring>(), bom, error);
    }

    // A script holds work when it holds anything a template did not put there.
    bool ScriptsFolder::isEdited(const std::filesystem::path& path) const
    {
        std::error_code errorCode;
        const std::uintmax_t size = std::filesystem::file_size(path, errorCode);
        if (errorCode || size == 0ull)
            return false;
        return !matchesTemplate(path);
    }

    // One mark for every script, whatever it holds.
    void ScriptsFolder::drawIcon(std::wstring_view, DrawIconEvent& event)
    {
        AppIcon::drawScriptIcon(event);
    }
}
