module;
#include "../System/EventBindings.h"

export module ClaFi.Core.Context.UpdateCheck;

import ClaFi.Core.DomEngine;
import ClaFi.Core.DomEngine_Dt;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.WebFetch;

import ClaFi.StdLib;

namespace ClaFi
{
    // Where an application's releases are published - a GitHub repository and its tags. See Context
    export struct UpdateSource
    {
        std::wstring_view repository{}; // owner/name, as the repository's address spells it
        std::wstring_view tagPrefix{}; // what a release's tag holds ahead of its version
        std::wstring_view historyFile{ L"UpdateCheck.cfg" }; // relative to the config folder
    };

    // What the update check has found out so far.
    export enum class UpdateState
    {
        Unchecked,  // nothing has been asked
        Checking,   // the question is out
        Latest,     // no published release is newer than the running one
        Newer,      // a newer release is published
        Failed      // no answer arrived, or the one that did could not be read
    };

    export class UpdateCheck;

    // The update check's state has moved. See Context
    export class UpdateCheckEvent : public EventOf<UpdateCheck>
    {
    public:
        explicit UpdateCheckEvent(UpdateCheck& sender);
    };

    // Asks where the application's releases are published whether a newer one is. See Context
    export class UpdateCheck : public EventComponent
    {
    public:
        // Time of a check or an attempt, if recorded.
        using OptionalCheckTime = std::optional<std::chrono::sys_seconds>;
    public:
        UpdateCheck(const UpdateSource&, std::wstring_view version);
        UpdateCheck(const UpdateCheck&) = delete;
        UpdateCheck& operator=(const UpdateCheck&) = delete;
    public:
        DECLARE_EVENT(UpdateCheckEvent, OnChange, onChange)
    public:
        // Defines the section used by bindConfig. See Context
        [[nodiscard]] static Dom::Dt::Section createConfigSchema();
        // Requires a repository and a running version in major.minor.patch form.
        [[nodiscard]] bool isConfigured() const;
        [[nodiscard]] const std::wstring& failureMessage() const { return m_failureMessage; }
        [[nodiscard]] UpdateState state() const { return m_state; }
        // A known newer version stays available while a later request runs or fails.
        [[nodiscard]] std::wstring_view newerVersion() const { return m_newerVersion; }
        // The release page for newerVersion, empty until a newer release is known.
        [[nodiscard]] std::wstring newerReleaseUrl() const;
        // Includes successful checks from earlier runs. A failed check leaves this time unchanged.
        [[nodiscard]] OptionalCheckTime lastSuccessfulCheckAt() const
        {
            return m_lastSuccessfulCheckAt;
        }
        // Whether startIfDue may run a check at startup. See Context
        [[nodiscard]] bool automaticChecksEnabled() const;
        // Saves the setting if a config section is bound.
        void setAutomaticChecksEnabled(bool enabled);
        // Loads the saved result and stores subsequent results in this section. See Context
        void bindConfig(Dom::Section&, const std::filesystem::path& historyPath = {});
        // Asks, unless the question is out already. See Context
        void start();
        // Starts an opted-in check at most once in 24 hours, including failed attempts. See Context
        void startIfDue();
    private:
        // Lists the repository tags that match the configured prefix.
        [[nodiscard]] std::wstring matchingTagsUrl() const;
        // Updates the check state after a request succeeds or fails.
        void handleFetchCompletion(const WebFetch&);
        // Saves the result in the history file and config section when configured.
        void saveCheckResult(std::chrono::sys_seconds answeredAt, std::wstring_view newestVersion);
        // Applies a newer result from the bound config section.
        void loadConfigResult();
        // Raises OnChange if the result changes the state, version or time.
        void applyCheckResult(std::chrono::sys_seconds answeredAt, std::wstring_view newestVersion);
        void setState(UpdateState);
    private:
        UpdateSource m_source;
        std::wstring_view m_runningVersion;
        std::wstring m_failureMessage{};
        UpdateState m_state{ UpdateState::Unchecked };
        std::wstring m_newerVersion{};
        OptionalCheckTime m_lastSuccessfulCheckAt{};
        OptionalCheckTime m_lastAutomaticAttemptAt{};
        std::filesystem::path m_historyPath{};
        std::unique_ptr<WebFetch> m_fetch{};
        // The section passed to bindConfig, or null until then.
        Dom::Section* m_configSection{ nullptr };
        ScopedEventConnection m_configChangeConnection{};
    };
}
