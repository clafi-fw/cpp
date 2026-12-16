module;
#include "Windows.Headers.h"
#include <ShlObj.h>
#include <sherrors.h>

module ClaFi.Core.System.FileTransfer;

import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::FileOperations
{
    namespace
    {
        [[nodiscard]] HRESULT recycle(const std::filesystem::path& path)
        {
            using Microsoft::WRL::ComPtr;

            ComPtr<IShellItem> item;
            HRESULT result = ::SHCreateItemFromParsingName(path.c_str(), nullptr, IID_PPV_ARGS(&item));
            if (FAILED(result))
            {
                return result;
            }
            ComPtr<IShellItem> parent;
            result = item->GetParent(&parent);
            if (FAILED(result))
            {
                return result;
            }
            ComPtr<ITransferSource> source;
            result = parent->BindToHandler(nullptr, BHID_Transfer, IID_PPV_ARGS(&source));
            if (FAILED(result))
            {
                return result;
            }
            ComPtr<IShellItem> bin;
            result = ::SHGetKnownFolderItem(FOLDERID_RecycleBinFolder, KF_FLAG_DEFAULT, nullptr,
                IID_PPV_ARGS(&bin));
            if (FAILED(result))
            {
                return result;
            }
            ComPtr<IShellItem> recycled;
            result = source->RecycleItem(item.Get(), bin.Get(), TSF_NORMAL, &recycled);
            return SUCCEEDED(result) && !recycled ? E_ABORT : result;
        }

        // FormatMessage has no messages for Shell copy engine errors.
        [[nodiscard]] int systemError(const HRESULT result)
        {
            switch (result)
            {
                case COPYENGINE_E_SHARING_VIOLATION_SRC:
                case COPYENGINE_E_SHARING_VIOLATION_DEST:
                    return ERROR_SHARING_VIOLATION;
                case COPYENGINE_E_ACCESS_DENIED_SRC:
                case COPYENGINE_E_ACCESS_DENIED_DEST:
                case COPYENGINE_E_ACCESSDENIED_READONLY:
                    return ERROR_ACCESS_DENIED;
                case COPYENGINE_E_PATH_NOT_FOUND_SRC:
                    return ERROR_PATH_NOT_FOUND;
                case COPYENGINE_E_RECYCLE_FORCE_NUKE:
                case COPYENGINE_E_RECYCLE_BIN_NOT_FOUND:
                    return ERROR_NOT_SUPPORTED;
                case COPYENGINE_E_RECYCLE_SIZE_TOO_BIG:
                    return ERROR_FILE_TOO_LARGE;
                case COPYENGINE_E_RECYCLE_PATH_TOO_LONG:
                    return ERROR_FILENAME_EXCED_RANGE;
                default:
                    return HRESULT_FACILITY(result) == FACILITY_WIN32 ? HRESULT_CODE(result) : result;
            }
        }
    }

    std::error_code trashItem(const std::filesystem::path& path, std::wstring* nativeMessage)
    {
        HRESULT result = ::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        if (SUCCEEDED(result))
        {
            result = recycle(path);
            ::CoUninitialize();
        }
        if (SUCCEEDED(result))
        {
            return {};
        }
        const std::error_code error{ systemError(result), std::system_category() };
        if (nativeMessage && HRESULT_FACILITY(result) != FACILITY_WIN32 && error.value() != result)
        {
            *nativeMessage = std::format(L"{} (Shell 0x{:08X})",
                errorDescription(error), static_cast<unsigned long>(result));
        }
        return error;
    }
}
