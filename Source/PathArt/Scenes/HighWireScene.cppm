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
    enum class CameraSway
    {
        Off,
        Low,
        Medium,
        High
    };

    constexpr auto enumNames(CameraSway)
    {
        return std::array<std::wstring_view, 4>{ L"Off", L"Low", L"Medium", L"High" };
    }

    export class HighWireScene : public Scene
    {
    public:
        [[nodiscard]] std::wstring_view name() const override { return k_name; }
        void drawIcon(Graphics::Canvas&, const FloatRect& bounds) const override;
        [[nodiscard]] SceneReadoutColors readoutColors() const override;
        void prepare(const SceneParams&) override;
        void draw(Graphics::Canvas&, const FloatRect& bounds, SceneTime) override;
        [[nodiscard]] std::span<const SceneChoice> choices() const override;
        [[nodiscard]] std::size_t chosenOption(std::size_t choiceIndex) const override;
        void chooseOption(std::size_t choiceIndex, std::size_t option) override;
        void storeView(Dom::Section& view) const override;
        void restoreView(const Dom::Section& view) override;
        [[nodiscard]] static Dom::Dt::Section viewSchema();
    private:
        static void drawSky(const SceneFrame&);
        static void drawBuildings(const SceneFrame&, std::size_t layer);
        static void drawPavement(const SceneFrame&);
        static void drawBridgeFacades(const SceneFrame&);
    private:
        struct WireWalk;

        struct StreetLayers
        {
            SceneLayer pavement{ drawPavement, SceneLayer::Sampling::Bilinear };
            SceneLayer bridgeFacades{ drawBridgeFacades, SceneLayer::Sampling::Bilinear };
        };
    private:
        static constexpr std::wstring_view k_name{ L"High Wire" };
        static constexpr CameraSway k_defaultCameraSway{ CameraSway::Medium };
        CameraSway m_cameraSway{ k_defaultCameraSway };
        SceneLayer m_sky{ drawSky, SceneLayer::Sampling::Bilinear };
        std::array<SceneLayer, 5> m_buildings{
            SceneLayer{ [](const SceneFrame& frame) { drawBuildings(frame, 0); }, SceneLayer::Sampling::Bilinear },
            SceneLayer{ [](const SceneFrame& frame) { drawBuildings(frame, 1); }, SceneLayer::Sampling::Bilinear },
            SceneLayer{ [](const SceneFrame& frame) { drawBuildings(frame, 2); }, SceneLayer::Sampling::Bilinear },
            SceneLayer{ [](const SceneFrame& frame) { drawBuildings(frame, 3); }, SceneLayer::Sampling::Bilinear },
            SceneLayer{ [](const SceneFrame& frame) { drawBuildings(frame, 4); }, SceneLayer::Sampling::Bilinear }
        };
        std::optional<StreetLayers> m_gpuStreet{};
        std::shared_ptr<const WireWalk> m_wireWalk{};
    };
}
