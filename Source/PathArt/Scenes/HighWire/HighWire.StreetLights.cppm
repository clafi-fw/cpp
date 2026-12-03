export module ClaFi.PathArt.HighWire.StreetLights;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

namespace ClaFi::PathArt::HighWire
{
    using namespace ::ClaFi::Graphics;

    export void drawLuminaire(const SceneFrame& fixture, float halfWidth, Color light);

    export LinearGradient streetPoleGradient(float halfWidth, int side);

    export void drawCrosswalkGantry(const Avenue&, const SceneFrame& ground, float phase, float greenStart);
}
