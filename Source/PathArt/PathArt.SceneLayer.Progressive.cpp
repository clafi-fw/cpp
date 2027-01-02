module ClaFi.PathArt.SceneLayer;

import ClaFi.PathArt.SceneHelpers;
import ClaFi.PathArt.Scene;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    using namespace ::ClaFi::Graphics;

    namespace
    {
        using DetailTask = std::packaged_task<std::unique_ptr<SceneLayer>()>;

        class LayerWorkers
        {
        public:
            LayerWorkers();
            ~LayerWorkers();
        public:
            void submit(const std::shared_ptr<DetailTask>&);
        private:
            void run(std::stop_token);
        private:
            std::mutex m_mutex{};
            std::condition_variable_any m_wake{};
            std::deque<std::weak_ptr<DetailTask>> m_queue{};
            std::vector<std::jthread> m_threads{};
        };

        LayerWorkers::LayerWorkers()
        {
            const unsigned workers = std::thread::hardware_concurrency() >= 4 ? 2 : 1;
            for (unsigned i = 0; i < workers; ++i)
            {
                m_threads.emplace_back([this](std::stop_token stop) {
                    run(stop);
                });
            }
        }

        LayerWorkers::~LayerWorkers()
        {
            for (std::jthread& thread : m_threads)
            {
                thread.request_stop();
            }
        }

        void LayerWorkers::submit(const std::shared_ptr<DetailTask>& task)
        {
            {
                std::lock_guard lock{ m_mutex };
                std::erase_if(m_queue, [](const auto& entry) {
                    return entry.expired();
                });
                m_queue.emplace_back(task);
            }
            m_wake.notify_one();
        }

        void LayerWorkers::run(const std::stop_token stop)
        {
            while (!stop.stop_requested())
            {
                std::shared_ptr<DetailTask> task;
                {
                    std::unique_lock lock{ m_mutex };
                    m_wake.wait(lock, stop, [this] {
                        return !m_queue.empty();
                    });
                    if (stop.stop_requested())
                    {
                        return;
                    }
                    task = m_queue.front().lock();
                    m_queue.pop_front();
                }
                if (task)
                {
                    (*task)();
                }
            }
        }

        struct DetailCoverage
        {
            std::vector<IntRect> sharp{};
            std::vector<IntRect> preview{};
        };

        // Split at device pixel centers so translucent layers are composited once along a rotated edge.
        DetailCoverage detailCoverage(const FloatRect& bounds, const Matrix3x2& toDevice, const IntSize size)
        {
            std::array<FloatPoint, k_cornersNum> corners = bounds.corners();
            for (FloatPoint& corner : corners)
                corner = toDevice.transform(corner);
            DetailCoverage coverage;
            const auto append = [&](const int top, const int bottom, const int left, const int right) {
                if (left < right)
                {
                    coverage.sharp.emplace_back(left, top, right, bottom);
                }
                if (left > 0)
                {
                    coverage.preview.emplace_back(0, top, left, bottom);
                }
                if (right < size.x)
                {
                    coverage.preview.emplace_back(right, top, size.x, bottom);
                }
            };
            int top{};
            int left{};
            int right{};
            for (int row = 0; row < size.y; ++row)
            {
                const double y = row + .5;
                double first = size.x;
                double last = 0;
                FloatPoint a = corners.back();
                for (const FloatPoint b : corners)
                {
                    if ((a.y > y) != (b.y > y))
                    {
                        const double x = a.x + (y - a.y) * (b.x - a.x) / (b.y - a.y);
                        first = std::min(first, x);
                        last = std::max(last, x);
                    }
                    a = b;
                }
                const int end = static_cast<int>(std::clamp(std::ceil(last - .5), 0.0, static_cast<double>(size.x)));
                const int begin = static_cast<int>(std::clamp(std::ceil(first - .5), 0.0, static_cast<double>(end)));
                const int nextLeft = begin == end ? 0 : begin;
                const int nextRight = begin == end ? 0 : end;
                if (nextLeft != left || nextRight != right)
                {
                    if (row > top)
                    {
                        append(top, row, left, right);
                    }
                    top = row;
                    left = nextLeft;
                    right = nextRight;
                }
            }
            if (top < size.y)
            {
                append(top, size.y, left, right);
            }
            return coverage;
        }

        class DeviceClip
        {
        public:
            DeviceClip(Canvas&, std::span<const IntRect> rectangles);
            ~DeviceClip();
            DeviceClip(const DeviceClip&) = delete;
            DeviceClip& operator=(const DeviceClip&) = delete;
        private:
            IBackend& m_backend;
        };

        DeviceClip::DeviceClip(Canvas& canvas, const std::span<const IntRect> rectangles)
            : m_backend{ *canvas.backend() }
        {
            PixelPath mask;
            if (rectangles.size() > 1)
            {
                for (const IntRect& rect : rectangles)
                {
                    const FloatRect box = rect.toFloat();
                    mask.addRect(box);
                }
            }
            m_backend.resetTransform();
            if (rectangles.size() == 1)
                m_backend.pushClip(rectangles.front().toFloat());
            else
                m_backend.pushClip(mask);
            m_backend.setTransform(canvas.transform());
        }

        DeviceClip::~DeviceClip()
        {
            m_backend.popClip();
        }

    }

    // The inverse of the camera maps all four pane corners into the layer, including camera roll.
    FloatRect visibleLayerBounds(const Matrix3x2& layerToCanvas, const FloatRect& pane)
    {
        const float determinant = layerToCanvas.determinant();
        if (determinant == 0 || pane.empty())
        {
            return {};
        }
        const Matrix3x2 inverse = layerToCanvas.inverseAxes();
        const FloatPoint center = inverse.transformVector(pane.center() - FloatPoint{ layerToCanvas.e, layerToCanvas.f });
        const FloatPoint half = pane.dimensions() * .5f;
        return FloatRect::FromCenter(center, inverse.transformExtent(half));
    }

    ProgressiveSceneLayer::ProgressiveSceneLayer(const SceneLayer::Drawing drawing, const float resolution)
        :
        m_drawing{ drawing },
        m_resolution{ std::clamp(resolution, .05f, 1.0f) },
        m_preview{ drawing, SceneLayer::Sampling::Bilinear, m_resolution * .25f, SceneLayer::Extent::Artwork }
    {
    }

    void ProgressiveSceneLayer::prepare(const SceneParams& params)
    {
        if (m_params == params)
        {
            return;
        }
        m_task.reset();
        m_result = {};
        m_cpuDetail.reset();
        m_deviceDetail = {};
        m_ready = {};
        m_requested = {};
        m_lastVisible = {};
        m_velocity = {};
        m_retryAfter = {};
        m_preview.prepare(params);
        m_params = params;
    }

    static float detailScale(const float density)
    {
        // Half-octaves let small changes in camera scale reuse the same pixels.
        return std::exp2(std::round(2 * std::log2(density)) * .5f);
    }

    static FloatRect detailBounds(const FloatRect& layer, const FloatRect& visible,
        const FloatRect& ahead, const float scale)
    {
        const FloatRect padded = ahead.inflated(visible.width() * .15f + 2 / scale, visible.height() * .15f + 2 / scale);
        return FloatRect::intersection(layer, padded);
    }

    void ProgressiveSceneLayer::cacheView(const SceneFrame& frame, const FloatRect& pane)
    {
        if (!m_preview.cacheOnDevice(frame))
        {
            return;
        }
        const FloatRect layer = FloatRect::FromSize({ frame.width, frame.height });
        const FloatRect visible = FloatRect::intersection(layer, visibleLayerBounds(frame.toCanvas, pane));
        const float density = (frame.canvas.transform() * frame.toCanvas).getScaleFactor();
        if (!visible.empty() && density > 0 && std::isfinite(density))
        {
            const float scale = detailScale(density);
            prepareDeviceDetail(frame, { detailBounds(layer, visible, visible, scale), scale });
        }
    }

    void ProgressiveSceneLayer::draw(const SceneFrame& frame, const FloatPoint shift, LayerView& view)
    {
        if (view.previewOnly)
        {
            view.detailReady = false;
            m_preview.draw(frame, shift, SceneLayer::ZoomDetail::Prepared);
            return;
        }
        const Matrix3x2 placement = frame.toCanvas * Matrix3x2::Translation(shift);
        const FloatRect layer = FloatRect::FromSize({ frame.width, frame.height });
        const FloatRect visible = FloatRect::intersection(layer, visibleLayerBounds(placement, view.pane));
        if (visible.empty())
        {
            return;
        }
        const float density = (frame.canvas.transform() * placement).getScaleFactor();
        if (!m_params || m_params->backend != frame.canvas.backend()->type()
            || m_params->bounds.dimensions() != layer.dimensions() || density <= 0 || !std::isfinite(density))
        {
            view.detailReady = false;
            m_preview.draw(frame, shift, SceneLayer::ZoomDetail::Prepared);
            return;
        }
        const bool first = m_lastVisible.empty();
        const float elapsed = std::chrono::duration<float>(view.sampledAt - m_lastSample).count();
        const bool continuous = !first && elapsed > 0 && elapsed < .25f;
        const FloatPoint velocity = continuous ? (visible.center() - m_lastVisible.center()) * (1 / elapsed) : FloatPoint{};
        const FloatPoint change = velocity - m_velocity;
        const bool predictable = continuous && std::abs(change.x) < visible.width() * .2f + std::abs(velocity.x) * .5f
            && std::abs(change.y) < visible.height() * .2f + std::abs(velocity.y) * .5f
            && std::abs(visible.width() - m_lastVisible.width()) < visible.width() * .025f
            && std::abs(visible.height() - m_lastVisible.height()) < visible.height() * .025f;
        m_lastVisible = visible;
        m_lastSample = view.sampledAt;
        m_velocity = velocity;

        const float scale = detailScale(density);
        const float lookAheadSeconds = view.interacting ? .2f : .3f;
        const float leadX = predictable ? std::clamp(velocity.x * lookAheadSeconds, -visible.width() * .5f, visible.width() * .5f) : 0;
        const float leadY = predictable ? std::clamp(velocity.y * lookAheadSeconds, -visible.height() * .5f, visible.height() * .5f) : 0;
        FloatRect ahead = visible;
        ahead.unionWith(FloatRect::FromDimensions(visible.topLeft() + FloatPoint{ leadX, leadY }, visible.dimensions()));
        ahead.intersectWith(layer);
        const bool cpu = frame.canvas.backend()->type() == BackendType::Cpu;
        if (cpu)
        {
            collectDetail(visible, scale);
        }
        const bool needsDetail = m_ready.scale != scale || !m_ready.covers(ahead);
        // Finish a window that's still on screen. A jump can replace a queued window entirely out of sight.
        if (needsDetail && view.sampledAt >= m_retryAfter && (!m_task || !m_requested.bounds.intersects(visible)))
        {
            const DetailWindow next{ detailBounds(layer, visible, ahead, scale), scale };
            if (cpu)
            {
                queueDetail(frame, next);
            }
            else if (!first && view.deviceBuildAvailable
                && frame.canvas.backend()->type() == BackendType::Direct2D)
            {
                view.deviceBuildAvailable = false;
                if (!prepareDeviceDetail(frame, next))
                {
                    m_retryAfter = view.sampledAt + std::chrono::seconds(1);
                }
            }
        }
        if (m_ready.covers(visible))
        {
            if (m_ready.scale != scale || m_task)
            {
                view.detailReady = false;
            }
            if (cpu && m_cpuDetail)
            {
                m_cpuDetail->draw(frame, shift, SceneLayer::ZoomDetail::Prepared);
                return;
            }
            if (!cpu && drawDeviceDetail(frame, placement))
            {
                return;
            }
        }
        view.detailReady = false;
        if (m_ready.bounds.intersects(visible) && drawPartialDetail(frame, shift, placement))
        {
            return;
        }
        m_preview.draw(frame, shift, SceneLayer::ZoomDetail::Prepared);
    }

    bool ProgressiveSceneLayer::DetailWindow::covers(const FloatRect& area) const
    {
        return bounds.containsRect(area);
    }

    void ProgressiveSceneLayer::queueDetail(const SceneFrame& frame, const DetailWindow& next)
    {
        const SceneParams params{ FloatRect::FromSize({ frame.width, frame.height }),
            Matrix3x2::Scale(next.scale), BackendType::Cpu };
        // The worker owns its input and result even if the scene or its window has already closed.
        auto task = std::make_shared<DetailTask>([drawing = m_drawing, resolution = m_resolution, params, next] {
            auto detail = std::make_unique<SceneLayer>(drawing, SceneLayer::Sampling::Bilinear, resolution, SceneLayer::Extent::Artwork);
            detail->prepareRegion(params, &next.bounds);
            return detail;
        });
        m_result = task->get_future();
        m_task = task;
        m_requested = next;
        static LayerWorkers workers;
        workers.submit(task);
    }

    void ProgressiveSceneLayer::collectDetail(const FloatRect& visible, const float scale)
    {
        if (!m_task || m_result.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
        {
            return;
        }
        m_task.reset();
        try
        {
            std::unique_ptr<SceneLayer> finished = m_result.get();
            const FloatRect covered = FloatRect::intersection(visible, m_requested.bounds);
            const FloatRect previous = FloatRect::intersection(visible, m_ready.bounds);
            if (!covered.empty() && (previous.empty() || (m_requested.scale == scale
                && (m_ready.scale != scale || static_cast<float>(covered.area()) >= static_cast<float>(previous.area())))))
            {
                m_cpuDetail = std::move(finished);
                m_ready = m_requested;
            }
        }
        catch (const std::exception&)
        {
            m_retryAfter = m_lastSample + std::chrono::seconds(1);
        }
    }

    bool ProgressiveSceneLayer::drawPartialDetail(const SceneFrame& frame, const FloatPoint shift, const Matrix3x2& placement)
    {
        const Matrix3x2& transform = frame.canvas.transform();
        // Leave the outer texel to the preview where bilinear sampling would reach beyond the HD window.
        const FloatRect interior = m_ready.bounds.inflated(-1 / (m_ready.scale * m_resolution));
        if (interior.empty())
            return false;
        const DetailCoverage coverage = detailCoverage(interior, transform * placement, frame.canvas.backend()->size());
        if (coverage.sharp.empty())
            return false;
        if (m_cpuDetail)
        {
            const Matrix3x2 moved = transform * frame.toCanvas;
            if (!m_cpuDetail->drawTransformed(frame, moved, shift, SceneLayer::ZoomDetail::Prepared, coverage.sharp))
                return false;
            if (!coverage.preview.empty() && !m_preview.drawTransformed(frame, moved, shift, SceneLayer::ZoomDetail::Prepared, coverage.preview))
            {
                for (const IntRect& rect : coverage.preview)
                {
                    const DeviceClip clip{ frame.canvas, std::span{ &rect, 1 } };
                    m_preview.draw(frame, shift, SceneLayer::ZoomDetail::Prepared);
                }
            }
        }
        else
        {
            {
                const DeviceClip clip{ frame.canvas, coverage.sharp };
                if (!drawDeviceDetail(frame, placement))
                    return false;
            }
            if (!coverage.preview.empty())
            {
                const DeviceClip clip{ frame.canvas, coverage.preview };
                m_preview.draw(frame, shift, SceneLayer::ZoomDetail::Prepared);
            }
        }
        return true;
    }

    bool ProgressiveSceneLayer::prepareDeviceDetail(const SceneFrame& frame, const DetailWindow& next)
    {
        const float pixels = next.scale * m_resolution;
        // Keep the detail window on the scene's pixel grid as the camera moves its edges.
        DetailWindow aligned = next;
        const FloatPoint corner = (next.bounds.topLeft() * pixels).floored() / pixels;
        aligned.bounds.left = corner.x;
        aligned.bounds.top = corner.y;
        const std::optional<IntSize> size = checkedCacheSize(aligned.bounds.dimensions() * pixels);
        if (!size)
        {
            return false;
        }
        const Matrix3x2 toPixels = Matrix3x2::Scale(pixels) * Matrix3x2::Translation(-aligned.bounds.left, -aligned.bounds.top);
        auto drawing = frame.canvas.backend()->cacheDrawing(*size,
            [&](std::unique_ptr<IBackend> target) {
                Canvas canvas{ std::move(target) };
                m_drawing({ canvas, frame.width, frame.height, frame.unit, toPixels });
            });
        if (!drawing)
        {
            return false;
        }
        m_deviceDetail = std::move(drawing);
        m_ready = aligned;
        return true;
    }

    bool ProgressiveSceneLayer::drawDeviceDetail(const SceneFrame& frame, const Matrix3x2& placement)
    {
        const Matrix3x2 fromPixels = placement * Matrix3x2::Translation(m_ready.bounds.topLeft())
            * Matrix3x2::Scale(1 / (m_ready.scale * m_resolution));
        if (m_deviceDetail && m_deviceDetail(*frame.canvas.backend(), fromPixels))
        {
            return true;
        }
        m_deviceDetail = {};
        m_ready = {};
        return false;
    }
}
