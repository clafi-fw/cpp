module SeeDocs_App.Cli;

import SeeDocs_App.Articles;
import SeeDocs_App.Checks;
import SeeDocs_App.Database;
import SeeDocs_App.Project;
import SeeDocs_App.Scanner;
import SeeDocs_App.Surface;

import ClaFi.App.CommandLine;
import ClaFi.Core.TextEngine.StyleSheet;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace SeeDocs_App
{
    using namespace ClaFi;

    namespace
    {
        constexpr std::wstring_view k_scanCommand = L"scan";
        constexpr std::wstring_view k_checkCommand = L"check";
        constexpr std::wstring_view k_outOption = L"--out";
        constexpr std::wstring_view k_timeOption = L"--time";
        constexpr std::wstring_view k_totalLabel = L"total";
        constexpr std::wstring_view k_unreachedWarning =
            L"no item of the sidebar reaches this article";

        constexpr std::wstring_view k_description =
            L"Reads a project's sources and checks its documentation.\n\n"
            L"  SeeDocsCli scan [folder] [--out file] [--time]  Write the project's Surface.cfg\n"
            L"  SeeDocsCli check [folder]                       Report issues, exit 1 on errors\n\n"
            L"The folder containing Project.cfg defaults to the working directory.\n"
            L"With --out, scan also accepts a source folder of ClaFi modules.\n"
            L"For AnyCppAndDelphi projects, check covers styles and articles only.";

        constexpr CommandLine::Option k_options[]{
            { k_outOption, L"file", L"Write the scanned database to this file" },
            { k_timeOption, {}, L"Show the time spent on each scan step and on writing and reading the database" }
        };

        [[nodiscard]] double seconds(const std::chrono::steady_clock::duration duration)
        {
            return std::chrono::duration<double>{ duration }.count();
        }

        // A line per step with the seconds aligned, and their total last.
        [[nodiscard]] std::wstring formatScanTimings(const ScanSteps& steps)
        {
            std::size_t width = k_totalLabel.size();
            for (const ScanStep& step : steps)
                width = std::max(width, step.name.size());
            std::wstring text;
            std::chrono::steady_clock::duration total{};
            for (const ScanStep& step : steps)
            {
                text += std::format(L"{:<{}}  {:>8.3f} s\n", step.name, width,
                    seconds(step.duration));
                total += step.duration;
            }
            text += std::format(L"{:<{}}  {:>8.3f} s\n", k_totalLabel, width, seconds(total));
            return text;
        }

        [[nodiscard]] std::size_t publicTopLevelClassCount(const Surface& surface)
        {
            std::size_t count = 0;
            for (const Type& type : surface.types())
            {
                if (type.isPublic() && type.kind == TypeKind::Class && !isNested(type))
                    ++count;
            }
            return count;
        }

        // A folder without a project file is a source folder for a ClaFi module scan.
        [[nodiscard]] Project loadProjectOrUseSourceFolder(const std::filesystem::path& folder)
        {
            if (std::optional<Project> project = readProject(folder))
                return std::move(*project);
            return Project{
                .sources = { { .written = folder.wstring() } },
                .mode = ScanMode::ClaFiModules,
                .hints = { .format = HintFormat::AnyComment, .seeLinks = true }
            };
        }

        [[nodiscard]] int scan(const std::filesystem::path& folder, std::filesystem::path output,
            const bool showTimings)
        {
            const Project project = loadProjectOrUseSourceFolder(folder);
            if (output.empty() && project.folder.empty())
            {
                writeErrorToConsole(L"No project stands for " + folder.wstring()
                    + L" - name a project's folder, or the file to write with --out\n");
                return ExitCode::Misused;
            }
            if (output.empty())
                output = project.databasePath();
            ScanSteps steps;
            ScanSteps* timedSteps = showTimings ? &steps : nullptr;
            const Surface surface = scanSources(project.sourceFolders(), project.mode,
                project.hints, timedSteps);
            const Database database{ surface, timedSteps };
            try
            {
                database.saveOrThrow(output);
            }
            catch (const std::exception& error)
            {
                writeErrorToConsole(output.wstring() + L" - " + fromUtf8(error.what()) + L"\n");
                return ExitCode::Failed;
            }
            writeToConsole(std::to_wstring(publicTopLevelClassCount(surface)) + L" classes, "
                + std::to_wstring(surface.types().size()) + L" types, "
                + std::to_wstring(surface.functions().size()) + L" functions -> "
                + output.wstring() + L"\n");
            if (showTimings)
            {
                const Surface shown = database.surface();
                writeToConsole(formatScanTimings(steps));
            }
            return ExitCode::Ok;
        }

        // Warnings from the project's styles and articles. Checks::Report covers the sources.
        struct ProjectContentWarnings
        {
            std::wstring text;
            std::size_t count{ 0 };
        };

        // Keep the first occurrence of each unknown style name in reading order.
        [[nodiscard]] std::vector<std::wstring> collectUnknownStyleNames(
            const std::function<void()>& read)
        {
            std::vector<std::wstring> names;
            const ScopedEventConnection listening{
                StyleSheet::events().connect([&names](UnknownStyleEvent& event) {
                    if (std::ranges::find(names, event.name()) == names.end())
                        names.emplace_back(event.name());
                })
            };
            read();
            return names;
        }

        // A line for the file, its path under the project's.
        void addWarning(ProjectContentWarnings& warnings, const Project& project,
            const std::filesystem::path& file, const std::wstring_view message)
        {
            warnings.text += file.lexically_relative(project.folder).generic_wstring();
            warnings.text += L": warning: ";
            warnings.text += message;
            warnings.text += L"\n";
            ++warnings.count;
        }

        // Report unknown styles and articles that the sidebar does not link to.
        [[nodiscard]] ProjectContentWarnings collectProjectContentWarnings(const Project& project)
        {
            ProjectContentWarnings warnings;
            const auto addUnknownStyleWarnings = [&warnings, &project](
                const std::filesystem::path& file, const std::vector<std::wstring>& names) {
                for (const std::wstring& name : names)
                    addWarning(warnings, project, file, L"no style named \"" + name + L"\"");
            };
            StyleSheet styles{ &StyleSheet::application() };
            addUnknownStyleWarnings(project.stylesPath(),
                collectUnknownStyleNames([&project, &styles]() {
                    readStyles(project, styles);
                }));
            const std::vector<std::filesystem::path> unreached = Articles::unreached(project);
            for (const std::filesystem::path& article : Articles::files(project))
            {
                addUnknownStyleWarnings(article, collectUnknownStyleNames([&article, &styles]() {
                    static_cast<void>(Articles::read(article, styles));
                }));
                if (std::ranges::find(unreached, article) != unreached.end())
                    addWarning(warnings, project, article, k_unreachedWarning);
            }
            return warnings;
        }

        // **A project reading any C++ has its styles and articles checked alone**: what the checks
        // ask of the sources is the routine's. The footnotes the references reach are a project's,
        // so a folder that is none is refused.
        [[nodiscard]] int check(const std::filesystem::path& folder)
        {
            const Project project = loadProjectOrUseSourceFolder(folder);
            if (project.folder.empty())
            {
                writeErrorToConsole(L"No project stands for " + folder.wstring() + L"\n");
                return ExitCode::Misused;
            }
            const ProjectContentWarnings contentWarnings = collectProjectContentWarnings(project);
            if (project.mode == ScanMode::AnyCppAndDelphi)
            {
                writeToConsole(contentWarnings.text);
                writeToConsole(project.name + L" reads any C++ and Delphi, so its sources are not checked; "
                    + std::to_wstring(contentWarnings.count) + L" warnings\n");
                return ExitCode::Ok;
            }
            const Surface surface = scanSources(project.sourceFolders(), ScanMode::ClaFiModules,
                project.hints);
            const Checks::Report report = Checks::checkSurface(surface, project.footnotesFolder());
            writeToConsole(Checks::formatReport(report, surface));
            writeToConsole(contentWarnings.text);
            writeToConsole(L"\n" + std::to_wstring(publicTopLevelClassCount(surface))
                + L" classes, " + std::to_wstring(report.errorCount()) + L" errors, "
                + std::to_wstring(report.warningCount() + contentWarnings.count) + L" warnings\n");
            return report.errorCount() == 0 ? ExitCode::Ok : ExitCode::Failed;
        }
    }

    int run(Arguments arguments)
    {
        const CommandLine commandLine{ std::move(arguments), L"SeeDocsCli", CLAFI_APP_VERSION,
            k_description, k_options };
        if (const std::optional<int> answer = handleStandardOptionsAndErrors(commandLine))
            return *answer;

        const std::vector<std::wstring_view> positionalArguments =
            commandLine.positionalArguments();
        const std::optional<std::wstring_view> output = commandLine.optionValue(k_outOption);
        const bool showTimings = commandLine.hasOption(k_timeOption);
        if (positionalArguments.empty() || positionalArguments.size() > 2
            || (positionalArguments.front() != k_scanCommand
                && positionalArguments.front() != k_checkCommand)
            || (positionalArguments.front() == k_checkCommand && (output || showTimings))
            || (output && output->empty()))
        {
            return reportCommandLineMisuse(commandLine);
        }

        const std::filesystem::path folder =
            positionalArguments.size() == 2 ? positionalArguments[1] : L".";
        std::error_code error;
        const std::filesystem::path project = normalizedFolder(folder, error);
        if (error || !std::filesystem::is_directory(project, error))
        {
            writeErrorToConsole(L"No such folder: " + folder.wstring() + L"\n");
            return ExitCode::Misused;
        }
        if (positionalArguments.front() == k_checkCommand)
            return check(project);

        // A bare output name needs a parent folder for the database writer.
        std::filesystem::path file;
        if (output)
        {
            file = std::filesystem::absolute(*output, error);
            if (error)
            {
                writeErrorToConsole(std::wstring{ *output } + L" - " + errorDescription(error) + L"\n");
                return ExitCode::Misused;
            }
        }
        return scan(project, file, showTimings);
    }
}
