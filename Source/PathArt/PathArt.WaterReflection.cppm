export module ClaFi.PathArt.WaterReflection;

import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    using namespace ::ClaFi::Graphics;

    // How the water breaks a reflection: each row shifted sideways, more toward the viewer.
    export struct Ripples
    {
        float top; // the water's highest row in the frame, where the shifts are least
        float farReach; // how far the ripple moves a row at `top`, in units of the frame
        float nearReach; // how far it moves the frame's bottom row
        float cycleTime; // the ripples run a whole number of times a cycle
        float opacity; // how much of the water's color the reflection covers
        float shadingDepth{ 0.18f }; // the share of opacity lost on the darkest ripple rows
    };

    // How far the ripples move row `y` of the frame sideways, in its pixels. See PathArt
    export [[nodiscard]] float rippleShiftAt(const Ripples&, const SceneFrame&, float y);

    export void drawWaterSparkle(const SceneFrame&, const Ripples&, FloatPoint center,
        float halfWidth, float thickness, Color);
    // The curved water fleck and its optional halo, painted at the scene's size and opacity.
    export void paintWaterFleck(const SceneFrame&, FloatPoint center, float halfWidth, float thickness,
        float phase, Color ink, bool glowing, const Ripples* ripples = nullptr);
    export void drawGlitterPathGlow(const SceneFrame&, FloatPoint far, FloatPoint near, Color glow);
    export void drawGlitterPath(const SceneFrame&, const Ripples&, FloatPoint far, FloatPoint near,
        Color glow, Color sparkle);
    export using WaterSparkleShape = std::function<PixelPath(float halfWidth, float thickness, int index)>;
    export void drawGlitterPathSource(const SceneFrame&, float cycleTime, FloatPoint far, FloatPoint near,
        Color glow, Color sparkle, const WaterSparkleShape& shape);
    // Draws each sparkle at its place along the trail, from the far end (0) to the near end (1).
    export using WaterSparkleDrawing = std::function<void(FloatPoint center, float along, int index)>;
    export void drawGlitterPathSource(const SceneFrame&, FloatPoint far, FloatPoint near, Color glow,
        int sparkleCount, const WaterSparkleDrawing& drawSparkle);

    // What a scene shows mirrored in its water, laid into the water in rippling rows. See PathArt
    export class WaterReflection
    {
    public:
        // Draws parts of the scene as the water shows them, into the frame.
        using Drawing = std::function<void(const SceneFrame&)>;
    public:
        WaterReflection();
        WaterReflection(const WaterReflection&) = delete;
        WaterReflection& operator=(const WaterReflection&) = delete;
        ~WaterReflection();
    public:
        // Drops the kept pixels, for a scene whose still parts or water have changed.
        void forget();
        // `still` is drawn once and kept, `moving` every frame; `still` may be empty. See PathArt
        void draw(const SceneFrame&, const PixelPath& water, const Drawing& still,
            const Drawing& moving, const Ripples&);
    private:
        // The first and the last column the water covers in a row; first past last where it
        // covers none.
        struct ColumnSpan
        {
            int first;
            int last;
        };
    private:
        // The CPU backend's way: the mirror on a canvas of its own, its rows shifted in memory.
        void drawRows(const SceneFrame&, const PixelPath& water, const Drawing& still,
            const Drawing& moving, const Ripples&);
        // Every other backend's: the mirror in kept images, laid into the water strip by strip.
        void drawStrips(const SceneFrame&, const PixelPath& water, const Drawing& still,
            const Drawing& moving, const Ripples&);
        void keep(const SceneFrame&, const PixelPath& water, const Drawing& still, float top,
            IntSize size);
    private:
        std::unique_ptr<Canvas> m_mirrorCanvas{}; // where each frame's reflection is drawn
        Bitmap m_still{}; // what `still` drew, from the water's top row down
        Bitmap m_rippled{}; // the frame's reflection as it is laid into the water
        std::vector<ColumnSpan> m_waterSpans{}; // one for each row
        std::vector<std::uint8_t> m_waterCoverage{}; // the water's share of each pixel, 0 to 255
        IntRect m_waterBounds{};
        std::size_t m_coveredPixels{};
        IntSize m_keptSize{};
        float m_keptTop{};
        bool m_kept{ false };
        bool m_stillImageKept{ false }; // whether the surface's still image holds `still`
    };
}
