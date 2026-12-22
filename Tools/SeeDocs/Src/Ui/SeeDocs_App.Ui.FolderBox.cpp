module SeeDocs_App.Ui.FolderBox;

import SeeDocs_App.Ui.Icons;

import ClaFi.Controls.DropList;
import ClaFi.Controls.TextBox;
import ClaFi.Controls.TextItems;

import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.InkWell;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace SeeDocs_App::Ui
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;

    std::optional<std::filesystem::path> pickFolder(FormBase& owner, const std::wstring_view title,
        std::filesystem::path candidate)
    {
        std::error_code error;
        return Platform::pickFolder(&owner, title, nearestDirectory(std::move(candidate), error));
    }

    namespace
    {
        // What parts the folders of a path on the desktop it runs on.
        constexpr std::wstring_view k_pathSeparators =
            std::filesystem::path::preferred_separator == L'\\' ? L"\\/" : L"/";
        constexpr std::size_t k_maxFolderSuggestions = 200;   // First entries in name order.
        constexpr float k_iconGap = 5.0f;              // between a line's icon and its name

        // Where the name of the last folder starts in what is typed: past the last separator.
        [[nodiscard]] std::size_t folderNameStart(const std::wstring_view typed)
        {
            const std::size_t separator = typed.find_last_of(k_pathSeparators);
            return separator == std::wstring_view::npos ? 0 : separator + 1;
        }

        // A folder picked is closed with the separator typed last, or the desktop's own.
        [[nodiscard]] wchar_t completionSeparator(const std::wstring_view parent)
        {
            if (parent.empty())
                return static_cast<wchar_t>(std::filesystem::path::preferred_separator);
            return parent.back();
        }

        [[nodiscard]] bool isPathSeparator(const wchar_t value)
        {
            return k_pathSeparators.find(value) != std::wstring_view::npos;
        }

        // **A server named alone is not listed**: its shares are looked up over the network, which
        // a keystroke does not wait on.
        [[nodiscard]] bool isUncServerRoot(const std::filesystem::path& folder)
        {
            const std::wstring root = folder.root_name().wstring();
            const bool server = root.size() > 2
                && isPathSeparator(root[0]) && isPathSeparator(root[1]);
            return server && !folder.has_relative_path();
        }

        // The folders in that folder whose names start with the leaf, case aside, by name. A name
        // starting with a dot is listed only for a leaf that does.
        [[nodiscard]] FolderNames matchingSubfolderNames(const std::filesystem::path& folder,
            const std::wstring_view leaf)
        {
            FolderNames names;
            const bool includeDotFolders = leaf.starts_with(L'.');
            std::error_code error;
            std::filesystem::directory_iterator entry{
                folder,
                std::filesystem::directory_options::skip_permission_denied,
                error
            };
            for (; !error && entry != std::filesystem::directory_iterator{}; entry.increment(error))
            {
                std::error_code entryError;
                if (!entry->is_directory(entryError))
                    continue;
                std::wstring name = entry->path().filename().wstring();
                if (name.starts_with(L'.') && !includeDotFolders)
                    continue;
                if (startsWithIgnoringCase(name, leaf))
                    names.push_back(std::move(name));
            }
            std::ranges::sort(names, lessIgnoringCase);
            if (names.size() > k_maxFolderSuggestions)
                names.resize(k_maxFolderSuggestions);
            return names;
        }
    }

    // FolderSuggestionProvider

    void FolderSuggestionProvider::setBaseFolder(std::filesystem::path base)
    {
        m_baseFolder = std::move(base);
    }

    EditSuggestions FolderSuggestionProvider::suggest(const Text& text, const SuggestionRequest request)
    {
        m_matchingFolderNames.clear();
        // A project lists its source folders from the project root. A standalone path
        // has no base folder, so Down lists the path the user entered.
        if (m_baseFolder.empty())
            m_typedPath = text.plainText();
        else if (request == SuggestionRequest::All)
            m_typedPath.clear();
        else
        {
            m_typedPath = textWithoutInlineObjects(text);
            trim(m_typedPath);
            if (m_typedPath.empty())
                return {};
        }
        const std::wstring_view typed = m_typedPath;
        const std::size_t start = folderNameStart(typed);
        std::wstring_view parent = typed.substr(0, start);
        trimLeft(parent);
        const std::wstring_view leaf = typed.substr(start);
        const std::filesystem::path typedParentPath{ std::wstring{ parent } };
        const std::filesystem::path folder = m_baseFolder / typedParentPath;
        if ((!typedParentPath.is_absolute() && m_baseFolder.empty()) || isUncServerRoot(folder))
            return {};
        m_matchingFolderNames = matchingSubfolderNames(folder, leaf);
        EditSuggestions matches;
        for (const std::wstring_view name : m_matchingFolderNames)
        {
            DropListItem item;
            item.text << rowIcon(RowIcon::Folder) << Space{ k_iconGap };
            item.text.appendMarked(name, TextRange{ 0, leaf.size() });
            matches.items.push_back(std::move(item));
        }
        return matches;
    }

    // **A folder picked is walked into**: it closes with a separator, and the folders under it are
    // listed in turn.
    std::optional<std::wstring> FolderSuggestionProvider::replacementText(const std::size_t itemIndex)
    {
        if (itemIndex >= m_matchingFolderNames.size())
            return std::nullopt;
        const std::size_t start = folderNameStart(m_typedPath);
        std::wstring completedPath = m_typedPath.substr(0, start);
        completedPath.append(m_matchingFolderNames[itemIndex]);
        completedPath.push_back(
            completionSeparator(std::wstring_view{ m_typedPath }.substr(0, start)));
        return completedPath;
    }
}
