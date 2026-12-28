export module ClaFi.PathArt.HighWire.Skyline;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.SceneLayer;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt::HighWire
{
    export void drawDistantRoofs(const Avenue&);

    export void drawSkylineBlock(const Avenue&, float trackY);

    export struct CitySky
    {
        Color upper, lower, horizon, base;
        Color diskBottom, innerGlow, cloudShade;
    };

    export CitySky skyColors(HighWireTheme theme);

    export void drawRoadSurface(const Avenue&);

    export float skyHalfWidth(const Avenue&);
    export void drawNightStars(const Avenue&, float cycleTime, float top);

    export float skyBottom(const Avenue&);
    export void drawSky(const Avenue&);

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
