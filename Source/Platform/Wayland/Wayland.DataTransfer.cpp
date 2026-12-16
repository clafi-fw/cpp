module;
#include "Wayland.Headers.h"
#include <cerrno>
#include <csignal>
#include <fcntl.h>
module ClaFi.Platform.Wayland.DataTransfer;

import ClaFi.Platform.Wayland.Display;

import ClaFi.Core.Transfer.Formats;
import ClaFi.Core.System.Url;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::PlatformImplementation::Wayland
{
    namespace
    {
        // How long a pipe may stall before the transfer is abandoned. A paste is served on the
        // event loop, so this is the longest the application can be unresponsive for one.
        constexpr int k_pipeTimeoutMs = 1000;

        // **A reader that closes early must not kill the process.** Writing into a pipe nobody is
        // reading raises SIGPIPE, whose default action is termination, and a paste the user
        // abandoned does exactly that. The disposition belongs to the process, so it is set once.
        void ignoreBrokenPipe()
        {
            [[maybe_unused]] static const bool s_ignored
                = std::signal(SIGPIPE, SIG_IGN) != SIG_ERR;
        }

        [[nodiscard]] bool makePipe(int& readEnd, int& writeEnd)
        {
            int ends[2] = { -1, -1 };
            if (::pipe(ends) != 0)
                return false;

            // **Not inherited by a child process.** A process started while a transfer is open
            // would hold the write end, and the reader would wait for an end of data that never
            // comes.
            ::fcntl(ends[0], F_SETFD, FD_CLOEXEC);
            ::fcntl(ends[1], F_SETFD, FD_CLOEXEC);
            readEnd = ends[0];
            writeEnd = ends[1];
            return true;
        }

        [[nodiscard]] std::string readAll(const int fd, std::error_code& error)
        {
            std::string bytes{};
            char buffer[4096]{};
            while (true)
            {
                pollfd waiting{};
                waiting.fd = fd;
                waiting.events = POLLIN;
                const int ready = ::poll(&waiting, 1, k_pipeTimeoutMs);
                if (ready < 0 && errno == EINTR)
                    continue;
                if (ready <= 0)
                {
                    error = ready == 0 ? std::make_error_code(std::errc::timed_out)
                        : std::error_code{ errno, std::generic_category() };
                    return {};
                }

                const ssize_t count = ::read(fd, buffer, sizeof(buffer));
                if (count < 0)
                {
                    if (errno == EINTR)
                        continue;
                    error = { errno, std::generic_category() };
                    return {};
                }
                if (count == 0)
                    break;

                bytes.append(buffer, static_cast<std::size_t>(count));
            }

            return bytes;
        }
    }

    [[nodiscard]] std::string fileUris(const Transfer::FileSelection& files, const bool gnome)
    {
        std::string bytes;
        if (gnome)
        {
            bytes = files.cut ? "cut" : "copy";
        }
        for (const std::filesystem::path& path : files.paths)
        {
            if (gnome)
            {
                bytes += '\n';
            }
            bytes += toUtf8(Url::Build(L"file", path.wstring(), {}, {}, L"").str());
            if (!gnome)
            {
                bytes += "\r\n";
            }
        }
        return bytes;
    }

    [[nodiscard]] std::optional<Transfer::FileSelection> readFileUris(std::string_view bytes, const bool gnome, const bool cut)
    {
        Transfer::FileSelection files{ .cut = cut };
        bool header = gnome;
        while (!bytes.empty())
        {
            const std::size_t end = bytes.find('\n');
            std::string_view line = bytes.substr(0, end);
            bytes.remove_prefix(end == bytes.npos ? bytes.size() : end + 1);
            if (line.ends_with('\r'))
            {
                line.remove_suffix(1);
            }
            if (header)
            {
                if (line != "cut" && line != "copy")
                {
                    return {};
                }
                files.cut = line == "cut";
                header = false;
                continue;
            }
            if (line.empty() || line.front() == '#')
            {
                continue;
            }
            const std::optional<Url> url = Url::Parse(fromUtf8(line));
            if (!url || url->scheme() != L"file" || !url->path().starts_with(L'/')
                || (url->authority() && !url->authority()->empty() && *url->authority() != L"localhost")
                || url->path().find(L'\0') != std::wstring::npos || !url->query().empty()
                || !url->fragment().empty())
            {
                return {};
            }
            std::filesystem::path path{ toUtf8(url->path()) };
            if (!path.has_filename())
            {
                path = path.parent_path();
            }
            files.paths.push_back(std::move(path));
        }
        if (files.paths.empty())
        {
            return {};
        }
        return files;
    }

    std::string readOffer(DisplayManager& display, const SelectionOffer& offer, const char* mimeName,
        std::error_code& error)
    {
        int readEnd = -1;
        int writeEnd = -1;
        if (!makePipe(readEnd, writeEnd))
        {
            error = { errno, std::generic_category() };
            return {};
        }

        display.receiveSelection(offer, mimeName, writeEnd);
        // **The request reaches the compositor before the read.** Requests are buffered
        // client-side, and a read waiting on a pipe whose other end was never asked for waits
        // out the timeout and comes back empty.
        if (::wl_display_flush(display.display()) < 0 && errno != EAGAIN)
            error = { errno, std::generic_category() };
        ::close(writeEnd);

        const std::string bytes = error ? std::string{} : readAll(readEnd, error);
        ::close(readEnd);

        // **No envelope.** A compositor hands over a stream that ends when the writer closes
        // it, so the payload's length is the read's own answer and nothing is written in front
        // of it - see the Windows twin, which cannot do that.
        return bytes;
    }

    void writeAll(const int fd, const std::string_view bytes)
    {
        ignoreBrokenPipe();
        std::size_t written = 0;
        while (written < bytes.size())
        {
            pollfd waiting{};
            waiting.fd = fd;
            waiting.events = POLLOUT;
            if (::poll(&waiting, 1, k_pipeTimeoutMs) <= 0)
                return;

            const ssize_t count = ::write(fd, bytes.data() + written, bytes.size() - written);
            if (count <= 0)
                return;

            written += static_cast<std::size_t>(count);
        }
    }
}
