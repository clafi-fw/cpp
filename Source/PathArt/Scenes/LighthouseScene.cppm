export module ClaFi.PathArt.LighthouseScene;

import ClaFi.PathArt.Scene;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.PathArt.SceneLayer;
import ClaFi.PathArt.WaterReflection;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    export class LighthouseScene : public Scene
    {
    public:
        [[nodiscard]] std::wstring_view name() const override { return L"Lighthouse"; }
        [[nodiscard]] SceneBenchmark benchmark() const override;
        void drawIcon(Graphics::Canvas&, const FloatRect& bounds) const override;
        [[nodiscard]] SceneReadoutColors readoutColors() const override;
        void prepare(const SceneParams&) override;
        void draw(Graphics::Canvas&, const FloatRect& bounds, SceneTime) override;
    private:
        static void drawBackdrop(const SceneFrame&);
        static void drawForeground(const SceneFrame&);
    private:
        SceneLayer m_backdrop{ drawBackdrop };
        SceneLayer m_foreground{ drawForeground };
        WaterReflection m_reflection{};
    };
}
