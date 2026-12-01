export module ClaFi.PathArt.HighWireScene;

import ClaFi.PathArt.SceneLayer;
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

    enum class CameraPosition
    {
        Rooftops,
        TheAvenue
    };

    constexpr auto enumNames(CameraPosition)
    {
        return std::array<std::wstring_view, 2>{ L"She", L"They" };
    }

    enum class HighWireTheme
    {
        Sunset,
        Night
    };

    constexpr auto enumNames(HighWireTheme)
    {
        return std::array<std::wstring_view, 2>{ L"Sunset", L"Night" };
    }

    export class HighWireScene : public Scene
    {
    public:
        [[nodiscard]] std::wstring_view name() const override { return k_name; }
        void drawIcon(Graphics::Canvas&, const FloatRect& bounds) const override;
        [[nodiscard]] SceneReadoutColors readoutColors() const override;
        [[nodiscard]] bool wearLocalTheme(std::wstring_view name) override;
        void prepare(const SceneParams&) override;
        void draw(Graphics::Canvas&, const FloatRect& bounds, SceneTime) override;
        [[nodiscard]] std::span<const SceneChoice> choices() const override;
        [[nodiscard]] std::span<const SceneReadoutColors> canvasChoicePanes(std::size_t choiceIndex) const override;
        [[nodiscard]] std::size_t chosenOption(std::size_t choiceIndex) const override;
        void chooseOption(std::size_t choiceIndex, std::size_t option) override;
        [[nodiscard]] std::span<const std::wstring_view> switches() const override;
        [[nodiscard]] std::wstring_view switchTooltip(std::size_t index) const override;
        [[nodiscard]] bool showsSwitchOnCanvas(std::size_t index) const override;
        [[nodiscard]] bool isSwitchOn(std::size_t index) const override;
        void setSwitch(std::size_t index, bool on) override;
        void storeView(Dom::Section& view) const override;
        void restoreView(const Dom::Section& view) override;
        [[nodiscard]] static Dom::Dt::Section viewSchema();
    private:
        struct WireWalk;

        struct CityLayers
        {
            CityLayers(CameraPosition, HighWireTheme);

            CameraPosition position;
            SceneLayer sky;
            std::array<SceneLayer, 5> buildings;
            SceneLayer bridgeFacades;
            std::optional<SceneLayer> gpuPavement{};
        };
    private:
        template<typename Visit>
        void forEachCamera(const FloatRect& bounds, Visit&&);
        void drawCamera(CityLayers&, Graphics::Canvas&, const FloatRect& bounds, SceneTime, float cropProgress);
        void setCityTheme(HighWireTheme);
        void advanceCameraBlend(float seconds);
        void setCameraPosition(CameraPosition);
        void settleCameraBlend();
    private:
        static constexpr std::wstring_view k_name{ L"High Wire" };
        static constexpr CameraSway k_defaultCameraSway{ CameraSway::Medium };
        CameraSway m_cameraSway{ k_defaultCameraSway };
        HighWireTheme m_theme{ HighWireTheme::Sunset };
        HighWireTheme m_savedTheme{ HighWireTheme::Sunset };
        CityLayers m_rooftops{ CameraPosition::Rooftops, m_theme };
        CityLayers m_street{ CameraPosition::TheAvenue, m_theme };
        CameraPosition m_cameraPosition{ CameraPosition::Rooftops };
        bool m_splitView{};
        float m_cameraProgress{};
        float m_blendVelocity{};
        bool m_warmCameraLayers{};
        std::optional<std::chrono::steady_clock::time_point> m_lastCameraFrame{};
        std::shared_ptr<const WireWalk> m_wireWalk{};
    };
}
