export module ClaFi.PathArt.ClockworkScene;

import ClaFi.PathArt.Scene;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.PathArt.SceneLayer;
import ClaFi.Core.DomEngine_Dt;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    // A pendulum escapement ticks a train of brass and copper gears. See PathArt
    export class ClockworkScene : public Scene
    {
    public:
        [[nodiscard]] std::wstring_view name() const override { return L"Clockwork"; }
        [[nodiscard]] bool offersPlaybackResume() const override { return true; }
        [[nodiscard]] SceneBenchmark benchmark() const override;
        [[nodiscard]] static Dom::Dt::Section viewSchema();
        void prepare(const SceneParams&) override;
        void draw(Graphics::Canvas&, const FloatRect& bounds, SceneTime) override;
        void drawIcon(Graphics::Canvas&, const FloatRect& bounds) const override;
        [[nodiscard]] SceneReadoutColors readoutColors() const override;
    private:
        static void drawPlate(const SceneFrame&);
        static void drawPipes(const SceneFrame&);
        static void drawSteamAndNeedle(const SceneFrame&, FloatPoint center, float size,
            float cycleTime, float safetyPressureChange);
    private:
        SceneLayer m_plate{ drawPlate };
        SceneLayer m_pipes{ drawPipes };
    };
}
