module ClaFi.Documents.Folder;

import ClaFi.Controls.InPlaceEdit;

import ClaFi.Core.DomEngine;
import ClaFi.Core.System.FileTransfer;
import ClaFi.Core.System.DirWatch;
import ClaFi.Core.TextEngine.Text;

import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::Documents
{
    namespace
    {
        // A name split into its words and the number it ends in, so that (2) sorts before (10).
        struct SortKey
        {
            std::wstring_view words;
            long number;
        };

        [[nodiscard]] SortKey sortKeyOf(const std::wstring_view stem)
        {
            std::size_t i = stem.size();
            while (i != 0ull && (std::iswdigit(stem[i - 1ull]) || stem[i - 1ull] == L')'))
                --i;
            if (i == stem.size())
                return { .words = stem, .number = 0l };

            wchar_t* end{};
            return {
                .words = stem.substr(0ull, i),
                .number = std::wcstol(stem.data() + i, &end, 10)
            };
        }

        [[nodiscard]] std::filesystem::path resolvedDirectory(const std::filesystem::path& path,
            std::error_code& error)
        {
            if (path.empty())
            {
                return {};
            }
            const std::filesystem::path absolute = std::filesystem::absolute(path, error);
            if (error)
            {
                return {};
            }
            std::filesystem::path resolved = std::filesystem::weakly_canonical(absolute, error);
            if (error)
            {
                return {};
            }
            return withoutTrailingSeparator(resolved);
        }
    }

    DocumentsFolder::DocumentsFolder(const std::filesystem::path& directory,
        const DocumentKind& kind)
        :
        m_directory{ directory },
        m_kind{ kind }
    {
        std::error_code error;
        m_resolvedDirectory = resolvedDirectory(directory, error);
        watchDirectory();
    }

    std::wstring DocumentsFolder::name() const
    {
        return m_name.empty() ? storageName(m_directory) : m_name;
    }

    void DocumentsFolder::setName(const std::wstring_view name)
    {
        m_name = name;
    }

    void DocumentsFolder::setReadOnly(const bool readOnly)
    {
        m_readOnly = readOnly;
    }

    void DocumentsFolder::detach()
    {
        m_available = false;
        stopWatching();
        notifyListeners();
    }

    const FilePaths& DocumentsFolder::files()
    {
        update();
        return m_files;
    }

    const FilePaths& DocumentsFolder::subfolders()
    {
        update();
        return m_subfolders;
    }

    FilePaths DocumentsFolder::filesInTree() const
    {
        FilePaths result;
        std::error_code error;
        if (!available() || !directoryUnchanged(error))
        {
            return result;
        }
        using Iterator = std::filesystem::recursive_directory_iterator;
        const auto options = std::filesystem::directory_options::skip_permission_denied;
        for (Iterator item{ m_directory, options, error }; item != Iterator{} && !error; item.increment(error))
        {
            std::error_code statusError;
            const std::filesystem::file_status status = item->symlink_status(statusError);
            if (std::filesystem::is_directory(status))
            {
                if (subdirectory(item->path().lexically_relative(m_directory), statusError).empty())
                {
                    item.disable_recursion_pending();
                }
            }
            else
            {
                item.disable_recursion_pending();
                if (std::filesystem::is_regular_file(status) && item->path().extension() == m_kind.extension)
                {
                    result.push_back(item->path());
                }
            }
        }
        std::ranges::sort(result);
        return result;
    }

    std::filesystem::path DocumentsFolder::subdirectory(const std::filesystem::path& relative,
        std::error_code& error) const
    {
        error.clear();
        if (!available() || relative.empty() || relative.has_root_path() || !directoryUnchanged(error))
        {
            return {};
        }
        std::filesystem::path path = m_directory;
        for (const std::filesystem::path& part : relative)
        {
            if (fileOf(part.wstring()).empty())
            {
                return {};
            }
            path /= part;
            if (!std::filesystem::is_directory(std::filesystem::symlink_status(path, error)))
            {
                return {};
            }
        }
        // A junction can look like a directory while resolving outside this storage.
        const std::filesystem::path resolved = resolvedDirectory(path, error);
        return !error && resolved == m_resolvedDirectory / relative ? path : std::filesystem::path{};
    }

    bool DocumentsFolder::transferFile(const std::filesystem::path& file, DocumentsFolder& destination,
        const DocumentTransfer transfer, std::error_code& error) const
    {
        error.clear();
        const std::wstring name = file.filename().wstring();
        const std::filesystem::path target = destination.fileOf(name);
        if (!available() || (transfer == DocumentTransfer::Move && !canWrite())
            || file.empty() || file != fileOf(name) || file.extension() != m_kind.extension
            || destination.kind().extension != m_kind.extension || !directoryUnchanged(error)
            || !std::filesystem::is_regular_file(std::filesystem::symlink_status(file, error))
            || !destination.prepareWrite(target, error))
        {
            if (!error)
            {
                error = std::make_error_code(std::errc::operation_not_permitted);
            }
            return false;
        }
        FileOperations::Progress progress;
        const FileOperations::Result result = FileOperations::transfer(file, target,
            transfer == DocumentTransfer::Move ? FileOperations::Operation::Move : FileOperations::Operation::Copy,
            false, progress);
        error = result.error;
        return !error;
    }

    bool DocumentsFolder::canChangeFolder(const std::filesystem::path& path) const
    {
        std::error_code error;
        return canWrite() && !path.empty() && path == subdirectory(path.filename(), error);
    }

    std::wstring DocumentsFolder::createSubfolder(std::error_code& error)
    {
        createDirectoryIfMissing(error);
        if (error)
        {
            return {};
        }
        for (std::size_t number = 1; ; ++number)
        {
            const std::wstring name = number == 1 ? L"New folder" : std::format(L"New folder ({})", number);
            if (createSubfolderInExistingDirectory(name, error))
            {
                return name;
            }
            if (error && error != std::errc::file_exists)
            {
                return {};
            }
        }
    }

    bool DocumentsFolder::createSubfolder(const std::wstring_view name, std::error_code& error)
    {
        if (!portableFilenameRefusal(name).empty())
        {
            error = std::make_error_code(std::errc::invalid_argument);
            return false;
        }
        createDirectoryIfMissing(error);
        return !error && createSubfolderInExistingDirectory(name, error);
    }

    std::wstring DocumentsFolder::renameFolder(const std::filesystem::path& path,
        AcceptEditEvent& event) const
    {
        const std::wstring name{ event.text.plainText() };
        if (name == path.filename().wstring())
        {
            return {};
        }
        if (const std::wstring refusal = portableFilenameRefusal(name); !refusal.empty())
        {
            event.refuse(refusal);
            return {};
        }
        const std::filesystem::path destination = fileOf(name);
        if (destination.empty())
        {
            event.refuse(L"Enter a valid folder name.");
            return {};
        }
        std::error_code error;
        if (!canWrite() || path.empty() || path != subdirectory(path.filename(), error))
        {
            event.refuse(error ? operationError(L"Could not check the folder.", error)
                : L"This folder cannot be renamed.");
            return {};
        }
        const std::filesystem::file_status status = std::filesystem::symlink_status(destination, error);
        if (error == std::errc::no_such_file_or_directory)
        {
            error.clear();
        }
        if (!error && std::filesystem::exists(status) && (!std::filesystem::is_directory(status)
            || !std::filesystem::equivalent(path, destination, error)))
        {
            event.refuse(L"An item already has that name.");
            return {};
        }
        if (!error)
        {
            std::filesystem::rename(path, destination, error);
        }
        if (error)
        {
            event.refuse(operationError(L"Could not rename the folder.", error));
            return {};
        }
        return name;
    }

    void DocumentsFolder::refresh()
    {
        m_loaded = false;
        notifyListeners();
    }

    std::filesystem::path DocumentsFolder::fileOf(const std::wstring_view fileName) const
    {
        const std::filesystem::path name{ fileName };
        if (m_directory.empty() || name.empty() || name.has_root_path()
            || name != name.filename() || name == L"." || name == L".."
            || fileName.find(L'\0') != std::wstring_view::npos)
        {
            return {};
        }
        if constexpr (std::filesystem::path::preferred_separator == L'\\')
        {
            if (fileName.find(L':') != std::wstring_view::npos || fileName.back() == L'.' || fileName.back() == L' ')
            {
                return {};
            }
        }
        return m_directory / name;
    }

    std::wstring DocumentsFolder::fileNameOf(const std::wstring_view stem) const
    {
        return std::wstring{ stem }.append(m_kind.extension);
    }

    bool DocumentsFolder::canWrite() const
    {
        return m_available && !m_readOnly && !m_directory.empty();
    }

    bool DocumentsFolder::canWriteFile(const std::filesystem::path& path) const
    {
        std::error_code error;
        return canWriteFile(path, error);
    }

    bool DocumentsFolder::canWriteFile(const std::filesystem::path& path, std::error_code& error) const
    {
        error.clear();
        if (!canWrite() || path.empty() || path != fileOf(path.filename().wstring())
            || !directoryUnchanged(error))
        {
            return false;
        }
        const std::filesystem::file_status status = std::filesystem::symlink_status(path, error);
        if (status.type() == std::filesystem::file_type::not_found
            && (!error || error == std::errc::no_such_file_or_directory))
        {
            error.clear();
            return true;
        }
        return !error && std::filesystem::is_regular_file(status);
    }

    std::filesystem::path DocumentsFolder::directoryForDeletion() const
    {
        std::error_code error;
        return directoryForDeletion(error);
    }

    std::filesystem::path DocumentsFolder::directoryForDeletion(std::error_code& error) const
    {
        error.clear();
        if (!canWrite() || !m_directory.is_absolute() || !directoryUnchanged(error)
            || m_resolvedDirectory == m_resolvedDirectory.root_path())
        {
            return {};
        }
        const std::filesystem::path path = withoutTrailingSeparator(m_directory.lexically_normal());
        const std::filesystem::file_status status = std::filesystem::symlink_status(path, error);
        return !error && std::filesystem::is_directory(status) ? m_resolvedDirectory
            : std::filesystem::path{};
    }

    bool DocumentsFolder::saveDocument(const Dom::DomNodeBase& document,
        const std::filesystem::path& path)
    {
        std::error_code error;
        return saveDocument(document, path, error);
    }

    bool DocumentsFolder::saveDocument(const Dom::DomNodeBase& document,
        const std::filesystem::path& path, std::error_code& error)
    {
        return prepareWrite(path, error) && writeDocument(document, path, error);
    }

    bool DocumentsFolder::deleteFile(const std::filesystem::path& path) const
    {
        std::error_code error;
        return deleteFile(path, error);
    }

    bool DocumentsFolder::deleteFile(const std::filesystem::path& path, std::error_code& error,
        std::wstring* nativeMessage) const
    {
        if (!canWriteFile(path, error))
        {
            if (nativeMessage)
            {
                nativeMessage->clear();
            }
            return false;
        }
        return FileOperations::moveToTrash(path, error, nativeMessage);
    }

    bool DocumentsFolder::createDirectoryIfMissing()
    {
        std::error_code error;
        return createDirectoryIfMissing(error);
    }

    bool DocumentsFolder::createDirectoryIfMissing(std::error_code& error)
    {
        error.clear();
        if (!canWrite() || !directoryUnchanged(error))
        {
            if (!error)
            {
                error = std::make_error_code(std::errc::permission_denied);
            }
            return false;
        }
        const bool created = std::filesystem::create_directories(m_directory, error);
        if (error)
        {
            return false;
        }
        if (!directoryUnchanged(error) || !std::filesystem::is_directory(m_directory, error))
        {
            if (!error)
            {
                error = std::make_error_code(std::errc::not_a_directory);
            }
            return false;
        }
        if (created)
        {
            watchDirectory();
        }
        return created;
    }

    std::wstring DocumentsFolder::createFile(const DocumentTemplate* documentTemplate)
    {
        std::error_code error;
        return createFile(documentTemplate, error);
    }

    std::wstring DocumentsFolder::createFile(const DocumentTemplate* documentTemplate, std::error_code& error)
    {
        error.clear();

        const std::wstring_view stem = documentTemplate
            && !documentTemplate->defaultFileStem.empty()
            ? std::wstring_view{ documentTemplate->defaultFileStem }
            : m_kind.defaultFileStem;
        if (stem.empty() || !portableFilenameRefusal(fileNameOf(stem)).empty())
        {
            error = std::make_error_code(std::errc::invalid_argument);
            return {};
        }
        createDirectoryIfMissing(error);
        if (error)
        {
            return {};
        }
        int counter = 0;
        std::filesystem::path file{};
        do
        {
            ++counter;
            file = newFile(stem, counter);
        }
        while (std::filesystem::exists(std::filesystem::symlink_status(file, error)));

        if ((error && error != std::errc::no_such_file_or_directory) || !canWriteFile(file, error))
        {
            return {};
        }

        if (documentTemplate && documentTemplate->document)
        {
            if (!saveDocument(*documentTemplate->document, file, error))
            {
                return {};
            }
        }
        else
        {
            error = writeFileBytes(file, {});
            if (error)
                return {};
        }
        return file.filename().wstring();
    }

    std::wstring DocumentsFolder::renameFile(const std::filesystem::path& oldPath,
        AcceptEditEvent& event) const
    {
        std::error_code errorCode;
        if (!canWriteFile(oldPath, errorCode))
        {
            event.refuse(errorCode ? operationError(L"Could not check the file.", errorCode)
                : L"This file is read-only.");
            return {};
        }
        const std::wstring proposedStem{ event.text.plainText() };
        validateFileStem(event, proposedStem);
        if (event.refused())
            return {};
        // Nothing to do is not a refusal - the user looked at the name and left it alone.
        if (proposedStem == oldPath.stem().wstring())
            return {};

        const std::wstring newName = fileNameOf(proposedStem);
        std::filesystem::path newPath = oldPath;
        newPath.replace_filename(newName);
        if (!canWriteFile(newPath, errorCode))
        {
            event.refuse(errorCode ? operationError(L"Could not check the new name.", errorCode)
                : L"This name cannot be used.");
            return {};
        }

        // The name that is already taken may be this file's own: the stem comparison above is
        // case sensitive and the file system is not, so `unit1` renamed to `Unit1` reaches here
        // and finds itself. equivalent() asks whether the two paths name one file, which lets a
        // change of capitalization through.
        if (std::filesystem::exists(newPath, errorCode)
            && !std::filesystem::equivalent(oldPath, newPath, errorCode))
        {
            if (errorCode)
            {
                event.refuse(operationError(L"Could not compare the files.", errorCode));
                return {};
            }
            event.refuse(std::wstring{ L"Another " }.append(m_kind.singularName)
                .append(L" already has that name."));
            return {};
        }

        if (errorCode)
        {
            event.refuse(operationError(L"Could not check the new name.", errorCode));
            return {};
        }
        std::filesystem::rename(oldPath, newPath, errorCode);
        if (errorCode)
        {
            event.refuse(operationError(L"Could not rename the file.", errorCode));
            return {};
        }

        return newName;
    }

    void DocumentsFolder::validateFileStem(AcceptEditEvent& event,
        const std::wstring_view stem) const
    {
        if (stem.empty())
        {
            event.refuse(std::wstring{ L"The " }.append(m_kind.singularName)
                .append(L" needs a name."));
            return;
        }
        if (const std::wstring refusal = portableFilenameRefusal(fileNameOf(stem)); !refusal.empty())
        {
            event.refuse(refusal);
        }
    }

    bool DocumentsFolder::matchesTemplate(const std::filesystem::path& path) const
    {
        for (const DocumentTemplate& documentTemplate : m_templates)
        {
            if (!documentTemplate.document)
                continue;
            // A node of the template's own type, so the read fills what the comparison expects.
            const std::unique_ptr<Dom::DomNodeBase> read =
                documentTemplate.document->clone(nullptr);
            if (readDocument(path, *read) && Dom::sameValue(*read, *documentTemplate.document))
                return true;
        }
        return false;
    }

    void DocumentsFolder::update()
    {
        watchDirectory();
        if (m_loaded)
            return;
        m_loaded = true;
        m_files.clear();
        m_subfolders.clear();

        std::error_code errorCode;
        if (m_available && directoryUnchanged(errorCode) && std::filesystem::is_directory(m_directory, errorCode))
        {
            const std::filesystem::directory_iterator end{};
            for (std::filesystem::directory_iterator item{ m_directory, errorCode };
                item != end && !errorCode; item.increment(errorCode))
            {
                std::error_code statusError;
                const std::filesystem::file_status status = item->symlink_status(statusError);
                if (std::filesystem::is_directory(status))
                {
                    if (!subdirectory(item->path().filename(), statusError).empty())
                    {
                        m_subfolders.push_back(item->path());
                    }
                }
                else if (std::filesystem::is_regular_file(status) && item->path().extension() == m_kind.extension)
                {
                    m_files.push_back(item->path());
                }
            }

            std::ranges::sort(m_subfolders);
            using Path = std::filesystem::path;
            std::ranges::sort(m_files, [](const Path& alpha, const Path& beta) {
                const std::wstring stemA = alpha.stem().wstring();
                const std::wstring stemB = beta.stem().wstring();
                const SortKey keyA = sortKeyOf(stemA);
                const SortKey keyB = sortKeyOf(stemB);
                if (keyA.words == keyB.words)
                    return keyA.number < keyB.number;
                return keyA.words < keyB.words;
                });
        }
        // A directory that is not there reads as no files, and that is told too.
        filesRead(m_files);
    }

    void DocumentsFolder::relocate(const std::filesystem::path& directory)
    {
        stopWatching();
        m_directory = directory;
        std::error_code error;
        m_resolvedDirectory = resolvedDirectory(directory, error);
        watchDirectory();
        notifyListeners();
    }

    void DocumentsFolder::stopWatching()
    {
        m_dirWatchConnection = {};
        m_dirWatcher.reset();
        m_loaded = false;
    }

    bool DocumentsFolder::directoryUnchanged(std::error_code& error) const
    {
        const std::filesystem::path current = resolvedDirectory(m_directory, error);
        return !error && !m_resolvedDirectory.empty() && current == m_resolvedDirectory;
    }

    bool DocumentsFolder::prepareWrite(const std::filesystem::path& path, std::error_code& error)
    {
        if (!canWriteFile(path, error))
        {
            return false;
        }
        createDirectoryIfMissing(error);
        return !error && canWriteFile(path, error);
    }

    bool DocumentsFolder::createSubfolderInExistingDirectory(const std::wstring_view name,
        std::error_code& error)
    {
        const std::filesystem::path path = fileOf(name);
        if (path.empty())
        {
            error = std::make_error_code(std::errc::invalid_argument);
            return false;
        }
        if (!std::filesystem::create_directory(path, error))
        {
            return false;
        }
        m_loaded = false;
        return true;
    }

    std::filesystem::path DocumentsFolder::newFile(const std::wstring_view stem,
                                                   const int counter) const
    {
        std::wstring name{ stem };
        if (counter > 1)
            name.append(L" (").append(std::to_wstring(counter)).append(L")");
        name.append(m_kind.extension);
        return m_directory / name;
    }

    void DocumentsFolder::watchDirectory()
    {
        if (!m_available || (m_dirWatcher && m_dirWatcher->watching()))
        {
            return;
        }
        std::error_code errorCode;
        if (!std::filesystem::is_directory(m_directory, errorCode))
        {
            return;
        }
        if (m_dirWatcher)
        {
            m_dirWatcher->restart();
        }
        else
        {
            m_dirWatcher.emplace(m_directory);
            m_dirWatchConnection = m_dirWatcher->onChange(this, &DocumentsFolder::refresh);
        }
        // Whatever the list holds was read while nothing was watching, so it is read again.
        m_loaded = false;
    }

    void DocumentsFolder::notifyListeners() const
    {
        for (IListener* listener : m_listeners)
            listener->documentsFolderChanged();
    }

    std::wstring storageName(const std::filesystem::path& path)
    {
        const std::filesystem::path folder = withoutTrailingSeparator(path);
        return folder.has_filename() ? folder.filename().wstring() : folder.wstring();
    }
}
