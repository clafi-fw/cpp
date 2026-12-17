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

        [[nodiscard]] double seconds(const std::chrono::steady_clock::duration took)
        {
            return std::chrono::duration<double>{ took }.count();
        }

        // A line per step with the seconds aligned, and their total last.
        [[nodiscard]] std::wstring stepsText(const ScanSteps& steps)
        {
            std::size_t width = k_totalLabel.size();
            for (const ScanStep& step : steps)
                width = std::max(width, step.name.size());
            std::wstring text;
            std::chrono::steady_clock::duration total{};
            for (const ScanStep& step : steps)
            {
                text += std::format(L"{:<{}}  {:>8.3f} s\n", step.name, width, seconds(step.took));
                total += step.took;
            }
            text += std::format(L"{:<{}}  {:>8.3f} s\n", k_totalLabel, width, seconds(total));
            return text;
        }

        [[nodiscard]] std::size_t classCount(const Surface& surface)
        {
            std::size_t count = 0;
            for (const Type& type : surface.types())
            {
                const bool nested = type.name.find(L"::") != std::wstring::npos;
                if (type.isPublic() && type.kind == TypeKind::Class && !nested)
                    ++count;
            }
            return count;
        }

        // The project the folder stands for; for a folder that stands for none, one reading it
        // as ClaFi modules in the SeeLinks syntax, with no folder of its own.
        [[nodiscard]] Project projectOf(const std::filesystem::path& folder)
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
            const bool timed)
        {
            const Project project = projectOf(folder);
            if (output.empty() && project.folder.empty())
            {
                writeErrorToConsole(L"No project stands for " + folder.wstring()
                    + L" - name a project's folder, or the file to write with --out\n");
                return ExitCode::Misused;
            }
            if (output.empty())
                output = project.databasePath();
            ScanSteps steps;
            ScanSteps* timedSteps = timed ? &steps : nullptr;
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
            writeToConsole(std::to_wstring(classCount(surface)) + L" classes, "
                + std::to_wstring(surface.types().size()) + L" types, "
                + std::to_wstring(surface.functions().size()) + L" functions -> "
                + output.wstring() + L"\n");
            if (timed)
            {
                const Surface shown = database.surface();
                writeToConsole(stepsText(steps));
            }
            return ExitCode::Ok;
        }

        // The warnings about a project's own files, its sources aside, as lines and as a count.
        struct FileWarnings
        {
            std::wstring text;
            std::size_t count{ 0 };
        };

        // The style names the read states that no style holds, each once, in the order met.
        [[nodiscard]] std::vector<std::wstring> unknownStylesOf(const std::function<void()>& read)
        {
            std::vector<std::wstring> names;
            const ScopedEventConnection listening{
                StyleSheet::events().connect<UnknownStyleEvent>([&names](UnknownStyleEvent& event) {
                    if (std::ranges::find(names, event.name()) == names.end())
                        names.emplace_back(event.name());
                })
            };
            read();
            return names;
        }

        // A line for the file, its path under the project's.
        void addWarning(FileWarnings& warnings, const Project& project,
            const std::filesystem::path& file, const std::wstring_view what)
        {
            warnings.text += file.lexically_relative(project.folder).generic_wstring();
            warnings.text += L": warning: ";
            warnings.text += what;
            warnings.text += L"\n";
            ++warnings.count;
        }

        // **A name no style holds** in the project's styles or in one of its articles, and an
        // article no item of the sidebar reaches - each article's lines together, in path order.
        // The articles are read over the project's styles.
        [[nodiscard]] FileWarnings fileWarnings(const Project& project)
        {
            FileWarnings warnings;
            const auto addUnknown = [&warnings, &project](const std::filesystem::path& file,
                const std::vector<std::wstring>& names) {
                for (const std::wstring& name : names)
                    addWarning(warnings, project, file, L"no style named \"" + name + L"\"");
            };
            StyleSheet styles{ &StyleSheet::application() };
            addUnknown(project.stylesPath(), unknownStylesOf([&project, &styles]() {
                readStyles(project, styles);
            }));
            const std::vector<std::filesystem::path> unreached = Articles::unreached(project);
            for (const std::filesystem::path& article : Articles::files(project))
            {
                addUnknown(article, unknownStylesOf([&article, &styles]() {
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
            const Project project = projectOf(folder);
            if (project.folder.empty())
            {
                writeErrorToConsole(L"No project stands for " + folder.wstring() + L"\n");
                return ExitCode::Misused;
            }
            const FileWarnings files = fileWarnings(project);
            if (project.mode == ScanMode::AnyCppAndDelphi)
            {
                writeToConsole(files.text);
                writeToConsole(project.name + L" reads any C++ and Delphi, so its sources are not checked; "
                    + std::to_wstring(files.count) + L" warnings\n");
                return ExitCode::Ok;
            }
            const Surface surface = scanSources(project.sourceFolders(), ScanMode::ClaFiModules,
                project.hints);
            const Report report = checkSurface(surface, project.footnotesFolder());
            writeToConsole(formatReport(report, surface));
            writeToConsole(files.text);
            writeToConsole(L"\n" + std::to_wstring(classCount(surface)) + L" classes, "
                + std::to_wstring(report.errorCount()) + L" errors, "
                + std::to_wstring(report.warningCount() + files.count) + L" warnings\n");
            return report.errorCount() == 0 ? ExitCode::Ok : ExitCode::Failed;
        }
    }

    int run(Arguments arguments)
    {
        const CommandLine commandLine{ std::move(arguments), L"SeeDocsCli", CLAFI_APP_VERSION,
            k_description, k_options };
        if (const std::optional<int> answer = answerCommandLine(commandLine))
            return *answer;

        const std::vector<std::wstring_view> words = commandLine.positionals();
        const std::optional<std::wstring_view> output = commandLine.value(k_outOption);
        const bool timed = commandLine.has(k_timeOption);
        if (words.empty() || words.size() > 2
            || (words.front() != k_scanCommand && words.front() != k_checkCommand)
            || (words.front() == k_checkCommand && (output || timed))
            || (output && output->empty()))
        {
            writeErrorToConsole(commandLine.usage());
            return ExitCode::Misused;
        }

        const std::filesystem::path folder = words.size() == 2 ? words[1] : L".";
        std::error_code error;
        const std::filesystem::path project = std::filesystem::absolute(folder, error).lexically_normal();
        if (error || !std::filesystem::is_directory(project, error))
        {
            writeErrorToConsole(L"No such folder: " + folder.wstring() + L"\n");
            return ExitCode::Misused;
        }
        if (words.front() == k_checkCommand)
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
        return scan(project, file, timed);
    }
}
