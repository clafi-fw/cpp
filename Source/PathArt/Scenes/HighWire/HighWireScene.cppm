export module ClaFi.PathArt.HighWireScene;

import ClaFi.PathArt.HighWire.Walker;
import ClaFi.PathArt.HighWire.Traffic;
import ClaFi.PathArt.HighWire.Avenue;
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
    export class HighWireScene : public Scene
    {
    public:
        [[nodiscard]] std::wstring_view name() const override { return k_name; }
        [[nodiscard]] bool offersPlaybackResume() const override { return true; }
        [[nodiscard]] SceneBenchmark benchmark() const override;
        [[nodiscard]] bool benchmarkReady() const override;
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
        [[nodiscard]] std::span<const SceneGesture> gestures() const override;
        [[nodiscard]] bool offersView() const override { return true; }
        [[nodiscard]] bool usesViewInertia() const override { return false; }
        [[nodiscard]] bool usesWheelEasing() const override { return true; }
        void holdView(bool held) override;
        void holdViewIn(std::size_t viewIndex, bool held) override;
        void letGoView(FloatPoint, const FloatRect&) override;
        void dragView(FloatPoint by, const FloatRect& bounds) override;
        void scrollView(float notches) override;
        [[nodiscard]] std::size_t viewIndexAt(FloatPoint point, const FloatRect& bounds) const override;
        void dragViewIn(std::size_t viewIndex, FloatPoint by, const FloatRect& bounds) override;
        void scrollViewIn(std::size_t viewIndex, float notches) override;
        void scrollViewAt(std::size_t viewIndex, float notches, FloatPoint point) override;
        void storeView(Dom::Section& view) const override;
        void restoreView(const Dom::Section& view) override;
        [[nodiscard]] static Dom::Dt::Section viewSchema();
    private:
        struct CameraFraming
        {
            FloatPoint aim{}; // offset from the optical center in single-view widths and heights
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
            CityLayers(HighWire::CameraPosition, HighWire::HighWireTheme);

            HighWire::CameraPosition position;
            ProgressiveSceneLayer sky;
            std::array<ProgressiveSceneLayer, 5> buildings;
            ProgressiveSceneLayer bridgeFacades;
            HighWire::WindowReflections windowReflections;
            std::optional<ProgressiveSceneLayer> gpuPavement{};

            template<typename Visit>
            void forEachLayer(Visit&&);
        };
    private:
        template<typename Visit>
        void forEachCamera(Visit&&);
        void drawCamera(CityLayers&, Graphics::Canvas&, const FloatRect& bounds, const FloatRect& pane, AnimationFrame&);
        void setCityTheme(HighWire::HighWireTheme);
        [[nodiscard]] float followTargetX(const HighWire::Avenue&, AnimationFrame&, float leadDistance);
        void applyZoomPan(SceneFrame& frame, FloatPoint panSize, const FloatRect& pane, std::size_t viewIndex,
            std::optional<float> followShiftX, float margin, const AnimationFrame&);
        void holdFollowCamera();
        [[nodiscard]] float followReturnShare(std::chrono::steady_clock::time_point now) const;
        [[nodiscard]] float followPanY(const HighWire::Avenue&, const AnimationFrame&, const FloatRect& pane);
        [[nodiscard]] float cameraPaneScale(HighWire::CameraPosition) const;
        [[nodiscard]] float cameraSlideTarget() const;
        void advanceCameraSlide(float seconds);
        void setCameraView(HighWire::CameraPosition, bool split);
        void settleCameraSlide();
    private:
        static constexpr std::wstring_view k_name{ L"High Wire" };
        static constexpr HighWire::CameraSway k_defaultCameraSway{ HighWire::CameraSway::Medium };
        static constexpr bool k_defaultFollowWalker{ false };
        static constexpr CameraFraming k_defaultRooftopCamera{ .aim = { 0, -.22f }, .zoom = .9f, .zoomPan = {} };
        HighWire::CameraSway m_cameraSway{ k_defaultCameraSway };
        HighWire::HighWireTheme m_theme{ HighWire::HighWireTheme::Sunset };
        HighWire::HighWireTheme m_savedTheme{ HighWire::HighWireTheme::Sunset };
        CityLayers m_rooftops{ HighWire::CameraPosition::Rooftops, m_theme };
        CityLayers m_street{ HighWire::CameraPosition::TheAvenue, m_theme };
        HighWire::CameraPosition m_cameraPosition{ HighWire::CameraPosition::Rooftops };
        bool m_splitView{};
        bool m_followWalker{ k_defaultFollowWalker };
        std::optional<bool> m_followAfterDrag{};
        float m_cameraProgress{};
        float m_slideVelocity{};
        std::array<CameraFraming, 2> m_cameraFramings{ k_defaultRooftopCamera, CameraFraming{} };
        std::array<ZoomView, 2> m_zoomViews{};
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
        std::array<SwayPhase, 2> m_swayPhases{};
        std::optional<std::size_t> m_heldView{};
        std::array<std::chrono::steady_clock::time_point, 2> m_wheelSettles{};
        float m_rooftopHeightShare{ 1.0f };
        bool m_warmCameraLayers{};
        bool m_visibleLayersReady{};
        std::optional<std::chrono::steady_clock::time_point> m_lastCameraFrame{};
        std::shared_ptr<const HighWire::WireWalk> m_wireWalk{};
    };
}
