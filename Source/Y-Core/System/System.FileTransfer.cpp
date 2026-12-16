module;
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>
#endif

module ClaFi.Core.System.FileTransfer;

import ClaFi.StdLib;

namespace ClaFi::FileOperations
{
    namespace
    {
        using Path = std::filesystem::path;
        using Status = std::filesystem::file_status;

        struct Entry
        {
            Path path;
            Status status;
            std::filesystem::file_time_type modified;
            std::uintmax_t size{};
        };

        using Entries = std::vector<Entry>;

        [[nodiscard]] bool samePart(const Path& left, const Path& right)
        {
#ifdef _WIN32
            return CompareStringOrdinal(left.c_str(), -1, right.c_str(), -1, TRUE) == CSTR_EQUAL;
#else
            return left == right;
#endif
        }

        void checkCancelled(const Progress& progress)
        {
            if (progress.cancel)
            {
                throw std::system_error{ std::make_error_code(std::errc::operation_canceled) };
            }
        }

        [[nodiscard]] Status checkedStatus(const Path& path)
        {
            const Status status = std::filesystem::symlink_status(path);
            if (!std::filesystem::exists(status))
            {
                return status;
            }
#ifdef _WIN32
            const DWORD attributes = GetFileAttributesW(path.c_str());
            if (attributes == INVALID_FILE_ATTRIBUTES)
            {
                throw std::system_error{ static_cast<int>(GetLastError()), std::system_category() };
            }
            if (attributes & FILE_ATTRIBUTE_REPARSE_POINT)
            {
                throw std::system_error{ std::make_error_code(std::errc::too_many_symbolic_link_levels) };
            }
#endif
            if (!std::filesystem::is_regular_file(status) && !std::filesystem::is_directory(status))
            {
                throw std::system_error{ std::make_error_code(std::errc::operation_not_supported) };
            }
            return status;
        }

        void checkParent(const Path& path)
        {
            if (path.native().find(Path::value_type{}) != Path::string_type::npos
                || !path.is_absolute() || !path.has_filename() || path != path.lexically_normal()
                || path.filename() == "." || path.filename() == ".." || path == path.root_path())
            {
                throw std::system_error{ std::make_error_code(std::errc::invalid_argument) };
            }
#ifdef _WIN32
            for (const Path& part : path.relative_path())
            {
                if (part.native().find(L':') != std::wstring::npos || part.native().ends_with(L'.')
                    || part.native().ends_with(L' '))
                {
                    throw std::system_error{ std::make_error_code(std::errc::invalid_argument) };
                }
            }
#endif
            Path parent = path.root_path();
            for (const Path& part : path.parent_path().relative_path())
            {
                parent /= part;
                if (!std::filesystem::is_directory(checkedStatus(parent)))
                {
                    throw std::system_error{ std::make_error_code(std::errc::not_a_directory) };
                }
            }
        }

        [[nodiscard]] Entry inspect(const Path& path)
        {
            const Status status = checkedStatus(path);
            return { path, status, std::filesystem::last_write_time(path),
                std::filesystem::is_regular_file(status) ? std::filesystem::file_size(path) : 0 };
        }

        [[nodiscard]] Entries inventory(const Path& source, const Progress& progress, Path& current)
        {
            current = source;
            Entries entries{ inspect(source) };
            if (std::filesystem::is_directory(entries.front().status))
            {
                for (const auto& item : std::filesystem::recursive_directory_iterator{ source })
                {
                    checkCancelled(progress);
                    current = item.path();
                    entries.push_back(inspect(current));
                }
            }
            return entries;
        }

        void verify(const Entries& entries, Path& current)
        {
            for (const Entry& entry : entries)
            {
                current = entry.path;
                const Entry actual = inspect(current);
                if (entry.status.type() != actual.status.type() || entry.modified != actual.modified
                    || entry.size != actual.size)
                {
                    throw std::system_error{ std::make_error_code(std::errc::device_or_resource_busy) };
                }
            }
        }

        // A destination can appear after the conflict dialog closes.
        [[nodiscard]] std::error_code renameExclusive(const Path& source, const Path& target)
        {
#ifdef _WIN32
            if (!MoveFileExW(source.c_str(), target.c_str(), MOVEFILE_WRITE_THROUGH))
            {
                const DWORD code = GetLastError();
                if (code == ERROR_NOT_SAME_DEVICE)
                {
                    return std::make_error_code(std::errc::cross_device_link);
                }
                return { static_cast<int>(code), std::system_category() };
            }
#else
            if (renameat2(AT_FDCWD, source.c_str(), AT_FDCWD, target.c_str(), RENAME_NOREPLACE) != 0)
            {
                return { errno, std::generic_category() };
            }
#endif
            return {};
        }

#ifdef _WIN32
        struct CopyState
        {
            Progress& progress;
            std::uint64_t previousBytes;
        };

        DWORD CALLBACK reportProgress(LARGE_INTEGER, LARGE_INTEGER transferred, LARGE_INTEGER,
            LARGE_INTEGER, DWORD, DWORD, HANDLE, HANDLE, LPVOID context)
        {
            auto& state = *static_cast<CopyState*>(context);
            state.progress.bytes = state.previousBytes + transferred.QuadPart;
            return state.progress.cancel ? PROGRESS_CANCEL : PROGRESS_CONTINUE;
        }
#endif

        void copyFile(const Entry& entry, const Path& target, Progress& progress)
        {
#ifdef _WIN32
            CopyState state{ progress, progress.bytes.load() };
            if (!CopyFileExW(entry.path.c_str(), target.c_str(), reportProgress, &state, nullptr,
                COPY_FILE_FAIL_IF_EXISTS))
            {
                const std::error_code error{ static_cast<int>(GetLastError()), std::system_category() };
                checkCancelled(progress);
                throw std::system_error{ error };
            }
#else
            const int input = open(entry.path.c_str(), O_RDONLY | O_NOFOLLOW);
            if (input < 0)
            {
                throw std::system_error{ errno, std::generic_category() };
            }
            const int output = open(target.c_str(), O_CREAT | O_WRONLY | O_EXCL, 0600);
            std::error_code error;
            if (output < 0)
            {
                error = { errno, std::generic_category() };
            }
            std::array<char, 128 * 1024> buffer;
            while (!error && !progress.cancel)
            {
                const ssize_t count = read(input, buffer.data(), buffer.size());
                if (count <= 0)
                {
                    if (count < 0)
                    {
                        error = { errno, std::generic_category() };
                    }
                    break;
                }
                ssize_t offset = 0;
                while (offset < count)
                {
                    const ssize_t written = write(output, buffer.data() + offset, count - offset);
                    if (written <= 0)
                    {
                        error = { written < 0 ? errno : EIO, std::generic_category() };
                        break;
                    }
                    offset += written;
                    progress.bytes += written;
                }
            }
            if (output >= 0 && close(output) != 0 && !error)
            {
                error = { errno, std::generic_category() };
            }
            close(input);
            if (error)
            {
                throw std::system_error{ error };
            }
            checkCancelled(progress);
            std::filesystem::permissions(target, entry.status.permissions() & std::filesystem::perms::all);
            std::filesystem::last_write_time(target, entry.modified);
#endif
            ++progress.files;
        }

        void copyTree(const Entries& entries, const Path& target, Progress& progress, Path& current)
        {
            for (const Entry& entry : entries)
            {
                checkCancelled(progress);
                current = entry.path;
                const Path output = entry.path == entries.front().path ? target
                    : target / entry.path.lexically_relative(entries.front().path);
                if (std::filesystem::is_directory(entry.status))
                {
                    if (!std::filesystem::create_directory(output))
                    {
                        throw std::system_error{ std::make_error_code(std::errc::file_exists) };
                    }
                }
                else
                {
                    copyFile(entry, output, progress);
                }
            }
            for (const Entry& entry : std::views::reverse(entries))
            {
                if (std::filesystem::is_directory(entry.status))
                {
                    const Path output = entry.path == entries.front().path ? target
                        : target / entry.path.lexically_relative(entries.front().path);
                    std::filesystem::last_write_time(output, entry.modified);
                    std::filesystem::permissions(output, entry.status.permissions() & std::filesystem::perms::all);
                }
            }
        }

        [[nodiscard]] Path createWorkspace(const Path& directory)
        {
            std::random_device random;
            for (;;)
            {
                const Path path = directory / (".clafi-transfer-" + std::to_string(random()));
                if (std::filesystem::create_directory(path))
                {
                    return path;
                }
            }
        }
    }

    bool containsPath(const Path& ancestor, const Path& path)
    {
        return !ancestor.empty()
            && std::mismatch(ancestor.begin(), ancestor.end(), path.begin(), path.end(), samePart).first
                == ancestor.end();
    }

    Path numberedPath(const Path& target, const bool directory, std::error_code& error)
    {
        const Path name = directory ? target.filename() : target.stem();
        for (std::size_t number = 2; ; ++number)
        {
            Path candidate = target.parent_path() / name;
            candidate += " (" + std::to_string(number) + ")";
            if (!directory)
            {
                candidate += target.extension();
            }
            if (std::filesystem::symlink_status(candidate, error).type() == std::filesystem::file_type::not_found)
            {
                error.clear();
                return candidate;
            }
            if (error)
            {
                return {};
            }
        }
    }

    bool moveToTrash(const Path& path, std::error_code& error, std::wstring* nativeMessage)
    {
        if (nativeMessage)
        {
            nativeMessage->clear();
        }
        try
        {
            checkParent(path);
            if (!std::filesystem::exists(checkedStatus(path)))
            {
                error = std::make_error_code(std::errc::no_such_file_or_directory);
                return false;
            }
            error = trashItem(path, nativeMessage);
        }
        catch (const std::system_error& failure)
        {
            error = failure.code();
        }
        return !error;
    }

    Result transfer(const Path& source, const Path& target, const Operation operation,
        const bool replace, Progress& progress)
    {
        Result result;
        Path workspace;
        Path backup;
        Path current = source;
        try
        {
            checkCancelled(progress);
            checkParent(source);
            current = target;
            checkParent(target);
            if (containsPath(source, target) || containsPath(target, source))
            {
                throw std::system_error{ std::make_error_code(std::errc::invalid_argument) };
            }
            // On a volume with short names a second spelling can hide an ancestor.
            const Path resolvedSource = std::filesystem::canonical(source);
            for (Path parent = target.parent_path(); ; parent = parent.parent_path())
            {
                if (std::filesystem::equivalent(parent, resolvedSource))
                {
                    throw std::system_error{ std::make_error_code(std::errc::invalid_argument) };
                }
                if (parent == parent.root_path())
                {
                    break;
                }
            }
            const Entries entries = inventory(source, progress, current);
            current = target;
            const Status existing = checkedStatus(target);
            Entries replaced;
            if (std::filesystem::exists(existing))
            {
                if (!replace || existing.type() != entries.front().status.type()
                    || std::filesystem::equivalent(source, target))
                {
                    throw std::system_error{ std::make_error_code(std::errc::file_exists) };
                }
                replaced = inventory(target, progress, current);
            }
            checkCancelled(progress);
            const bool move = operation == Operation::Move;
            if (move && !std::filesystem::exists(existing))
            {
                const std::error_code error = renameExclusive(source, target);
                if (!error)
                {
                    return { .published = true, .moved = true };
                }
                if (error != std::errc::cross_device_link)
                {
                    throw std::system_error{ error };
                }
            }
            current = target;
            workspace = createWorkspace(target.parent_path());
            const Path staged = workspace / "item";
            copyTree(entries, staged, progress, current);
            verify(entries, current);
            verify(replaced, current);
            checkCancelled(progress);
            current = target;
            checkParent(target);
            if (std::filesystem::exists(existing))
            {
                const Path previous = workspace / "previous";
                if (const std::error_code error = renameExclusive(target, previous))
                {
                    throw std::system_error{ error };
                }
                backup = previous;
            }
            if (const std::error_code error = renameExclusive(staged, target))
            {
                throw std::system_error{ error };
            }
            result.published = true;
            if (move)
            {
                checkParent(source);
                verify(entries, current);
                for (const Entry& entry : std::views::reverse(entries))
                {
                    current = entry.path;
                    std::filesystem::remove(current);
                }
                result.moved = true;
            }
        }
        catch (const std::system_error& failure)
        {
            result.error = failure.code();
            result.failedPath = current;
        }
        if (!workspace.empty())
        {
            if (!result.published && !backup.empty())
            {
                if (const std::error_code error = renameExclusive(backup, target))
                {
                    return { error, backup };
                }
            }
            std::error_code cleanup;
            std::filesystem::remove_all(workspace, cleanup);
            if (cleanup && !result.error)
            {
                result.error = cleanup;
                result.failedPath = workspace;
            }
        }
        return result;
    }
}
