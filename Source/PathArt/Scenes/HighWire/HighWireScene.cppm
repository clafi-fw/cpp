export module ClaFi.PathArt.HighWireScene;

import ClaFi.PathArt.HighWire.Walker;
import ClaFi.PathArt.HighWire.Pedestrians;
import ClaFi.PathArt.HighWire.Traffic;
import ClaFi.PathArt.HighWire.Skyline;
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
        ~HighWireScene() override;
    public:
        [[nodiscard]] std::wstring_view name() const override { return k_name; }
        [[nodiscard]] bool offersPlaybackResume() const override { return true; }
        [[nodiscard]] SceneBenchmark benchmark() const override;
        [[nodiscard]] bool benchmarkReady() const override;
        void drawIcon(Graphics::Canvas&, const FloatRect& bounds) const override;
        [[nodiscard]] SceneReadoutColors readoutColors() const override;
        void prepareTheme(std::size_t index) override;
        void setTheme(std::size_t index) override;
        void wearTheme(std::size_t index) override;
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
        [[nodiscard]] bool canResetCamera() const override;
        void resetCamera() override;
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
            FloatPoint zoomPan{}; // translation in fractions of the city layer size

            [[nodiscard]] float scale() const;
            [[nodiscard]] Graphics::Matrix3x2 transform(FloatPoint citySize, const Graphics::Matrix3x2& pose) const;
            [[nodiscard]] FloatRect viewInCity(FloatPoint citySize) const;
            void store(Dom::Section&) const;
            [[nodiscard]] static CameraFraming restored(const Dom::Section&);
        };

        struct AnimationFrame;

        // The center and its limits are offsets from the city center in fractions of the layer size.
        struct CameraView
        {
            FloatRect bounds{};
            FloatRect targets{};
            FloatPoint centerBeforePan{};
            FloatPoint citySizeAtUnitZoom{};
            FloatPoint safeHalfSize{};

            [[nodiscard]] float fitZoom() const;
            [[nodiscard]] FloatRect panBounds(float zoom) const;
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
            explicit CityLayers(HighWire::HighWireTheme, bool isPreview = false);

            HighWire::HighWireTheme lighting;
            bool isPreview{};
            std::unique_ptr<Graphics::Canvas> surface{};
            ProgressiveSceneLayer sky;
            HighWire::Moon moon;
            HighWire::CloudBanks clouds;
            std::array<ProgressiveSceneLayer, 5> buildings;
            ProgressiveSceneLayer bridgeBlock;
            ProgressiveSceneLayer bridgeFacades;
            HighWire::WindowReflections windowReflections;
            HighWire::TrafficReflections trafficReflections{};
            Graphics::IBackend::GradientPalette steamGradients{};
            Graphics::IBackend::GradientPalette roadCrewGradients{};
            Graphics::IBackend::GradientPalette beamGradients{};
            std::optional<ProgressiveSceneLayer> pavement{};
            Graphics::BackendType pavementBackend{ Graphics::BackendType::Cpu };

            void prepare(const SceneParams&);
            template<typename Visit>
            void forEachLayer(Visit&&);
        };

        using CityResult = std::future<std::unique_ptr<CityLayers>>;

        struct ThemePreview
        {
            HighWire::HighWireTheme lighting;
            SceneParams params;
            FloatRect pane;
            Graphics::Matrix3x2 placement;
            FloatPoint citySway;
            Graphics::IBackend::CacheBuilderFactory factory;
            std::stop_token stop;

            [[nodiscard]] std::unique_ptr<CityLayers> preview() const;
            [[nodiscard]] std::unique_ptr<CityLayers> build() const;
        };
    private:
        void advanceThemePreview(const SceneFrame&, const FloatRect& bounds);
        [[nodiscard]] static float openingViewTop(const HighWire::Avenue&);
        [[nodiscard]] static Graphics::RadialGradient cityVignette(const SceneFrame&);
        template<void (*drawLayer)(const HighWire::Avenue&)>
        static ProgressiveSceneLayer cityLayer(HighWire::HighWireTheme, float resolution = 1.0f);
        void drawCity(Graphics::Canvas&, const FloatRect& bounds, const AnimationFrame&);
        void drawPalette(CityLayers&, const SceneFrame&, const AnimationFrame&, LayerView&);
        void drawCityLayers(CityLayers&, const SceneFrame&, const FloatRect& weatherBounds,
            const AnimationFrame&, LayerView&);
        [[nodiscard]] CityLayers& cityLayers(HighWire::HighWireTheme);
        [[nodiscard]] float followTargetX(const HighWire::Avenue&, const AnimationFrame&, float leadDistance);
        void applyZoomPan(SceneFrame& frame, const HighWire::Avenue& layout, const FloatRect& bounds,
            std::optional<float> followPanX, const AnimationFrame&);
        void clearCameraMotion();
        [[nodiscard]] float followReturnShare(std::chrono::steady_clock::time_point now) const;
        [[nodiscard]] float followPanY(const HighWire::Avenue&, const AnimationFrame&, const FloatRect& bounds);
    private:
        static constexpr std::wstring_view k_name{ L"High Wire" };
        static constexpr int k_outgoingCity{ 10 };
        static constexpr HighWire::CameraSway k_defaultCameraSway{ HighWire::CameraSway::Medium };
        static constexpr bool k_defaultFollowWalker{ true };
        static constexpr float k_zoomPerNotch{ 1.18f };
        static constexpr CameraFraming k_unitFraming{ .aim = { 0, -.22f }, .zoom = 1.0f, .zoomPan = {} };
        static constexpr CameraFraming k_defaultFraming{
            .aim = k_unitFraming.aim, .zoom = k_unitFraming.zoom / k_zoomPerNotch, .zoomPan = {}
        };
        HighWire::CameraSway m_cameraSway{ k_defaultCameraSway };
        std::unique_ptr<CityLayers> m_city{};
        std::optional<std::size_t> m_requestedTheme{};
        bool m_isPreviewConfirmed{};
        SceneParams m_previewParams{};
        std::stop_source m_cancelPreview{ std::nostopstate };
        CityResult m_preview{};
        std::stop_source m_cancelDetail{ std::nostopstate };
        CityResult m_detail{};
        SceneParams m_detailParams{};
        std::unique_ptr<CityLayers> m_incoming{};
        SceneFade m_themeFade{ k_outgoingCity };
        bool m_followWalker{ k_defaultFollowWalker };
        CameraFraming m_manualFraming{ k_defaultFraming };
        CameraFraming m_liveFraming{ k_defaultFraming };
        CameraView m_cameraView{};
        std::optional<FloatPoint> m_zoomCenter{};
        std::optional<FollowCamera> m_followCamera{};
        std::optional<SceneTime> m_lastSceneTime{};
        float m_followReturnOffsetX{};
        FollowAxis m_followCorrectionY{};
        bool m_startFollowFromManualPan{};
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
