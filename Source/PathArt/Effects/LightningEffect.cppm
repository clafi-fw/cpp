export module ClaFi.PathArt.LightningEffect;

import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.System.UiTypes;

namespace ClaFi::PathArt
{
    // A flickering bolt and a sky flash three times per cycle.
    export struct Lightning
    {
        float strength{ 1.0f };
        Color color{ 0xFFFFFFFF };
        bool fadesAtEdges{};
    };

    export void drawLightning(const SceneFrame&, float cycleTime, const Lightning&);
}
