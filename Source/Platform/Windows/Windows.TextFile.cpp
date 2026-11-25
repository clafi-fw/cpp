module;
#include "Windows.Headers.h"

module ClaFi.Documents.TextFile;

import ClaFi.StdLib;

namespace ClaFi::Documents
{
    [[nodiscard]] std::optional<std::wstring> fromWindowsAnsi(const std::string_view bytes,
        std::error_code& error)
    {
        if (bytes.empty())
        {
            return std::wstring{};
        }
        if (!std::in_range<int>(bytes.size()))
        {
            error = std::make_error_code(std::errc::value_too_large);
            return std::nullopt;
        }
        const int byteCount = static_cast<int>(bytes.size());
        const int length = ::MultiByteToWideChar(CP_ACP, 0, bytes.data(), byteCount, nullptr, 0);
        if (length == 0)
        {
            error = { static_cast<int>(::GetLastError()), std::system_category() };
            return std::nullopt;
        }
        std::wstring text(static_cast<std::size_t>(length), L'\0');
        if (::MultiByteToWideChar(CP_ACP, 0, bytes.data(), byteCount, text.data(), length) != length)
        {
            error = { static_cast<int>(::GetLastError()), std::system_category() };
            return std::nullopt;
        }
        return text;
    }
}
