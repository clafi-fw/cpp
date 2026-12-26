export module ClaFi.PathArt.FirefliesEffect;

import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    // Wandering lights scattered across an area. See PathArt
    export struct Fireflies
    {
        float opacity{ 1.0f };
        Color light{ 0xFFFFFFFF }; // the firefly itself
        Color glow{ 0xFFFFFFFF }; // the glow round it, at half its alpha
        int count{ 20 };
        FloatRect area{}; // where the places lie
        float size{ 1.0f }; // of a firefly and its wandering, below 1 for a swarm further off
        float seed{ 0.0f }; // shifts where the fireflies are and when each blinks
        bool blink{ true }; // blink twice a cycle, or shine steadily when false
        int driftSteps{}; // light spacings traveled per cycle, positive to the right
    };

    export using FireflyTile = ParticleTile<std::optional<FloatPoint>>;
    export void drawFireflies(const SceneFrame&, float cycleTime, const Fireflies&,
        FireflyTile* = nullptr, IntSize grid = { 1, 1 });
}
