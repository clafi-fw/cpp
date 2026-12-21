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
    export using WriteFileCallback = std::function<bool(const std::filesystem::path&)>;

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
        void queueWrite(std::filesystem::path file, WriteFileCallback);
        void waitUntilIdle();   // Waits for both queued and active writes.
        // Replaces a file before returning. A concurrent save reports that the file is busy.
        [[nodiscard]] static std::wstring writeNow(const std::filesystem::path&,
            const WriteFileCallback&);
    private:
        struct WriteJob
        {
            std::filesystem::path file;
            WriteFileCallback writeContent;
        };
        using WriteQueue = std::deque<WriteJob>;
        using Failures = std::vector<WriteFailure>;
    private:
        void processWriteQueue();
        [[nodiscard]] static std::wstring writeAndReplaceFile(const std::filesystem::path& file,
            const std::filesystem::path& temporary, const WriteFileCallback&);
        void reportWriteFailures();   // Raises a WriteFailedEvent for each failure on the UI thread.
    private:
        static constexpr std::wstring_view k_writingSuffix = L".writing";
        std::mutex m_mutex{};
        std::condition_variable m_writeStateChanged{};   // write queued, finished or stop requested
        WriteQueue m_writeQueue{};
        bool m_writeInProgress{ false };
        bool m_stopRequested{ false };
        Failures m_pendingFailures{};
        UiTimer m_failureReportTimer{};
        std::thread m_writerThread{};   // starts after the queue and timer are initialized
    };
}
