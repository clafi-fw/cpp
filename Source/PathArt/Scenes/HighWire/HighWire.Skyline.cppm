export module ClaFi.PathArt.HighWire.Skyline;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.SceneLayer;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt::HighWire
{
    export void drawDistantRoofs(const Avenue&);

    export void drawSkylineBlock(const Avenue&, float trackY);

    export struct CitySky
    {
        Color upper, lower, horizon, base;
        Color stoneLight;
        // The disk and halo share one color. Its alpha sets the halo's share of the light.
        Color diskLight;
        Color cloudShade;
    };

    export CitySky skyColors(HighWireTheme theme);

    export void drawRoadSurface(const Avenue&);

    export float skyHalfWidth(const Avenue&);
    export void drawNightStars(const Avenue&, float cycleTime, float top);

    export void drawSky(const Avenue&);
    export void drawSkyHalo(const Avenue&);
    export void drawReflectedDisk(const SceneFrame&, HighWireTheme, FloatPoint center, float radius);

    export class Moon
    {
    public:
        explicit Moon(HighWireTheme);
    public:
        void draw(const Avenue&);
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
