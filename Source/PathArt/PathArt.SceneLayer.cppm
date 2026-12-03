export module ClaFi.PathArt.SceneLayer;

import ClaFi.PathArt.Scene;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    // Stationary artwork kept as pixels for later frames. See PathArt
    export class SceneLayer
    {
    public:
        // Draws the part into the scene's frame, from nothing but the frame.
        using Drawing = void (*)(const SceneFrame&);
    public:
        enum class Sampling { Nearest, Bilinear };
        enum class ZoomDetail
        {
            Automatic,
            Prepared
        };
        // The resolution is the GPU's kept pixels as a fraction of the frame's, a smooth layer's
        // way of trading detail no one sees for fill; the CPU keeps its own pixels whole.
        explicit SceneLayer(Drawing, Sampling = Sampling::Nearest, float resolution = 1.0f);
    public:
        // Keeps the part's pixels for the params, unless they are kept for them already.
        void prepare(const SceneParams&);
        // The kept pixels where they fit the frame, moved by `shift`; else drawn live. See PathArt
        void draw(const SceneFrame&, FloatPoint shift = {}, ZoomDetail = ZoomDetail::Automatic) const;
    private:
        [[nodiscard]] bool drawGpu(const SceneFrame&, FloatPoint shift, ZoomDetail) const;
        [[nodiscard]] bool drawTransformed(const SceneFrame&, const Graphics::Matrix3x2& frameToPixels,
            FloatPoint shift, ZoomDetail) const;
        // A band of rows of the kept pixels, from the first column drawn in it to the last.
        struct Band
        {
            Graphics::Bitmap pixels{};
            FloatPoint at{}; // the top left on the canvas, in pixels
        };
    private:
        Drawing m_drawing;
        Sampling m_sampling;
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
}
