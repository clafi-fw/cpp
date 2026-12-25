export module ClaFi.PathArt.HighWire.StreetLights;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

namespace ClaFi::PathArt::HighWire
{
    using namespace ::ClaFi::Graphics;

    export inline constexpr Color k_walkSignalGreen{ 0xFF79DCAC };

    export [[nodiscard]] bool isWalkPhase(float phase);
    export void drawCrosswalkReflections(const Avenue&, const SceneFrame& ground, float phase, float greenStart);

    export struct StreetPole
    {
        float halfWidth;
        Brush brush;
    };

    export void drawLuminaire(const SceneFrame& fixture, float halfWidth, Color emission, const AvenueHaze& haze);

    export [[nodiscard]] StreetPole streetPole(const SceneFrame& post, float halfWidth, int side,
        const AvenueHaze& haze, Color windowLight = {});

    export struct GantryLights
    {
        SceneFrame gantry;
        AvenueHaze haze;
        float phase;
        float greenStart;

        void draw() const;
    };

    export [[nodiscard]] GantryLights drawCrosswalkGantry(const Avenue&, const SceneFrame& ground,
        float phase, float greenStart);
}
