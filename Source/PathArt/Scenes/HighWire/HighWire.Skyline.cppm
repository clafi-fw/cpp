export module ClaFi.PathArt.HighWire.Skyline;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.SceneLayer;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt::HighWire
{
    export void drawDistantRoofs(const Avenue&);

    export void drawSkylineBlock(const Avenue&, float trackY);

    export struct MoonReflection
    {
        explicit MoonReflection(const Avenue&);

        Color light;
        float mirrorDepth;

        [[nodiscard]] float opacity(float depth, float offset) const;
    };

    export void drawAsphalt(const Avenue&, const SceneFrame& ground, const Graphics::PixelPath& asphalt,
        float leftOffset, float rightOffset);
    export void drawRoadSurface(const Avenue&);

    export float skyHalfWidth(const Avenue&);
    export void drawNightStars(const Avenue&, float cycleTime, float top);

    export void drawSky(const Avenue&);
    export void drawSkyHalo(const Avenue&);
    export void drawReflectedDisk(const SceneFrame&, HighWireTheme, FloatPoint center, float radius);

    export class Moon
    {
    public:
        explicit Moon(HighWireTheme, float resolution = 1.0f);
    public:
        void prepare(const Avenue&);
        void draw(const Avenue&);
    private:
        [[nodiscard]] SceneFrame surfaceFrame(const Avenue&);
    private:
        SceneLayer m_surface;
    };

    export class CloudBanks
    {
    public:
        explicit CloudBanks(HighWireTheme);
    public:
        void draw(const Avenue&, double seconds);
    private:
        std::array<SceneLayer, 11> m_layers;
    };
}
