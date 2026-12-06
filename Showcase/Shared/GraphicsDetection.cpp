module;
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

module ClaFiApps.GraphicsDetection;

#ifdef _WIN32
import ClaFi.Platform.Windows.FormWindow;
#else
import ClaFi.Platform.Wayland.Window;
#endif
import ClaFi.Controls.Label;
import ClaFi.Controls.MessageDialog;
import ClaFi.Controls.Button;
import ClaFi.Controls.Panel;
import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.DomEngine;
import ClaFi.Core.Dom_StdSerializers;
import ClaFi.Core.Foundation;
import ClaFi.PathArt.Scene;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Timer;
import ClaFi.Core.System.Utils;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.StdLib;

namespace ClaFiApps
{
    using namespace ClaFi;
    using namespace ClaFi::Controls;

    namespace
    {
        using Clock = std::chrono::steady_clock;
        constexpr int k_warmupFrames = 5;
        constexpr int k_sampleFrames = 40;

        struct DisplayMode
        {
            IntSize size{};
            double refreshHz{};
            bool operator==(const DisplayMode&) const = default;
        };

#ifdef _WIN32
        MONITORINFOEXW monitorInfo(FormBase& form)
        {
            const HWND hwnd = static_cast<PlatformImplementation::Windows::FormWindow&>(form.window()).handle();
            MONITORINFOEXW info{};
            info.cbSize = sizeof(info);
            if (!GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &info))
                throw std::system_error(GetLastError(), std::system_category(), "Could not read the playback display");
            return info;
        }

        double activeRefresh(const wchar_t* device)
        {
            UINT32 paths{}, modes{};
            std::vector<DISPLAYCONFIG_PATH_INFO> active;
            std::vector<DISPLAYCONFIG_MODE_INFO> details;
            LONG status;
            do
            {
                if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &paths, &modes) != ERROR_SUCCESS || !paths)
                    return 0.0;
                active.resize(paths);
                details.resize(modes);
                status = QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &paths, active.data(), &modes, details.data(), nullptr);
            } while (status == ERROR_INSUFFICIENT_BUFFER);
            if (status != ERROR_SUCCESS)
                return 0.0;
            active.resize(paths);
            for (const auto& path : active)
            {
                DISPLAYCONFIG_SOURCE_DEVICE_NAME source{};
                source.header = { DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME, sizeof(source),
                    path.sourceInfo.adapterId, path.sourceInfo.id };
                if (DisplayConfigGetDeviceInfo(&source.header) != ERROR_SUCCESS
                    || CompareStringOrdinal(device, -1, source.viewGdiDeviceName, -1, TRUE) != CSTR_EQUAL)
                    continue;
                auto rate = path.targetInfo.refreshRate;
                const UINT32 index = path.targetInfo.modeInfoIdx;
                if ((!rate.Numerator || !rate.Denominator) && index < modes
                    && details[index].infoType == DISPLAYCONFIG_MODE_INFO_TYPE_TARGET)
                    rate = details[index].targetMode.targetVideoSignalInfo.vSyncFreq;
                if (rate.Numerator && rate.Denominator)
                    return static_cast<double>(rate.Numerator) / rate.Denominator;
            }
            return 0.0;
        }
#endif

        DisplayMode displayMode(FormBase& form)
        {
#ifdef _WIN32
            const MONITORINFOEXW info = monitorInfo(form);
            const RECT& rect = info.rcMonitor;
            return { { rect.right - rect.left, rect.bottom - rect.top }, activeRefresh(info.szDevice) };
#else
            const auto [size, hz] = static_cast<PlatformImplementation::Wayland::Window&>(form.window()).outputMode();
            return { size, hz };
#endif
        }

        struct Candidate
        {
            BackendChoice backend{};
            int percent{ 100 };
            double fps{};
            double cpuSecondsPerFrame{};
        };

        bool eligible(IntSize size, int percent)
        {
            const int width = static_cast<int>(std::lround(size.x * (percent / 100.0)));
            const int height = static_cast<int>(std::lround(size.y * (percent / 100.0)));
            return percent == 100 || (std::min(width, height) >= 1080
                && static_cast<std::int64_t>(width) * height >= 1920 * 1080);
        }

        Candidate bestCandidate(const std::vector<Candidate>& measured, double target)
        {
            const auto quality = [target](const Candidate& candidate) {
                for (const double tier : { target, 60.0, 30.0, 15.0 })
                {
                    if (tier <= target && candidate.fps >= tier)
                        return std::tuple{ tier, candidate.percent, candidate.fps };
                }
                return std::tuple{ 0.0, 0, candidate.fps };
            };
            return *std::ranges::max_element(measured, {}, quality);
        }

        class Calibration : public Panel
        {
        public:
            Calibration(const CreateParams&, PathArt::Scene&, std::span<const double>, const DrawCalibrationFrame&);
            void start(std::function<void()> firstFrameReady);
            std::optional<Candidate> result;
            DisplayMode display;
            std::wstring error;
        protected:
            void paintSurface(PaintEvent&) override;
            void nestedKeyDown(KeyDownEvent&) override;
        private:
            void beginCandidate();
            void beginMoment();
            void finishMoment();
            void presented(bool success);
            void finishCandidate(bool success);
            void nextFrame();
            void stop();
        private:
            PathArt::Scene& m_scene;
            const std::span<const double> m_sampleStarts;
            const DrawCalibrationFrame& m_draw;
            std::size_t m_moment{};
            std::vector<Candidate> m_candidates;
            std::vector<Candidate> m_measured;
            std::size_t m_index{};
            int m_frames{};
            bool m_matchedRate{};
            bool m_started{};
            bool m_stopping{};
            bool m_drew{};
            bool m_validBackend{};
            Clock::time_point m_frameStart{};
            Clock::time_point m_nextFrameDue{};
            Clock::time_point m_lastProgress{};
            std::optional<Clock::time_point> m_waitingForDetail{};
            std::chrono::nanoseconds m_cpuBefore{};
            std::chrono::nanoseconds m_sampleCpuTime{};
            std::vector<double> m_seconds;
            LabelWithTextLayout& m_status;
            std::function<void()> m_firstFrameReady;
            UiTimer m_deferred;
            UiTimer m_watchdog;
        };

        Calibration::Calibration(const CreateParams& params, PathArt::Scene& scene,
            std::span<const double> sampleStarts, const DrawCalibrationFrame& draw)
            : Panel{ params, Padding{ 0 }, Border{ Thickness::None }, Radius{ 0.0f },
                ClickTarget::Self, MouseFocus::Self },
            m_scene{ scene }, m_sampleStarts{ sampleStarts }, m_draw{ draw },
            m_status{ createBody<LabelWithTextLayout>(
                L"Detecting graphics settings\nClick or press Esc to cancel", UiElement::Section,
                MinSize{ 280.0f, 0.0f }, Padding{ 16.0f, 10.0f }, WordWrap::No,
                HorizontalAlign::Center, VerticalAlign::Center,
                HorizontalTextAnchor::Center, VerticalTextAnchor::Center) }
        {
            onClick([this](ClickEvent&) { form().close(); });
            m_deferred.onTick([this](TimerEvent&) {
                if (m_stopping)
                    form().close();
                else
                    invalidate();
            });
            m_watchdog.onTick([this](TimerEvent&) {
                if (Clock::now() - m_lastProgress >= std::chrono::seconds{ 5 })
                {
                    error = L"The playback display did not produce a full-resolution frame.";
                    stop();
                }
                else
                    m_watchdog.start(MilliSeconds{ 1000 });
            });
        }

        void Calibration::start(std::function<void()> firstFrameReady)
        {
            m_firstFrameReady = std::move(firstFrameReady);
            m_lastProgress = Clock::now();
            form().window().framePresented = [this](bool success) {
                try
                {
                    presented(success);
                }
                catch (const std::system_error& failure)
                {
                    error = fromUtf8(failure.what()) + L" (" + fromUtf8(failure.code().category().name())
                        + L" " + std::to_wstring(failure.code().value()) + L")";
                    stop();
                }
            };
            m_watchdog.start(MilliSeconds{ 1000 });
            invalidate();
        }

        void Calibration::beginCandidate()
        {
            Candidate& candidate = m_candidates[m_index];
            Graphics::Canvas& canvas = formContext().canvas();
            canvas.setBackend(appContext().createBackend(form().window(),
                { canvas.width(), canvas.height() }, candidate.backend));
            m_moment = 0;
            if (m_matchedRate)
                candidate.cpuSecondsPerFrame = 0;
            else
                candidate.fps = std::numeric_limits<double>::infinity();
            beginMoment();
        }

        void Calibration::beginMoment()
        {
            m_frames = 0;
            m_seconds.clear();
            m_waitingForDetail.reset();
            m_sampleCpuTime = {};
            const Candidate& candidate = m_candidates[m_index];
            m_status.text() = Text{ std::format(L"Testing {} at {}%  ({} of {})\nClick or press Esc to cancel",
                candidate.backend == BackendChoice::Gpu ? L"GPU" : L"CPU", candidate.percent,
                m_moment + 1, m_sampleStarts.size()) };
            invalidate();
        }

        void Calibration::paintSurface(PaintEvent& event)
        {
            m_drew = false;
            if (m_stopping)
                return;
            const FloatRect bounds = event.controlBounds();
            int percent = 100;
            if (m_started)
            {
                if (bounds.roundedOut().dimensions() != display.size || FloatRect::intersection(event.canvas().clipBox(), bounds) != bounds)
                    return;
                const Candidate& candidate = m_candidates[m_index];
                percent = candidate.percent;
                m_frameStart = Clock::now();
                m_drew = true;
                m_validBackend = candidate.backend == BackendChoice::Cpu
                    || event.canvas().backend()->getNativeRenderTarget();
                if (!m_validBackend)
                    return;
            }
            else if (!form().isFullscreen() || !form().window().alpha())
                return;
            // Wayland learns the output after mapping. The first buffer carries an unmeasured scene.
            try
            {
                const double seconds = std::max(0.0, m_sampleStarts[m_moment] + (m_frames - k_warmupFrames) / 60.0);
                m_draw(m_scene, event.canvas(), bounds, percent, seconds);
            }
            catch (const std::exception&)
            {
                m_validBackend = false;
                return;
            }
        }

        void Calibration::presented(bool success)
        {
            if (m_stopping)
                return;
            if (!m_started)
            {
                if (!form().isFullscreen())
                {
                    nextFrame();
                    return;
                }
                display = displayMode(form());
                if (display.size.x <= 0 || display.size.y <= 0)
                {
                    nextFrame();
                    return;
                }
                m_started = true;
                m_candidates.push_back({ BackendChoice::Cpu });
                if (appContext().gpuAvailable())
                    m_candidates.push_back({ BackendChoice::Gpu });
                for (int percent : std::views::reverse(AppContext::k_renderScalePercents))
                {
                    if (percent < 100 && eligible(display.size, percent))
                        m_candidates.push_back({ BackendChoice::Cpu, percent });
                }
                beginCandidate();
                return;
            }
            if (!m_drew)
            {
                nextFrame();
                return;
            }
            m_drew = false;
            const Clock::time_point completed = Clock::now();
            m_lastProgress = completed;
            if (!success || !m_validBackend)
            {
                finishCandidate(false);
                return;
            }
            if (m_firstFrameReady)
                std::exchange(m_firstFrameReady, {})();
            if (!m_scene.benchmarkReady())
            {
                if (!m_waitingForDetail)
                    m_waitingForDetail = completed;
                if (completed - *m_waitingForDetail >= std::chrono::seconds{ 60 })
                    finishCandidate(false);
                else
                    m_deferred.start(MilliSeconds{ 1 });
                return;
            }
            // After a cache miss, redraw the same sample once with all its detail already in place.
            const bool resumed = m_waitingForDetail.has_value() && m_frames >= k_warmupFrames;
            m_waitingForDetail.reset();
            if (!resumed)
            {
                ++m_frames;
                if (m_frames > k_warmupFrames)
                    m_seconds.push_back(std::chrono::duration<double>(completed - m_frameStart).count());
            }
            if (m_matchedRate && m_frames >= k_warmupFrames)
            {
                if (resumed || m_frames == k_warmupFrames)
                {
                    m_nextFrameDue = completed;
                    m_cpuBefore = Platform::processCpuTime();
                }
                else
                {
                    const double rate = display.refreshHz > 0.0 ? std::min(100.0, display.refreshHz) : 100.0;
                    m_nextFrameDue += std::chrono::round<Clock::duration>(std::chrono::duration<double>{ 1.0 / rate });
                    std::this_thread::sleep_until(m_nextFrameDue);
                    const std::chrono::nanoseconds cpuNow = Platform::processCpuTime();
                    m_sampleCpuTime += cpuNow - m_cpuBefore;
                    m_cpuBefore = cpuNow;
                }
            }
            if (m_seconds.size() == k_sampleFrames)
                finishMoment();
            else
                nextFrame();
        }

        void Calibration::nextFrame()
        {
            if (!m_matchedRate && m_frames % 8 == 0)
                m_deferred.start(MilliSeconds{ 0 });
            else
                invalidate();
        }

        void Calibration::finishMoment()
        {
            Candidate& candidate = m_candidates[m_index];
            if (m_matchedRate)
            {
                const double cpuSeconds = std::chrono::duration<double>(m_sampleCpuTime).count();
                candidate.cpuSecondsPerFrame += cpuSeconds / (m_seconds.size() * m_sampleStarts.size());
            }
            else
            {
                std::ranges::sort(m_seconds);
                const std::size_t index = (95 * m_seconds.size() + 99) / 100 - 1;
                candidate.fps = std::min(candidate.fps, 1.0 / std::max(m_seconds[index], 1e-9));
            }
            if (m_moment + 1 < m_sampleStarts.size())
            {
                ++m_moment;
                beginMoment();
            }
            else
                finishCandidate(true);
        }

        void Calibration::finishCandidate(bool success)
        {
            if (displayMode(form()) != display)
            {
                error = L"The playback display changed during the test. Run detection again.";
                stop();
                return;
            }
            Candidate& candidate = m_candidates[m_index];
            if (!m_matchedRate && success)
                m_measured.push_back(candidate);
            else if (m_matchedRate && !success)
                candidate.cpuSecondsPerFrame = std::numeric_limits<double>::infinity();

            ++m_index;
            const double target = display.refreshHz > 0 ? display.refreshHz : 60.0;
            const bool testedNative = !appContext().gpuAvailable() || m_index >= 2;
            if (!m_matchedRate && testedNative && m_measured.size() == 2
                && std::ranges::all_of(m_measured, [](const Candidate& item) { return item.percent == 100 && item.fps > 100.0; }))
            {
                m_candidates = m_measured;
                m_index = 0;
                m_matchedRate = true;
                beginCandidate();
                return;
            }
            if (!m_matchedRate && testedNative && !m_measured.empty() && bestCandidate(m_measured, target).fps >= target)
                m_index = m_candidates.size();
            if (m_index < m_candidates.size())
            {
                beginCandidate();
                return;
            }
            if (m_matchedRate)
            {
                const Candidate best = *std::ranges::min_element(m_candidates, {}, &Candidate::cpuSecondsPerFrame);
                if (std::isfinite(best.cpuSecondsPerFrame))
                    result = best;
            }
            else if (!m_measured.empty())
                result = bestCandidate(m_measured, target);
            if (!result)
                error = L"No renderer completed the full-screen test.";
            stop();
        }

        void Calibration::stop()
        {
            m_stopping = true;
            m_watchdog.stop();
            m_deferred.start(MilliSeconds{ 0 });
        }

        void Calibration::nestedKeyDown(KeyDownEvent& event)
        {
            if (event.key == Keys::Escape)
            {
                event.handled = true;
                form().close();
                return;
            }
            Panel::nestedKeyDown(event);
        }
    }

    void detectGraphicsSettings(Control& owner, PathArt::Scene& scene, const DrawCalibrationFrame& draw,
        const std::function<void(FormBase&)>& enterFullscreen, const std::function<void()>& measurementFinished,
        const std::function<void()>& firstFrameReady)
    {
        FormBase& page = owner.form();
        FormBase& root = page.rootForm();
        // The full-screen window takes focus from the Graphics menu. Keep the menu and its
        // native owner chain available for the answer and for the return to the same button.
        const auto keepOpen = [](FormClosingEvent& event) { event.refuse(); };
        const ScopedEventConnection holdPage{ page.onClosing(keepOpen) };
        ScopedEventConnection holdRoot;
        if (&root != &page)
            holdRoot = ScopedEventConnection{ root.onClosing(keepOpen) };
        AppContext& context = owner.appContext();
        std::optional<Candidate> result;
        DisplayMode display;
        std::wstring error;
        try
        {
            PathArt::SceneBenchmark benchmark = scene.benchmark();
            if (benchmark.sampleStarts.empty())
                throw std::runtime_error("This scene has no benchmark moments.");
            if (!std::ranges::all_of(benchmark.sampleStarts, [](double seconds) { return std::isfinite(seconds) && seconds >= 0; }))
                throw std::runtime_error("The scene supplied an invalid benchmark time.");
            if (benchmark.playback)
                benchmark.playback->setLook(scene.look());
            PathArt::Scene& playback = benchmark.playback ? *benchmark.playback : scene;
            Form<Calibration> test{ context, WindowRole::Dialog, root, playback, benchmark.sampleStarts, draw };
            test.setWindowTitle(L"Detect optimal graphics settings");
            test.focusOnShow(test.content());
#ifdef _WIN32
            // Win32 positions a visible window. Reveal its surface after the first scene frame.
            test.window().setAlpha(0);
#else
            if (!enterFullscreen)
            {
                using PlatformImplementation::Wayland::Window;
                static_cast<Window&>(test.window()).enterFullscreenOn(static_cast<Window&>(root.window()));
            }
#endif
            test.show();
            if (enterFullscreen)
                enterFullscreen(test);
#ifdef _WIN32
            else
            {
                const RECT screen = monitorInfo(root).rcMonitor;
                const HWND window = static_cast<PlatformImplementation::Windows::FormWindow&>(test.window()).handle();
                if (!SetWindowPos(window, nullptr, std::midpoint(screen.left, screen.right),
                    std::midpoint(screen.top, screen.bottom), 1, 1, SWP_NOZORDER | SWP_NOACTIVATE))
                    throw std::system_error(GetLastError(), std::system_category(), "Could not select the playback display");
                test.setFullscreen(true);
            }
#endif
            test.start([&] {
#ifdef _WIN32
                test.window().setAlpha(255);
#endif
                if (firstFrameReady)
                    firstFrameReady();
            });
            test.execute();
            test.window().framePresented = {};
            result = test.result;
            display = test.display;
            error = test.error;
        }
        catch (const std::system_error& failure)
        {
            error = fromUtf8(failure.what()) + L" (" + fromUtf8(failure.code().category().name())
                + L" " + std::to_wstring(failure.code().value()) + L")";
        }
        catch (const std::exception& failure)
        {
            error = fromUtf8(failure.what());
        }
        owner.trySetFocus();
        if (measurementFinished)
            measurementFinished();
        if (!error.empty())
        {
            MessageDialog message{ owner, L"Graphics detection", Text{ error }, MessageIcon::Error };
            message.onClosing(keepOpen);
            message.add(DialogAnswer::Ok);
            message.execute();
            return;
        }
        if (!result)
            return;
        const bool useDisplayRate = AppContext::validFrameRate(display.refreshHz);
        const TabTo valueColumn = { 112.0f };
        Text summary{
            L"Renderer", valueColumn, BoldText{ result->backend == BackendChoice::Gpu ? L"GPU" : L"CPU" },
            L"\nRender scale", valueColumn, BoldText{ std::format(L"{}%", result->percent) },
            L"\nMax frame rate", valueColumn
        };
        if (useDisplayRate)
        {
            const double shownRate = std::round(display.refreshHz * 1000.0) / 1000.0;
            summary << BoldText{ std::format(L"{} FPS", shownRate) }
                << std::format(L"\nThis cap matches your {} Hz display.", shownRate);
        }
        else
        {
            const double currentRate = context.playbackFrameRate();
            summary << BoldText{ currentRate > 0.0 ? std::format(L"{} FPS", currentRate) : L"Off" }
                << L"\nKeeping your setting because the display refresh rate is unavailable.";
        }
        summary << L"\n\n" << BoldText{ std::format(L"Test on a {} \u00d7 {} display", display.size.x, display.size.y) }
            << std::format(L"\n{:.1f} FPS in the slowest sequence tested.", result->fps);
        MessageDialog confirmation{ owner, L"Recommended graphics settings", summary };
        Button& apply = confirmation.add(DialogAnswer::Ok);
        apply.text() = Text{ L"Apply" };
        confirmation.focusOnShow(apply);
        if (confirmation.execute() != DialogAnswer::Ok)
            return;
        if (auto* backend = context.backendChoice())
            backend->set(result->backend);
        context.renderScale()->set(result->percent);
        if (useDisplayRate)
        {
            context.frameLimit()->set(display.refreshHz);
        }
    }
}
