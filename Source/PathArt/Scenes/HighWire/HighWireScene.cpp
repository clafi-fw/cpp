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
import ClaFi.PathArt.FirefliesEffect;
import ClaFi.PathArt.LightningEffect;
import ClaFi.PathArt.WeatherEffect;
import ClaFi.PathArt.ThemeBlend;
import ClaFi.PathArt.Themes;
import ClaFi.PathArt.Types;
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
        constexpr std::array<SceneReadoutColors, k_cityThemeCount> k_readoutColors{ {
            { .field = 0xFFE6B7A5, .series = 0xFF533B50, .ink = 0xFF312630 },
            { .field = 0xFF243552, .series = 0xFFB4CFF1, .ink = 0xFFE6EEFC },
            { .field = 0xFFFAD1D1, .series = 0xFF803B61, .ink = 0xFF352039 },
            { .field = 0xFFB0E8F4, .series = 0xFF175880, .ink = 0xFF132D49 },
            { .field = 0xFF442754, .series = 0xFFFFBCAC, .ink = 0xFFFFF0DE },
            { .field = 0xFFC9DFEB, .series = 0xFF445B7B, .ink = 0xFF1E2A3F }
        } };

        constexpr auto k_themes = cityThemeTable([]<HighWireTheme theme>() { return cityPalette(theme).name; });
        constexpr auto k_themeIcons = cityThemeTable([]<HighWireTheme theme>() { return drawCityThemeIcon<theme>; });
        constexpr std::array<std::wstring_view, k_cityThemeCount> k_themeTooltips{
            L"Watch the city at sunset", L"Watch the city by moonlight",
            L"Watch the city at dawn", L"Watch the city at midday",
            L"Watch the city at twilight", L"Watch the city in winter"
        };

        constexpr std::wstring_view k_cameraGroupName{ L"Camera" };
        constexpr std::size_t k_themeChoice{ 0 };
        constexpr std::size_t k_followWalkerSwitch{ 0 };
        constexpr std::array k_choices{
            SceneChoice{ .name = L"Theme", .options = k_themes, .optionTooltips = k_themeTooltips,
                .showOnCanvas = true, .optionIcons = k_themeIcons, .selectsTheme = true },
            SceneChoice{ .name = L"Sway", .options = k_cameraSwayOptions,
                .tooltip = L"Adds subtle camera motion. Turn it off if you experience motion sickness.",
                .checkboxSwitch = k_followWalkerSwitch, .groupName = k_cameraGroupName }
        };

        constexpr std::array<std::wstring_view, 1> k_switches{ L"Follow her" };
        constexpr std::wstring_view k_followWalkerNode{ L"FollowWalker" };
        constexpr std::wstring_view k_cameraSwayNode{ L"CameraSway" };
        constexpr std::wstring_view k_aimXNode{ L"AimX" };
        constexpr std::wstring_view k_aimYNode{ L"AimY" };
        constexpr std::wstring_view k_zoomNode{ L"Zoom" };
        constexpr std::wstring_view k_zoomPanXNode{ L"ZoomPanX" };
        constexpr std::wstring_view k_zoomPanYNode{ L"ZoomPanY" };
        constexpr std::array k_gestures{
            SceneGesture{ L"Drag", L"to turn the camera" },
            SceneGesture{ L"Mouse wheel", L"to zoom at the pointer" }
        };

        constexpr float k_turnSideMargin{ .52f };
        constexpr std::chrono::seconds k_followReleaseDelay{ 3 };
        constexpr float k_followReturnSeconds{ 3.0f };
        constexpr float k_minZoom{ .9f };
        constexpr float k_maxZoom{ 3.0f };
        constexpr float k_followRateAtMaxZoom{ 1.1f };

        float followPanShare(const float zoom, const float halfWidth, const float cityHalfWidth)
        {
            // A wide shot can let her cross more of the view before the camera catches up.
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
            constexpr const SceneTheme& palette = cityPalette(theme);
            icon.fillRoundedRectangle({ -19, -16, 19, 16 }, 4, LinearGradient::Simple({ 0, -16 }, { 0, 7 },
                palette.skyTop, palette.skyBottom));
            if constexpr (isMoonlit(theme))
            {
                icon.fillCircle({ 6, -7 }, 4.5f, SolidColor{ palette.sunDisk });
                icon.fillCircle({ 4.8f, -7.7f }, 1.4f, SolidColor{ 0xFFD8CBB4 });
                for (const FloatPoint star : { FloatPoint{ -13, -9 }, { -7, -5 }, { -2, -12 }, { 14, -2 } })
                {
                    icon.fillCircle(star, .75f, SolidColor{ 0xFFDCE7FC });
                }
            }
            else if constexpr (theme == HighWireTheme::Snowfall)
            {
                for (const FloatPoint snow : { FloatPoint{ -13, -9 }, { -5, -4 }, { 1, -11 }, { 5, -2 }, { 12, -8 } })
                {
                    icon.fillCircle(snow, 1.65f, SolidColor{ 0xFFFFFFFF });
                }
            }
            else if constexpr (theme == HighWireTheme::Midday)
            {
                icon.fillCircle({ -2, -7 }, 5, SolidColor{ palette.sunDisk });
                icon.fillEllipse({ 8, -4 }, 7, 1.5f, SolidColor{ 0xDFFFFFFF });
            }
            else
            {
                icon.fillCircle({ 0, 4 }, 8, SolidColor{ palette.sunDisk });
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
            icon.fillPath(roofs, SolidColor{ ambientColor(theme, 0xFF785458) });
        }

        struct WeatherLayer
        {
            float size;
            float density;
            float opacity;
            float parallax;
            float seed;
        };

        constexpr WeatherLayer k_streetWeather{ .48f, .4f, .65f, .8f, 10 };
        constexpr WeatherLayer k_roofWeather{ .78f, .4f, .85f, 1.6f, 20 };
        constexpr WeatherLayer k_nearWeather{ 1.15f, .2f, .95f, 2.2f, 30 };

        void drawCityWeather(const SceneFrame& frame, const FloatRect& bounds, const FloatPoint travel,
            const SceneTheme& theme, const float cycle, const WeatherLayer& layer)
        {
            if (activeWeatherEffect(theme) == WeatherEffect::None)
            {
                return;
            }

            // Repeat one field across the camera's view so a pan follows the same particles.
            const FloatPoint center = frame.toCanvas.transform(
                FloatPoint{ frame.width, frame.height } * .5f + travel * layer.parallax);
            const float zoom = std::sqrt(frame.toCanvas.a * frame.toCanvas.d);
            const float scale = bounds.shortSide() * zoom / 1200.0f;
            const FloatPoint tile = bounds.dimensions() * zoom;
            const float margin = 180.0f * scale * layer.size;
            const FloatRect visible = bounds.inflated(margin);
            const FloatPoint origin = center - tile * .5f;
            const float left = origin.x + std::floor((visible.left - origin.x) / tile.x) * tile.x;
            const float top = origin.y + std::floor((visible.top - origin.y) / tile.y) * tile.y;
            Weather weather = weatherOf(theme);
            weather.opacity = layer.opacity;
            weather.density = layer.density;
            weather.fallPace = layer.size;
            weather.windPace = layer.size;
            weather.seed = layer.seed;
            Fireflies fireflies = firefliesOf(theme);
            fireflies.count = static_cast<int>(std::round(fireflies.count * layer.density));
            fireflies.opacity *= layer.opacity;
            fireflies.seed = layer.seed;
            fireflies.area = FloatRect::FromSize(tile / scale);
            for (float y = top; y < visible.bottom; y += tile.y)
            {
                for (float x = left; x < visible.right; x += tile.x)
                {
                    const SceneFrame field = {
                        frame.canvas,
                        tile.x / scale,
                        tile.y / scale,
                        2.0f * layer.size,
                        Matrix3x2::Translation(x, y) * Matrix3x2::Scale(scale)
                    };
                    drawWeather(field, cycle, weather);
                    drawFireflies(field, cycle, fireflies);
                }
            }
        }

        float skyBottom(const Avenue& street, const SceneFrame& frame, const FloatRect& bounds,
            const FloatPoint distantShift)
        {
            if (frame.canvas.backend()->type() != BackendType::Cpu || frame.canvas.transform() != Matrix3x2::Identity())
            {
                return bounds.bottom;
            }
            // The camera keeps the horizon level. Only cut off the sky where the first building
            // layer covers the entire width with pavement, even in its quarter-size preview.
            const Matrix3x2& view = street.frame.toCanvas;
            const FloatPoint shift = frame.toCanvas.transformVector(distantShift);
            const FloatPoint horizon = view.transform({ 0, street.horizon }) + shift;
            const float halfWidth = street.halfWidth * view.a;
            const float margin = 8 * frame.toCanvas.getScaleFactor() + 2;
            if (horizon.x - halfWidth > bounds.left - margin || horizon.x + halfWidth < bounds.right + margin
                || view.transform({ 0, street.sceneryBounds.bottom }).y + shift.y < bounds.bottom + margin)
            {
                return bounds.bottom;
            }
            return std::min(bounds.bottom, horizon.y + margin);
        }

        void drawCityLightning(const Avenue& street, const FloatRect& bounds, const SceneTheme& theme,
            const float cycle)
        {
            if (theme.hasLightning <= 0.0f)
            {
                return;
            }
            const float horizon = street.frame.toCanvas.transform({ 0.0f, street.horizon }).y;
            const FloatRect sky = { bounds.left, bounds.top, bounds.right, std::min(horizon, bounds.bottom) };
            if (!sky.empty())
            {
                drawLightning(SceneFrame::FromBounds(street.frame.canvas, sky), cycle,
                    Lightning{ .strength = theme.hasLightning, .color = theme.sunDisk });
            }
        }

        template<std::size_t layer>
        void drawBuildings(const Avenue& avenue)
        {
            const BridgeShadow projection{ avenue };
            if (layer == 0)
            {
                drawDistantRoofs(avenue);
                drawRoadSurface(avenue);
                const float trackY = avenue.roadPoint(k_tunnelDepth, 0).y
                    + trackBaseY(projection.distanceToHorizon) * projection.scale;
                drawSkylineBlock(avenue, trackY);
            }
            forEachBuilding(avenue, k_buildingLayerEdges[layer], k_buildingLayerEdges[layer + 1], [&](const Building& building) {
                if (!projection.reachesBuilding(building.back))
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
            const FloatPoint base = avenue.roadPoint(k_tunnelDepth, 0);
            const SceneFrame bridge = avenue.frame.within(Matrix3x2::Translation(base)
                * Matrix3x2::Scale(projection.scale));
            forEachBuilding(avenue, k_tunnelDepth, std::numeric_limits<float>::infinity(), [&](const Building& building) {
                if (projection.reachesBuilding(building.back))
                {
                    drawBuilding(avenue, avenue.frame, building);
                    drawBuildingShadow(avenue, bridge, projection, building);
                }
            });
        }

        FloatPoint zoomPanSize(const FloatRect& wide)
        {
            // Saved wheel pans use the original city dimensions, independent of the scenery painted for turns.
            return { wide.width() * 1.96f, wide.height() * 1.48f };
        }

        template<void (*draw)(const Avenue&), HighWireTheme theme>
        void drawCityLayer(const SceneFrame& frame)
        {
            draw(avenueIn(frame, theme, k_wideCameraCoverage, k_turnSideMargin));
        }

        template<void (*draw)(const Avenue&)>
        ProgressiveSceneLayer cityLayer(const HighWireTheme theme, const float resolution = 1.0f)
        {
            static constexpr auto k_drawings = cityThemeTable([]<HighWireTheme lighting>() {
                return drawCityLayer<draw, lighting>;
            });
            return ProgressiveSceneLayer{ k_drawings[static_cast<std::size_t>(theme)], resolution };
        }
    }

    HighWireScene::HighWireScene()
        :
        ThemedScene{ Themes::highWire }
    {
        wearTheme(themes().defaultIndex);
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
        float followResponseRate;
        bool holdFollow{};
        float followFrameShare{ 1.0f };
    };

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

    HighWireScene::CityLayers::CityLayers(const HighWireTheme theme)
        :
        lighting{ theme },
        sky{ cityLayer<drawSky>(theme, 0.5f) },
        buildings{
            cityLayer<drawBuildings<0>>(theme), cityLayer<drawBuildings<1>>(theme),
            cityLayer<drawBuildings<2>>(theme), cityLayer<drawBuildings<3>>(theme),
            cityLayer<drawBuildings<4>>(theme)
        },
        bridgeFacades{ cityLayer<drawBridgeFacades>(theme) },
        windowReflections{ makeWindowReflections(theme) }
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
        if (pavement)
        {
            visit(*pavement);
        }
    }

    SceneBenchmark HighWireScene::benchmark() const
    {
        // The crossing crowd, the train and its street shadow, and moving traffic late in the signal cycle.
        static constexpr std::array moments{ 10.5, 21.2, 41.2 };
        auto player = std::make_unique<HighWireScene>();
        m_themes.copyAppearanceTo(player->m_themes);
        player->m_cameraSway = m_cameraSway;
        player->m_framing = m_framing;
        player->m_followWalker = m_followWalker;
        player->m_followPanY = m_framing.zoomPan.y;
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
        return k_readoutColors[m_themes.pickedIndex()];
    }

    void HighWireScene::prepare(const SceneParams& params)
    {
        if (params.bounds.empty())
        {
            return;
        }
        SceneParams cityParams = params;
        cityParams.bounds = cameraBounds(wideCameraBounds(params.bounds), k_turnSideMargin);
        for (std::size_t index = 0; index != m_cities.size(); ++index)
        {
            if (m_themes.paletteShare(index) <= 0.0f)
            {
                m_cities[index].reset();
                continue;
            }
            const auto lighting = static_cast<HighWireTheme>(index);
            CityLayers& city = cityLayers(lighting);
            if (!city.pavement || city.pavementBackend != params.backend)
            {
                const float resolution = params.backend == BackendType::Cpu ? 1.0f : 0.5f;
                city.pavement.emplace(cityLayer<drawPavement>(lighting, resolution));
                city.pavementBackend = params.backend;
            }
            city.forEachLayer([&](ProgressiveSceneLayer& layer) {
                layer.prepare(cityParams);
            });
        }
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
        AnimationFrame animation = {
            .time = time,
            .drawnAt = now,
            .cycle = fractionalPart(time.cycleTime),
            .followResponseRate = k_followRateAtMaxZoom * (m_framing.zoom / k_maxZoom),
            .holdFollow = m_isViewHeld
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
        if (m_isViewHeld || m_swayPhase.resumeFromHold)
        {
            m_swayPhase.offset = m_swayPhase.cycle - animation.cycle;
            m_swayPhase.resumeFromHold = m_isViewHeld;
        }
        else
        {
            m_swayPhase.cycle = fractionalPart(animation.cycle + m_swayPhase.offset);
            m_swayPhase.pose = cameraPose(bounds, m_swayPhase.cycle, m_cameraSway);
        }
        const ScopedCanvasClip clipScope{ canvas, bounds };
        if (canvas.backend()->type() == BackendType::Cpu)
        {
            // Limit the cost of starting workers for many short passes over the city layers.
            constexpr int k_drawingThreads = 8;
            const auto limit = limitSpreadOverCores(k_drawingThreads);
            drawCity(canvas, bounds, animation);
        }
        else
        {
            drawCity(canvas, bounds, animation);
        }
        m_lastSceneTime = time;
        m_lastCameraFrame = now;
    }

    void HighWireScene::drawCity(Canvas& canvas, const FloatRect& bounds, const AnimationFrame& animation)
    {
        const FloatRect wide = wideCameraBounds(bounds);
        const SceneFrame view = SceneFrame::FromBounds(canvas, cameraBounds(wide, k_turnSideMargin));
        const CameraPose& camera = m_swayPhase.pose;
        if (m_followWalker)
        {
            if (m_startFollowFromManualPan && !animation.holdFollow)
            {
                m_followReturnStartsAt = animation.drawnAt;
            }
            m_visibleFollowReturnShare = followReturnShare(animation.drawnAt);
        }
        const FloatPoint center = {
            view.width * .5f,
            view.height * .5f
        };
        const FloatPoint panSize = zoomPanSize(wide);
        const Matrix3x2 turn = cameraTurn(m_framing.aim, bounds);
        const Matrix3x2 pose = turn * Matrix3x2::Translation(camera.aim);
        const float margin = 2.0f * maxCameraTravel(bounds.dimensions()) + 1.0f;
        const auto lighting = static_cast<HighWireTheme>(m_themes.pickedIndex());
        const Avenue layout = avenueIn(view, lighting, k_wideCameraCoverage, k_turnSideMargin);
        const float wireHalfWidth = layout.halfWidth * layout.scale;
        float zoom = m_framing.zoom;
        if (m_followWalker && wireHalfWidth > margin)
        {
            const float halfView = .5f * bounds.width() / pose.a;
            zoom = std::max(zoom, halfView / (wireHalfWidth - margin));
        }
        SceneFrame frame = view.within(Matrix3x2::Translation(center)
            * Matrix3x2::Scale(zoom) * pose * Matrix3x2::Translation(-center));
        std::optional<float> followShiftX;
        if (m_followWalker)
        {
            constexpr float k_forwardShare{ .69f };
            const Matrix3x2& matrix = frame.toCanvas;
            // Project the view back onto the city layers so tracking cannot pan past their edges.
            const float middle = (bounds.centerX() - matrix.e) / matrix.a;
            const float halfWidth = .5f * bounds.width() / matrix.a;
            const FloatRect panBounds = FloatRect::FromDimensions(center - panSize * .5f, panSize);
            // Keep the ends of the wire outside the view, including the room needed for sway.
            const float left = std::min(0.0f, std::max(panBounds.left - middle, -wireHalfWidth) + halfWidth + margin);
            const float right = std::max(0.0f, std::min(panBounds.right - middle, wireHalfWidth) - halfWidth - margin);
            const float clearance = walkerClearance(halfWidth, layout.height * layout.scale);
            const float travel = halfWidth - clearance;
            const float lead = std::min(travel, (k_forwardShare - .5f) * bounds.width() / matrix.a);
            const float target = followTargetX(layout, animation, lead / layout.scale) * layout.scale;
            const float share = followPanShare(zoom, halfWidth, wireHalfWidth);
            float trackingPan = std::clamp(target * share, left, right);
            if (m_followCamera)
            {
                const float walkerX = m_followCamera->relativeWalkerX * layout.walkHalfWidth * layout.scale;
                const float pan = keepWalkerInFrame(trackingPan, walkerX, travel, clearance);
                trackingPan = std::clamp(pan, left, right);
            }
            const float turnShift = (m_followDragX * m_visibleFollowReturnShare - m_framing.aim.x)
                * bounds.width() * turn.a * zoom;
            followShiftX = turnShift - matrix.a * trackingPan;
        }
        applyZoomPan(frame, panSize, bounds, followShiftX, margin, animation);
        const float walkCenter = -m_stoppedCamera.zoomPan.x * panSize.x - m_stoppedCamera.aim.x * bounds.width();
        LayerView viewDetail = {
            .pane = bounds,
            .sampledAt = animation.drawnAt,
            .interacting = m_isViewHeld || animation.drawnAt < m_wheelSettlesAt
        };
        // An interrupted crossfade can leave more than two palettes visible. Give each
        // new layer its share of the city drawn so far, keeping the first one opaque.
        float total = 0.0f;
        for (std::size_t index = 0; index != m_cities.size(); ++index)
        {
            const float share = m_themes.paletteShare(index);
            if (share <= 0.0f)
            {
                continue;
            }
            total += share;
            const ScopedCanvasOpacity opacity{ canvas, share / total };
            CityLayers& city = cityLayers(static_cast<HighWireTheme>(index));
            drawCityLayers(city, frame, bounds, walkCenter, animation, viewDetail);
        }
        drawCityWeather(frame, bounds, camera.travel, m_themes.worn(), animation.cycle, k_nearWeather);
        m_visibleLayersReady = viewDetail.detailReady && viewDetail.deviceBuildAvailable;
    }

    void HighWireScene::drawCityLayers(CityLayers& city, const SceneFrame& frame, const FloatRect& bounds,
        const float walkCenter, const AnimationFrame& animation, LayerView& viewDetail)
    {
        const float cycle = animation.cycle;
        const CameraPose& camera = m_swayPhase.pose;
        const FloatPoint citySway = camera.travel * .5f;
        const Avenue street = avenueIn(frame, city.lighting, k_wideCameraCoverage, k_turnSideMargin);
        const FloatPoint distantShift = citySway * k_horizonParallax;
        const float bottom = skyBottom(street, frame, bounds, distantShift);
        if (bottom > bounds.top)
        {
            std::optional<ScopedCanvasClip> clip{};
            if (bottom < bounds.bottom)
            {
                clip.emplace(frame.canvas, FloatRect{ bounds.left, bounds.top, bounds.right, bottom });
            }
            if (isMoonlit(city.lighting))
            {
                drawNightSky(street, cycle);
            }
            city.sky.draw(frame, {}, viewDetail);
        }
        drawCityLightning(street, bounds, m_themes.worn(), cycle);
        city.buildings.front().draw(frame, distantShift, viewDetail);
        const SceneFrame ground = roadFrame(street, citySway);
        const SceneTime signal = streetTimeAt(animation.time, k_signalCycleSeconds);
        const float signalPhase = signal.cycleTime;
        const StreetCrowd crowd = m_pedestrians.crowdAt(street, animation.time);
        const bool isNight = street.theme == HighWireTheme::Night;
        if (isNight)
        {
            drawCrosswalkReflections(street, ground, signalPhase, crowd.crosswalk.greenStart);
        }
        const SceneFrame streetLayer = streetLayerFrame(ground, city.lighting, k_wideCameraCoverage, k_turnSideMargin);
        if (city.pavement && city.pavementBackend == frame.canvas.backend()->type())
        {
            city.pavement->draw(streetLayer, {}, viewDetail);
        }
        else
        {
            drawStreetDetails(street, ground);
        }
        const Traffic traffic = m_traffic.trafficAt(street, signal, crowd.crosswalk);
        drawHeadlightBeams(street, ground, traffic);
        std::vector<CarLamps> distantLamps;
        m_trafficDrawing.draw(street, ground, city.windowReflections, traffic,
            street.tunnelBackDepth(), k_signalDepth, &distantLamps);
        struct Dormer
        {
            int buildingIndex;
            int bay;
            float blinkDelay;
            std::optional<Building> roof{};
        };
        std::array dormers{
            Dormer{ k_rightCafeBuilding, 1, 0 },
            Dormer{ k_grayCatBuilding, 0, 4 },
            Dormer{ k_loungingCatBuilding, 0, 11 }
        };
        std::array sidewalkDepths = k_buildingLayerEdges;
        forEachBuilding(street, k_tunnelDepth, std::numeric_limits<float>::infinity(), [&](const Building& building) {
            // The midpoint selects the facade's layer. Its sidewalk starts at the far end of the wall.
            const float middle = std::midpoint(building.back, building.front);
            const auto nearEdge = std::ranges::upper_bound(k_buildingLayerEdges, middle);
            const std::size_t layer = static_cast<std::size_t>(nearEdge - k_buildingLayerEdges.begin() - 1);
            sidewalkDepths[layer] = std::min(sidewalkDepths[layer], building.back);
            for (Dormer& dormer : dormers)
            {
                if (building.index == dormer.buildingIndex)
                {
                    dormer.roof = building;
                }
            }
        });
        const bool hasWalkLight = isNight && isWalkPhase(signalPhase);
        PedestrianDrawing people{ street, ground, crowd.people, sidewalkDepths, hasWalkLight };
        people.draw(k_tunnelDepth);
        const BridgeShadow projection{ street };
        const FloatPoint bridgeBase = street.roadPoint(k_tunnelDepth, 0);
        const SceneFrame shadow = ground.within(Matrix3x2::Translation(bridgeBase)
            * Matrix3x2::Scale(projection.scale));
        const SceneFrame bridge = street.uprightAt(ground, bridgeBase, projection.scale);
        const float trainX = std::lerp(-k_bridgeHalfSpan - k_coachCount * k_coachSpacing, k_bridgeHalfSpan,
            fractionalPart(2 * cycle + .44f));
        drawRoadShadow(street, shadow, projection, trainX);
        drawTunnelShade(street, bridge);
        // The deck and tunnel shade the traffic. Their masonry still occludes its emitted light.
        for (const CarLamps& lamps : distantLamps)
        {
            lamps.draw();
        }
        drawRailwayBridge(street, bridge, projection.distanceToHorizon, trainX);
        drawCrossStreet(street, bridge, projection.distanceToHorizon, cycle);
        city.bridgeFacades.draw(streetLayer, {}, viewDetail);
        drawCityWeather(frame, bounds, camera.travel, m_themes.worn(), cycle, k_streetWeather);
        for (std::size_t layer = 1; layer < city.buildings.size(); ++layer)
        {
            if (layer + 1 == city.buildings.size())
            {
                // The side street disappears behind the nearest block.
                PedestrianDrawing shoppers{ street, ground, crowd.sideStreet };
                shoppers.draw(std::numeric_limits<float>::infinity());
            }
            const FloatPoint layerShift = citySway * (k_horizonParallax + k_buildingDepths[layer]);
            city.buildings[layer].draw(frame, layerShift, viewDetail);
            if (layer + 1 == city.buildings.size())
            {
                for (const Dormer& dormer : dormers)
                {
                    if (dormer.roof)
                    {
                        const float seconds = fractionalPart(cycle - dormer.blinkDelay / k_sceneSeconds) * k_sceneSeconds;
                        drawDormerEyes(street, *dormer.roof, dormer.bay, layerShift, dormerEyeOpening(seconds));
                    }
                }
            }
            const float farDepth = sidewalkDepths[layer];
            const float nearDepth = sidewalkDepths[layer + 1];
            if (farDepth <= k_signalDepth && k_signalDepth < nearDepth)
            {
                people.drawWithLamps(farDepth, k_signalDepth);
                const GantryLights lights = drawCrosswalkGantry(street, ground, signalPhase, crowd.crosswalk.greenStart);
                people.drawWithLamps(k_signalDepth, nearDepth);
                m_trafficDrawing.draw(street, ground, city.windowReflections, traffic,
                    k_signalDepth, k_streetLampDepths.back());
                // A bus roof can still be under the lights after its near bumper passes the gantry.
                lights.draw();
            }
            else
            {
                people.drawWithLamps(farDepth, nearDepth);
            }
        }
        // A passing bus can hide the base of the nearest streetlamp.
        m_trafficDrawing.draw(street, ground, city.windowReflections, traffic,
            k_streetLampDepths.back(), std::numeric_limits<float>::infinity());
        drawCityWeather(frame, bounds, camera.travel, m_themes.worn(), cycle, k_roofWeather);
        const Avenue avenue = avenueIn(frame.within(Matrix3x2::Translation(camera.travel * 1.85f)),
            city.lighting, k_wideCameraCoverage, k_turnSideMargin);
        drawWireWalk(m_wireWalk, { avenue, m_followWalker, walkCenter / avenue.scale, m_stoppedCamera.zoom },
            animation.time, cycle);
    }

    HighWireScene::CityLayers& HighWireScene::cityLayers(const HighWireTheme lighting)
    {
        std::unique_ptr<CityLayers>& layers = m_cities[static_cast<std::size_t>(lighting)];
        if (!layers)
        {
            layers = std::make_unique<CityLayers>(lighting);
        }
        return *layers;
    }

    std::span<const SceneChoice> HighWireScene::choices() const
    {
        return k_choices;
    }

    std::size_t HighWireScene::chosenOption(const std::size_t choiceIndex) const
    {
        if (choiceIndex >= k_choices.size())
        {
            noReach("HighWireScene offers no such choice");
        }
        if (choiceIndex == k_themeChoice)
        {
            return m_themes.pickedIndex();
        }
        return static_cast<std::size_t>(m_cameraSway);
    }

    void HighWireScene::chooseOption(const std::size_t choiceIndex, const std::size_t option)
    {
        if (choiceIndex >= k_choices.size() || option >= k_choices[choiceIndex].options.size())
        {
            noReach("HighWireScene offers no such option");
        }
        if (choiceIndex == k_themeChoice)
        {
            setTheme(option);
            return;
        }
        m_cameraSway = static_cast<CameraSway>(option);
    }

    float HighWireScene::followTargetX(const Avenue& rooftops, const AnimationFrame& animation, const float leadDistance)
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

    void HighWireScene::applyZoomPan(SceneFrame& frame, const FloatPoint panSize, const FloatRect& bounds,
        const std::optional<float> followShiftX, const float margin, const AnimationFrame& animation)
    {
        const Matrix3x2 cityToCanvas = frame.toCanvas * Matrix3x2::Scale(panSize);
        const Matrix3x2 axes = cityToCanvas.inverseAxes();
        const Matrix3x2 canvasToCity = axes * Matrix3x2::Translation(-cityToCanvas.e, -cityToCanvas.f);
        const FloatPoint cityHalf = FloatSize{ frame.width, frame.height } * 0.5f / panSize;
        const FloatPoint viewHalf = axes.transformExtent(bounds.dimensions()) * .5f
            + FloatPoint{ margin } / panSize;
        const FloatPoint travel = FloatPoint{}.componentMax(cityHalf - viewHalf);
        const FloatPoint center = canvasToCity.transform(bounds.center()) - cityHalf;
        const FloatRect allowedPan = FloatRect::FromDimensions(center - travel, travel * 2);
        const FloatPoint manualOrigin = allowedPan.closestPoint({});
        FloatPoint& manualPan = m_framing.zoomPan;
        FloatPoint pan = allowedPan.closestPoint(manualOrigin + manualPan);
        if (m_zoomView.anchor)
        {
            const ZoomAnchor& anchor = *m_zoomView.anchor;
            const FloatPoint anchored = canvasToCity.transform(anchor.canvasPoint) - anchor.cityPoint;
            pan = allowedPan.closestPoint(manualOrigin + FloatRect{ -1, -1, 1, 1 }.closestPoint(anchored - manualOrigin));
        }
        if (followShiftX)
        {
            const float followOriginX = std::clamp(axes.a * *followShiftX, allowedPan.left, allowedPan.right);
            if (m_startFollowFromManualPan || m_zoomView.anchor)
            {
                m_followDragPanX = pan.x - followOriginX;
                m_followPanY = pan.y - manualOrigin.y;
                m_startFollowFromManualPan = false;
            }
            if (!m_zoomView.anchor)
            {
                pan.x = std::clamp(followOriginX + m_followDragPanX * m_visibleFollowReturnShare,
                    allowedPan.left, allowedPan.right);
            }
            pan.y = std::clamp(manualOrigin.y + m_followPanY, allowedPan.top, allowedPan.bottom);
            if (!m_zoomView.anchor && !animation.holdFollow)
            {
                const SceneFrame pannedFrame = frame.within(Matrix3x2::Translation(pan * panSize)
                    * Matrix3x2::Translation(m_swayPhase.pose.travel * 1.85f));
                const auto lighting = static_cast<HighWireTheme>(m_themes.pickedIndex());
                const Avenue walkerView = avenueIn(pannedFrame, lighting, k_wideCameraCoverage, k_turnSideMargin);
                const float correction = followPanY(walkerView, animation, bounds) / cityToCanvas.d;
                const float correctedPan = std::clamp(pan.y + correction, allowedPan.top, allowedPan.bottom);
                m_followPanY += correctedPan - pan.y;
                pan.y = correctedPan;
            }
            if (m_visibleFollowReturnShare == 1)
            {
                m_followDragPanX = pan.x - followOriginX;
            }
        }
        manualPan = pan - manualOrigin;
        m_zoomView.anchor.reset();
        frame.toCanvas = frame.toCanvas * Matrix3x2::Translation(pan * panSize);
        m_zoomView.canvasToCity = Matrix3x2::Translation(-pan) * canvasToCity;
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

    float HighWireScene::followPanY(const Avenue& walkerView, const AnimationFrame& animation, const FloatRect& bounds)
    {
        const auto [crown, soles] = walkerVerticalSpanOnCanvas(m_wireWalk, { walkerView, m_followWalker },
            animation.time, animation.cycle);
        if (crown >= bounds.top && soles <= bounds.bottom)
        {
            m_followCorrectionY = {};
            return 0;
        }
        const float spareHeight = bounds.height() - (soles - crown);
        float target = bounds.centerY() - std::midpoint(crown, soles);
        if (spareHeight >= 0)
        {
            const float overflow = crown < bounds.top ? bounds.top - crown : bounds.bottom - soles;
            const float clearance = std::min(spareHeight * .25f, .12f * bounds.height());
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

    std::span<const std::wstring_view> HighWireScene::switches() const
    {
        return k_switches;
    }

    std::wstring_view HighWireScene::switchTooltip(const std::size_t index) const
    {
        if (index != k_followWalkerSwitch)
        {
            noReach("HighWireScene offers no such switch");
        }
        return L"Follow the tightrope walker";
    }

    bool HighWireScene::showsSwitchOnCanvas(const std::size_t index) const
    {
        return index == k_followWalkerSwitch;
    }

    bool HighWireScene::isSwitchOn(const std::size_t index) const
    {
        if (index != k_followWalkerSwitch)
        {
            noReach("HighWireScene offers no such switch");
        }
        return m_followAfterDrag.value_or(m_followWalker);
    }

    void HighWireScene::setSwitch(const std::size_t index, const bool on)
    {
        if (index != k_followWalkerSwitch)
        {
            noReach("HighWireScene offers no such switch");
        }
        if (m_isViewHeld)
        {
            m_followAfterDrag = on;
            return;
        }
        if (on != m_followWalker)
        {
            // On stopping the camera, keep subsequent crossings in the shot it left on screen.
            m_stoppedCamera = !on && m_followCamera ? m_framing : CameraFraming{};
            m_followWalker = on;
            m_followCamera.reset();
            m_followDragX = 0;
            m_followDragPanX = 0;
            m_followPanY = m_framing.zoomPan.y;
            m_visibleFollowReturnShare = 1.0f;
            m_followCorrectionY = {};
            m_startFollowFromManualPan = on && m_lastCameraFrame;
            m_resumeFollowAt.reset();
            m_followReturnStartsAt.reset();
            if (m_startFollowFromManualPan)
            {
                m_followCamera.emplace();
                m_followDragX = m_framing.aim.x;
                m_followDragPanX = m_framing.zoomPan.x;
            }
        }
    }

    std::span<const SceneGesture> HighWireScene::gestures() const
    {
        return k_gestures;
    }

    void HighWireScene::holdView(const bool held)
    {
        if (m_isViewHeld == held)
        {
            return;
        }
        m_isViewHeld = held;
        if (held)
        {
            m_swayPhase.resumeFromHold = true;
            m_resumeFollowAt.reset();
            holdFollowCamera();
        }
        else
        {
            if (const std::optional<bool> follow = std::exchange(m_followAfterDrag, {}))
            {
                setSwitch(k_followWalkerSwitch, *follow);
            }
            if (m_followWalker)
            {
                m_followReturnStartsAt.reset();
                m_resumeFollowAt = std::chrono::steady_clock::now() + k_followReleaseDelay;
            }
        }
    }

    void HighWireScene::letGoView(FloatPoint, const FloatRect&)
    {
        holdView(false);
    }

    void HighWireScene::dragView(const FloatPoint by, const FloatRect& bounds)
    {
        if (bounds.empty())
        {
            return;
        }
        if (m_followWalker && m_followReturnStartsAt)
        {
            holdFollowCamera();
        }
        const FloatPoint panSize = zoomPanSize(wideCameraBounds(bounds));
        float& panX = m_followWalker ? m_followDragPanX : m_framing.zoomPan.x;
        float& panY = m_followWalker ? m_followPanY : m_framing.zoomPan.y;
        const FloatPoint delta = {
            dragAfterZoomPan(by.x / m_framing.zoom, panSize.x, panX) / bounds.width(),
            dragAfterZoomPan(by.y / m_framing.zoom, panSize.y, panY) / bounds.height()
        };
        if (m_zoomView.anchor)
        {
            // A drag between the wheel event and its paint moves the anchored point too.
            m_zoomView.anchor->canvasPoint = m_zoomView.anchor->canvasPoint + by;
            m_zoomView.canvasToCity = *m_zoomView.canvasToCity * Matrix3x2::Translation(-by);
        }
        if (m_followWalker)
        {
            m_followDragX = limitedCameraAim({ m_followDragX + delta.x, 0 }).x;
        }
        m_framing.aim = limitedCameraAim(m_framing.aim + delta);
    }

    void HighWireScene::scrollView(const float notches)
    {
        constexpr float k_zoomPerNotch{ 1.18f };
        m_framing.zoom = std::clamp(m_framing.zoom * std::pow(k_zoomPerNotch, notches), k_minZoom, k_maxZoom);
        m_wheelSettlesAt = std::chrono::steady_clock::now() + std::chrono::milliseconds(100);
    }

    void HighWireScene::scrollViewAt(const float notches, const FloatPoint point)
    {
        const float previousZoom = m_framing.zoom;
        scrollView(notches);
        if (m_framing.zoom == previousZoom)
        {
            return;
        }
        if (!m_zoomView.canvasToCity)
        {
            return;
        }
        m_zoomView.anchor = ZoomAnchor{
            point,
            m_zoomView.canvasToCity->transform(point)
        };
        // Wheel events can arrive at different points before the next paint.
        m_zoomView.canvasToCity = *m_zoomView.canvasToCity * Matrix3x2::Translation(point)
            * Matrix3x2::Scale(previousZoom / m_framing.zoom) * Matrix3x2::Translation(-point);
        if (m_followWalker)
        {
            holdFollowCamera();
            if (!m_isViewHeld)
            {
                m_resumeFollowAt = std::chrono::steady_clock::now() + k_followReleaseDelay;
            }
        }
    }

    void HighWireScene::storeView(Dom::Section& view) const
    {
        Dom::Section& camera = view.childSection(k_cameraGroupName);
        (camera / k_cameraSwayNode).set(m_cameraSway);
        (camera / k_followWalkerNode).set(m_followAfterDrag.value_or(m_followWalker));
        m_framing.store(camera);
    }

    void HighWireScene::restoreView(const Dom::Section& view)
    {
        const Dom::Section& camera = view.childSection(k_cameraGroupName);
        m_cameraSway = (camera / k_cameraSwayNode).get<CameraSway>();
        m_isViewHeld = false;
        m_followAfterDrag.reset();
        m_followWalker = (camera / k_followWalkerNode).get<bool>();
        m_stoppedCamera = {};
        m_framing = CameraFraming::restored(camera);
        m_followDragX = 0;
        m_followPanY = m_framing.zoomPan.y;
        m_followCamera.reset();
        m_lastSceneTime.reset();
        m_followCorrectionY = {};
        m_startFollowFromManualPan = false;
        m_resumeFollowAt.reset();
        m_followReturnStartsAt.reset();
        m_swayPhase = {};
        m_wheelSettlesAt = {};
        m_followDragPanX = 0;
        m_visibleFollowReturnShare = 1.0f;
        m_zoomView = {};
        m_lastCameraFrame.reset();
        m_visibleLayersReady = false;
    }

    Dom::Dt::Section HighWireScene::viewSchema()
    {
        return Dom::Dt::Section{
            k_name,
            playbackSchema(),
            Dom::Dt::Section{
                k_cameraGroupName,
                Dom::Dt::Value{ k_cameraSwayNode, k_defaultCameraSway },
                Dom::Dt::Value{ k_followWalkerNode, k_defaultFollowWalker },
                Dom::Dt::Value{ k_aimXNode, k_defaultFraming.aim.x },
                Dom::Dt::Value{ k_aimYNode, k_defaultFraming.aim.y },
                Dom::Dt::Value{ k_zoomNode, k_defaultFraming.zoom },
                Dom::Dt::Value{ k_zoomPanXNode, k_defaultFraming.zoomPan.x },
                Dom::Dt::Value{ k_zoomPanYNode, k_defaultFraming.zoomPan.y }
            }
        };
    }
}
