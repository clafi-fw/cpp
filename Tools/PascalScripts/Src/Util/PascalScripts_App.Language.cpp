module;
#ifdef _WIN32
#include <stdlib.h>
#endif
module PascalScripts_App.Language;

import PascalScripts_App.Consts;

import ClaFi.Documents.Folder;
import ClaFi.Dom.Formats.ClaFi;

import ClaFi.Core.Syntax.Completion;
import ClaFi.Core.Syntax.Types;

import ClaFi.Core.Context.FormContext;
import ClaFi.Core.DomEngine;
import ClaFi.Core.DomEngine_Document;
import ClaFi.Core.DomEngine_Dt;
// The std::wstring serializer: without it a node's get reads a string as a sequence.
import ClaFi.Core.Dom_StdSerializers;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace PascalScripts_App
{
    using namespace ::ClaFi;

    namespace
    {
        namespace Keys
        {
            constexpr std::wstring_view Extension = L"Extension";
            constexpr std::wstring_view WindowTitle = L"WindowTitle";
            constexpr std::wstring_view Information = L"Information";
            constexpr std::wstring_view Storages = L"Storages";
            constexpr std::wstring_view Location = L"Location";
            constexpr std::wstring_view ReadOnly = L"ReadOnly";
            constexpr std::wstring_view Templates = L"Templates";
            constexpr std::wstring_view Completion = L"Completion";
            constexpr std::wstring_view Name = L"Name";
            constexpr std::wstring_view NewStem = L"NewStem";
            constexpr std::wstring_view Text = L"Text";
            constexpr std::wstring_view Kind = L"Kind";
            constexpr std::wstring_view Signature = L"Signature";
            constexpr std::wstring_view Hint = L"Hint";
            constexpr std::wstring_view Type = L"Type";
            constexpr std::wstring_view Parent = L"Parent";
            constexpr std::wstring_view Methods = L"Methods";
            constexpr std::wstring_view Properties = L"Properties";
            constexpr std::wstring_view TitlePrefix = L"TitlePrefix";
            constexpr std::wstring_view TitleKeys = L"TitleKeys";
            constexpr std::wstring_view List = L"List";
            constexpr std::wstring_view Values = L"Values";
        }

        using Sections = Dom::Sequence<Dom::Section>;
        constexpr std::wstring_view k_versionPlaceholder = L"{version}";

        [[nodiscard]] std::wstring readString(const Dom::DomNodeBase& item,
            const std::wstring_view key)
        {
            return (item / key).get<std::wstring>();
        }

        [[nodiscard]] std::filesystem::path programDataDirectory()
        {
#ifdef _WIN32
            wchar_t* value{};
            std::size_t length{};
            if (::_wdupenv_s(&value, &length, L"ProgramData") == 0 && value)
            {
                const std::unique_ptr<wchar_t, decltype(&std::free)> directory{ value, &std::free };
                return std::filesystem::path{ directory.get() };
            }
#endif
            return {};
        }

        [[nodiscard]] std::filesystem::path resolveStoragePath(std::wstring location)
        {
            std::ranges::replace(location, L'\\', L'/');
            const std::filesystem::path path{ location };
            if (path.is_absolute() || path.empty())
            {
                return path;
            }
            const std::filesystem::path token = *path.begin();
            std::filesystem::path root;
            if (token == L"%Documents%")
            {
                root = Platform::documentsPath();
            }
            else if (token == L"%ProgramData%")
            {
                root = programDataDirectory();
            }
            if (!root.is_absolute())
            {
                return {};
            }
            return root / path.lexically_relative(token);
        }

        [[nodiscard]] bool isVersionFolderName(const std::wstring_view name)
        {
            bool hasDigit = false;
            for (const wchar_t ch : name)
            {
                if (asciiDigit(ch))
                {
                    hasDigit = true;
                }
                else if ((ch == L'-' || ch == L'.') && hasDigit)
                {
                    hasDigit = false;
                }
                else
                {
                    return false;
                }
            }
            return hasDigit;
        }

        void appendStorageDefaults(const Dom::Section& entry,
            std::vector<Documents::StorageDefault>& storages)
        {
            const std::filesystem::path location =
                resolveStoragePath(readString(entry, Keys::Location));
            if (location.empty())
            {
                return;
            }
            const std::wstring name = readString(entry, Keys::Name);
            const bool readOnly = (entry / Keys::ReadOnly).get<bool>();
            const auto versionPlaceholderComponent =
                std::find(location.begin(), location.end(), k_versionPlaceholder);
            if (versionPlaceholderComponent == location.end())
            {
                storages.push_back({ location.lexically_normal(), name, readOnly });
                return;
            }
            std::filesystem::path parent;
            for (auto part = location.begin(); part != versionPlaceholderComponent; ++part)
            {
                parent /= *part;
            }
            std::filesystem::path suffix;
            for (auto part = std::next(versionPlaceholderComponent); part != location.end(); ++part)
            {
                suffix /= *part;
            }
            const std::size_t firstNewStorageIndex = storages.size();
            std::error_code error;
            for (std::filesystem::directory_iterator dir{ parent, error }, end;
                !error && dir != end; dir.increment(error))
            {
                const std::wstring versionFolderName = dir->path().filename().wstring();
                if (!isVersionFolderName(versionFolderName))
                {
                    continue;
                }
                const std::filesystem::path folder = suffix.empty() ? dir->path() : dir->path() / suffix;
                std::error_code statusError;
                if (std::filesystem::is_directory(folder, statusError))
                {
                    std::wstring label = name;
                    const std::size_t versionPlaceholderOffset = label.find(k_versionPlaceholder);
                    if (versionPlaceholderOffset != std::wstring::npos)
                    {
                        label.replace(versionPlaceholderOffset, k_versionPlaceholder.size(),
                            versionFolderName);
                    }
                    storages.push_back({ folder, std::move(label), readOnly });
                }
            }
            std::ranges::sort(std::span{ storages }.subspan(firstNewStorageIndex), {},
                &Documents::StorageDefault::location);
        }

        // What every completion entry states, at either level.
        [[nodiscard]] Dom::Dt::Section completionEntrySchema()
        {
            using namespace Dom::Dt;
            return {
                Value{ Keys::Name, std::wstring{} },
                Value{ Keys::Kind, std::wstring{} },
                Value{ Keys::Signature, std::wstring{} },
                Value{ Keys::Hint, std::wstring{} },
                Value{ Keys::Type, std::wstring{} }
            };
        }

        // Skip entries without a name. Only top-level entries can specify a parent, methods
        // and properties. A missing or unknown kind takes the default for the list.
        void appendCompletionEntries(const Dom::DomNodeBase& list, const bool includeClassDetails,
            const Syntax::CompletionKind defaultKind, Syntax::CompletionEntries& into)
        {
            for (const Dom::Section& item : list.as<Sections>())
            {
                Syntax::CompletionEntry entry = {
                    .name = readString(item, Keys::Name),
                    .kind = Syntax::completionKindOf(readString(item, Keys::Kind))
                        .value_or(defaultKind),
                    .signature = readString(item, Keys::Signature),
                    .hint = readString(item, Keys::Hint),
                    .type = readString(item, Keys::Type)
                };
                if (entry.name.empty())
                    continue;
                if (includeClassDetails)
                {
                    entry.parent = readString(item, Keys::Parent);
                    appendCompletionEntries(item / Keys::Methods, false,
                        Syntax::CompletionKind::Procedure, entry.methods);
                    appendCompletionEntries(item / Keys::Properties, false,
                        Syntax::CompletionKind::Property, entry.properties);
                }
                into.push_back(std::move(entry));
            }
        }

        // Reads the title block's keys and each key's values, leaving out those with no name.
        void readTitleKeys(const Dom::DomNodeBase& list, Syntax::TitleKeys& into)
        {
            for (const Dom::Section& item : list.as<Sections>())
            {
                Syntax::TitleKey key = {
                    .entry = {
                        .name = readString(item, Keys::Name),
                        .kind = Syntax::CompletionKind::Key,
                        .signature = readString(item, Keys::Signature),
                        .hint = readString(item, Keys::Hint)
                    },
                    .allowsMultipleValues = (item / Keys::List).get<bool>()
                };
                if (key.entry.name.empty())
                    continue;
                for (const Dom::Section& value : (item / Keys::Values).as<Sections>())
                {
                    Syntax::CompletionEntry entry = {
                        .name = readString(value, Keys::Name),
                        .kind = Syntax::CompletionKind::Value,
                        .hint = readString(value, Keys::Hint)
                    };
                    if (!entry.name.empty())
                        key.values.push_back(std::move(entry));
                }
                into.push_back(std::move(key));
            }
        }
    }

    Language::Language(const std::filesystem::path& configFolder)
        :
        m_configPath{ findConfigFile(configFolder) },
        m_scriptExtension{ k_scriptKind.extension },
        m_documentKind{ k_scriptKind }
    {
        if (!m_configPath.empty())
            loadConfig();
    }

    // The config folder's copy stands over the one shipped beside the executable, whole.
    std::filesystem::path Language::findConfigFile(const std::filesystem::path& configFolder)
    {
        std::error_code error;
        if (!configFolder.empty())
        {
            const std::filesystem::path own = configFolder / k_fileName;
            if (std::filesystem::exists(own, error))
                return own;
        }
        const std::wstring executableDirectory = Platform::executableDirectory();
        if (executableDirectory.empty())
            return {};
        const std::filesystem::path shipped =
            std::filesystem::path{ executableDirectory } / k_fileName;
        if (std::filesystem::exists(shipped, error))
            return shipped;
        return {};
    }

    void Language::loadConfig()
    {
        using namespace Dom::Dt;
        const Section layout = {
            Value{ Keys::Extension, std::wstring{} },
            Value{ Keys::WindowTitle, std::wstring{} },
            Value{ Keys::Information, std::wstring{} },
            Sequence{
                Keys::Storages,
                Section{
                    Value{ Keys::Location, std::wstring{} },
                    Value{ Keys::Name, std::wstring{} },
                    Value{ Keys::ReadOnly, false }
                }
            },
            Sequence
            {
                Keys::Templates,
                Section
                {
                    Value{ Keys::Name, std::wstring{} },
                    Value{ Keys::NewStem, std::wstring{} },
                    Value{ Keys::Text, std::wstring{} }
                }
            },
            Sequence
            {
                Keys::Completion,
                Section
                {
                    completionEntrySchema(),
                    Value{ Keys::Parent, std::wstring{} },
                    Sequence{ Keys::Methods, completionEntrySchema() },
                    Sequence{ Keys::Properties, completionEntrySchema() }
                }
            },
            Value{ Keys::TitlePrefix, std::wstring{} },
            Sequence
            {
                Keys::TitleKeys,
                Section
                {
                    Value{ Keys::Name, std::wstring{} },
                    Value{ Keys::Signature, std::wstring{} },
                    Value{ Keys::Hint, std::wstring{} },
                    Value{ Keys::List, false },
                    Sequence
                    {
                        Keys::Values,
                        Section
                        {
                            Value{ Keys::Name, std::wstring{} },
                            Value{ Keys::Hint, std::wstring{} }
                        }
                    }
                }
            }
        };
        Dom::Document<Dom::FileFormat::ClaFi> document{
            m_configPath,
            Dom::AutoSave::No,
            layout,
            Dom::WriteDefaults::No
        };
        if (!document.load())
            return;

        // A stated extension replaces the compiled-in one; a file saying nothing keeps it.
        const std::wstring extension = readString(document, Keys::Extension);
        if (!extension.empty())
        {
            m_scriptExtension = extension;
            m_documentKind.extension = m_scriptExtension;
        }
        m_windowTitle = readString(document, Keys::WindowTitle);
        m_information = readString(document, Keys::Information);
        for (const Dom::Section& item : (document / Keys::Storages).as<Sections>())
        {
            appendStorageDefaults(item, m_defaultStorages);
        }

        // A template with no name could not be listed, so it is left out.
        for (const Dom::Section& item : (document / Keys::Templates).as<Sections>())
        {
            std::wstring name = readString(item, Keys::Name);
            if (name.empty())
                continue;
            m_templates.push_back({
                .name = std::move(name),
                .defaultFileStem = readString(item, Keys::NewStem),
                .text = readString(item, Keys::Text)
            });
        }
        appendCompletionEntries(document / Keys::Completion, true, Syntax::CompletionKind::Variable,
            m_completionEntries);
        m_titleBlock.prefix = readString(document, Keys::TitlePrefix);
        readTitleKeys(document / Keys::TitleKeys, m_titleBlock.keys);
    }
}
