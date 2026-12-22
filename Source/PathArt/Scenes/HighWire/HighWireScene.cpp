module ClaFi.PathArt.HighWireScene;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.HighWire.Buildings;
import ClaFi.PathArt.HighWire.Pavement;
import ClaFi.PathArt.HighWire.Pedestrians;
import ClaFi.PathArt.HighWire.Railway;
import ClaFi.PathArt.HighWire.Skyline;
import ClaFi.PathArt.HighWire.StreetLayout;
import ClaFi.PathArt.HighWire.StreetLights;
import ClaFi.PathArt.HighWire.Traffic;
import ClaFi.PathArt.HighWire.Walker;
import ClaFi.PathArt.Scene;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.PathArt.SceneLayer;
import ClaFi.Core.DomEngine;
import ClaFi.Core.DomEngine_Dt;
import ClaFi.Core.Dom_StdSerializers;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    using namespace ::ClaFi::Graphics;
    using namespace HighWire;

    namespace
    {
        template<HighWireTheme theme>
        void drawCityThemeIcon(Canvas&, const FloatRect&);

        constexpr auto k_cameraSwayOptions = enumNames(CameraSway{});
        constexpr auto k_cameraPositions = enumNames(CameraPosition{});
        constexpr std::array<std::wstring_view, 2> k_cameraPositionTooltips{
            L"Watch the girl from the rooftops", L"Watch the people from the street"
        };

        constexpr std::array k_cameraPositionIcons{ drawRooftopsIcon, drawStreetIcon };
        constexpr std::array k_cameraColors{
            SceneReadoutColors{ .field = 0xFFE6B7A5, .series = 0xFF533B50, .ink = 0xFF312630 },
            SceneReadoutColors{ .field = 0xFF352932, .series = 0xFFFFD9AC, .ink = 0xFFFFF6E8 }
        };

        constexpr std::array k_nightCameraColors{
            SceneReadoutColors{ .field = 0xFF243552, .series = 0xFFB4CFF1, .ink = 0xFFE6EEFC },
            SceneReadoutColors{ .field = 0xFF1E243C, .series = 0xFFF9D1A0, .ink = 0xFFF5EFE6 }
        };

        constexpr auto k_themes = enumNames(HighWireTheme{});
        constexpr std::array k_themeIcons{ drawCityThemeIcon<HighWireTheme::Sunset>, drawCityThemeIcon<HighWireTheme::Night> };
        constexpr std::array<std::wstring_view, 2> k_themeTooltips{
            L"Watch the city at sunset", L"Watch the city by moonlight"
        };

        constexpr std::size_t k_themeChoice{ 0 };
        constexpr std::size_t k_cameraPositionChoice{ 1 };
        constexpr std::size_t k_cameraSwayChoice{ 2 };
        constexpr std::size_t k_splitViewSwitch{ 0 };
        constexpr std::size_t k_followWalkerSwitch{ 1 };
        constexpr std::array k_choices{
            SceneChoice{ .name = L"Theme", .options = k_themes, .optionTooltips = k_themeTooltips,
                .optionIcons = k_themeIcons, .isLocalTheme = true },
            SceneChoice{ .name = L"Camera", .options = k_cameraPositions,
                .optionTooltips = k_cameraPositionTooltips, .showOnCanvas = true, .optionIcons = k_cameraPositionIcons,
                .combinedViewSwitch = k_splitViewSwitch, .checkboxSwitch = k_followWalkerSwitch },
            SceneChoice{ L"Camera sway", k_cameraSwayOptions,
                L"Adds subtle camera motion. Turn it off if you experience motion sickness." }
        };

        constexpr std::array<std::wstring_view, 2> k_switches{ L"Both", L"Follow her" };
        constexpr std::wstring_view k_splitViewNode{ L"SplitView" };
        constexpr std::wstring_view k_followWalkerNode{ L"FollowWalker" };
        constexpr std::wstring_view k_followPanOffsetYNode{ L"FollowPanOffsetY" };
        constexpr std::wstring_view k_themeNode{ L"Theme" };
        constexpr std::wstring_view k_cameraSwayNode{ L"CameraSway" };
        constexpr std::wstring_view k_cameraPositionNode{ L"CameraPosition" };
        constexpr std::wstring_view k_aimXNode{ L"AimX" };
        constexpr std::wstring_view k_aimYNode{ L"AimY" };
        constexpr std::wstring_view k_zoomNode{ L"Zoom" };
        constexpr std::wstring_view k_zoomPanXNode{ L"ZoomPanX" };
        constexpr std::wstring_view k_zoomPanYNode{ L"ZoomPanY" };
        constexpr std::wstring_view k_rooftopCameraNode{ L"RooftopCamera" };
        constexpr std::wstring_view k_streetCameraNode{ L"StreetCamera" };
        constexpr std::array k_gestures{
            SceneGesture{ L"Drag", L"to turn the camera" },
            SceneGesture{ L"Mouse wheel", L"to zoom at the pointer" }
        };

        constexpr float k_wideCameraCoverage{ 2.0f };
        constexpr float k_minPaneScale{ 1 / k_wideCameraCoverage };
        constexpr float k_turnSideMargin{ .52f };
        constexpr std::chrono::seconds k_followReleaseDelay{ 3 };
        constexpr float k_followReturnSeconds{ 3.0f };
        constexpr float k_minZoom{ .9f };
        constexpr float k_maxZoom{ 3.0f };
        constexpr float k_followRateAtMaxZoom{ 1.1f };

        float followPanShare(const float zoom, const float halfWidth, const float cityHalfWidth)
        {
            // A wide shot can let her cross more of the pane before the camera catches up.
            const float zoomShare = (zoom - k_minZoom) / (k_maxZoom - k_minZoom);
            return std::lerp(1 - halfWidth / cityHalfWidth, 1.0f, zoomShare);
        }

        float walkerClearance(const float halfWidth, const float cityHeight)
        {
            // Allow room for the outstretched arms and, in a wider shot, the trailing skirt.
            const float armReach = std::min(halfWidth, .055f * cityHeight);
            return std::max(armReach, std::min(.5f * halfWidth, .08f * cityHeight));
        }

        float keepWalkerInFrame(const float pan, const float walkerX, const float travel, const float clearance)
        {
            // A backward step can carry her out of a close shot while the camera holds through a feint.
            const float offset = pan - walkerX;
            const float excess = std::abs(offset) - travel;
            if (excess <= 0)
            {
                return pan;
            }
            // Match the pan speed at the boundary, then ease into the last tenth of the margin.
            const float easingDistance = .1f * clearance;
            const float distance = travel + easingDistance * excess / (easingDistance + excess);
            return walkerX + std::copysign(distance, offset);
        }

        FloatPoint limitedCameraAim(const FloatPoint aim)
        {
            constexpr FloatPoint limit{ .48f, .41f };
            return { std::isfinite(aim.x) ? std::clamp(aim.x, -limit.x, limit.x) : 0.0f,
                std::isfinite(aim.y) ? std::clamp(aim.y, -limit.y, limit.y) : 0.0f };
        }

        float dragAfterZoomPan(const float movement, const float cityExtent, float& zoomPan)
        {
            const float distanceToCenter = -zoomPan * cityExtent;
            const float panMovement = std::clamp(movement, std::min(0.0f, distanceToCenter),
                std::max(0.0f, distanceToCenter));
            zoomPan = (panMovement - distanceToCenter) / cityExtent;
            return movement - panMovement;
        }

        Matrix3x2 cameraTurn(const FloatPoint aim, const FloatRect& bounds)
        {
            const FloatPoint shift = aim * bounds.dimensions();
            const float focalLength = std::max(bounds.width(), bounds.height());
            const FloatPoint slope = shift * (1 / focalLength);
            const float horizontal = std::hypot(1.0f, slope.x);
            const float distance = std::hypot(horizontal, slope.y);
            // Foreshorten each axis independently to keep the horizon level during a turn.
            const Matrix3x2 scale = Matrix3x2::Scale(1 / (horizontal * distance), horizontal / (distance * distance));
            return scale * Matrix3x2::Translation(shift);
        }

        FloatRect wideCameraBounds(const FloatRect& bounds)
        {
            return bounds.inflated(bounds.width() * (k_wideCameraCoverage - 1) * .5f, 0);
        }

        template<HighWireTheme theme>
        void drawCityThemeIcon(Canvas& canvas, const FloatRect& bounds)
        {
            const SceneFrame frame = SceneFrame::Spanning(canvas, bounds, 40);
            const SceneFrame icon = frame.within(Matrix3x2::Translation(frame.width * .5f, frame.height * .5f)
                * Matrix3x2::Scale(frame.unit));
            constexpr bool night = theme == HighWireTheme::Night;
            fillRoundedBox(icon, { -19, -16, 19, 16 }, 4, LinearGradient::Simple({ 0, -16 }, { 0, 16 },
                night ? 0xFF202C55 : 0xFFBC817C, night ? 0xFF606D94 : 0xFFFFCF93));
            if constexpr (night)
            {
                fillDisc(icon, { 6, -7 }, 4.5f, SolidColor{ 0xFFFFE9BF });
                fillDisc(icon, { 4.8f, -7.7f }, 1.4f, SolidColor{ 0xFFD8CBB4 });
                for (const FloatPoint star : { FloatPoint{ -13, -9 }, { -7, -5 }, { -2, -12 }, { 14, -2 } })
                {
                    fillDisc(icon, star, .75f, SolidColor{ 0xFFDCE7FC });
                }
            }
            else
            {
                fillDisc(icon, { 0, 4 }, 8, SolidColor{ 0xFFFFE2A3 });
            }
            PixelPath roofs;
            roofs.moveTo(-19, 3);
            for (const FloatPoint corner : { FloatPoint{ -12, 3 }, { -12, -1 }, { -7, -1 }, { -7, 7 },
                { 3, 7 }, { 3, 4 }, { 10, 4 }, { 10, 1 }, { 15, 1 }, { 15, 5 }, { 19, 5 }, { 19, 12 } })
            {
                roofs.lineTo(corner);
            }
            roofs.quadTo({ 19, 16 }, { 15, 16 });
            roofs.lineTo(-15, 16);
            roofs.quadTo({ -19, 16 }, { -19, 12 });
            roofs.close();
            fillShape(icon, roofs, SolidColor{ night ? 0xFF263049 : 0xFF785458 });
        }

        template<std::size_t layer>
        void drawBuildings(const Avenue& avenue)
        {
            if (layer == 0)
            {
                drawDistantRoofs(avenue);
                drawRoadSurface(avenue);
            }
            const BridgeShadow projection{ avenue };
            forEachBuilding(avenue, k_buildingLayerEdges[layer], k_buildingLayerEdges[layer + 1], [&](const Building& building) {
                if (!projection.reachesBuilding(avenue.camera.projectDepth(building.back)))
                {
                    drawBuilding(avenue, avenue.frame, building);
                }
            });
        }

        void drawPavement(const Avenue& avenue)
        {
            drawStreetDetails(avenue, avenue.frame);
        }

        void drawBridgeFacades(const Avenue& avenue)
        {
            const BridgeShadow projection{ avenue };
            const float base = std::lerp(avenue.horizon, avenue.height, k_tunnelDepth);
            const SceneFrame bridge = avenue.frame.within(Matrix3x2::Translation(0, base)
                * Matrix3x2::Scale(projection.scale));
            forEachBuilding(avenue, k_tunnelDepth, std::numeric_limits<float>::infinity(), [&](const Building& building) {
                if (projection.reachesBuilding(avenue.camera.projectDepth(building.back)))
                {
                    drawBuilding(avenue, avenue.frame, building);
                    drawBuildingShadow(avenue, bridge, projection, building);
                }
            });
        }

        FloatPoint zoomPanSize(const FloatRect& wide, const CameraPosition position)
        {
            // Saved wheel pans use the original city dimensions, independent of the scenery painted for turns.
            const float sideMargin = position == CameraPosition::Rooftops ? .48f : k_cameraSideMargin;
            return { wide.width() * (1 + 2 * sideMargin), wide.height() * 1.48f };
        }

        template<void (*draw)(const Avenue&), CameraPosition position, HighWireTheme theme>
        void drawCityLayer(const SceneFrame& frame)
        {
            draw(avenueIn(frame, position, theme, k_wideCameraCoverage, k_turnSideMargin));
        }

        template<void (*draw)(const Avenue&)>
        ProgressiveSceneLayer cityLayer(const CameraPosition position, const HighWireTheme theme, const float resolution = 1.0f)
        {
            const auto make = [&]<CameraPosition camera>() {
                const SceneLayer::Drawing drawing = theme == HighWireTheme::Night
                    ? drawCityLayer<draw, camera, HighWireTheme::Night>
                    : drawCityLayer<draw, camera, HighWireTheme::Sunset>;
                return ProgressiveSceneLayer{ drawing, resolution };
            };
            return position == CameraPosition::TheAvenue ? make.template operator()<CameraPosition::TheAvenue>()
                : make.template operator()<CameraPosition::Rooftops>();
        }
    }

    void HighWireScene::CameraFraming::store(Dom::Section& view) const
    {
        (view / k_aimXNode).set(aim.x);
        (view / k_aimYNode).set(aim.y);
        (view / k_zoomNode).set(zoom);
        (view / k_zoomPanXNode).set(zoomPan.x);
        (view / k_zoomPanYNode).set(zoomPan.y);
    }

    HighWireScene::CameraFraming HighWireScene::CameraFraming::restored(const Dom::Section& view)
    {
        const float storedZoom = (view / k_zoomNode).get<float>();
        const float zoom = std::isfinite(storedZoom) ? std::clamp(storedZoom, k_minZoom, k_maxZoom) : 1.0f;
        const FloatPoint aim = { (view / k_aimXNode).get<float>(), (view / k_aimYNode).get<float>() };
        const auto pan = [&](const std::wstring_view node) {
            const float value = (view / node).get<float>();
            return std::isfinite(value) ? std::clamp(value, -1.0f, 1.0f) : 0.0f;
        };
        return { limitedCameraAim(aim), zoom, { pan(k_zoomPanXNode), pan(k_zoomPanYNode) } };
    }

    struct HighWireScene::AnimationFrame
    {
        SceneTime time;
        std::chrono::steady_clock::time_point drawnAt;
        float cycle;
        SceneTime signal;
        float sidewalkCycle;
        float followResponseRate;
        std::optional<StreetCrowd> crowd{};
        LayerView layerView{};
        bool holdFollow{};
        float followFrameShare{ 1.0f };

        [[nodiscard]] const StreetCrowd& crowdFor(Canvas&, const FloatRect& bounds, HighWireTheme);
    };

    const StreetCrowd& HighWireScene::AnimationFrame::crowdFor(Canvas& canvas, const FloatRect& bounds,
        const HighWireTheme theme)
    {
        if (!crowd)
        {
            // Both cameras follow the rooftop layout's shop doors, including those outside the street view.
            const SceneFrame view = SceneFrame::FromBounds(canvas, cameraBounds(wideCameraBounds(bounds)));
            crowd = streetCrowd(avenueIn(view, CameraPosition::Rooftops, theme, k_wideCameraCoverage), signal, sidewalkCycle);
        }
        return *crowd;
    }

    void HighWireScene::FollowAxis::advance(const float target, const float seconds, const float responseRate)
    {
        // A critically damped camera carries its velocity through changes of target.
        const float offset = position - target;
        const float slope = velocity + responseRate * offset;
        const float decay = std::exp(-responseRate * seconds);
        position = target + (offset + slope * seconds) * decay;
        velocity = (velocity - responseRate * slope * seconds) * decay;
        if (std::abs(position - target) < .00001f && std::abs(velocity) < .00002f)
        {
            position = target;
            velocity = 0;
        }
    }

    HighWireScene::CityLayers::CityLayers(const CameraPosition cameraPosition, const HighWireTheme theme)
        :
        position{ cameraPosition },
        // **The sky and the pavement are smooth light**, and half their pixels are enough: the
        // gradient, the clouds, the sun's glow, the road, curbs, pavement and street shadows.
        sky{ cityLayer<drawSky>(position, theme, 0.5f) },
        buildings{
            cityLayer<drawBuildings<0>>(position, theme), cityLayer<drawBuildings<1>>(position, theme),
            cityLayer<drawBuildings<2>>(position, theme), cityLayer<drawBuildings<3>>(position, theme),
            cityLayer<drawBuildings<4>>(position, theme)
        },
        bridgeFacades{ cityLayer<drawBridgeFacades>(position, theme) }
    {
    }

    template<typename Visit>
    void HighWireScene::CityLayers::forEachLayer(Visit&& visit)
    {
        visit(sky);
        for (ProgressiveSceneLayer& layer : buildings)
        {
            visit(layer);
        }
        visit(bridgeFacades);
        if (gpuPavement)
        {
            visit(*gpuPavement);
        }
    }

    SceneBenchmark HighWireScene::benchmark() const
    {
        // The crossing crowd, the train and its street shadow, and moving traffic late in the signal cycle.
        static constexpr std::array moments{ 10.5, 21.2, 41.2 };
        auto player = std::make_unique<HighWireScene>();
        player->setCityTheme(m_theme);
        player->m_cameraSway = m_cameraSway;
        player->m_cameraFramings = m_cameraFramings;
        player->m_followWalker = m_followWalker;
        player->m_followHeightPan = m_cameraFramings.front().zoomPan;
        player->setCameraView(m_cameraPosition, m_splitView);
        return { moments, std::move(player) };
    }

    bool HighWireScene::benchmarkReady() const
    {
        return m_visibleLayersReady;
    }

    void HighWireScene::drawIcon(Canvas& canvas, const FloatRect& bounds) const
    {
        drawRooftopsIcon(canvas, bounds);
    }

    SceneReadoutColors HighWireScene::readoutColors() const
    {
        const std::span<const SceneReadoutColors> colors = m_theme == HighWireTheme::Night ? k_nightCameraColors : k_cameraColors;
        return colors[m_splitView ? 0 : static_cast<std::size_t>(m_cameraPosition)];
    }

    bool HighWireScene::wearLocalTheme(const std::wstring_view name)
    {
        const auto theme = enumValue<HighWireTheme>(k_themes, name);
        if (!theme)
            return false;
        setCityTheme(*theme);
        return true;
    }

    template<typename Visit>
    void HighWireScene::forEachCamera(Visit&& visit)
    {
        const float target = cameraSlideTarget();
        if (m_cameraProgress < 1 || target < 1)
        {
            visit(m_rooftops);
        }
        if (m_cameraProgress > 0 || target > 0)
        {
            visit(m_street);
        }
    }

    void HighWireScene::prepare(const SceneParams& params)
    {
        if (params.bounds.empty())
        {
            return;
        }
        SceneParams cityParams = params;
        forEachCamera([&](CityLayers& city) {
            cityParams.bounds = cameraBounds(wideCameraBounds(params.bounds), k_turnSideMargin);
            if (params.backend == BackendType::Direct2D)
            {
                if (!city.gpuPavement)
                {
                    city.gpuPavement.emplace(cityLayer<drawPavement>(city.position, m_theme, 0.5f));
                }
            }
            else
            {
                city.gpuPavement.reset();
            }
            city.forEachLayer([&](ProgressiveSceneLayer& layer) {
                layer.prepare(cityParams);
            });
        });
    }

    void HighWireScene::draw(Canvas& canvas, const FloatRect& bounds, const SceneTime time)
    {
        m_visibleLayersReady = false;
        if (bounds.empty())
        {
            return;
        }
        if (!m_lastCameraFrame)
        {
            // A host can defer prepare until the window size settles.
            prepare(SceneParams::FromCanvas(canvas, bounds));
        }
        const auto now = std::chrono::steady_clock::now();
        const bool resuming = std::ranges::any_of(m_swayPhases, &SwayPhase::resumeFromHold);
        if (m_lastCameraFrame && !m_warmCameraLayers && !m_heldView && !resuming)
        {
            advanceCameraSlide(std::chrono::duration<float>(now - *m_lastCameraFrame).count());
        }
        float divider = std::lerp(bounds.bottom, bounds.top, m_cameraProgress);
        float dividerHalfHeight = 1.0f;
        const Matrix3x2& transform = canvas.transform();
        if (m_cameraProgress > 0 && m_cameraProgress < 1 && transform.b == 0 && transform.d > 0)
        {
            // Both clips meet on one device pixel edge, including at a fractional display scale.
            const float pixel = std::round(transform.d * divider + transform.f);
            divider = std::clamp((pixel - transform.f) / transform.d, bounds.top, bounds.bottom);
            dividerHalfHeight = 1.0f / transform.d;
        }
        m_rooftopHeightShare = (divider - bounds.top) / bounds.height();
        AnimationFrame animation{
            .time = time,
            .drawnAt = now,
            .cycle = fractionalPart(time.cycleTime),
            .signal = streetTimeAt(time, k_signalCycleSeconds),
            .sidewalkCycle = streetTimeAt(time, k_sidewalkCycleSeconds).cycleTime,
            .followResponseRate = k_followRateAtMaxZoom * (m_cameraFramings.front().zoom / k_maxZoom),
            .holdFollow = m_heldView == static_cast<std::size_t>(CameraPosition::Rooftops)
        };
        if (m_resumeFollowAt)
        {
            if (now < *m_resumeFollowAt)
            {
                animation.holdFollow = true;
            }
            else
            {
                m_startFollowFromManualPan = true;
                if (m_lastCameraFrame && *m_lastCameraFrame < *m_resumeFollowAt)
                {
                    animation.followFrameShare = std::chrono::duration<float>(now - *m_resumeFollowAt)
                        / std::chrono::duration<float>(now - *m_lastCameraFrame);
                }
                m_resumeFollowAt.reset();
            }
        }
        for (std::size_t i{}; i < m_swayPhases.size(); ++i)
        {
            SwayPhase& sway = m_swayPhases[i];
            if (m_heldView == i || sway.resumeFromHold)
            {
                sway.offset = sway.cycle - animation.cycle;
                if (m_heldView != i)
                {
                    sway.resumeFromHold = false;
                }
            }
            else
            {
                sway.cycle = fractionalPart(animation.cycle + sway.offset);
                sway.pose = cameraPose(bounds, sway.cycle, m_cameraSway);
            }
        }
        forEachCamera([&](CityLayers& city) {
            const bool street = city.position == CameraPosition::TheAvenue;
            const FloatRect pane = street ? FloatRect{ bounds.left, divider, bounds.right, bounds.bottom }
                : FloatRect{ bounds.left, bounds.top, bounds.right, divider };
            if (pane.empty())
            {
                return;
            }
            const ScopedCanvasClip clipScope{ canvas, pane };
            drawCamera(city, canvas, bounds, pane, animation);
        });
        if (divider > bounds.top && divider < bounds.bottom)
        {
            const FloatRect strip{ bounds.left, std::max(bounds.top, divider - dividerHalfHeight),
                bounds.right, std::min(bounds.bottom, divider + dividerHalfHeight) };
            canvas.fillRectangle(strip, Color{ 0xFF000000 });
        }
        if (m_rooftopHeightShare == 0)
            m_followCamera.reset();

        m_lastSceneTime = time;
        m_visibleLayersReady = animation.layerView.detailReady && animation.layerView.deviceBuildAvailable;
        m_lastCameraFrame = m_warmCameraLayers ? std::chrono::steady_clock::now() : now;
        m_warmCameraLayers = false;
    }

    float HighWireScene::cameraSlideTarget() const
    {
        if (m_splitView)
        {
            return .5f;
        }
        return m_cameraPosition == CameraPosition::TheAvenue ? 1.0f : 0.0f;
    }

    void HighWireScene::advanceCameraSlide(const float seconds)
    {
        const float destination = cameraSlideTarget();
        if (m_cameraProgress == destination && m_slideVelocity == 0)
        {
            return;
        }
        // Critical damping carries the divider's velocity through a reversal.
        constexpr float k_responseRate{ 13.0f };
        const float offset = m_cameraProgress - destination;
        const float slope = m_slideVelocity + k_responseRate * offset;
        const float decay = std::exp(-k_responseRate * seconds);
        const float remaining = (offset + slope * seconds) * decay;
        m_cameraProgress = std::clamp(destination + remaining, 0.0f, 1.0f);
        m_slideVelocity = (m_slideVelocity - k_responseRate * slope * seconds) * decay;
        if (offset * remaining <= 0 || (std::abs(remaining) < .0001f && std::abs(m_slideVelocity) < .001f))
        {
            settleCameraSlide();
        }
    }

    void HighWireScene::drawCamera(CityLayers& city, Canvas& canvas, const FloatRect& bounds, const FloatRect& pane,
        AnimationFrame& animation)
    {
        const float cycle = animation.cycle;
        const FloatRect wide = wideCameraBounds(bounds);
        SceneFrame view = SceneFrame::FromBounds(canvas, cameraBounds(wide, k_turnSideMargin));
        // The entire image height fits a half pane. A smaller pane slides that wide shot out of view.
        const bool streetView = city.position == CameraPosition::TheAvenue;
        const float scale = cameraPaneScale(city.position);
        const FloatPoint cropSize = pane.dimensions() * (1 / scale);
        const FloatPoint cropOrigin = {
            wide.centerX() - cropSize.x * .5f,
            streetView ? wide.top : wide.bottom - cropSize.y
        };
        view.toCanvas = Matrix3x2::Translation(pane.topLeft()) * Matrix3x2::Scale(scale)
            * Matrix3x2::Translation(-cropOrigin) * view.toCanvas;
        const auto viewIndex = static_cast<std::size_t>(city.position);
        const CameraPose& camera = m_swayPhases[viewIndex].pose;
        CameraFraming& framing = m_cameraFramings[viewIndex];
        const bool followsWalker = !streetView && m_followWalker;
        if (followsWalker)
        {
            if (m_startFollowFromManualPan && !animation.holdFollow)
            {
                m_followReturnStartsAt = animation.drawnAt;
            }
            m_visibleFollowReturnShare = followReturnShare(animation.drawnAt);
        }
        const FloatPoint center{ view.width * .5f, view.height * .5f };
        const FloatPoint panSize = zoomPanSize(wide, city.position);
        const Matrix3x2 turn = cameraTurn(framing.aim, bounds);
        const Matrix3x2 pose = turn * Matrix3x2::Translation(camera.aim) * Matrix3x2::Rotation(camera.roll);
        const float margin = 2.0f * maxCameraTravel(bounds.dimensions()) + 1.0f;
        const Avenue layout = avenueIn(view, city.position, m_theme, k_wideCameraCoverage, k_turnSideMargin);
        const float wireHalfWidth = layout.halfWidth * layout.scale;
        float zoom = framing.zoom;
        if (followsWalker && wireHalfWidth > margin)
        {
            // Fit a wide split pane between the anchors while following the walker.
            const float halfView = .5f * pose.inverseAxes().transformExtent(cropSize).x;
            zoom = std::max(zoom, halfView / (wireHalfWidth - margin));
        }
        SceneFrame frame = view.within(Matrix3x2::Translation(center)
            * Matrix3x2::Scale(zoom) * pose * Matrix3x2::Translation(-center));
        std::optional<float> followShiftX;
        if (followsWalker)
        {
            const Avenue& rooftops = layout;
            constexpr float k_forwardShare{ .69f };
            const Matrix3x2& matrix = frame.toCanvas;
            // Project the pane back onto the city layers so tracking cannot pan past their edges.
            const float determinant = matrix.determinant();
            const float middle = (matrix.d * (pane.centerX() - matrix.e) - matrix.c * (pane.centerY() - matrix.f)) / determinant;
            const float halfWidth = .5f * (std::abs(matrix.d) * pane.width() + std::abs(matrix.c) * pane.height()) / determinant;
            const FloatRect panBounds = FloatRect::FromDimensions(center - panSize * .5f, panSize);
            // Keep the ends of the wire outside the pane, including the room needed for sway.
            const float left = std::min(0.0f, std::max(panBounds.left - middle, -wireHalfWidth) + halfWidth + margin);
            const float right = std::max(0.0f, std::min(panBounds.right - middle, wireHalfWidth) - halfWidth - margin);
            const float clearance = walkerClearance(halfWidth, rooftops.height * rooftops.scale);
            const float travel = halfWidth - clearance;
            const float lead = std::min(travel, (k_forwardShare - .5f) * pane.width() / matrix.a);
            const float target = followTargetX(rooftops, animation, lead / rooftops.scale) * rooftops.scale;
            const float share = followPanShare(zoom, halfWidth, wireHalfWidth);
            float trackingPan = std::clamp(target * share, left, right);
            if (m_followCamera)
            {
                const float walkerX = m_followCamera->relativeWalkerX * rooftops.walkHalfWidth * rooftops.scale;
                const float pan = keepWalkerInFrame(trackingPan, walkerX, travel, clearance);
                trackingPan = std::clamp(pan, left, right);
            }
            const float turnShift = (m_followDragX * m_visibleFollowReturnShare - framing.aim.x)
                * bounds.width() * turn.a * scale * zoom;
            followShiftX = turnShift - matrix.a * trackingPan;
        }
        applyZoomPan(frame, panSize, pane, viewIndex, followShiftX, margin, animation);
        const float walkCenter = -m_stoppedCamera.zoomPan.x * panSize.x - m_stoppedCamera.aim.x * bounds.width();
        const FloatPoint citySway = camera.travel * .5f;
        const Avenue street = avenueIn(frame, city.position, m_theme, k_wideCameraCoverage, k_turnSideMargin);
        if (m_theme == HighWireTheme::Night)
        {
            drawNightSky(street, cycle);
        }
        LayerView& viewDetail = animation.layerView;
        viewDetail.pane = pane;
        viewDetail.sampledAt = animation.drawnAt;
        viewDetail.interacting = m_heldView == viewIndex || animation.drawnAt < m_wheelSettles[viewIndex];
        city.sky.draw(frame, {}, viewDetail);
        // A manual pan can reveal either end of the city. Leave the sky beyond it clear.
        std::optional<ScopedCanvasClip> cityClip;
        if (!streetView)
        {
            const Matrix3x2& matrix = street.frame.toCanvas;
            const float middle = matrix.transform({ 0, street.horizon }).x;
            const float extent = matrix.a * street.halfWidth;
            const FloatRect cityBounds{ middle - extent, pane.top, middle + extent, pane.bottom };
            if (cityBounds.right <= pane.left || cityBounds.left >= pane.right)
            {
                return;
            }
            if (cityBounds.left > pane.left || cityBounds.right < pane.right)
            {
                cityClip.emplace(canvas, FloatRect::intersection(pane, cityBounds));
            }
        }
        city.buildings.front().draw(frame, citySway * k_horizonParallax, viewDetail);
        const SceneFrame ground = roadFrame(street, citySway);
        const SceneFrame streetLayer = streetLayerFrame(ground, city.position, m_theme, k_wideCameraCoverage, k_turnSideMargin);
        if (city.gpuPavement && canvas.backend()->type() == BackendType::Direct2D)
        {
            city.gpuPavement->draw(streetLayer, {}, viewDetail);
        }
        else
        {
            drawStreetDetails(street, ground);
        }
        const float signalPhase = animation.signal.cycleTime;
        const StreetCrowd& crowd = animation.crowdFor(canvas, bounds, m_theme);
        std::vector<CarLamps> distantLamps;
        drawTraffic(street, ground, signalPhase, crowd.vehicleGreenStart, street.tunnelBackDepth(), k_signalDepth, &distantLamps);
        std::span<const Pedestrian> remainingPeople = crowd.people;
        drawPedestrians(street, ground, remainingPeople, k_tunnelDepth);
        const BridgeShadow projection{ street };
        const float bridgeBase = std::lerp(street.horizon, street.height, k_tunnelDepth);
        const SceneFrame bridge = ground.within(Matrix3x2::Translation(0, bridgeBase)
            * Matrix3x2::Scale(projection.scale));
        const float trainX = std::lerp(-k_bridgeHalfSpan - k_coachCount * k_coachSpacing, k_bridgeHalfSpan,
            fractionalPart(2 * cycle + .44f));
        drawRoadShadow(street, bridge, projection, trainX);
        drawTunnelShade(bridge, street.theme);
        // The deck and tunnel shade the traffic. Their masonry still occludes its emitted light.
        for (const CarLamps& lamps : distantLamps)
        {
            lamps.draw();
        }
        drawRailwayBridge(bridge, trainX, street.theme);
        city.bridgeFacades.draw(streetLayer, {}, viewDetail);
        std::optional<Building> cellTower;
        std::optional<Building> nearerRoof;
        std::optional<Building> antennaBirdRoof;
        std::optional<Building> grayCatRoof;
        std::array sidewalkDepths = k_buildingLayerEdges;
        forEachBuilding(street, k_tunnelDepth, std::numeric_limits<float>::infinity(), [&](const Building& building) {
            // The midpoint selects the facade's layer. Its sidewalk starts at the far end of the wall.
            const float middle = std::midpoint(building.back, building.front);
            const auto nearEdge = std::ranges::upper_bound(k_buildingLayerEdges, middle);
            const std::size_t layer = static_cast<std::size_t>(nearEdge - k_buildingLayerEdges.begin() - 1);
            sidewalkDepths[layer] = std::min(sidewalkDepths[layer], building.back);
            if (building.hasCellTower)
            {
                cellTower = building;
            }
            else if (cellTower && building.side == cellTower->side && building.index == cellTower->index + 1)
            {
                nearerRoof = building;
            }
            else if (building.index == k_antennaBirdBuilding)
            {
                antennaBirdRoof = building;
            }
            else if (building.index == k_grayCatBuilding)
            {
                grayCatRoof = building;
            }
        });
        for (std::size_t layer = 1; layer < city.buildings.size(); ++layer)
        {
            const FloatPoint layerShift = citySway * (k_horizonParallax + street.camera.projectDepth(k_buildingDepths[layer]));
            city.buildings[layer].draw(frame, layerShift, viewDetail);
            if (layer == k_cellTowerLayer + 1)
            {
                constexpr float k_blinkDelaySeconds{ 4 };
                const float eyeOpening = dormerEyeOpening(cycle * k_sceneSeconds);
                const float delayedOpening = dormerEyeOpening(fractionalPart(cycle - k_blinkDelaySeconds / k_sceneSeconds)
                    * k_sceneSeconds);
                if (nearerRoof)
                {
                    drawDormerEyes(street, *nearerRoof, 1, layerShift, eyeOpening);
                    drawDormerEyes(street, *nearerRoof, 0, layerShift, delayedOpening);
                }
                if (antennaBirdRoof)
                {
                    drawDormerEyes(street, *antennaBirdRoof, 1, layerShift, eyeOpening);
                }
                if (grayCatRoof)
                {
                    drawDormerEyes(street, *grayCatRoof, 0, layerShift, delayedOpening);
                }
            }
            const float farDepth = sidewalkDepths[layer];
            const float nearDepth = sidewalkDepths[layer + 1];
            if (farDepth <= k_signalDepth && k_signalDepth < nearDepth)
            {
                drawPedestriansAndLamps(street, ground, remainingPeople, farDepth, k_signalDepth);
                drawCrosswalkGantry(street, ground, signalPhase, crowd.vehicleGreenStart);
                drawPedestriansAndLamps(street, ground, remainingPeople, k_signalDepth, nearDepth);
                drawTraffic(street, ground, signalPhase, crowd.vehicleGreenStart, k_signalDepth, std::numeric_limits<float>::infinity());
            }
            else
            {
                drawPedestriansAndLamps(street, ground, remainingPeople, farDepth, nearDepth);
            }
            if (layer == k_cellTowerLayer && cellTower && nearerRoof)
            {
                drawCellTowerWires(street, citySway, *cellTower, *nearerRoof);
            }
        }
        if (city.position == CameraPosition::TheAvenue)
        {
            return;
        }
        const Avenue avenue = avenueIn(frame.within(Matrix3x2::Translation(camera.travel * 1.85f)),
            CameraPosition::Rooftops, m_theme, k_wideCameraCoverage, k_turnSideMargin);
        drawWireWalk(m_wireWalk, { avenue, m_followWalker, walkCenter / avenue.scale, m_stoppedCamera.zoom },
            animation.time, cycle);
    }

    std::span<const SceneChoice> HighWireScene::choices() const
    {
        return k_choices;
    }

    std::span<const SceneReadoutColors> HighWireScene::canvasChoicePanes(const std::size_t choiceIndex) const
    {
        if (m_splitView && choiceIndex == k_cameraPositionChoice)
        {
            return m_theme == HighWireTheme::Night ? k_nightCameraColors : k_cameraColors;
        }
        return {};
    }

    std::size_t HighWireScene::chosenOption(const std::size_t choiceIndex) const
    {
        if (choiceIndex >= k_choices.size())
        {
            noReach("HighWireScene offers no such choice");
        }
        if (choiceIndex == k_themeChoice)
        {
            return static_cast<std::size_t>(m_theme);
        }
        return choiceIndex == k_cameraSwayChoice ? static_cast<std::size_t>(m_cameraSway)
            : static_cast<std::size_t>(m_cameraPosition);
    }

    void HighWireScene::chooseOption(const std::size_t choiceIndex, const std::size_t option)
    {
        if (choiceIndex >= k_choices.size() || option >= k_choices[choiceIndex].options.size())
        {
            noReach("HighWireScene offers no such option");
        }
        if (choiceIndex == k_cameraPositionChoice)
        {
            setCameraView(static_cast<CameraPosition>(option), false);
            return;
        }
        if (choiceIndex == k_themeChoice)
        {
            m_savedTheme = static_cast<HighWireTheme>(option);
            setCityTheme(m_savedTheme);
            return;
        }
        m_cameraSway = static_cast<CameraSway>(option);
    }

    void HighWireScene::setCityTheme(const HighWireTheme theme)
    {
        if (m_theme != theme)
        {
            m_theme = theme;
            m_rooftops = CityLayers{ CameraPosition::Rooftops, theme };
            m_street = CityLayers{ CameraPosition::TheAvenue, theme };
        }
    }

    float HighWireScene::followTargetX(const Avenue& rooftops, AnimationFrame& animation, const float leadDistance)
    {
        if (animation.holdFollow)
        {
            return m_followCamera ? m_followCamera->bodyX.position * rooftops.walkHalfWidth
                + m_followCamera->facingX.position * leadDistance : 0;
        }
        bool inTurnStepTurn{};
        const WalkerView view{ rooftops, m_followWalker };
        const auto [bodyX, facingX] = walkerCameraPoseAt(m_wireWalk, view, animation.time, animation.cycle, inTurnStepTurn);
        const float relativeX = bodyX / rooftops.walkHalfWidth;
        float seconds{};
        if (m_lastSceneTime)
        {
            const double cycles = static_cast<double>(animation.time.cyclesPassed) - static_cast<double>(m_lastSceneTime->cyclesPassed);
            seconds = static_cast<float>((cycles + (animation.time.cycleTime - m_lastSceneTime->cycleTime)) * k_sceneSeconds)
                * animation.followFrameShare;
        }
        // A seek starts a new shot. A paused scene can still finish a pan in real time.
        if (!m_followCamera || !inRange(seconds, 0.0f, 2 * k_followReturnSeconds))
        {
            m_followCamera = FollowCamera{ { relativeX }, { facingX } };
        }
        else if (inTurnStepTurn)
        {
            m_followCamera->bodyX.velocity = 0;
            m_followCamera->facingX.velocity = 0;
        }
        else
        {
            if (seconds == 0 && m_lastCameraFrame)
            {
                seconds = std::chrono::duration<float>(animation.drawnAt - *m_lastCameraFrame).count() * animation.followFrameShare;
            }

            m_followCamera->bodyX.advance(relativeX, seconds, animation.followResponseRate);
            m_followCamera->facingX.advance(facingX, seconds, animation.followResponseRate);
        }
        m_followCamera->relativeWalkerX = walkerXAt(m_wireWalk, view, animation.time, animation.cycle) / rooftops.walkHalfWidth;
        return m_followCamera->bodyX.position * rooftops.walkHalfWidth + m_followCamera->facingX.position * leadDistance;
    }

    void HighWireScene::applyZoomPan(SceneFrame& frame, const FloatPoint panSize, const FloatRect& pane,
        const std::size_t viewIndex, const std::optional<float> followShiftX, const float margin, const AnimationFrame& animation)
    {
        ZoomView& view = m_zoomViews[viewIndex];
        const Matrix3x2 cityToCanvas = frame.toCanvas * Matrix3x2::Scale(panSize);
        const Matrix3x2 axes = cityToCanvas.inverseAxes();
        const Matrix3x2 canvasToCity = axes * Matrix3x2::Translation(-cityToCanvas.e, -cityToCanvas.f);
        const FloatPoint cityHalf = FloatSize{ frame.width, frame.height } * 0.5f / panSize;
        const FloatPoint paneHalf = axes.transformExtent(pane.dimensions()) * .5f
            + FloatPoint{ margin } / panSize;
        const FloatPoint travel = FloatPoint{}.componentMax(cityHalf - paneHalf);
        const FloatPoint center = canvasToCity.transform(pane.center()) - cityHalf;
        const FloatRect allowedPan = FloatRect::FromDimensions(center - travel, travel * 2);
        const FloatPoint manualOrigin = allowedPan.closestPoint({});
        FloatPoint& manualPan = m_cameraFramings[viewIndex].zoomPan;
        FloatPoint pan = allowedPan.closestPoint(manualOrigin + manualPan);
        if (view.anchor)
        {
            const FloatPoint anchored = canvasToCity.transform(view.anchor->canvasPoint) - view.anchor->cityPoint;
            pan = allowedPan.closestPoint(manualOrigin + FloatRect{ -1, -1, 1, 1 }.closestPoint(anchored - manualOrigin));
        }
        if (followShiftX)
        {
            const float followOriginX = std::clamp(axes.a * *followShiftX, allowedPan.left, allowedPan.right);
            if (m_startFollowFromManualPan || view.anchor)
            {
                m_followDragPanX = pan.x - followOriginX;
                m_followHeightPan = pan - manualOrigin;
                m_startFollowFromManualPan = false;
            }
            if (!view.anchor)
            {
                pan.x = std::clamp(followOriginX + m_followDragPanX * m_visibleFollowReturnShare,
                    allowedPan.left, allowedPan.right);
            }
            const FloatPoint heightPan = allowedPan.closestPoint(manualOrigin + m_followHeightPan);
            // A horizontal pan across a rolled shot also needs a translation along the city's vertical axis.
            const float rolledY = heightPan.y + (heightPan.x - pan.x) * cityToCanvas.b / cityToCanvas.d;
            pan.y = std::clamp(rolledY, allowedPan.top, allowedPan.bottom);
            if (pan.y != rolledY)
            {
                pan.x = heightPan.x + (heightPan.y - pan.y) * cityToCanvas.d / cityToCanvas.b;
            }
            if (!view.anchor && !animation.holdFollow)
            {
                const SceneFrame pannedFrame = frame.within(Matrix3x2::Translation(pan * panSize)
                    * Matrix3x2::Translation(m_swayPhases[viewIndex].pose.travel * 1.85f));
                const Avenue walkerView = avenueIn(pannedFrame, CameraPosition::Rooftops, m_theme, k_wideCameraCoverage, k_turnSideMargin);
                const float correction = followPanY(walkerView, animation, pane) / cityToCanvas.d;
                const float correctedPan = std::clamp(pan.y + correction, allowedPan.top, allowedPan.bottom);
                m_followHeightPan.y += correctedPan - pan.y;
                pan.y = correctedPan;
            }
            if (m_visibleFollowReturnShare == 1)
            {
                m_followDragPanX = pan.x - followOriginX;
            }
        }
        manualPan = pan - manualOrigin;
        view.anchor.reset();
        frame.toCanvas = frame.toCanvas * Matrix3x2::Translation(pan * panSize);
        view.canvasToCity = Matrix3x2::Translation(-pan) * canvasToCity;
    }

    void HighWireScene::holdFollowCamera()
    {
        if (m_followReturnStartsAt)
        {
            m_followDragX *= m_visibleFollowReturnShare;
            m_followDragPanX *= m_visibleFollowReturnShare;
            m_followReturnStartsAt.reset();
        }
        m_followCorrectionY.velocity = 0;
        if (m_followWalker && !m_followCamera)
        {
            m_followCamera.emplace();
        }
        if (m_followCamera)
        {
            m_followCamera->bodyX.velocity = 0;
            m_followCamera->facingX.velocity = 0;
        }
    }

    float HighWireScene::followReturnShare(const std::chrono::steady_clock::time_point now) const
    {
        if (m_followReturnStartsAt)
        {
            const float seconds = std::chrono::duration<float>(now - *m_followReturnStartsAt).count();
            return 1 - smoothStep(0, k_followReturnSeconds, seconds);
        }
        return 1.0f;
    }

    float HighWireScene::followPanY(const Avenue& walkerView, const AnimationFrame& animation, const FloatRect& pane)
    {
        // The divider clips the rooftop view during a switch. Keep the camera at its chosen height.
        if (1 - m_cameraProgress < k_minPaneScale)
        {
            m_followCorrectionY = {};
            return 0;
        }
        const auto [crown, soles] = walkerVerticalSpanOnCanvas(m_wireWalk, { walkerView, m_followWalker },
            animation.time, animation.cycle);
        if (crown >= pane.top && soles <= pane.bottom)
        {
            m_followCorrectionY = {};
            return 0;
        }
        const float spareHeight = pane.height() - (soles - crown);
        float target = pane.centerY() - std::midpoint(crown, soles);
        if (spareHeight >= 0)
        {
            const float overflow = crown < pane.top ? pane.top - crown : pane.bottom - soles;
            const float clearance = std::min(spareHeight * .25f, .12f * pane.height());
            if (std::abs(overflow) <= 1)
            {
                m_followCorrectionY = {};
                return overflow + std::copysign(std::min(1.0f, clearance), overflow);
            }
            target = overflow + std::copysign(clearance, overflow);
        }
        if (!m_lastCameraFrame)
        {
            return target;
        }
        const float seconds = std::chrono::duration<float>(animation.drawnAt - *m_lastCameraFrame).count();
        m_followCorrectionY.position = 0;
        m_followCorrectionY.advance(target, seconds, std::max(3 / k_followReturnSeconds, animation.followResponseRate));
        return m_followCorrectionY.position;
    }

    float HighWireScene::cameraPaneScale(const CameraPosition position) const
    {
        const float share = position == CameraPosition::TheAvenue ? m_cameraProgress : 1 - m_cameraProgress;
        return std::max(share, k_minPaneScale);
    }

    void HighWireScene::setCameraView(const CameraPosition position, const bool split)
    {
        if (m_cameraPosition == position && m_splitView == split)
        {
            return;
        }
        m_cameraPosition = position;
        m_splitView = split;
        if (!m_lastCameraFrame || m_cameraProgress == cameraSlideTarget())
        {
            settleCameraSlide();
        }
        else
        {
            m_warmCameraLayers = m_cameraProgress == 0 || m_cameraProgress == 1;
            m_lastCameraFrame = std::chrono::steady_clock::now();
        }
    }

    void HighWireScene::settleCameraSlide()
    {
        m_cameraProgress = cameraSlideTarget();
        m_rooftopHeightShare = 1 - m_cameraProgress;
        m_slideVelocity = 0;
        m_warmCameraLayers = false;
    }

    std::span<const std::wstring_view> HighWireScene::switches() const
    {
        return k_switches;
    }

    std::wstring_view HighWireScene::switchTooltip(const std::size_t index) const
    {
        if (index == k_followWalkerSwitch)
            return L"Follow the tightrope walker with the rooftop camera";

        if (index != k_splitViewSwitch)
        {
            noReach("HighWireScene offers no such switch");
        }
        return L"She above them";
    }

    bool HighWireScene::showsSwitchOnCanvas(const std::size_t index) const
    {
        return index == k_splitViewSwitch;
    }

    bool HighWireScene::isSwitchOn(const std::size_t index) const
    {
        if (index == k_followWalkerSwitch)
            return m_followAfterDrag.value_or(m_followWalker);

        if (index != k_splitViewSwitch)
        {
            noReach("HighWireScene offers no such switch");
        }
        return m_splitView;
    }

    void HighWireScene::setSwitch(const std::size_t index, const bool on)
    {
        if (index == k_followWalkerSwitch)
        {
            if (m_heldView == static_cast<std::size_t>(CameraPosition::Rooftops))
            {
                m_followAfterDrag = on;
                return;
            }
            if (on != m_followWalker)
            {
                // On stopping the camera, keep subsequent crossings in the shot it left on screen.
                m_stoppedCamera = !on && m_followCamera ? m_cameraFramings.front() : CameraFraming{};
                m_followWalker = on;
                m_followCamera.reset();
                m_followDragX = 0;
                m_followDragPanX = 0;
                m_followHeightPan = m_cameraFramings.front().zoomPan;
                m_visibleFollowReturnShare = 1.0f;
                m_followCorrectionY = {};
                m_startFollowFromManualPan = on && m_lastCameraFrame && m_rooftopHeightShare > 0;
                m_resumeFollowAt.reset();
                m_followReturnStartsAt.reset();
                if (m_startFollowFromManualPan)
                {
                    const CameraFraming& framing = m_cameraFramings.front();
                    m_followCamera.emplace();
                    m_followDragX = framing.aim.x;
                    m_followDragPanX = framing.zoomPan.x;
                }
            }
            return;
        }
        if (index != k_splitViewSwitch)
        {
            noReach("HighWireScene offers no such switch");
        }
        setCameraView(m_cameraPosition, on);
    }

    std::span<const SceneGesture> HighWireScene::gestures() const
    {
        return k_gestures;
    }

    void HighWireScene::holdView(const bool held)
    {
        const std::size_t selected = static_cast<std::size_t>(m_cameraPosition);
        holdViewIn(held ? selected : m_heldView.value_or(selected), held);
    }

    void HighWireScene::holdViewIn(const std::size_t viewIndex, const bool held)
    {
        if (held)
        {
            if (m_heldView == viewIndex)
            {
                return;
            }
            if (m_heldView)
            {
                holdViewIn(*m_heldView, false);
            }
            m_heldView = viewIndex;
            m_swayPhases.at(viewIndex).resumeFromHold = true;
            if (viewIndex == static_cast<std::size_t>(CameraPosition::Rooftops))
            {
                m_resumeFollowAt.reset();
                holdFollowCamera();
            }
        }
        else if (m_heldView == viewIndex)
        {
            m_heldView.reset();
            if (const std::optional<bool> follow = std::exchange(m_followAfterDrag, {}))
            {
                setSwitch(k_followWalkerSwitch, *follow);
            }
            if (m_followWalker && viewIndex == static_cast<std::size_t>(CameraPosition::Rooftops))
            {
                m_followReturnStartsAt.reset();
                m_resumeFollowAt = std::chrono::steady_clock::now() + k_followReleaseDelay;
            }
        }
    }

    void HighWireScene::letGoView(FloatPoint, const FloatRect&)
    {
        if (m_heldView)
        {
            holdViewIn(*m_heldView, false);
        }
    }

    void HighWireScene::dragView(const FloatPoint by, const FloatRect& bounds)
    {
        dragViewIn(static_cast<std::size_t>(m_cameraPosition), by, bounds);
    }

    void HighWireScene::scrollView(const float notches)
    {
        scrollViewIn(static_cast<std::size_t>(m_cameraPosition), notches);
    }

    std::size_t HighWireScene::viewIndexAt(const FloatPoint point, const FloatRect& bounds) const
    {
        const float divider = std::lerp(bounds.top, bounds.bottom, m_rooftopHeightShare);
        const bool street = m_rooftopHeightShare == 0 || (m_rooftopHeightShare < 1 && point.y >= divider);
        return static_cast<std::size_t>(street ? CameraPosition::TheAvenue : CameraPosition::Rooftops);
    }

    void HighWireScene::dragViewIn(const std::size_t viewIndex, const FloatPoint by, const FloatRect& bounds)
    {
        if (bounds.empty())
        {
            return;
        }
        CameraFraming& framing = m_cameraFramings.at(viewIndex);
        const CameraPosition position = static_cast<CameraPosition>(viewIndex);
        const bool followsWalker = position == CameraPosition::Rooftops && m_followWalker;
        if (followsWalker && m_followReturnStartsAt)
        {
            holdFollowCamera();
        }
        const float scale = framing.zoom * cameraPaneScale(position);
        const FloatPoint panSize = zoomPanSize(wideCameraBounds(bounds), position);
        float& panX = followsWalker ? m_followDragPanX : framing.zoomPan.x;
        float& panY = followsWalker ? m_followHeightPan.y : framing.zoomPan.y;
        const FloatPoint delta = {
            dragAfterZoomPan(by.x / scale, panSize.x, panX) / bounds.width(),
            dragAfterZoomPan(by.y / scale, panSize.y, panY) / bounds.height()
        };
        ZoomView& view = m_zoomViews[viewIndex];
        if (view.anchor)
        {
            // A drag between the wheel event and its paint moves the anchored point too.
            view.anchor->canvasPoint = view.anchor->canvasPoint + by;
            view.canvasToCity = *view.canvasToCity * Matrix3x2::Translation(-by);
        }
        if (followsWalker)
        {
            m_followDragX = limitedCameraAim({ m_followDragX + delta.x, 0 }).x;
        }
        framing.aim = limitedCameraAim(framing.aim + delta);
    }

    void HighWireScene::scrollViewIn(const std::size_t viewIndex, const float notches)
    {
        constexpr float k_zoomPerNotch{ 1.18f };
        CameraFraming& framing = m_cameraFramings.at(viewIndex);
        framing.zoom = std::clamp(framing.zoom * std::pow(k_zoomPerNotch, notches), k_minZoom, k_maxZoom);
        m_wheelSettles[viewIndex] = std::chrono::steady_clock::now() + std::chrono::milliseconds(100);
    }

    void HighWireScene::scrollViewAt(const std::size_t viewIndex, const float notches, const FloatPoint point)
    {
        const CameraFraming& framing = m_cameraFramings.at(viewIndex);
        const float previousZoom = framing.zoom;
        scrollViewIn(viewIndex, notches);
        if (framing.zoom == previousZoom)
        {
            return;
        }
        ZoomView& view = m_zoomViews[viewIndex];
        if (!view.canvasToCity)
        {
            return;
        }
        view.anchor = ZoomAnchor{ point, view.canvasToCity->transform(point) };
        // Wheel events can arrive at different points before the next paint.
        view.canvasToCity = *view.canvasToCity * Matrix3x2::Translation(point)
            * Matrix3x2::Scale(previousZoom / framing.zoom) * Matrix3x2::Translation(-point);
        if (m_followWalker && viewIndex == static_cast<std::size_t>(CameraPosition::Rooftops))
        {
            holdFollowCamera();
            if (m_heldView != viewIndex)
            {
                m_resumeFollowAt = std::chrono::steady_clock::now() + k_followReleaseDelay;
            }
        }
    }

    void HighWireScene::storeView(Dom::Section& view) const
    {
        (view / k_themeNode).set(m_savedTheme);
        (view / k_cameraSwayNode).set(m_cameraSway);
        (view / k_cameraPositionNode).set(m_cameraPosition);
        (view / k_splitViewNode).set(m_splitView);
        Dom::Section& rooftopView = view.childSection(k_rooftopCameraNode);
        (rooftopView / k_followWalkerNode).set(m_followAfterDrag.value_or(m_followWalker));
        const auto& [rooftops, street] = m_cameraFramings;
        rooftops.store(rooftopView);
        street.store(view.childSection(k_streetCameraNode));
    }

    void HighWireScene::restoreView(const Dom::Section& view)
    {
        m_savedTheme = (view / k_themeNode).get<HighWireTheme>();
        setCityTheme(m_savedTheme);
        m_cameraSway = (view / k_cameraSwayNode).get<CameraSway>();
        m_cameraPosition = (view / k_cameraPositionNode).get<CameraPosition>();
        m_splitView = (view / k_splitViewNode).get<bool>();
        m_heldView.reset();
        m_followAfterDrag.reset();
        const Dom::Section& rooftopView = view.childSection(k_rooftopCameraNode);
        setSwitch(k_followWalkerSwitch, (rooftopView / k_followWalkerNode).get<bool>());
        auto& [rooftops, street] = m_cameraFramings;
        m_stoppedCamera = {};
        rooftops = CameraFraming::restored(rooftopView);
        street = CameraFraming::restored(view.childSection(k_streetCameraNode));
        m_followDragX = 0;
        m_followHeightPan = rooftops.zoomPan;
        m_followCamera.reset();
        m_lastSceneTime.reset();
        m_followCorrectionY = {};
        m_startFollowFromManualPan = false;
        m_resumeFollowAt.reset();
        m_followReturnStartsAt.reset();
        m_swayPhases = {};
        m_wheelSettles = {};
        m_followDragPanX = 0;
        m_visibleFollowReturnShare = 1.0f;
        m_zoomViews = {};
        settleCameraSlide();
        m_lastCameraFrame.reset();
    }

    Dom::Dt::Section HighWireScene::viewSchema()
    {
        const auto framing = [] {
            return Dom::Dt::Section{
                Dom::Dt::Value{ k_aimXNode, 0.0f },
                Dom::Dt::Value{ k_aimYNode, 0.0f },
                Dom::Dt::Value{ k_zoomNode, 1.0f },
                Dom::Dt::Value{ k_zoomPanXNode, 0.0f },
                Dom::Dt::Value{ k_zoomPanYNode, 0.0f }
            };
        };
        return Dom::Dt::Section{
            k_name,
            playbackSchema(),
            Dom::Dt::Value{ k_cameraSwayNode, k_defaultCameraSway },
            Dom::Dt::Value{ k_cameraPositionNode, CameraPosition::Rooftops },
            Dom::Dt::Value{ k_splitViewNode, false },
            Dom::Dt::Value{ k_themeNode, HighWireTheme::Sunset },
            Dom::Dt::Section{ k_rooftopCameraNode, framing(),
                Dom::Dt::Value{ k_followWalkerNode, k_defaultFollowWalker },
                Dom::Dt::Value{ k_followPanOffsetYNode, 0.0f } // accepted in older settings
            },
            Dom::Dt::Section{ k_streetCameraNode, framing() }
        };
    }
}
