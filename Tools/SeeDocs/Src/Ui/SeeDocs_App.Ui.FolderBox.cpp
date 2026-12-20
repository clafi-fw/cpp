module SeeDocs_App.Ui.FolderBox;

import SeeDocs_App.Ui.Icons;

import ClaFi.Controls.DropList;
import ClaFi.Controls.InPlaceEdit;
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
        constexpr std::wstring_view k_separators =
            std::filesystem::path::preferred_separator == L'\\' ? L"\\/" : L"/";
        constexpr std::size_t k_listedFolders = 200;   // the most a list holds, the first by name
        constexpr float k_iconGap = 5.0f;              // between a line's icon and its name

        // Where the name of the last folder starts in what is typed: past the last separator.
        [[nodiscard]] std::size_t leafStart(const std::wstring_view typed)
        {
            const std::size_t separator = typed.find_last_of(k_separators);
            return separator == std::wstring_view::npos ? 0 : separator + 1;
        }

        // A folder picked is closed with the separator typed last, or the desktop's own.
        [[nodiscard]] wchar_t separatorAfter(const std::wstring_view parent)
        {
            if (parent.empty())
                return static_cast<wchar_t>(std::filesystem::path::preferred_separator);
            return parent.back();
        }

        [[nodiscard]] bool isSeparator(const wchar_t value)
        {
            return k_separators.find(value) != std::wstring_view::npos;
        }

        // **A server named alone is not listed**: its shares are looked up over the network, which
        // a keystroke does not wait on.
        [[nodiscard]] bool namesServerOnly(const std::filesystem::path& folder)
        {
            const std::wstring root = folder.root_name().wstring();
            const bool server = root.size() > 2 && isSeparator(root[0]) && isSeparator(root[1]);
            return server && !folder.has_relative_path();
        }

        // The folders in that folder whose names start with the leaf, case aside, by name. A name
        // starting with a dot is listed only for a leaf that does.
        [[nodiscard]] FolderNames subfolders(const std::filesystem::path& folder,
            const std::wstring_view leaf)
        {
            FolderNames names;
            const bool dotted = leaf.starts_with(L'.');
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
                if (name.starts_with(L'.') && !dotted)
                    continue;
                if (startsWithFolded(name, leaf))
                    names.push_back(std::move(name));
            }
            std::ranges::sort(names, lessFolded);
            if (names.size() > k_listedFolders)
                names.resize(k_listedFolders);
            return names;
        }
    }

    // FolderSuggestionProvider

    void FolderSuggestionProvider::setBaseFolder(std::filesystem::path base)
    {
        m_baseFolder = std::move(base);
    }

    // **The text names a folder and the start of a name in it**: what stands up to the last
    // separator, read from the base where it is relative, and what follows.
    DropListItems FolderSuggestionProvider::suggest(const std::wstring_view typed)
    {
        m_typedPath = typed;
        const std::size_t start = leafStart(typed);
        std::wstring_view parent = typed.substr(0, start);
        trimLeft(parent);
        const std::wstring_view leaf = typed.substr(start);
        const std::filesystem::path written{ std::wstring{ parent } };
        const std::filesystem::path folder = m_baseFolder / written;
        if ((!written.is_absolute() && m_baseFolder.empty()) || namesServerOnly(folder))
        {
            m_matchingFolders.clear();
            return {};
        }
        m_matchingFolders = subfolders(folder, leaf);
        DropListItems items;
        for (const std::wstring_view name : m_matchingFolders)
        {
            DropListItem item;
            item.text << rowIcon(RowIcon::Folder) << Space{ k_iconGap };
            item.text.appendMarked(name, TextRange{ 0, leaf.size() });
            items.push_back(std::move(item));
        }
        return items;
    }

    // **A folder picked is walked into**: it closes with a separator, and the folders under it are
    // listed in turn.
    std::wstring FolderSuggestionProvider::replacementText(const std::size_t itemIndex)
    {
        if (itemIndex >= m_matchingFolders.size())
            return m_typedPath;
        const std::size_t start = leafStart(m_typedPath);
        std::wstring completedPath = m_typedPath.substr(0, start);
        completedPath.append(m_matchingFolders[itemIndex]);
        completedPath.push_back(separatorAfter(std::wstring_view{ m_typedPath }.substr(0, start)));
        return completedPath;
    }

    PromptSuggestions FolderBox::suggestions(const std::wstring_view typed, SuggestionRequest)
    {
        return { m_folderSuggestions.suggest(typed) };
    }

    std::optional<std::wstring> FolderBox::suggestionValue(const std::size_t itemIndex)
    {
        return m_folderSuggestions.replacementText(itemIndex);
    }
}
