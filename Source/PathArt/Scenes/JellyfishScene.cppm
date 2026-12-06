export module ClaFi.PathArt.JellyfishScene;

import ClaFi.PathArt.Scene;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.PathArt.SceneLayer;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    export class JellyfishScene : public Scene
    {
    public:
        [[nodiscard]] std::wstring_view name() const override { return L"Jellyfish"; }
        [[nodiscard]] SceneBenchmark benchmark() const override;
        [[nodiscard]] std::chrono::seconds cycleDuration() const override { return k_cycle; }
        void drawIcon(Graphics::Canvas&, const FloatRect& bounds) const override;
        [[nodiscard]] SceneReadoutColors readoutColors() const override;
        void prepare(const SceneParams&) override;
        void draw(Graphics::Canvas&, const FloatRect& bounds, SceneTime) override;
    private:
        static void drawBackdrop(const SceneFrame&);
    private:
        static constexpr std::chrono::seconds k_extraAtShell{ 32 };
        static constexpr auto k_cycle = std::chrono::seconds{ 80 } + k_extraAtShell;
        SceneLayer m_backdrop{ drawBackdrop, SceneLayer::Sampling::Bilinear };
    };
}
