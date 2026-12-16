export module ClaFi.Core.System.FileTransfer;

import ClaFi.StdLib;

namespace ClaFi::FileOperations
{
    // A move removes the source after the destination is complete. See Transfer#operation
    export enum class Operation
    {
        Copy,
        Move
    };

    export struct Progress
    {
        std::atomic_bool cancel{};
        std::atomic_uint64_t bytes{};
        std::atomic_size_t files{};
    };

    export struct Result
    {
        std::error_code error{};
        std::filesystem::path failedPath{};
        bool published{};
        bool moved{};
    };

    export [[nodiscard]] bool containsPath(const std::filesystem::path& ancestor,
        const std::filesystem::path& path);
    export [[nodiscard]] std::filesystem::path numberedPath(const std::filesystem::path& target,
        bool directory, std::error_code&);
    // Leaves the item in place if the system cannot recycle it. See Transfer#movetotrash
    export [[nodiscard]] bool moveToTrash(const std::filesystem::path&, std::error_code&,
        std::wstring* nativeMessage = nullptr);
    export [[nodiscard]] Result transfer(const std::filesystem::path& source,
        const std::filesystem::path& target, Operation, bool replace, Progress&);

    [[nodiscard]] std::error_code trashItem(const std::filesystem::path&, std::wstring* nativeMessage);
}
