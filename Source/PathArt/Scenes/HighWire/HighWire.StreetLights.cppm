export module ClaFi.PathArt.HighWire.StreetLights;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

namespace ClaFi::PathArt::HighWire
{
    using namespace ::ClaFi::Graphics;

    export inline constexpr CitySwatch k_walkSignalGreen{ 0xFF79DCAC };

    export struct LampLight
    {
        Color lens;
        Color halo;
    };

    export [[nodiscard]] LampLight lampLight(Color emission, float intensity, float presence);
    export void drawLampHalo(const SceneFrame& frame, FloatPoint center, FloatPoint reach, float rim, Color halo);
    export void drawLampBulb(const SceneFrame& frame, float halfWidth, float lensHalfHeight,
        Color emission, float haloOpacity);

    export [[nodiscard]] float walkSignalBrightness(float phase);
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
