module MillScene_App.Options;

import ClaFi.PathArt.MillScene;
import ClaFi.PathArt.Scene;
import ClaFi.PathArt.Scenes;
import ClaFi.PathArt.Themes;
import ClaFi.PathArt.Types;

import ClaFi.App.ApplicationProperties;
import ClaFi.App.CommandLine;

import ClaFi.Core.Context.UpdateCheck;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.TextEngine.Text;

import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace MillScene_App
{
    namespace
    {
        // Frame counts and dimensions must be between 1 and 100000.
        std::optional<int> parsePositiveInteger(const std::wstring_view text)
        {
            const auto value = ClaFi::parseNumber<int>(text, ClaFi::NumberFormat::CLocale);
            if (!value || !ClaFi::inRange(*value, 1, 100000))
                return std::nullopt;
            return value;
        }

        // Reject infinite values and NaN.
        std::optional<float> parseNonnegativeSeconds(const std::wstring_view text)
        {
            const auto value = ClaFi::parseNumber<float>(text, ClaFi::NumberFormat::CLocale);
            if (!value || !std::isfinite(*value) || *value < 0.0f)
                return std::nullopt;
            return value;
        }

        // A size written as the pixels across and down: 1280x720.
        std::optional<IntSize> parseFrameSize(const std::wstring_view text)
        {
            const std::size_t separatorIndex = text.find(L'x');
            if (separatorIndex == std::wstring_view::npos)
                return std::nullopt;
            const std::optional<int> width = parsePositiveInteger(text.substr(0, separatorIndex));
            const std::optional<int> height = parsePositiveInteger(text.substr(separatorIndex + 1));
            if (!width || !height)
                return std::nullopt;
            return IntSize{ *width, *height };
        }
    }

    ApplicationProperties millSceneProperties(const std::wstring_view name)
    {
        return {
            .name = Text{ name },
            .publisher = L"ClaFi Framework",
            .description = Text{
                L"Demonstrates the ClaFi path painter across a selection of scenes and themes."
            },
            .version = CLAFI_APP_VERSION,
            .updates = UpdateSource{
                .repository = L"clafi-fw/cpp",
                .tagPrefix = L"MillScene-v"
            }
        };
    }

    PathArt::SceneList launchScenes()
    {
        PathArt::SceneList scenes = PathArt::createScenes();
        scenes.insert(scenes.begin(), std::make_unique<PathArt::MillScene>());
        return scenes;
    }

    std::optional<std::size_t> sceneIndexNamed(const PathArt::SceneList& scenes, std::wstring_view name)
    {
        for (std::size_t index = 0; index != scenes.size(); ++index)
        {
            if (scenes[index]->name() == name)
                return index;
        }
        return std::nullopt;
    }

    std::optional<LaunchOptions> parseLaunchOptions(const CommandLine& commandLine,
        std::wstring_view savedScene, std::wstring& error)
    {
        LaunchOptions options{};
        if (const std::optional<std::wstring_view> theme = commandLine.optionValue(L"--theme"))
            options.themeName = *theme;

        if (const std::optional<std::wstring_view> at = commandLine.optionValue(L"--at"))
        {
            const std::optional<float> seconds = parseNonnegativeSeconds(*at);
            if (!seconds || *seconds >= static_cast<float>(std::numeric_limits<std::int64_t>::max()))
            {
                error = L"--at needs a non-negative number of seconds in range";
                return std::nullopt;
            }
            options.startTimeSeconds = *seconds;
        }

        options.scenes = launchScenes();
        // A stale saved pick falls back to the mill. An explicit unknown name is an error.
        const std::optional<std::wstring_view> requested = commandLine.optionValue(L"--scene");
        const std::optional<std::size_t> index = sceneIndexNamed(options.scenes, requested.value_or(savedScene));
        if (requested && !index)
        {
            error = L"no scene is offered under " + std::wstring{ *requested };
            return std::nullopt;
        }
        options.sceneIndex = index.value_or(0);
        if (!options.themeName.empty() && !PathArt::Themes::themeNamed(options.themeName)
            && !options.scenes[options.sceneIndex]->wearLocalTheme(options.themeName))
        {
            error = L"no theme is offered under " + options.themeName;
            return std::nullopt;
        }
        return options;
    }

    std::optional<RenderOptions> parseRenderOptions(const CommandLine& commandLine,
        std::wstring& error)
    {
        RenderOptions options{};
        if (const std::optional<std::wstring_view> render = commandLine.optionValue(L"--render"))
            options.outputPath = *render;
        if (options.outputPath.empty())
        {
            error = L"no file to render - name one with --render";
            return std::nullopt;
        }
        if (const std::optional<std::wstring_view> scene = commandLine.optionValue(L"--scene"))
            options.sceneName = *scene;
        if (const std::optional<std::wstring_view> theme = commandLine.optionValue(L"--theme"))
            options.themeName = *theme;

        if (const std::optional<std::wstring_view> at = commandLine.optionValue(L"--at"))
        {
            const std::optional<float> seconds = parseNonnegativeSeconds(*at);
            if (!seconds)
            {
                error = L"--at needs a number of seconds";
                return std::nullopt;
            }
            options.startTimeSeconds = *seconds;
        }
        if (const std::optional<std::wstring_view> every = commandLine.optionValue(L"--every"))
        {
            const std::optional<float> seconds = parseNonnegativeSeconds(*every);
            if (!seconds)
            {
                error = L"--every needs a number of seconds";
                return std::nullopt;
            }
            options.frameIntervalSeconds = *seconds;
        }
        if (const std::optional<std::wstring_view> frames = commandLine.optionValue(L"--frames"))
        {
            const std::optional<int> count = parsePositiveInteger(*frames);
            if (!count)
            {
                error = L"--frames needs a count";
                return std::nullopt;
            }
            options.frameCount = *count;
        }
        if (const std::optional<std::wstring_view> size = commandLine.optionValue(L"--size"))
        {
            const std::optional<IntSize> pixels = parseFrameSize(*size);
            if (!pixels)
            {
                error = L"--size needs the pixels as <width>x<height>";
                return std::nullopt;
            }
            options.frameSizePixels = *pixels;
        }
        return options;
    }
}
