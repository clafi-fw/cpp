export module ClaFi.App.CommandLine;

import ClaFi.StdLib;

namespace ClaFi
{
    export [[nodiscard]] std::vector<std::wstring> programArguments(int count,
        const char* const* arguments);
    export [[nodiscard]] std::vector<std::wstring> programArguments(int count,
        const wchar_t* const* arguments);

    // What the application accepts from the command line, and what this run asked for.
    export class CommandLine
    {
    public:
        // One option the application declares.
        struct Option
        {
            std::wstring_view name; // --scene
            std::wstring_view valueName; // <name>, empty for a flag
            std::wstring_view help;
        };
    public:
        CommandLine(std::vector<std::wstring> arguments, std::wstring_view programName,
            std::wstring_view version, std::wstring_view description,
            std::span<const Option> options);
        ~CommandLine() = default;
        CommandLine(const CommandLine&) = default;
        CommandLine& operator=(const CommandLine&) = default;
        CommandLine(CommandLine&&) noexcept = default;
        CommandLine& operator=(CommandLine&&) noexcept = default;
    public:
        [[nodiscard]] bool helpRequested() const { return m_helpRequested; }
        [[nodiscard]] bool versionRequested() const { return m_versionRequested; }
        [[nodiscard]] const std::optional<std::wstring>& parseError() const { return m_parseError; }
        [[nodiscard]] bool hasOption(std::wstring_view option) const;
        [[nodiscard]] std::optional<std::wstring_view> optionValue(std::wstring_view option) const;
        [[nodiscard]] std::vector<std::wstring_view> positionalArguments() const;
        // How the arguments are written, for --help and for one that cannot be read.
        [[nodiscard]] std::wstring usage() const;
        [[nodiscard]] std::wstring versionLine() const;
    private:
        // Each entry corresponds to the option at the same index in m_options.
        struct ParsedOption
        {
            bool present{ false };
            std::optional<std::wstring> value{};
        };
    private:
        [[nodiscard]] std::optional<std::size_t> optionIndex(std::wstring_view name) const;
        [[nodiscard]] std::wstring optionLabel(const Option&) const;
    private:
        std::vector<std::wstring> m_arguments;
        std::span<const Option> m_options;
        std::wstring m_programName;
        std::wstring m_version;
        std::wstring m_description;
        std::vector<ParsedOption> m_parsedOptions;
        std::vector<std::size_t> m_positionalArgumentIndices;
        bool m_helpRequested{ false };
        bool m_versionRequested{ false };
        std::optional<std::wstring> m_parseError{};
    };

    // The exit codes a console process answers with.
    export namespace ExitCode
    {
        constexpr int Ok = 0;
        constexpr int Failed = 1;
        constexpr int Misused = 2;
    }

    // Writes the text as UTF-8 to the process's standard output.
    export void writeToConsole(std::wstring_view text);
    // Writes the text as UTF-8 to the process's standard error.
    export void writeErrorToConsole(std::wstring_view text);
    export [[nodiscard]] int reportCommandLineMisuse(const CommandLine&, std::wstring_view error = {});
    // Returns an exit code for help, version or a parse error, or nullopt to continue.
    export [[nodiscard]] std::optional<int> handleStandardOptionsAndErrors(const CommandLine&);
}
