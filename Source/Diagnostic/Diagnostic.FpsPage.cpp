module ClaFi.Diagnostic.FpsPage;

import ClaFi.Diagnostic.Benchmark;
import ClaFi.Diagnostic.FpsChart;

import ClaFi.Controls.Grids_Dt;
import ClaFi.Controls.Grids;
import ClaFi.Controls.Button;
import ClaFi.Controls.Base.ButtonBase;
import ClaFi.Controls.Label;
import ClaFi.Controls.Stack;

import ClaFi.Icons.RestartIcon;

import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;

import ClaFi.Core.Foundation;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;

import ClaFi.Core.System.Animation;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.UiTypes;

import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::Diagnostic
{
    using namespace ::ClaFi::Controls;

    using Grids::Dt::Cell;
    using Grids::Dt::Column;
    using Grids::Dt::Columns;
    using Grids::Dt::ColumnWidth;
    using Grids::Dt::ColumnWidthMode;
    using Grids::Dt::Header;
    using Grids::Dt::CellTextLayoutMode;
    using Grids::Dt::Row;
    using Grids::Dt::Rows;
    using Grids::GridLines;

    // What a reading that has measured nothing is shown as.
    constexpr std::wstring_view k_noReading{ L"-" };

    constexpr std::array<std::wstring_view, 6> k_windowRowNames{
        L"Role",
        L"Title",
        L"Root",
        L"Size",
        L"Scale",
        L"Backend"
    };

    // What each backend is called where it is named, indexed as Graphics::BackendType.
    constexpr std::array<std::wstring_view, 2> k_backendNames{
        L"CPU",
        L"Direct2D (GPU)"
    };

    // What each row of the window grid is about.
    constexpr std::array<std::wstring_view, 6> k_windowRowNotes{
        L"What kind of window it is: a Dialog, a Menu, a Tooltip or a Timer.",
        L"The window's title, as its form last stated it.",
        L"The control at the root of the window, by its diagnostic name.",
        L"The surface painted, in pixels.",
        L"The system scale the window is drawn at.",
        L"What the windows are drawn through. One answer serves the whole\n"
        L"application, so this stands whether or not a window is being measured."
    };

    // What each metric measures, indexed as FpsPage::Metric.
    constexpr std::array<std::wstring_view, 4> k_metricNotes{
        L"The measured time of a whole frame of the window - a paint covering at\n"
        L"least 80% of it. A smaller paint is a control repainting itself, an arrival\n"
        L"like any other, and states no time.",
        L"What the paint time alone would allow, as 1000 / Paint time. The gap to\n"
        L"Frame rate is everything a frame waits on that the painting is not: the\n"
        L"copy to the screen, and whatever pace the display server keeps.",
        L"Paints of the window per second, whatever each covered - the rate the\n"
        L"window is actually seen at.",
        L"Single-core utilization by this process, sampled once a second."
    };

    // What a reading of a metric is, indexed as FpsPage::Reading, for a metric measured per
    // frame and for the one sampled on its own clock.
    using ReadingNotePair = std::array<std::wstring_view, 2>;
    constexpr std::array<ReadingNotePair, 4> k_readingNotes{ {
        { L"Over the last two seconds - what the chart spans.",
          L"The mean of the last ten samples." },
        { L"The last frame.",
          L"The last sample." },
        { L"The worst since the pointer reached this window, or since the last restart.",
          L"The highest sample since the last restart." },
        { L"The best since the pointer reached this window, or since the last restart.",
          L"The lowest sample since the last restart." }
    } };

    // What a column of the metrics grid holds, for its header cell.
    constexpr std::array<std::wstring_view, 4> k_headerNotes{
        L"Over the metric's own window: the last two seconds for the frame readings,\n"
        L"which is what the chart spans, and the last ten samples for CPU core.",
        L"The last frame - for CPU core, the last sample.",
        L"The worst since the pointer reached this window, or since the last\n"
        L"restart. CPU core's since the restart alone.",
        L"The best since the pointer reached this window, or since the last\n"
        L"restart. CPU core's since the restart alone."
    };

    [[nodiscard]] std::wstring_view orNoReading(const std::wstring_view value)
    {
        return value.empty() ? k_noReading : value;
    }

    FpsPage::FpsPage(const CreateParams& params)
        :
        ScrollBoxWith{
            params,
            HostProps{},
            BodyProps{ Orientation::Vertical, Padding{ 8.0f }, Spacing{ 8.0f } }
        },
        m_readingCells{
            Cell{ Tag{ Reading::Stats }, this, &FpsPage::writeReading },
            Cell{ Tag{ Reading::Last }, this, &FpsPage::writeReading },
            Cell{ Tag{ Reading::Worst }, this, &FpsPage::writeReading },
            Cell{ Tag{ Reading::Best }, this, &FpsPage::writeReading }
        },
        m_caption{ body().add<Label>(
            Text{ StyledText{ TextStyles::Section, L"Window under the pointer" } },
            OnEvent{ [](AdjustTooltipEvent& event) {
                writeMethodTooltip(event);
            } }
        ) },
        // The Value column moves for the size alone, and the words beside it cost nothing to
        // shape with it.
        m_windowGrid{ body().add<Grid>(
            GridLines::Horizontal,
            makeOnEvent(this, &FpsPage::writeWindowTooltip),
            Columns{
                Column{ Tag{ WindowColumn::Name }, TextFormat{ InkGrade::Muted } },
                Column{ Tag{ WindowColumn::Value }, ColumnWidthMode::Fill,
                    CellTextLayoutMode::Uncached }
            },
            Rows{
                windowRow(WindowRow::Role),
                windowRow(WindowRow::Title),
                windowRow(WindowRow::Root),
                windowRow(WindowRow::Size),
                windowRow(WindowRow::Scale),
                windowRow(WindowRow::Backend)
            }
        ) },
        // The three small readings sit against the middle of the Stats cell, which is two
        // lines tall and makes every row its height.
        m_metricsGrid{ body().add<Grid>(
            GridLines::Horizontal,
            makeOnEvent(this, &FpsPage::writeReadingTooltip),
            Columns{
                Column{ Tag{ Reading::Stats }, Text{ L"Stats" }, TextAlign::Right,
                    TextFormat{ TextStyles::Code }, ColumnWidthMode::Fixed,
                    ColumnWidth{ k_statsWidth }, CellTextLayoutMode::Uncached },
                Column{ Tag{ Reading::Last }, Text{ L"Last" }, TextAlign::Right,
                    TextFormat{ TextStyles::Code }, ColumnWidthMode::Fixed,
                    ColumnWidth{ k_readingWidth }, CellTextLayoutMode::Uncached,
                    VerticalTextAnchor::Center },
                Column{ Tag{ Reading::Worst }, Text{ L"Worst" }, TextAlign::Right,
                    TextFormat{ TextStyles::Code }, ColumnWidthMode::Fixed,
                    ColumnWidth{ k_readingWidth }, CellTextLayoutMode::Uncached,
                    VerticalTextAnchor::Center },
                Column{ Tag{ Reading::Best }, Text{ L"Best" }, TextAlign::Right,
                    TextFormat{ TextStyles::Code }, ColumnWidthMode::Fixed,
                    ColumnWidth{ k_readingWidth }, CellTextLayoutMode::Uncached,
                    VerticalTextAnchor::Center }
            },
            Header{},
            Rows{
                metricRow(Metric::PaintTime),
                metricRow(Metric::DrawRate),
                metricRow(Metric::FrameRate),
                metricRow(Metric::CpuCore)
            }
        ) },
        m_footerBar{ body().add<StackPanel>(
            Orientation::Horizontal,
            Spacing{ 4.0f }
        ) },
        // An icon-only button's words are its tooltip.
        m_restartButton{ m_footerBar.add<ToolButton>(
            IconSize{ k_restartIconSize },
            ButtonLayout::IconOnly,
            OnDrawIcon{ Icons::RestartIcon::draw },
            L"Start the measurement over",
            makeOnEvent<ClickEvent>(this, &FpsPage::restartMeasurement)
        ) },
        m_frameCountLabel{ m_footerBar.add<LabelWithTextLayout>(
            FixedWidth{ k_footerWidth },
            WordWrap::No,
            VerticalAlign::Center
        ) },
        m_chart{ body().add<FpsChart>(
            m_benchmark,
            OnEvent{ [](AdjustTooltipEvent& event) {
                writeChartTooltip(event);
            } }
        ) },
        m_frameRequestRepeater{
            bindEventMethod<RepeatEvent>(this, &FpsPage::requestTargetFrame),
            k_frameRequestInterval
        },
        m_paintConnection{
            appContext().events().connect(this, &FpsPage::formPainted)
        }
    {
        updateFrameCountLabel();
    }

    // Hiding the page stops both frame requests and polling for a target.
    void FpsPage::visibilityChanged()
    {
        ScrollBoxWith::visibilityChanged();
        if (visible())
        {
            m_frameRequestRepeater.setIntervals(k_frameRequestInterval, k_frameRequestInterval);
            m_frameRequestRepeater.start();
            return;
        }

        m_frameRequestRepeater.stop();
        pauseFrameMeasurement();
    }

    void FpsPage::requestTargetFrame()
    {
        FormBase* target = formUnderPointer();

        // The new interval takes effect on the next tick.
        const MilliSeconds interval = target ? k_frameRequestInterval : k_targetPollInterval;
        m_frameRequestRepeater.setIntervals(interval, interval);

        if (!target)
        {
            pauseFrameMeasurement();
            return;
        }

        // Another window is another measurement: what the readings said about the last one says
        // nothing about this one.
        if (target != m_target)
        {
            m_target = target;
            m_benchmark.restart();
            captureTargetWindowDetails(*target);
            m_windowGrid.invalidate();
        }
        m_isMeasuringFrames = true;
        // The root's bounds are the window's geometry. The form's own invalidate is the whole
        // surface, margins included, which is a resize frame: it lays the shadow band down and
        // no interaction ever pays for one.
        target->content().invalidate();
    }

    // Exclude the pause from the next measurement. See FpsBenchmark::breakFrameSequence
    void FpsPage::pauseFrameMeasurement()
    {
        if (!m_isMeasuringFrames)
            return;

        m_isMeasuringFrames = false;
        m_benchmark.breakFrameSequence();
    }

    void FpsPage::formPainted(FormPaintedEvent& event)
    {
        if (!m_isMeasuringFrames || &event.sender() != m_target)
            return;

        // Every paint is an arrival; one covering the window is a whole frame - see the class note.
        const IntRect& painted = event.dirtyRect();
        const FloatRect window = event.sender().geometry();
        const double paintedArea = painted.area();
        const double windowArea = window.area();
        const FrameExtent extent = paintedArea < windowArea * k_minWholeFrameCoverage
            ? FrameExtent::Partial
            : FrameExtent::Whole;

        m_benchmark.setDimensions(window.dimensions());
        m_benchmark.recordFrame(event.startedAt(), event.finishedAt(), extent);

        if (event.finishedAt() - m_chartShownAt >= k_chartInterval)
        {
            m_chartShownAt = event.finishedAt();
            m_chart.invalidate();
        }
        if (event.finishedAt() - m_readoutShownAt < k_readoutInterval)
            return;
        m_readoutShownAt = event.finishedAt();
        // The sender is live for the length of this call, which is what a title or a scale that
        // moved is read on.
        captureTargetWindowDetails(event.sender());
        m_windowGrid.invalidate();
        m_metricsGrid.invalidate();
        updateFrameCountLabel();
    }

    FormBase* FpsPage::formUnderPointer()
    {
        Control* hovered = Input::hoveredControl();
        if (!hovered)
            return nullptr;

        // Its own window is the one window the page must not measure: a frame of it is a frame
        // of the measurement.
        FormBase& hoveredForm = hovered->form();
        if (&hoveredForm == &form())
            return nullptr;

        return &hoveredForm;
    }

    // Read while the target is **live** - handed in by whoever holds it as such, never reached
    // through m_target.
    void FpsPage::captureTargetWindowDetails(FormBase& target)
    {
        m_targetWindowDetails.role = target.windowRole();
        m_targetWindowDetails.title = target.windowTitle();
        m_targetWindowDetails.rootControlDescription = target.content().diagnosticText();
        m_targetWindowDetails.systemScalePercent = target.scaler().systemPercent();
    }

    // The frame side and the CPU share both, which a change of target is not: the share is the
    // process's whatever window is under the pointer, and only the user's own restart drops it.
    void FpsPage::restartMeasurement()
    {
        m_benchmark.restart();
        m_benchmark.resetCpuUsage();
        updateFrameCountLabel();
        invalidate();
    }

    Row FpsPage::windowRow(const WindowRow row)
    {
        return Row{
            Tag{ row },
            Cell{ Tag{ WindowColumn::Name }, this, &FpsPage::writeWindowName },
            Cell{ Tag{ WindowColumn::Value }, this, &FpsPage::writeWindowValue }
        };
    }

    Row FpsPage::metricRow(const Metric metric)
    {
        return Row{
            Tag{ metric },
            m_readingCells
        };
    }

    void FpsPage::writeWindowName(GetCellTextEvent& event) const
    {
        const WindowRow row = event.row().tag<WindowRow>();
        event.text() << enumName(k_windowRowNames, row);
    }

    void FpsPage::writeWindowValue(GetCellTextEvent& event) const
    {
        Text& text = event.text();
        switch (event.row().tag<WindowRow>())
        {
            case WindowRow::Role:
                text << (m_targetWindowDetails.role
                    ? enumName(k_windowRoleNames, *m_targetWindowDetails.role)
                    : k_noReading);
                break;
            case WindowRow::Title:
                text << orNoReading(m_targetWindowDetails.title);
                break;
            case WindowRow::Root:
                text << orNoReading(m_targetWindowDetails.rootControlDescription);
                break;
            case WindowRow::Size:
                writeSize(text);
                break;
            case WindowRow::Scale:
                if (m_targetWindowDetails.systemScalePercent > 0)
                    text << m_targetWindowDetails.systemScalePercent << L'%';
                else
                    text << k_noReading;
                break;
            case WindowRow::Backend:
                writeBackend(text);
                break;
        }
    }

    void FpsPage::writeSize(Text& text) const
    {
        const ScaledSize dimensions = m_benchmark.dimensions();
        if (dimensions.x <= 0.0f)
        {
            text << StyledText{ TextStyles::Code, k_noReading };
            return;
        }
        text << StyledText{
            TextStyles::Code,
            std::format(L"{:.0f} x {:.0f}", dimensions.x, dimensions.y),
            ColoredText{ InkGrade::Muted, L" pix" }
        };
    }

    // **The application's answer, not the target's.** One context builds every window of an
    // application, so they all draw through the same kind and this page's own form answers for
    // them - which is what lets the row stand while nothing is being measured.
    void FpsPage::writeBackend(Text& text) const
    {
        const Graphics::IBackend* backend = formContext().canvas().backend();
        if (!backend)
        {
            text << k_noReading;
            return;
        }
        text << enumName(k_backendNames, backend->type());
    }

    // Every number carries its unit; a reading there is none of is a dash alone. The Stats cell
    // carries the metric's name under its value, which is what names the row. The column
    // supplies the alignment.
    void FpsPage::writeReading(GetCellTextEvent& event) const
    {
        const Metric metric = event.row().tag<Metric>();
        const Reading reading = event.column().tag().get<Reading>();
        const MetricSpec& spec = k_metricSpecs[static_cast<std::size_t>(metric)];
        const std::optional<double> value = readingOf(metric, reading);
        const std::wstring number = value
            ? std::format(L"{:.{}f}", *value, spec.decimals)
            : std::wstring{ k_noReading };
        const std::wstring_view unit = value ? spec.unit : std::wstring_view{};
        if (reading != Reading::Stats)
        {
            event.text() << number << ColoredText{ InkGrade::Muted, unit };
            return;
        }
        event.text() << SizedText{ 18.0f, number } << ColoredText{ InkGrade::Muted, unit };
        event.text() << k_endLine;
        event.text() << StyledText{ TextStyles::SubBody, ColoredText{ InkGrade::Muted, spec.name } };
    }

    void FpsPage::updateFrameCountLabel()
    {
        Text words;
        const std::wstring measured = std::format(L"Measured {} frames, {} whole",
            m_benchmark.frameInterval().sampleCount(),
            m_benchmark.paintTime().sampleCount());
        words << StyledText{ TextStyles::SubBody, ColoredText{ InkGrade::Muted, measured } };
        m_frameCountLabel.setDisplayText(std::move(words), InvalidationScope::Paint);
    }

    // Both columns of a row say the same thing: the row is one fact about the window.
    void FpsPage::writeWindowTooltip(GetCellTooltipEvent& event) const
    {
        if (&event.row() == m_windowGrid.header())
            return;

        const WindowRow row = event.row().tag<WindowRow>();
        event.tooltip().placement = FormPlacement::BottomLeft;
        event.text() << k_windowRowNotes[static_cast<std::size_t>(row)];
    }

    // A header cell says what its column holds; a data cell names its metric, says what it
    // measures, and then which reading of it this is.
    void FpsPage::writeReadingTooltip(GetCellTooltipEvent& event) const
    {
        const Reading reading = event.column().tag().get<Reading>();
        event.tooltip().placement = FormPlacement::BottomLeft;
        if (&event.row() == m_metricsGrid.header())
        {
            event.text() << k_headerNotes[static_cast<std::size_t>(reading)];
            return;
        }

        const Metric metric = event.row().tag<Metric>();
        const std::size_t sampled = metric == Metric::CpuCore ? 1 : 0;
        event.text() << StyledText{
            TextStyles::Section,
            k_metricSpecs[static_cast<std::size_t>(metric)].name,
            k_endLine
        };
        event.text() << k_metricNotes[static_cast<std::size_t>(metric)] << k_endLine;
        event.text() << ColoredText{
            InkGrade::Muted,
            k_readingNotes[static_cast<std::size_t>(reading)][sampled]
        };
    }

    void FpsPage::writeMethodTooltip(AdjustTooltipEvent& event)
    {
        event.placement = FormPlacement::BottomLeft;
        event.text.clear();
        event.text << StyledText{ TextStyles::Section, L"How the readings are taken\n" };
        event.text << L"While this page shows, the window under the pointer is asked for a whole\n"
            L"frame whenever the thread is idle, and a core is spent on that. A moving\n"
            L"pointer holds it off, and the paints it makes are then what Frame rate\n"
            L"counts. Over this page's own window, or over no framework window,\n"
            L"nothing is driven and the readings stand where they were.";
    }

    void FpsPage::writeChartTooltip(AdjustTooltipEvent& event)
    {
        event.placement = FormPlacement::BottomLeft;
        event.text.clear();
        event.text << StyledText{ TextStyles::Section, L"The last two seconds\n" };
        event.text << L"The filled area is Frame rate, the line over it Draw rate. They meet\n"
            L"when the drawing is what limits the rate, and part when something\n"
            L"after the drawing is - the copy to the screen, or the display server's\n"
            L"own pace.";
    }

    std::optional<double> FpsPage::readingOf(const Metric metric, const Reading reading) const
    {
        switch (metric)
        {
            case Metric::PaintTime:
                return paintTimeMs(reading);
            case Metric::DrawRate:
                return fpsFromMilliseconds(paintTimeMs(reading));
            case Metric::FrameRate:
                return frameRateOf(reading);
            case Metric::CpuCore:
                return cpuUsageOf(reading);
        }
        return std::nullopt;
    }

    // Over the history, the whole frames in it - or with none there the last whole frame there
    // was. The rest is the aggregate.
    std::optional<double> FpsPage::paintTimeMs(const Reading reading) const
    {
        if (reading != Reading::Stats)
            return aggregateOf(m_benchmark.paintTime(), reading);

        const FpsBenchmark::FrameSummary recent =
            m_benchmark.recentFrameSummary(FpsBenchmark::k_historySpan, Clock::now());
        if (recent.wholeFrameCount > 0)
            return recent.averagePaintTimeMs;
        return aggregateOf(m_benchmark.paintTime(), Reading::Last);
    }

    // Over the history, every paint of the window in it, whatever each covered. The rest is the
    // interval's aggregate turned into a rate, so the worst interval is the worst rate.
    std::optional<double> FpsPage::frameRateOf(const Reading reading) const
    {
        if (reading != Reading::Stats)
            return fpsFromMilliseconds(aggregateOf(m_benchmark.frameInterval(), reading));

        if (m_benchmark.frameInterval().sampleCount() == 0)
            return std::nullopt;
        const FpsBenchmark::FrameSummary recent =
            m_benchmark.recentFrameSummary(FpsBenchmark::k_historySpan, Clock::now());
        return recent.fps;
    }

    // The share is sampled once a second, so its window is its last ten samples - see
    // CpuUsage::recentAveragePercent.
    std::optional<double> FpsPage::cpuUsageOf(const Reading reading) const
    {
        if (reading != Reading::Stats)
            return aggregateOf(m_benchmark.cpuUsage(), reading);

        return m_benchmark.recentCpuUsage();
    }

    std::optional<double> FpsPage::aggregateOf(const SampleStatistics& value, const Reading reading)
    {
        if (value.sampleCount() == 0)
            return std::nullopt;
        switch (reading)
        {
            case Reading::Last:
                return value.lastValue();
            case Reading::Worst:
                return value.maxValue();
            case Reading::Best:
                return value.minValue();
            case Reading::Stats:
                break;
        }
        noReach("FpsPage: Stats is read over each metric's own window, never off the aggregate");
    }

    std::optional<double> FpsPage::fpsFromMilliseconds(const std::optional<double> milliseconds)
    {
        if (!milliseconds || *milliseconds <= 0.0)
            return std::nullopt;
        return 1000.0 / *milliseconds;
    }
}
