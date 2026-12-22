export module ClaFi.Diagnostic.Benchmark;

import ClaFi.Core.Context.FormContext;

import ClaFi.Core.System.RingBuffer;
import ClaFi.Core.System.UiTypes;

import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::Diagnostic
{
    export using Clock = std::chrono::steady_clock;
    export using TimePoint = Clock::time_point;

    // SampleStatistics

    // Count, last value, minimum, maximum and mean of a series of samples. See Diagnostic
    export class SampleStatistics
    {
    public:
        void reset();
        void addSample(float value);
        [[nodiscard]] int sampleCount() const { return m_sampleCount; }
        [[nodiscard]] float lastValue() const { return m_lastValue; }
        [[nodiscard]] float minValue() const { return m_minValue; }
        [[nodiscard]] float maxValue() const { return m_maxValue; }
        [[nodiscard]] float averageValue() const { return m_averageValue; }
    private:
        int m_sampleCount{ 0 };
        float m_lastValue{ k_maxFloat };
        float m_minValue{ k_maxFloat };
        float m_maxValue{ -1.0f };
        float m_averageValue{ 0.0f };
    };

    // CpuUsage

    // The share of one core this process is taking, sampled once a second at most. See Diagnostic
    export class CpuUsage
    {
    public:
        // Clears all samples and sets the baseline for the first measurement.
        void start();
        // Returns true when at least one second has elapsed and a sample was added.
        bool sampleIfDue(TimePoint now);
        [[nodiscard]] const SampleStatistics& usageStatistics() const { return m_usageStatistics; }
        // Mean of up to ten samples, or nullopt before the first sample.
        [[nodiscard]] std::optional<float> recentAveragePercent() const;
    private:
        using Samples = RingBuffer<float>;
    private:
        static constexpr std::size_t k_recentSampleCapacity{ 10 };
        // A sample taken over a shorter span than this says little: a platform accounts a
        // process's CPU time in steps of its own, and a span near the width of one of those steps
        // reads as a whole core or as none.
        static constexpr std::chrono::nanoseconds k_minSampleInterval{ std::chrono::seconds{ 1 } };
    private:
        std::chrono::nanoseconds m_prevCpuTime{ 0 };
        TimePoint m_prevSampleTime{};
        SampleStatistics m_usageStatistics{};
        Samples m_recentSamples{ k_recentSampleCapacity };
    };

    // FrameExtent

    // How much of what is measured a frame covered. See Diagnostic
    export enum class FrameExtent
    {
        Partial,
        Whole
    };

    // FpsBucket

    // The frames measured inside one slice of the history, held as their totals. See Diagnostic
    export struct FpsBucket
    {
        explicit FpsBucket(TimePoint start);

        // Average paint time for whole frames, or zero when there are none.
        [[nodiscard]] float averagePaintTimeMs() const;
        // Mean time between the starts of successive frames, including partial frames.
        [[nodiscard]] float averageFrameIntervalMs() const;

        TimePoint startedAt{};
        // Of the whole frames alone - see FrameExtent.
        float totalPaintTimeMs{ 0.0f };
        float totalFrameIntervalMs{ 0.0f };
        int frameCount{ 0 };
        int wholeFrameCount{ 0 };
    };

    // FpsBuckets

    export using FpsBuckets = RingBuffer<FpsBucket>;

    // FpsBenchmark

    // Measures frame intervals and the time spent painting whole frames. See Diagnostic
    export class FpsBenchmark
    {
    public:
        // Default time span for the frame chart and recent measurements.
        static constexpr std::chrono::milliseconds k_historySpan{ 2000 };
        // Counts all measured frames and averages paint time over whole frames only.
        struct FrameSummary
        {
            int frameCount{ 0 };
            int wholeFrameCount{ 0 };
            float averagePaintTimeMs{ 0.0f };
            double fps{ 0.0 };
        };
    public:
        FpsBenchmark();
    public:
        /// @brief The size of the scene being measured. A new size resets the aggregates: a frame
        /// time taken at one size says nothing about another.
        void setDimensions(ScaledSize value);
        [[nodiscard]] ScaledSize dimensions() const { return m_dimensions; }
        // Paint times in milliseconds for whole frames.
        [[nodiscard]] const SampleStatistics& paintTime() const { return m_paintTime; }
        // Milliseconds between successive frame starts, including time spent waiting.
        [[nodiscard]] const SampleStatistics& frameInterval() const { return m_frameInterval; }
        [[nodiscard]] const SampleStatistics& cpuUsage() const
            { return m_cpuUsage.usageStatistics(); }
        // Mean process CPU usage over the last ten samples, as a percentage of one core.
        [[nodiscard]] std::optional<float> recentCpuUsage() const
            { return m_cpuUsage.recentAveragePercent(); }
        // Resets CPU samples independently of frame measurements.
        void resetCpuUsage() { m_cpuUsage.start(); }
        [[nodiscard]] const FpsBuckets& buckets() const { return m_buckets; }
        // Clears the frame statistics and keeps the history and timing baseline.
        void reset();
        // Clears frame statistics, history and timing baseline. CPU samples remain available.
        void restart();
        // The next frame sets a new baseline so the pause contributes no frame interval.
        void breakFrameSequence();
        // Times the callback as a whole frame.
        void measureFrame(const std::function<void()>& measuredWork);
        // Records a frame timed by the caller.
        void recordFrame(TimePoint startedAt, TimePoint finishedAt,
            FrameExtent = FrameExtent::Whole);
        // A nonpositive span gives a frame rate of zero. See Diagnostic
        [[nodiscard]] FrameSummary recentFrameSummary(std::chrono::milliseconds span,
            TimePoint now) const;
    private:
        // The slice `startedAt` falls in: the newest one while that is younger than a slice, and
        // a new one after it otherwise.
        [[nodiscard]] FpsBucket& bucketFor(TimePoint startedAt);
    private:
        // Slices of 10 milliseconds, as many as the span takes: the same history whatever the
        // frame rate.
        static constexpr std::chrono::milliseconds k_bucketDuration{ 10 };
        static constexpr std::size_t k_bucketCount{ static_cast<std::size_t>(k_historySpan / k_bucketDuration) };
    private:
        FpsBuckets m_buckets{ k_bucketCount };
        ScaledSize m_dimensions{ 0.0f, 0.0f };
        SampleStatistics m_paintTime{};
        SampleStatistics m_frameInterval{};
        // When the previous frame started, and whether there has been one. An interval is between
        // two frames, so the first one establishes the clock and states nothing.
        TimePoint m_previousFrameStart{};
        bool m_hasPreviousFrame{ false };
        CpuUsage m_cpuUsage{};
    };


//-----------------------------------------------------------------------------


    // SampleStatistics

    // Every default stands at its declaration, so a reset is a fresh value rather than a second
    // statement of the same numbers.
    void SampleStatistics::reset()
    {
        *this = SampleStatistics{};
    }

    void SampleStatistics::addSample(const float value)
    {
        m_lastValue = value;
        ++m_sampleCount;
        m_averageValue += (m_lastValue - m_averageValue) / m_sampleCount;
        m_minValue = std::min(m_minValue, m_lastValue);
        m_maxValue = std::max(m_maxValue, m_lastValue);
    }

    // CpuUsage

    void CpuUsage::start()
    {
        m_prevSampleTime = Clock::now();
        m_prevCpuTime = Platform::processCpuTime();
        m_usageStatistics.reset();
        m_recentSamples.clear();
    }

    bool CpuUsage::sampleIfDue(TimePoint now)
    {
        const std::chrono::nanoseconds sinceSample = now - m_prevSampleTime;
        if (sinceSample < k_minSampleInterval)
            return false;

        const std::chrono::nanoseconds cpuTime = Platform::processCpuTime();
        const std::chrono::nanoseconds cpuStep = cpuTime - m_prevCpuTime;
        m_prevSampleTime = now;
        m_prevCpuTime = cpuTime;

        const float share = static_cast<float>(cpuStep.count())
            / static_cast<float>(sinceSample.count());
        m_usageStatistics.addSample(share * 100.0f);
        m_recentSamples.push_back(share * 100.0f);
        return true;
    }

    std::optional<float> CpuUsage::recentAveragePercent() const
    {
        if (m_recentSamples.empty())
            return std::nullopt;

        float total = 0.0f;
        for (const float sample : m_recentSamples)
            total += sample;
        return total / static_cast<float>(m_recentSamples.size());
    }

    // FpsBucket

    FpsBucket::FpsBucket(TimePoint start)
        :
        startedAt{ start }
    {
    }

    float FpsBucket::averagePaintTimeMs() const
    {
        if (wholeFrameCount == 0)
            return 0.0f;

        return totalPaintTimeMs / wholeFrameCount;
    }

    float FpsBucket::averageFrameIntervalMs() const
    {
        if (frameCount == 0)
            return 0.0f;

        return totalFrameIntervalMs / frameCount;
    }

    // FpsBenchmark

    FpsBenchmark::FpsBenchmark()
    {
        m_cpuUsage.start();
    }

    void FpsBenchmark::setDimensions(ScaledSize value)
    {
        if (m_dimensions == value)
            return;

        m_dimensions = value;
        reset();
    }

    // Keep the frame history and the previous frame start so the chart continues across a reset.
    void FpsBenchmark::reset()
    {
        m_paintTime.reset();
        m_frameInterval.reset();
    }

    void FpsBenchmark::restart()
    {
        reset();
        m_buckets.clear();
        m_hasPreviousFrame = false;
    }

    void FpsBenchmark::breakFrameSequence()
    {
        m_hasPreviousFrame = false;
    }

    void FpsBenchmark::measureFrame(const std::function<void()>& measuredWork)
    {
        const TimePoint startedAt = Clock::now();
        measuredWork();
        recordFrame(startedAt, Clock::now(), FrameExtent::Whole);
    }

    void FpsBenchmark::recordFrame(TimePoint startedAt, TimePoint finishedAt, FrameExtent extent)
    {
        using namespace std::chrono;

        m_cpuUsage.sampleIfDue(finishedAt);

        const TimePoint previousFrameStart = m_previousFrameStart;
        const bool hadPreviousFrame = m_hasPreviousFrame;
        m_previousFrameStart = startedAt;
        m_hasPreviousFrame = true;

        // **The first frame states nothing.** An interval is between two frames, and taking the
        // drawing time for it would report a rate this has never run at.
        if (!hadPreviousFrame)
            return;

        const float durationMs =
            static_cast<float>(duration_cast<microseconds>(finishedAt - startedAt).count())
            / 1000.0f;
        // **Measured start to start**, not end to start. A frame is the whole turn of the loop, and
        // an interval taken from where the drawing finished would leave the drawing out of it.
        const float intervalMs =
            static_cast<float>(duration_cast<microseconds>(startedAt - previousFrameStart).count())
            / 1000.0f;

        const bool whole = extent == FrameExtent::Whole;
        if (whole)
            m_paintTime.addSample(durationMs);
        m_frameInterval.addSample(intervalMs);

        FpsBucket& bucket = bucketFor(startedAt);
        bucket.totalFrameIntervalMs += intervalMs;
        ++bucket.frameCount;
        if (whole)
        {
            bucket.totalPaintTimeMs += durationMs;
            ++bucket.wholeFrameCount;
        }
    }

    FpsBenchmark::FrameSummary FpsBenchmark::recentFrameSummary(
        std::chrono::milliseconds span, TimePoint now) const
    {
        FrameSummary result{};
        const TimePoint since = now - span;
        for (const FpsBucket& bucket : m_buckets)
        {
            if (bucket.startedAt < since)
                continue;
            result.frameCount += bucket.frameCount;
            result.wholeFrameCount += bucket.wholeFrameCount;
            result.averagePaintTimeMs += bucket.totalPaintTimeMs;
        }
        if (result.wholeFrameCount > 0)
            result.averagePaintTimeMs /= static_cast<float>(result.wholeFrameCount);
        if (span.count() > 0)
            result.fps = result.frameCount * 1000.0 / static_cast<double>(span.count());
        return result;
    }

    FpsBucket& FpsBenchmark::bucketFor(TimePoint startedAt)
    {
        using namespace std::chrono;

        if (!m_buckets.empty())
        {
            FpsBucket& lastBucket = m_buckets.back();
            const milliseconds sinceSliceStart =
                duration_cast<milliseconds>(startedAt - lastBucket.startedAt);
            if (sinceSliceStart < k_bucketDuration)
                return lastBucket;
        }

        m_buckets.emplace_back(startedAt);
        return m_buckets.back();
    }
}
