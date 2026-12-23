export module ClaFi.PathArt.HighWire.Skyline;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

namespace ClaFi::PathArt::HighWire
{
    using namespace ::ClaFi::Graphics;

    export void drawDistantRoofs(const Avenue&);

    export LinearGradient riverGradient(HighWireTheme theme, const AvenueHaze&, float farBankY, float nearBankY);

    export void drawRoadSurface(const Avenue&);

    export void drawStreetWindowReflection(const SceneFrame& frame, const Avenue&, const Building&,
        const PixelPath& panes, float lowestSill, Color glass);

    export void drawNightSky(const Avenue&, float cycleTime);

    export void drawSky(const Avenue&);
}
