export module ClaFi.PathArt.HighWireScene;

import ClaFi.PathArt.SceneLayer;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.PathArt.Scene;
import ClaFi.Core.DomEngine_Dt;
import ClaFi.Core.DomEngine;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    export class HighWireScene : public Scene
    {
    public:
        [[nodiscard]] std::wstring_view name() const override { return k_name; }
        void drawIcon(Graphics::Canvas&, const FloatRect& bounds) const override;
        [[nodiscard]] SceneReadoutColors readoutColors() const override;
        void prepare(const SceneParams&) override;
        void draw(Graphics::Canvas&, const FloatRect& bounds, SceneTime) override;
        [[nodiscard]] std::span<const std::wstring_view> switches() const override;
        [[nodiscard]] std::wstring_view switchTooltip(std::size_t index) const override;
        [[nodiscard]] bool isSwitchOn(std::size_t index) const override;
        void setSwitch(std::size_t index, bool on) override;
        void storeView(Dom::Section& view) const override;
        void restoreView(const Dom::Section& view) override;
        [[nodiscard]] static Dom::Dt::Section viewSchema();
    private:
        static void drawSky(const SceneFrame&);
        static void drawBuildings(const SceneFrame&, std::size_t layer);
    private:
        static constexpr std::wstring_view k_name{ L"High Wire" };
        bool m_cameraSway{ true };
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
