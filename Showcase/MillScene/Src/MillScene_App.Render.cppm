export module MillScene_App.Render;

import MillScene_App.Options;

import ClaFi.App.CommandLine;

import ClaFi.PathArt.Scene;
import ClaFi.PathArt.Themes;
import ClaFi.PathArt.Scenes;

import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Cpu.Canvas;
import ClaFi.Core.Graphics.Png;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace MillScene_App
{
    using namespace ::ClaFi;

    // Draws the frames the options name, each into its own PNG; answers the process's exit code.
    export [[nodiscard]] int renderLaunchFrames(const RenderOptions&);

    namespace
    {
        // The file a frame goes to: the path itself where there is one frame, and the frame's
        // number before its extension where there are more.
        std::filesystem::path framePath(const std::wstring& render, const int frame,
            const int frames)
        {
            if (frames == 1)
                return render;
            const std::filesystem::path given{ render };
            const std::wstring numbered = given.stem().wstring() + L"-" + std::to_wstring(frame)
                + given.extension().wstring();
            return given.parent_path() / numbered;
        }

        // Keep a copy of the error beside the requested output.
        void reportRenderFailure(const RenderOptions& options, const std::wstring& text)
        {
            const std::wstring line = text + L"\n";
            writeErrorToConsole(line);
            const std::filesystem::path failures{ options.outputPath + L".error.txt" };
            if (const std::error_code error = writeFileBytes(failures, toUtf8(line), std::ios::out))
            {
                writeErrorToConsole(operationError(L"cannot write " + failures.wstring() + L".", error)
                    + L"\n");
            }
        }
    }

    // Draws the frames themselves. The exported renderLaunchFrames guards it, so that what a scene
    // throws lands beside the files rather than ending the process without a word.
    int renderFrames(const RenderOptions& options)
    {
        PathArt::SceneList scenes = launchScenes();
        // A render without a scene always draws the mill, independent of the window's saved pick.
        const std::optional<std::size_t> index = options.sceneName.empty()
            ? std::optional<std::size_t>{ 0 }
            : sceneIndexNamed(scenes, options.sceneName);
        if (!index)
        {
            reportRenderFailure(options, L"no scene is offered under " + options.sceneName);
            return ExitCode::Failed;
        }
        PathArt::Scene* scene = scenes[*index].get();
        if (scene->offersThemes())
        {
            std::size_t themeIndex = 0;
            if (!options.themeName.empty())
            {
                const std::optional<std::size_t> theme =
                    PathArt::Themes::themeNamed(options.themeName);
                if (!theme)
                {
                    reportRenderFailure(options, L"no theme is offered under " + options.themeName);
                    return ExitCode::Failed;
                }
                themeIndex = *theme;
            }
            // A render has no timer to land a crossfade with, so the theme is worn at once.
            scene->wearTheme(themeIndex);
        }
        else if (!options.themeName.empty() && !scene->wearLocalTheme(options.themeName))
        {
            reportRenderFailure(options,
                std::wstring{ scene->name() } + L" offers no theme named " + options.themeName);
            return ExitCode::Failed;
        }

        Graphics::Canvas canvas{
            std::make_unique<Graphics::Cpu::CpuBackend>(options.frameSizePixels) };
        const FloatRect bounds = FloatRect::FromSize(options.frameSizePixels.toFloat());
        scene->prepare(PathArt::SceneParams::FromCanvas(canvas, bounds));

        const IntRect whole = IntRect::FromSize(options.frameSizePixels);
        for (int frame = 0; frame != options.frameCount; ++frame)
        {
            const double seconds = options.startTimeSeconds
                + static_cast<double>(frame) * options.frameIntervalSeconds;
            const PathArt::SceneTime time = scene->timeAt(seconds);

            Graphics::Bitmap* drawn = nullptr;
            canvas.beginPaint(nullptr, whole);
            scene->draw(canvas, bounds, time);
            canvas.endPaint(nullptr, whole, drawn);
            if (!drawn)
            {
                reportRenderFailure(options, L"the scene drew no pixels");
                return ExitCode::Failed;
            }

            const std::optional<std::string> png = Graphics::encodePng(*drawn);
            if (!png)
            {
                reportRenderFailure(options, L"the pixels could not be written as a PNG");
                return ExitCode::Failed;
            }

            const std::filesystem::path path =
                framePath(options.outputPath, frame, options.frameCount);
            if (const std::error_code error = writeFileBytes(path, *png))
            {
                reportRenderFailure(options, operationError(L"cannot write " + path.wstring() + L".", error));
                return ExitCode::Failed;
            }
        }
        return ExitCode::Ok;
    }

    int renderLaunchFrames(const RenderOptions& options)
    {
        // **What is thrown lands beside the files**, where whoever asked for them is looking: a
        // render that ended the process without a word would be read as having written nothing.
        try
        {
            return renderFrames(options);
        }
        catch (const std::exception& error)
        {
            reportRenderFailure(options, L"the render could not go on: " + fromUtf8(error.what()));
            return ExitCode::Failed;
        }
    }
}
