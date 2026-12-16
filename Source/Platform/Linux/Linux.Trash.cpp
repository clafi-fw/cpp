module;
#include <cerrno>
#include <gio/gio.h>

module ClaFi.Core.System.FileTransfer;

import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::FileOperations
{
    namespace
    {
        [[nodiscard]] std::error_code fileError(const GError& error)
        {
            if (error.domain == G_IO_ERROR && error.code != G_IO_ERROR_FAILED)
            {
                for (const int code : { EACCES, ENOENT, ENOSPC, EROFS, EBUSY, ENOTSUP, EINVAL,
                    ENAMETOOLONG, ENOTDIR, EEXIST, ELOOP, EMFILE, ECANCELED })
                {
                    if (g_io_error_from_errno(code) == error.code)
                    {
                        return { code, std::generic_category() };
                    }
                }
            }
            return std::make_error_code(std::errc::io_error);
        }
    }

    std::error_code trashItem(const std::filesystem::path& path, std::wstring* nativeMessage)
    {
        const std::unique_ptr<GFile, decltype(&g_object_unref)> file{
            g_file_new_for_path(path.c_str()), &g_object_unref
        };
        GError* failure = nullptr;
        if (g_file_trash(file.get(), nullptr, &failure))
        {
            return {};
        }
        const std::unique_ptr<GError, decltype(&g_error_free)> error{ failure, &g_error_free };
        if (nativeMessage)
        {
            *nativeMessage = std::format(L"{} ({} {})", fromUtf8(error->message),
                fromUtf8(g_quark_to_string(error->domain)), error->code);
        }
        return fileError(*error);
    }
}
