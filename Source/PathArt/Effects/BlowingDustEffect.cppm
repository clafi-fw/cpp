export module ClaFi.PathArt.BlowingDustEffect;

import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    // Streaks of dust blown leftward in gusts and eddies, two to five widths a cycle at pace 1.
    export struct BlowingDust
    {
        float opacity{ 1.0f };
        Color color1{ 0xFFFFFFFF }; // one end of the range a streak's color is picked from
        Color color2{ 0xFFFFFFFF }; // the other end
        int count{ 200 };
        float pace{ 1.0f }; // times the usual speed, rounded to whole widths a cycle
        float seed{ 0.0f }; // shifts where the streaks are, so two sets over one frame differ
    };

    export struct DustStreak
    {
        FloatPoint center;
        FloatPoint tip;
    };

    export using DustTile = ParticleTile<DustStreak>;
    export void drawBlowingDust(const SceneFrame&, float cycleTime, const BlowingDust&,
        DustTile* = nullptr, IntSize grid = { 1, 1 });

    export using DustParticleDrawing = std::function<void(FloatPoint center, float age, int index)>;
    // Travel is in frame pixels per cycle, positive to the right. Age runs from 0 to 1.
    export void drawBlowingDust(const SceneFrame&, float cycleTime, int count, float seed,
        float travelPerCycle, const DustParticleDrawing& drawParticle);
}
