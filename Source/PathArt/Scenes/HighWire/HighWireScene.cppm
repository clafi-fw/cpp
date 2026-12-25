export module ClaFi.PathArt.HighWireScene;

import ClaFi.PathArt.HighWire.Walker;
import ClaFi.PathArt.HighWire.Pedestrians;
import ClaFi.PathArt.HighWire.Traffic;
import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.ThemeBlend;
import ClaFi.PathArt.SceneLayer;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.PathArt.Scene;
import ClaFi.Core.DomEngine_Dt;
import ClaFi.Core.DomEngine;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    export class HighWireScene : public ThemedScene
    {
    public:
        HighWireScene();
    public:
        [[nodiscard]] std::wstring_view name() const override { return k_name; }
        [[nodiscard]] bool offersPlaybackResume() const override { return true; }
        [[nodiscard]] SceneBenchmark benchmark() const override;
        [[nodiscard]] bool benchmarkReady() const override;
        void drawIcon(Graphics::Canvas&, const FloatRect& bounds) const override;
        [[nodiscard]] SceneReadoutColors readoutColors() const override;
        void prepare(const SceneParams&) override;
        void draw(Graphics::Canvas&, const FloatRect& bounds, SceneTime) override;
        [[nodiscard]] std::span<const SceneChoice> choices() const override;
        [[nodiscard]] std::size_t chosenOption(std::size_t choiceIndex) const override;
        void chooseOption(std::size_t choiceIndex, std::size_t option) override;
        [[nodiscard]] std::span<const std::wstring_view> switches() const override;
        [[nodiscard]] std::wstring_view switchTooltip(std::size_t index) const override;
        [[nodiscard]] bool showsSwitchOnCanvas(std::size_t index) const override;
        [[nodiscard]] bool isSwitchOn(std::size_t index) const override;
        void setSwitch(std::size_t index, bool on) override;
        [[nodiscard]] std::span<const SceneGesture> gestures() const override;
        [[nodiscard]] bool offersView() const override { return true; }
        [[nodiscard]] bool usesViewInertia() const override { return false; }
        [[nodiscard]] bool usesWheelEasing() const override { return true; }
        void holdView(bool held) override;
        void letGoView(FloatPoint, const FloatRect&) override;
        void dragView(FloatPoint by, const FloatRect& bounds) override;
        void scrollView(float notches) override;
        void scrollViewAt(float notches, FloatPoint point) override;
        void storeView(Dom::Section& view) const override;
        void restoreView(const Dom::Section& view) override;
        [[nodiscard]] static Dom::Dt::Section viewSchema();
    private:
        struct CameraFraming
        {
            FloatPoint aim{}; // offset from the optical center in view widths and heights
            float zoom{ 1.0f };
            FloatPoint zoomPan{}; // translation in fractions of the camera's pan bounds

            void store(Dom::Section&) const;
            [[nodiscard]] static CameraFraming restored(const Dom::Section&);
        };

        struct AnimationFrame;

        struct ZoomAnchor
        {
            FloatPoint canvasPoint;
            FloatPoint cityPoint;
        };

        struct ZoomView
        {
            std::optional<Graphics::Matrix3x2> canvasToCity{};
            std::optional<ZoomAnchor> anchor{};
        };

        struct FollowAxis
        {
            float position{};
            float velocity{};

            void advance(float target, float seconds, float responseRate);
        };

        struct FollowCamera
        {
            FollowAxis bodyX;
            FollowAxis facingX;
            float relativeWalkerX{};
        };

        struct SwayPhase
        {
            float cycle{};
            float offset{};
            HighWire::CameraPose pose{};
            bool resumeFromHold{};
        };

        struct CityLayers
        {
            explicit CityLayers(HighWire::HighWireTheme);

            HighWire::HighWireTheme lighting;
            ProgressiveSceneLayer sky;
            std::array<ProgressiveSceneLayer, 5> buildings;
            ProgressiveSceneLayer bridgeFacades;
            HighWire::WindowReflections windowReflections;
            std::optional<ProgressiveSceneLayer> pavement{};
            Graphics::BackendType pavementBackend{ Graphics::BackendType::Cpu };

            template<typename Visit>
            void forEachLayer(Visit&&);
        };
    private:
        void drawCity(Graphics::Canvas&, const FloatRect& bounds, const AnimationFrame&);
        void drawCityLayers(CityLayers&, const SceneFrame&, const FloatRect& bounds,
            float walkCenter, const AnimationFrame&, LayerView&);
        [[nodiscard]] CityLayers& cityLayers(HighWire::HighWireTheme);
        [[nodiscard]] float followTargetX(const HighWire::Avenue&, const AnimationFrame&, float leadDistance);
        void applyZoomPan(SceneFrame& frame, FloatPoint panSize, const FloatRect& bounds,
            std::optional<float> followShiftX, float margin, const AnimationFrame&);
        void holdFollowCamera();
        [[nodiscard]] float followReturnShare(std::chrono::steady_clock::time_point now) const;
        [[nodiscard]] float followPanY(const HighWire::Avenue&, const AnimationFrame&, const FloatRect& bounds);
    private:
        static constexpr std::wstring_view k_name{ L"High Wire" };
        static constexpr HighWire::CameraSway k_defaultCameraSway{ HighWire::CameraSway::Medium };
        static constexpr bool k_defaultFollowWalker{ true };
        static constexpr CameraFraming k_defaultFraming{ .aim = { 0, -.22f }, .zoom = .9f, .zoomPan = {} };
        HighWire::CameraSway m_cameraSway{ k_defaultCameraSway };
        std::array<std::unique_ptr<CityLayers>, HighWire::k_cityThemeCount> m_cities{};
        bool m_followWalker{ k_defaultFollowWalker };
        std::optional<bool> m_followAfterDrag{};
        CameraFraming m_framing{ k_defaultFraming };
        ZoomView m_zoomView{};
        std::optional<FollowCamera> m_followCamera{};
        CameraFraming m_stoppedCamera{};
        std::optional<SceneTime> m_lastSceneTime{};
        float m_followDragX{};
        float m_followDragPanX{};
        float m_followPanY{};
        float m_visibleFollowReturnShare{ 1.0f };
        FollowAxis m_followCorrectionY{};
        bool m_startFollowFromManualPan{};
        std::optional<std::chrono::steady_clock::time_point> m_resumeFollowAt{};
        std::optional<std::chrono::steady_clock::time_point> m_followReturnStartsAt{};
        SwayPhase m_swayPhase{};
        bool m_isViewHeld{};
        std::chrono::steady_clock::time_point m_wheelSettlesAt{};
        bool m_visibleLayersReady{};
        std::optional<std::chrono::steady_clock::time_point> m_lastCameraFrame{};
        HighWire::PedestrianFlow m_pedestrians{};
        HighWire::TrafficFlow m_traffic{};
        HighWire::TrafficDrawing m_trafficDrawing{};
        std::shared_ptr<const HighWire::WireWalk> m_wireWalk{};
    };
}
