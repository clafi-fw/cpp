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
        // The whole number `text` holds, or nothing where it holds anything else.
        std::optional<int> integerOf(const std::wstring_view text)
        {
            const auto value = ClaFi::parseNumber<int>(text, ClaFi::NumberFormat::CLocale);
            if (!value || !ClaFi::inRange(*value, 1, 100000))
                return std::nullopt;
            return value;
        }

        // The seconds `text` holds, or nothing where it holds anything else.
        std::optional<float> secondsOf(const std::wstring_view text)
        {
            const auto value = ClaFi::parseNumber<float>(text, ClaFi::NumberFormat::CLocale);
            if (!value || !std::isfinite(*value) || *value < 0.0f)
                return std::nullopt;
            return value;
        }

        // A size written as the pixels across and down: 1280x720.
        std::optional<IntSize> sizeOf(const std::wstring_view text)
        {
            const std::size_t across = text.find(L'x');
            if (across == std::wstring_view::npos)
                return std::nullopt;
            const std::optional<int> width = integerOf(text.substr(0, across));
            const std::optional<int> height = integerOf(text.substr(across + 1));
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

    std::optional<LaunchOptions> launchOptionsOf(const CommandLine& commandLine,
        std::wstring_view savedScene, std::wstring& error)
    {
        LaunchOptions options{};
        if (const std::optional<std::wstring_view> theme = commandLine.value(L"--theme"))
            options.theme = *theme;

        if (const std::optional<std::wstring_view> at = commandLine.value(L"--at"))
        {
            const std::optional<float> seconds = secondsOf(*at);
            if (!seconds || *seconds >= static_cast<float>(std::numeric_limits<std::int64_t>::max()))
            {
                error = L"--at needs a non-negative number of seconds in range";
                return std::nullopt;
            }
            options.at = *seconds;
        }

        options.scenes = launchScenes();
        // A stale saved pick falls back to the mill. An explicit unknown name is an error.
        const std::optional<std::wstring_view> requested = commandLine.value(L"--scene");
        const std::optional<std::size_t> index = sceneIndexNamed(options.scenes, requested.value_or(savedScene));
        if (requested && !index)
        {
            error = L"no scene is offered under " + std::wstring{ *requested };
            return std::nullopt;
        }
        options.sceneIndex = index.value_or(0);
        if (!options.theme.empty() && !PathArt::Themes::themeNamed(options.theme)
            && !options.scenes[options.sceneIndex]->wearLocalTheme(options.theme))
        {
            error = L"no theme is offered under " + options.theme;
            return std::nullopt;
        }
        return options;
    }

    std::optional<RenderOptions> renderOptionsOf(const CommandLine& commandLine,
        std::wstring& error)
    {
        RenderOptions options{};
        if (const std::optional<std::wstring_view> render = commandLine.value(L"--render"))
            options.render = *render;
        if (options.render.empty())
        {
            error = L"no file to render - name one with --render";
            return std::nullopt;
        }
        if (const std::optional<std::wstring_view> scene = commandLine.value(L"--scene"))
            options.scene = *scene;
        if (const std::optional<std::wstring_view> theme = commandLine.value(L"--theme"))
            options.theme = *theme;

        if (const std::optional<std::wstring_view> at = commandLine.value(L"--at"))
        {
            const std::optional<float> seconds = secondsOf(*at);
            if (!seconds)
            {
                error = L"--at needs a number of seconds";
                return std::nullopt;
            }
            options.at = *seconds;
        }
        if (const std::optional<std::wstring_view> every = commandLine.value(L"--every"))
        {
            const std::optional<float> seconds = secondsOf(*every);
            if (!seconds)
            {
                error = L"--every needs a number of seconds";
                return std::nullopt;
            }
            options.every = *seconds;
        }
        if (const std::optional<std::wstring_view> frames = commandLine.value(L"--frames"))
        {
            const std::optional<int> count = integerOf(*frames);
            if (!count)
            {
                error = L"--frames needs a count";
                return std::nullopt;
            }
            options.frames = *count;
        }
        if (const std::optional<std::wstring_view> size = commandLine.value(L"--size"))
        {
            const std::optional<IntSize> pixels = sizeOf(*size);
            if (!pixels)
            {
                error = L"--size needs the pixels as <width>x<height>";
                return std::nullopt;
            }
            options.size = *pixels;
        }
        return options;
    }
}
