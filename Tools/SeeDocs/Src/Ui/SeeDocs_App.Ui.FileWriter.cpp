module SeeDocs_App.Ui.FileWriter;

import ClaFi.Core.System.Events;
import ClaFi.Core.System.Timer;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace SeeDocs_App::Ui
{
    // WriteFailedEvent

    WriteFailedEvent::WriteFailedEvent(WriteFailure failed)
        :
        ::ClaFi::Event{},
        failure{ std::move(failed) }
    {
    }

    // FileWriter

    FileWriter::FileWriter()
    {
        m_failureReportTimer.onTick(this, &FileWriter::reportWriteFailures);
        m_writerThread = std::thread{ &FileWriter::processWriteQueue, this };
    }

    FileWriter::~FileWriter()
    {
        {
            std::lock_guard<std::mutex> lock{ m_mutex };
            m_stopRequested = true;
        }
        m_writeStateChanged.notify_all();
        m_writerThread.join();
    }

    void FileWriter::queueWrite(std::filesystem::path file, WriteFileCallback writeContent)
    {
        {
            std::lock_guard<std::mutex> lock{ m_mutex };
            std::erase_if(m_writeQueue, [&file](const WriteJob& job) {
                return job.file == file;
            });
            m_writeQueue.push_back({
                .file = std::move(file), .writeContent = std::move(writeContent) });
        }
        m_writeStateChanged.notify_all();
    }

    void FileWriter::waitUntilIdle()
    {
        std::unique_lock<std::mutex> lock{ m_mutex };
        m_writeStateChanged.wait(lock, [this]() {
            return m_writeQueue.empty() && !m_writeInProgress;
        });
    }

    std::wstring FileWriter::writeNow(const std::filesystem::path& file,
        const WriteFileCallback& writeContent)
    {
        std::filesystem::path staging = file;
        staging += L".saving";
        std::error_code error;
        if (!file.parent_path().empty())
        {
            std::filesystem::create_directories(file.parent_path(), error);
        }
        if (!error && !std::filesystem::create_directory(staging, error) && !error)
        {
            return L"The save folder already exists. Another save may be in progress.";
        }
        if (error)
        {
            return operationError(L"Could not create the save folder.", error);
        }
        const std::wstring reason = writeAndReplaceFile(file, staging / L"content", writeContent);
        std::filesystem::remove(staging, error);
        return reason;
    }

    // Finish pending writes before stopping. Release the document outside the lock because
    // destroying it can take time.
    void FileWriter::processWriteQueue()
    {
        while (true)
        {
            std::unique_lock<std::mutex> lock{ m_mutex };
            m_writeStateChanged.wait(lock, [this]() {
                return !m_writeQueue.empty() || m_stopRequested;
            });
            if (m_writeQueue.empty())
                return;
            WriteJob job = std::move(m_writeQueue.front());
            m_writeQueue.pop_front();
            m_writeInProgress = true;
            lock.unlock();
            std::filesystem::path temporary = job.file;
            temporary += k_writingSuffix;
            std::wstring reason = writeAndReplaceFile(job.file, temporary, job.writeContent);
            const bool failed = !reason.empty();
            job.writeContent = nullptr;
            lock.lock();
            m_writeInProgress = false;
            if (failed)
                m_pendingFailures.push_back({ std::move(job.file), std::move(reason) });
            lock.unlock();
            m_writeStateChanged.notify_all();
            if (failed)
                m_failureReportTimer.post();
        }
    }

    // **Written beside the file and renamed over it**, so that a write cut short leaves the file
    // as it was.
    std::wstring FileWriter::writeAndReplaceFile(const std::filesystem::path& file,
        const std::filesystem::path& temporary, const WriteFileCallback& writeContent)
    {
        std::wstring reason;
        std::wstring_view operation = L"Could not write the temporary file.";
        try
        {
            const bool saved = replaceFile(file, temporary, [&](const auto& output) {
                if (!writeContent(output))
                    return false;
                operation = L"Could not replace the saved file.";
                return true;
            });
            if (saved)
                return {};
            reason = L"Could not write the temporary file.";
        }
        catch (const std::system_error& error)
        {
            reason = operationError(operation, error.code());
        }
        catch (const std::exception& error)
        {
            reason = std::wstring{ operation } + fromUtf8(error.what());
        }
        catch (...)
        {
            reason = operation;
        }
        return reason;
    }

    void FileWriter::reportWriteFailures()
    {
        Failures failed;
        {
            std::lock_guard<std::mutex> lock{ m_mutex };
            failed.swap(m_pendingFailures);
        }
        for (WriteFailure& failure : failed)
        {
            emitEvent<WriteFailedEvent>(std::move(failure));
        }
    }
}
