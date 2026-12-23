export module ClaFi.PathArt.HighWire.StreetLights;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

namespace ClaFi::PathArt::HighWire
{
    using namespace ::ClaFi::Graphics;

    export struct StreetPole
    {
        float halfWidth;
        Brush brush;
    };

    export void drawLuminaire(const SceneFrame& fixture, float halfWidth, Color emission, const AvenueHaze& haze);

    export [[nodiscard]] StreetPole streetPole(const SceneFrame& post, float halfWidth, int side, const AvenueHaze& haze);

    export void drawCrosswalkGantry(const Avenue&, const SceneFrame& ground, float phase, float greenStart);
}
