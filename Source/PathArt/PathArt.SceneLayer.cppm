export module ClaFi.PathArt.SceneLayer;

import ClaFi.PathArt.Scene;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    [[nodiscard]] FloatRect visibleLayerBounds(const Graphics::Matrix3x2& layerToCanvas, const FloatRect& pane);
    [[nodiscard]] std::optional<IntSize> checkedCacheSize(FloatSize size);

    // Stationary artwork kept as pixels for later frames. See PathArt
    export class SceneLayer
    {
        friend class ProgressiveSceneLayer;
    public:
        // Draws the part into the scene's frame, from nothing but the frame.
        using Drawing = void (*)(const SceneFrame&);
    public:
        enum class Sampling { Nearest, Bilinear };
        enum class Extent { Frame, Artwork };
        enum class ZoomDetail
        {
            Automatic,
            Prepared
        };
        // A resolution of .5 keeps one pixel for every two along each axis.
        explicit SceneLayer(Drawing, Sampling = Sampling::Nearest, float resolution = 1.0f, Extent = Extent::Frame);
    public:
        // Keeps the part's pixels for the params, unless they are kept for them already.
        void prepare(const SceneParams&);
        // Returns true if this call built the prepared bitmap without drawing it to the frame. See PathArt
        [[nodiscard]] bool cacheOnDevice(const SceneFrame&) const;
        // The kept pixels where they fit the frame, moved by `shift`; else drawn live. See PathArt
        void draw(const SceneFrame&, FloatPoint shift = {}, ZoomDetail = ZoomDetail::Automatic) const;
    private:
        void prepareRegion(const SceneParams&, const FloatRect* region);
        [[nodiscard]] IntRect artworkBounds(IntSize, const Graphics::Matrix3x2&, const FloatRect&) const;
        [[nodiscard]] bool drawGpu(const SceneFrame&, FloatPoint shift, ZoomDetail, bool cacheOnly = false) const;
        [[nodiscard]] bool drawTransformed(const SceneFrame&, const Graphics::Matrix3x2& frameToPixels,
            FloatPoint shift, ZoomDetail, std::span<const IntRect> clips = {}) const;
        // One rectangle of kept pixels. A wide gap can split a row band in two.
        struct Band
        {
            Graphics::Bitmap pixels{};
            FloatPoint at{}; // the top left on the canvas, in pixels
        };
    private:
        Drawing m_drawing;
        Sampling m_sampling;
        Extent m_extent;
        float m_resolution{ 1.0f };
        std::vector<Band> m_bands{};
        Graphics::Matrix3x2 m_sceneToPixels{}; // the mapping the pixels were drawn through
        FloatPoint m_frameSize{}; // the width and height of the frame they were drawn for
        bool m_kept{ false };
        mutable Graphics::IBackend::CachedDrawing m_gpuDrawing{};
        mutable Graphics::IBackend::CachedDrawing m_gpuCloseup{};
        mutable FloatRect m_closeupBounds{};
        bool m_gpuPrepared{ false };
    };

    // Share one device build allowance across all layers in the paint pass. See PathArt
    export struct LayerView
    {
        FloatRect pane{};
        std::chrono::steady_clock::time_point sampledAt{};
        bool interacting{};
        bool previewOnly{};
        bool deviceBuildAvailable{ true };
        bool detailReady{ true }; // Every visible layer has finished preparing detail for this paint.
    };

    // A whole-scene preview and a sharper window that follows the camera. See PathArt
    export class ProgressiveSceneLayer
    {
    public:
        explicit ProgressiveSceneLayer(SceneLayer::Drawing, float resolution = 1.0f);
    public:
        void prepare(const SceneParams&);
        // Builds the preview and visible detail on a cache builder before the first paint.
        void cacheView(const SceneFrame&, const FloatRect& pane);
        void draw(const SceneFrame&, FloatPoint shift, LayerView&);
    private:
        struct DetailWindow
        {
            FloatRect bounds{};
            float scale{};
            bool covers(const FloatRect&) const;
        };
        using DetailTask = std::packaged_task<std::unique_ptr<SceneLayer>()>;
    private:
        void queueDetail(const SceneFrame&, const DetailWindow&);
        void collectDetail(const FloatRect& visible, float scale);
        bool drawPartialDetail(const SceneFrame&, FloatPoint shift, const Graphics::Matrix3x2& placement);
        bool prepareDeviceDetail(const SceneFrame&, const DetailWindow&);
        bool drawDeviceDetail(const SceneFrame&, const Graphics::Matrix3x2& placement);
    private:
        SceneLayer::Drawing m_drawing;
        float m_resolution;
        SceneLayer m_preview;
        std::optional<SceneParams> m_params{};
        DetailWindow m_ready{};
        DetailWindow m_requested{};
        std::shared_ptr<DetailTask> m_task{};
        std::future<std::unique_ptr<SceneLayer>> m_result{};
        std::unique_ptr<SceneLayer> m_cpuDetail{};
        Graphics::IBackend::CachedDrawing m_deviceDetail{};
        FloatRect m_lastVisible{};
        FloatPoint m_velocity{};
        std::chrono::steady_clock::time_point m_lastSample{};
        std::chrono::steady_clock::time_point m_retryAfter{};
    };
}
