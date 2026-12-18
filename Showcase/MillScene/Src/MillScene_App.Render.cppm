export module MillScene_App.Render;

import MillScene_App.Options;

import ClaFi.App.CommandLine;

import ClaFi.PathArt.MillScene;
import ClaFi.PathArt.Scene;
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
            const std::filesystem::path failures{ options.render + L".error.txt" };
            if (const std::error_code error = writeFileBytes(failures, toUtf8(line), std::ios::out))
            {
                writeErrorToConsole(L"cannot write " + failures.wstring() + L". "
                    + errorDescription(error) + L"\n");
            }
        }
    }

    // Draws the frames themselves. The exported renderLaunchFrames guards it, so that what a scene
    // throws lands beside the files rather than ending the process without a word.
    int renderFrames(const RenderOptions& options)
    {
        PathArt::MillScene mill{};
        PathArt::SceneList others{ PathArt::createScenes() };
        // A render that names no scene is the mill, the scene the showcase opens on.
        PathArt::Scene* scene = options.scene.empty()
            ? &mill
            : sceneNamed(options.scene, mill, others);
        if (!scene)
        {
            reportRenderFailure(options, L"no scene is offered under " + options.scene);
            return ExitCode::Failed;
        }
        if (scene->offersThemes())
        {
            std::size_t themeIndex = 0;
            if (!options.theme.empty())
            {
                const std::optional<std::size_t> theme = themeNamed(options.theme);
                if (!theme)
                {
                    reportRenderFailure(options, L"no theme is offered under " + options.theme);
                    return ExitCode::Failed;
                }
                themeIndex = *theme;
            }
            // A render has no timer to land a crossfade with, so the theme is worn at once.
            scene->wearTheme(themeIndex);
        }
        else if (!options.theme.empty() && !scene->wearLocalTheme(options.theme))
        {
            reportRenderFailure(options, std::wstring{ scene->name() } + L" offers no theme named " + options.theme);
            return ExitCode::Failed;
        }

        Graphics::Canvas canvas{ std::make_unique<Graphics::Cpu::CpuBackend>(options.size) };
        const FloatRect bounds = {
            0.0f,
            0.0f,
            static_cast<float>(options.size.x),
            static_cast<float>(options.size.y)
        };
        const PathArt::SceneParams params = {
            .bounds = bounds,
            .transform = canvas.transform(),
            .backend = Graphics::BackendType::Cpu
        };
        scene->prepare(params);

        const IntRect whole = IntRect::FromDimensions({}, options.size);
        for (int frame = 0; frame != options.frames; ++frame)
        {
            const double seconds = options.at + static_cast<double>(frame) * options.every;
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

            const std::filesystem::path path = framePath(options.render, frame, options.frames);
            if (const std::error_code error = writeFileBytes(path, *png))
            {
                reportRenderFailure(options, L"cannot write " + path.wstring() + L". "
                    + errorDescription(error));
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
