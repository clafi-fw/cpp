module;
#include "../Y-Core/System/EventBindings.h"
export module SeeDocs_App.Ui.FileWriter;

import ClaFi.Core.System.Events;
import ClaFi.Core.System.Timer;

import ClaFi.StdLib;

namespace SeeDocs_App::Ui
{
    using namespace ::ClaFi;

    export struct WriteFailure
    {
        std::filesystem::path file;
        std::wstring reason;
    };

    export class WriteFailedEvent : public ::ClaFi::Event
    {
    public:
        explicit WriteFailedEvent(WriteFailure);
    public:
        const WriteFailure failure;
    };

    // Writes the content to the supplied path and returns false on failure.
    export using FileContent = std::function<bool(const std::filesystem::path&)>;

    // Processes queued writes in order on a worker thread. See README#saving
    export class FileWriter : public EventComponent
    {
    public:
        FileWriter();
        FileWriter(const FileWriter&) = delete;
        FileWriter& operator=(const FileWriter&) = delete;
        ~FileWriter();   // Waits for queued writes to finish.
    public:
        // Reports a failed write on the UI thread.
        DECLARE_EVENT(WriteFailedEvent, OnWriteFailed, onWriteFailed)
    public:
        // Replaces any queued write to the same file. A write already in progress finishes first.
        void queueWrite(std::filesystem::path file, FileContent);
        void waitUntilIdle();   // Waits for both queued and active writes.
        // Replaces a file before returning. A concurrent save reports that the file is busy.
        [[nodiscard]] static std::wstring writeNow(const std::filesystem::path&, const FileContent&);
    private:
        struct Job
        {
            std::filesystem::path file;
            FileContent content;
        };
        using Jobs = std::deque<Job>;
        using Failures = std::vector<WriteFailure>;
    private:
        void run();
        [[nodiscard]] static std::wstring replaceFrom(const std::filesystem::path& file,
            const std::filesystem::path& temporary, const FileContent&);
        void reportWriteFailures();   // Raises a WriteFailedEvent for each failure on the UI thread.
    private:
        static constexpr std::wstring_view k_writingSuffix = L".writing";
        std::mutex m_mutex{};
        std::condition_variable m_changed{};   // a write asked for or done, or the end
        Jobs m_jobs{};
        bool m_writeInProgress{ false };
        bool m_stopRequested{ false };
        Failures m_pendingFailures{};
        UiTimer m_failureTimer{};
        std::thread m_thread{};   // started once every member it reaches stands
    };
}
