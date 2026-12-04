module;
#include <cstdio>
#ifdef _WIN32
#include <share.h>
#else
#include <sys/file.h>
#include <unistd.h>
#endif

module ClaFi.Core.Context.UpdateCheck;

import ClaFi.Dom.Formats.ClaFi;
import ClaFi.Core.DomEngine_Document;
import ClaFi.Core.Dom_StdSerializers;
import ClaFi.Core.DomEngine;
import ClaFi.Core.DomEngine_Dt;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.WebFetch;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi
{
    namespace
    {
        // A version as major.minor.patch, compared part by part.
        struct Version
        {
            std::uint32_t major{};
            std::uint32_t minor{};
            std::uint32_t patch{};
            [[nodiscard]] auto operator<=>(const Version&) const = default;
        };

        // The three numbers of a major.minor.patch spelling, or none for any other spelling.
        [[nodiscard]] std::optional<Version> parseVersion(std::wstring_view spelling);
        // The versions every tag in a matching-refs answer carries after the prefix.
        [[nodiscard]] std::optional<std::vector<std::wstring>> taggedVersions(
            std::string_view answer, std::wstring_view tagPrefix);
        // A moment as the config keeps it - UTC to the second, as 2026-10-04T09:20:34Z.
        [[nodiscard]] std::wstring utcSpelling(std::chrono::sys_seconds moment);
        // The moment a spelling names, or none for anything utcSpelling would not have written.
        [[nodiscard]] UpdateCheck::AnswerTime parseUtcSpelling(std::wstring_view spelling);

        // The two values an answer is kept in.
        using RecordNode = Dom::Value<std::wstring>;
        // The value Check automatically writes, in the same section.
        using AutomaticNode = Dom::Value<bool>;

        // The names of the values in that section.
        namespace RecordNodes
        {
            constexpr std::wstring_view AnsweredAt = L"AnsweredAt";
            constexpr std::wstring_view NewestVersion = L"NewestVersion";
            constexpr std::wstring_view Automatic = L"Automatic";
            constexpr std::wstring_view AttemptedAt = L"AttemptedAt";
        }

        // The least time from the last answer to the question startIfDue asks.
        constexpr std::chrono::hours k_automaticInterval{ 24 };

        // Where GitHub answers questions about a repository, and where it shows one.
        constexpr std::wstring_view k_apiAddress{ L"https://api.github.com/repos/" };
        constexpr std::wstring_view k_siteAddress{ L"https://github.com/" };
        constexpr int k_statusOk{ 200 };

        struct UpdateHistory
        {
            Dom::Section record{};
            RecordNode& attemptedAt{ record.addValue(RecordNodes::AttemptedAt, std::wstring{}) };
            RecordNode& answeredAt{ record.addValue(RecordNodes::AnsweredAt, std::wstring{}) };
            RecordNode& newestVersion{ record.addValue(RecordNodes::NewestVersion, std::wstring{}) };

            [[nodiscard]] bool read(const std::filesystem::path& path);
            [[nodiscard]] bool write(const std::filesystem::path& path) const;
        };

        using FileLock = std::unique_ptr<std::FILE, decltype(&std::fclose)>;
        [[nodiscard]] FileLock lockHistory(const std::filesystem::path& path);
    }

    // UpdateCheckEvent

    UpdateCheckEvent::UpdateCheckEvent(UpdateCheck& sender)
        :
        EventOf<UpdateCheck>{ sender }
    {
    }

    // UpdateCheck

    UpdateCheck::UpdateCheck(const UpdateSource& source, const std::wstring_view version)
        :
        m_source{ source },
        m_version{ version }
    {
    }

    // **The newest version is kept whether or not it was newer**, as its tag spells it, and empty
    // where no tag was published. Empty values are no answer at all.
    Dom::Dt::Section UpdateCheck::createConfigSchema()
    {
        return {
            Dom::Dt::Value{ RecordNodes::AnsweredAt, std::wstring{} },
            Dom::Dt::Value{ RecordNodes::NewestVersion, std::wstring{} },
            Dom::Dt::Value{ RecordNodes::Automatic, false }
        };
    }

    bool UpdateCheck::available() const
    {
        return !m_source.repository.empty() && parseVersion(m_version).has_value();
    }

    std::wstring UpdateCheck::releaseAddress() const
    {
        if (m_newerVersion.empty())
            return {};
        std::wstring address{ k_siteAddress };
        address += m_source.repository;
        address += L"/releases/tag/";
        address += m_source.tagPrefix;
        address += m_newerVersion;
        return address;
    }

    bool UpdateCheck::automatic() const
    {
        if (!m_record)
            return false;
        return (*m_record / RecordNodes::Automatic).as<AutomaticNode>().get();
    }

    void UpdateCheck::setAutomatic(const bool enabled)
    {
        if (!m_record)
            return;
        (*m_record / RecordNodes::Automatic).as<AutomaticNode>().set(enabled);
    }

    // **The section's own change is what a stored answer arrives on.** The config is read after the
    // context is built, inside one transaction, so the section is told once with both values in.
    void UpdateCheck::keepIn(Dom::Section& record, const std::filesystem::path& historyPath)
    {
        m_record = &record;
        m_historyPath = historyPath;
        m_recordConnection = ScopedEventConnection{ record.connectEvent(
            [this](Dom::NestedChangeEvent&) {
                takeRecord();
            }) };
        takeRecord();
        UpdateHistory history;
        if (!m_historyPath.empty() && history.read(m_historyPath))
        {
            const AnswerTime answeredAt = parseUtcSpelling(history.answeredAt.get());
            if (answeredAt && answeredAt > m_answeredAt)
                takeAnswer(*answeredAt, history.newestVersion.get());
        }
    }

    // **Not from inside an UpdateCheckEvent handler**: the fetch replaced here may be the one whose
    // done event raised it.
    void UpdateCheck::start()
    {
        if (!available() || m_state == UpdateState::Checking)
            return;
        m_failure.clear();
        m_fetch = std::make_unique<WebFetch>(tagsAddress());
        m_fetch->onDone([this](WebFetchEvent& event) {
            finish(event.sender());
        });
        setState(UpdateState::Checking);
    }

    void UpdateCheck::startIfDue()
    {
        if (!automatic() || !available() || m_state == UpdateState::Checking)
            return;
        const auto now = std::chrono::system_clock::now();
        const auto recent = [now](const AnswerTime time) {
            return time && *time > now - k_automaticInterval;
        };
        if (recent(m_answeredAt) || recent(m_attemptedAt))
            return;
        const std::chrono::sys_seconds attemptedAt = std::chrono::ceil<std::chrono::seconds>(now);
        if (!m_historyPath.empty())
        {
            // Reserve before the fetch. Other processes and interrupted requests share the interval.
            const FileLock lock = lockHistory(m_historyPath);
            UpdateHistory history;
            if (!lock || !history.read(m_historyPath) || recent(parseUtcSpelling(history.attemptedAt.get()))
                || recent(parseUtcSpelling(history.answeredAt.get())))
                return;
            history.attemptedAt.set(utcSpelling(attemptedAt));
            if (!history.write(m_historyPath))
                return;
        }
        m_attemptedAt = attemptedAt;
        start();
    }

    std::wstring UpdateCheck::tagsAddress() const
    {
        std::wstring address{ k_apiAddress };
        address += m_source.repository;
        address += L"/git/matching-refs/tags/";
        address += m_source.tagPrefix;
        return address;
    }

    // A failure leaves the last answer where it is, so its time still says when one arrived.
    void UpdateCheck::finish(const WebFetch& fetch)
    {
        const std::optional<std::vector<std::wstring>> versions = fetch.status() == k_statusOk
            ? taggedVersions(fetch.body(), m_source.tagPrefix)
            : std::nullopt;
        if (!versions)
        {
            m_failure = fetch.failure();
            if (m_failure.empty())
            {
                if (fetch.status() == k_statusOk)
                    m_failure = L"The server returned an invalid list of releases.";
                else if (fetch.status())
                    m_failure = std::format(L"The server returned HTTP {}.", fetch.status());
                else
                    m_failure = L"The server returned no response.";
            }
            setState(UpdateState::Failed);
            return;
        }
        std::optional<Version> newest{};
        std::wstring newestSpelling{};
        for (const std::wstring& spelling : versions.value())
        {
            const std::optional<Version> tagged = parseVersion(spelling);
            if (tagged && (!newest || tagged.value() > newest.value()))
            {
                newest = tagged;
                newestSpelling = spelling;
            }
        }
        const std::chrono::sys_seconds answeredAt =
            std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
        storeAnswer(answeredAt, newestSpelling);
        takeAnswer(answeredAt, newestSpelling);
    }

    // **One change for the two values.** The section's handler reads both, and a new time beside
    // the previous answer's version would be an answer nobody gave.
    void UpdateCheck::storeAnswer(const std::chrono::sys_seconds answeredAt,
        const std::wstring_view newestVersion)
    {
        if (!m_historyPath.empty())
        {
            const FileLock lock = lockHistory(m_historyPath);
            UpdateHistory history;
            if (lock && history.read(m_historyPath) && parseUtcSpelling(history.answeredAt.get()) <= answeredAt)
            {
                history.answeredAt.set(utcSpelling(answeredAt));
                history.newestVersion.set(std::wstring{ newestVersion });
                (void)history.write(m_historyPath);
            }
        }
        if (!m_record)
            return;
        const Dom::Transaction transaction = m_record->startTransaction();
        RecordNode& answeredAtNode = (*m_record / RecordNodes::AnsweredAt).as<RecordNode>();
        RecordNode& newestVersionNode = (*m_record / RecordNodes::NewestVersion).as<RecordNode>();
        answeredAtNode.set(utcSpelling(answeredAt));
        newestVersionNode.set(std::wstring{ newestVersion });
    }

    void UpdateCheck::takeRecord()
    {
        const RecordNode& answeredAtNode = (*m_record / RecordNodes::AnsweredAt).as<RecordNode>();
        const RecordNode& newestVersionNode =
            (*m_record / RecordNodes::NewestVersion).as<RecordNode>();
        const AnswerTime moment = parseUtcSpelling(answeredAtNode.get());
        if (!moment || moment <= m_answeredAt)
            return;
        takeAnswer(moment.value(), newestVersionNode.get());
    }

    // **A running version ahead of every tag is the latest** - one bumped and not yet released. An
    // answer kept by an earlier run is compared against the version running now, so an update
    // installed since then reads as the latest.
    void UpdateCheck::takeAnswer(const std::chrono::sys_seconds answeredAt,
        const std::wstring_view newestVersion)
    {
        const std::optional<Version> newest = parseVersion(newestVersion);
        const bool newer = newest && newest.value() > parseVersion(m_version).value_or(Version{});
        const UpdateState state = newer ? UpdateState::Newer : UpdateState::Latest;
        std::wstring newerVersion = newer ? std::wstring{ newestVersion } : std::wstring{};
        if (state == m_state && newerVersion == m_newerVersion && answeredAt == m_answeredAt)
            return;
        m_answeredAt = answeredAt;
        m_newerVersion = std::move(newerVersion);
        setState(state);
    }

    void UpdateCheck::setState(const UpdateState state)
    {
        m_state = state;
        emitEvent<UpdateCheckEvent>(*this);
    }

    // parseVersion, taggedVersions, utcSpelling, parseUtcSpelling

    namespace
    {
        FileLock lockHistory(const std::filesystem::path& path)
        {
            std::filesystem::path lockPath = path;
            lockPath += ".lock";
#ifdef _WIN32
            return FileLock{ ::_wfsopen(lockPath.c_str(), L"ab", _SH_DENYRW), &std::fclose };
#else
            FileLock file = { std::fopen(lockPath.c_str(), "ab"), &std::fclose };
            if (file && ::flock(::fileno(file.get()), LOCK_EX | LOCK_NB) != 0)
                file.reset();
            return file;
#endif
        }

        bool UpdateHistory::read(const std::filesystem::path& path)
        {
            std::error_code error;
            return Dom::FileFormat::ClaFi{}.loadSectionFromFile(record, path, error)
                || error == std::errc::no_such_file_or_directory;
        }

        bool UpdateHistory::write(const std::filesystem::path& path) const
        {
            std::filesystem::path temporary = path;
            temporary += ".tmp";
            try
            {
                Dom::FileFormat::ClaFi{}.saveSectionToFileOrThrow(record, temporary);
                std::filesystem::rename(temporary, path);
                return true;
            }
            catch (const std::system_error&)
            {
                std::error_code ignored;
                std::filesystem::remove(temporary, ignored);
                return false;
            }
        }

        std::optional<Version> parseVersion(const std::wstring_view spelling)
        {
            std::array<std::uint32_t, 3> parts{};
            std::size_t part = 0;
            bool digitSeen = false;
            for (const wchar_t chr : spelling)
            {
                if (chr == L'.')
                {
                    if (!digitSeen || part + 1 == parts.size())
                        return std::nullopt;
                    ++part;
                    digitSeen = false;
                }
                else if (chr >= L'0' && chr <= L'9')
                {
                    const std::uint32_t digit = static_cast<std::uint32_t>(chr - L'0');
                    if (parts[part] > (std::numeric_limits<std::uint32_t>::max() - digit) / 10u)
                        return std::nullopt;
                    parts[part] = parts[part] * 10u + digit;
                    digitSeen = true;
                }
                else
                {
                    return std::nullopt;
                }
            }
            if (!digitSeen || part + 1 != parts.size())
                return std::nullopt;
            return Version{ parts[0], parts[1], parts[2] };
        }

        // **The answer is a JSON array of refs**, and a ref name is the only string in it that
        // starts with refs/tags/ - every address in it starts with its scheme - so a quote followed
        // by that and the prefix opens one. Anything that is not an array is no answer at all.
        std::optional<std::vector<std::wstring>> taggedVersions(const std::string_view answer,
            const std::wstring_view tagPrefix)
        {
            const std::size_t first = answer.find_first_not_of(" \t\r\n");
            if (first == std::string_view::npos || answer[first] != '[')
                return std::nullopt;
            const std::string opening = std::string{ "\"refs/tags/" } + toUtf8(tagPrefix);
            std::vector<std::wstring> versions{};
            std::size_t pos = answer.find(opening);
            while (pos != std::string_view::npos)
            {
                const std::size_t start = pos + opening.size();
                const std::size_t end = answer.find('"', start);
                if (end == std::string_view::npos)
                    break;
                versions.push_back(fromUtf8(answer.substr(start, end - start)));
                pos = answer.find(opening, end);
            }
            return versions;
        }

        std::wstring utcSpelling(const std::chrono::sys_seconds moment)
        {
            const std::chrono::sys_days day = std::chrono::floor<std::chrono::days>(moment);
            const std::chrono::year_month_day date{ day };
            const std::chrono::hh_mm_ss<std::chrono::seconds> time{ moment - day };
            return std::format(L"{:04}-{:02}-{:02}T{:02}:{:02}:{:02}Z",
                static_cast<int>(date.year()),
                static_cast<unsigned>(date.month()),
                static_cast<unsigned>(date.day()),
                time.hours().count(),
                time.minutes().count(),
                time.seconds().count());
        }

        // **The spelling is read by its shape**: the config is text the user is free to edit, and
        // anything else - a time zone, a fraction of a second, a date that does not exist - is
        // taken for no answer.
        UpdateCheck::AnswerTime parseUtcSpelling(const std::wstring_view spelling)
        {
            constexpr std::wstring_view k_shape = L"0000-00-00T00:00:00Z";
            if (spelling.size() != k_shape.size())
                return std::nullopt;
            for (std::size_t i = 0; i < k_shape.size(); ++i)
            {
                const bool digit = spelling[i] >= L'0' && spelling[i] <= L'9';
                const bool fits = k_shape[i] == L'0' ? digit : spelling[i] == k_shape[i];
                if (!fits)
                    return std::nullopt;
            }
            const auto number = [spelling](const std::size_t start, const std::size_t length) {
                unsigned value = 0;
                for (const wchar_t chr : spelling.substr(start, length))
                    value = value * 10u + static_cast<unsigned>(chr - L'0');
                return value;
            };
            const std::chrono::year_month_day date{
                std::chrono::year{ static_cast<int>(number(0, 4)) },
                std::chrono::month{ number(5, 2) },
                std::chrono::day{ number(8, 2) }
            };
            const unsigned hours = number(11, 2);
            const unsigned minutes = number(14, 2);
            const unsigned seconds = number(17, 2);
            if (!date.ok() || hours > 23u || minutes > 59u || seconds > 59u)
                return std::nullopt;
            return std::chrono::sys_days{ date }
                + std::chrono::hours{ hours }
                + std::chrono::minutes{ minutes }
                + std::chrono::seconds{ seconds };
        }
    }
}
