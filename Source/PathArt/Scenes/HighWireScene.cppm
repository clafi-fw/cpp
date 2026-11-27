export module ClaFi.PathArt.HighWireScene;

import ClaFi.PathArt.SceneLayer;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.PathArt.Scene;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    export class HighWireScene : public Scene
    {
    public:
        [[nodiscard]] std::wstring_view name() const override { return L"High Wire"; }
        void drawIcon(Graphics::Canvas&, const FloatRect& bounds) const override;
        [[nodiscard]] SceneReadoutColors readoutColors() const override;
        void prepare(const SceneParams&) override;
        void draw(Graphics::Canvas&, const FloatRect& bounds, SceneTime) override;
    private:
        static void drawSky(const SceneFrame&);
        static void drawBuildings(const SceneFrame&, std::size_t layer);
    private:
        SceneLayer m_sky{ drawSky, SceneLayer::Sampling::Bilinear };
        std::array<SceneLayer, 5> m_buildings{
            SceneLayer{ [](const SceneFrame& frame) { drawBuildings(frame, 0); }, SceneLayer::Sampling::Bilinear },
            SceneLayer{ [](const SceneFrame& frame) { drawBuildings(frame, 1); }, SceneLayer::Sampling::Bilinear },
            SceneLayer{ [](const SceneFrame& frame) { drawBuildings(frame, 2); }, SceneLayer::Sampling::Bilinear },
            SceneLayer{ [](const SceneFrame& frame) { drawBuildings(frame, 3); }, SceneLayer::Sampling::Bilinear },
            SceneLayer{ [](const SceneFrame& frame) { drawBuildings(frame, 4); }, SceneLayer::Sampling::Bilinear }
        };
    };
}
