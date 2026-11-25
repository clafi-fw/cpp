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
        m_failedTimer.onTick([this](TimerEvent&) {
            deliver();
        });
        m_thread = std::thread{ &FileWriter::run, this };
    }

    FileWriter::~FileWriter()
    {
        {
            std::lock_guard<std::mutex> lock{ m_mutex };
            m_ending = true;
        }
        m_changed.notify_all();
        m_thread.join();
    }

    void FileWriter::write(std::filesystem::path file, FileContent content)
    {
        {
            std::lock_guard<std::mutex> lock{ m_mutex };
            std::erase_if(m_jobs, [&file](const Job& job) {
                return job.file == file;
            });
            m_jobs.push_back({ .file = std::move(file), .content = std::move(content) });
        }
        m_changed.notify_all();
    }

    void FileWriter::waitIdle()
    {
        std::unique_lock<std::mutex> lock{ m_mutex };
        m_changed.wait(lock, [this]() {
            return m_jobs.empty() && !m_writing;
        });
    }

    std::wstring FileWriter::writeNow(const std::filesystem::path& file, const FileContent& content)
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
            return L"Could not create the save folder. " + errorDescription(error);
        }
        const std::wstring reason = replaceFrom(file, staging / L"content", content);
        std::filesystem::remove(staging, error);
        return reason;
    }

    // **The end lets the thread go only once the writes asked for are done.** A write's content
    // is let go before the lock is taken again, since letting go of a document takes a while.
    void FileWriter::run()
    {
        while (true)
        {
            std::unique_lock<std::mutex> lock{ m_mutex };
            m_changed.wait(lock, [this]() {
                return !m_jobs.empty() || m_ending;
            });
            if (m_jobs.empty())
                return;
            Job job = std::move(m_jobs.front());
            m_jobs.pop_front();
            m_writing = true;
            lock.unlock();
            std::filesystem::path temporary = job.file;
            temporary += k_writingSuffix;
            std::wstring reason = replaceFrom(job.file, temporary, job.content);
            const bool failed = !reason.empty();
            job.content = nullptr;
            lock.lock();
            m_writing = false;
            if (failed)
                m_failed.push_back({ std::move(job.file), std::move(reason) });
            lock.unlock();
            m_changed.notify_all();
            if (failed)
                m_failedTimer.start(MilliSeconds{ 0u });
        }
    }

    // **Written beside the file and renamed over it**, so that a write cut short leaves the file
    // as it was.
    std::wstring FileWriter::replaceFrom(const std::filesystem::path& file,
        const std::filesystem::path& temporary, const FileContent& content)
    {
        std::wstring reason;
        std::wstring_view operation = L"Could not write the temporary file. ";
        try
        {
            if (content(temporary))
            {
                operation = L"Could not replace the saved file. ";
                std::filesystem::rename(temporary, file);
                return {};
            }
            reason = L"Could not write the temporary file.";
        }
        catch (const std::system_error& error)
        {
            reason = std::wstring{ operation } + errorDescription(error.code());
        }
        catch (const std::exception& error)
        {
            reason = std::wstring{ operation } + fromUtf8(error.what());
        }
        catch (...)
        {
            reason = operation;
        }
        std::error_code cleanup;
        if (std::filesystem::is_regular_file(std::filesystem::symlink_status(temporary, cleanup)))
            std::filesystem::remove(temporary, cleanup);
        return reason;
    }

    void FileWriter::deliver()
    {
        Failures failed;
        {
            std::lock_guard<std::mutex> lock{ m_mutex };
            failed.swap(m_failed);
        }
        for (WriteFailure& failure : failed)
        {
            WriteFailedEvent event{ std::move(failure) };
            emitEvent(event);
        }
    }
}
