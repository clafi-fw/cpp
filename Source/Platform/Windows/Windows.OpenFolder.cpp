module;
#define STRICT_TYPED_ITEMIDS
#include "Windows.Headers.h"
#include <ShlObj.h>

module ClaFi.Core.Context.FormContext;

import ClaFi.StdLib;

namespace ClaFi
{
    namespace
    {
        using ShellItemId = std::unique_ptr<ITEMIDLIST_ABSOLUTE, decltype(&::CoTaskMemFree)>;

        [[nodiscard]] ShellItemId shellItemId(const std::filesystem::path& path)
        {
            PIDLIST_ABSOLUTE id = nullptr;
            ::SHParseDisplayName(path.c_str(), nullptr, &id, 0, nullptr);
            return ShellItemId{ id, &::CoTaskMemFree };
        }

        [[nodiscard]] bool openWithSelection(const std::filesystem::path& folder,
            std::span<const std::filesystem::path> selectedFiles)
        {
            const ShellItemId folderId = shellItemId(folder);
            if (!folderId)
            {
                return false;
            }

            // Each child ID points into the full ID of its file.
            std::vector<ShellItemId> fileIds;
            std::vector<PCUITEMID_CHILD> childIds;
            for (const std::filesystem::path& file : selectedFiles)
            {
                ShellItemId fileId = shellItemId(file);
                if (fileId && ::ILIsParent(folderId.get(), fileId.get(), TRUE))
                {
                    childIds.push_back(::ILFindLastID(fileId.get()));
                    fileIds.push_back(std::move(fileId));
                }
            }
            // A count of zero selects the folder in its parent.
            return !childIds.empty() && SUCCEEDED(::SHOpenFolderAndSelectItems(folderId.get(),
                static_cast<UINT>(childIds.size()), childIds.data(), 0));
        }
    }

    void Platform::openFolder(const IForm* form, const std::filesystem::path& folder,
        std::span<const std::filesystem::path> selectedFiles)
    {
        if (selectedFiles.empty() || !openWithSelection(folder, selectedFiles))
        {
            shellExecute(form, (folder / L"").wstring());
        }
    }
}
