export module ClaFi.PathArt.HighWire.Skyline;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

namespace ClaFi::PathArt::HighWire
{
    using namespace ::ClaFi::Graphics;

    export void drawDistantRoofs(const Avenue&);

    export void drawSkylineBlock(const Avenue&, float trackY);

    export struct CitySky
    {
        Color upper, lower, horizon, base;
        Color diskBottom, innerGlow, cloudShade;
    };

    export CitySky skyColors(HighWireTheme theme);

    export void drawRoadSurface(const Avenue&);

    export void drawNightStars(const Avenue&, float cycleTime);

    export void drawSky(const Avenue&);
}
