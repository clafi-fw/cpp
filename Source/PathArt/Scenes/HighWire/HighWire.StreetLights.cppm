export module ClaFi.PathArt.HighWire.StreetLights;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

namespace ClaFi::PathArt::HighWire
{
    using namespace ::ClaFi::Graphics;

    export inline constexpr CitySwatch k_walkSignalGreen{ 0xFF79DCAC };

    export [[nodiscard]] bool isWalkPhase(float phase);
    export void drawCrosswalkReflections(const Avenue&, const SceneFrame& ground, float phase, float greenStart);

    export void drawStreetLamps(const Avenue&, const SceneFrame& ground, float depth);

    export struct GantryLights
    {
        SceneFrame gantry;
        AtmosphericHaze haze;
        float phase;
        float greenStart;

        void draw() const;
    };

    export [[nodiscard]] GantryLights drawCrosswalkGantry(const Avenue&, const SceneFrame& ground,
        float phase, float greenStart);
}
