module ClaFi.PathArt.HighWireScene;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.HighWire.Buildings;
import ClaFi.PathArt.HighWire.Pavement;
import ClaFi.PathArt.HighWire.Pedestrians;
import ClaFi.PathArt.HighWire.Railway;
import ClaFi.PathArt.HighWire.Skyline;
import ClaFi.PathArt.HighWire.Storefronts;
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
import ClaFi.Core.System.Events;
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
            { .field = 0xFF243552, .series = 0xFFFFBF64, .ink = 0xFFE6EEFC },
            { .field = 0xFFFAD1D1, .series = 0xFF803B61, .ink = 0xFF352039 },
            { .field = 0xFFB0E8F4, .series = 0xFF175880, .ink = 0xFF132D49 },
            { .field = 0xFF442754, .series = 0xFFFFBCAC, .ink = 0xFFFFF0DE },
            { .field = 0xFFC9DFEB, .series = 0xFF445B7B, .ink = 0xFF1E2A3F },
            { .field = 0xFF232323, .series = 0xFFFF7777, .ink = 0xFFF9F9F9 },
            { .field = 0xFF092C20, .series = 0xFFB4FF64, .ink = 0xFFE7FFCC },
            { .field = 0xFF162431, .series = 0xFFFFB681, .ink = 0xFFE6EEEF }
        } };

        constexpr auto k_themes = cityThemeTable([]<HighWireTheme theme>() { return cityPalette(theme).name; });
        constexpr auto k_themeIcons = cityThemeTable([]<HighWireTheme theme>() { return drawCityThemeIcon<theme>; });

        constexpr std::wstring_view k_cameraGroupName{ L"Camera" };
        constexpr std::size_t k_themeChoice{ 0 };
        constexpr std::size_t k_followWalkerSwitch{ 0 };
        constexpr std::array k_choices{
            SceneChoice{ .name = L"Theme", .options = k_themes, .optionIcons = k_themeIcons, .selectsTheme = true },
            SceneChoice{ .name = L"Sway", .options = k_cameraSwayOptions,
                .tooltip = L"Adds subtle camera motion. Turn it off if you experience motion sickness.",
                .checkboxSwitch = k_followWalkerSwitch, .groupName = k_cameraGroupName, .showsCameraReset = true }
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
            SceneGesture{ L"Drag", L"to pan across the city" },
            SceneGesture{ L"Mouse wheel", L"to zoom at the pointer" }
        };

        constexpr float k_turnSideMargin{ .52f };
        constexpr Color k_outerVignette{ 0xA3000000 };
        constexpr float k_followReturnSeconds{ 3.0f };
        constexpr float k_scaleAtUnitZoom{ .9f };
        constexpr float k_minZoom{ .25f / k_scaleAtUnitZoom };
        constexpr float k_maxZoom{ 3.0f / k_scaleAtUnitZoom };
        constexpr float k_followRateAtMaxZoom{ 1.1f };

        float followPanShare(const float zoomShare, const float halfWidth, const float cityHalfWidth)
        {
            // A wide shot can let her cross more of the view before the camera catches up.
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
            constexpr CityColors colors = { theme };
            icon.fillRoundedRectangle({ -19, -16, 19, 16 }, 4, LinearGradient::Simple({ 0, -16 }, { 0, 7 },
                palette.skyTop, palette.skyBottom));
            if constexpr (isMoonlit(theme))
            {
                icon.fillCircle({ 6, -7 }, 4.5f, SolidColor{ palette.sunDisk });
                icon.fillCircle({ 4.8f, -7.7f }, 1.4f, SolidColor{ colors(0xFFD8CBB4) });
                for (const FloatPoint star : { FloatPoint{ -13, -9 }, { -7, -5 }, { -2, -12 }, { 14, -2 } })
                {
                    icon.fillCircle(star, .75f, SolidColor{ colors(0xFFDCE7FC) });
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
            icon.fillPath(roofs, SolidColor{ ambientColor(theme, colors(0xFF785458)) });
            const auto drawWindows = [&](const SolidColor light, const SolidColor accent) {
                icon.fillRectangle({ -11, 3, -8, 7 }, light);
                icon.fillRectangle({ -16, 8, -13, 12 }, accent);
                icon.fillRectangle({ 5, 8, 8, 12 }, light);
                icon.fillRectangle({ 11, 5, 14, 9 }, accent);
            };
            if constexpr (theme == HighWireTheme::IvoryNight)
            {
                drawWindows({ 0xFFFFF1D2 }, { 0xFFC6DEFF });
            }
            else if constexpr (theme == HighWireTheme::AmberNight)
            {
                drawWindows({ 0xFFFFBF64 }, { 0xFFFF8787 });
            }
            else if constexpr (theme == HighWireTheme::MoonlitAvenue)
            {
                drawWindows({ 0xFFFFD3A5 }, { 0xFFEF9792 });
            }
        }

        struct WeatherLayer
        {
            float size;
            float density;
            float opacity;
            float parallax;
            float seed;
        };

        struct WeatherParticles
        {
            WeatherTile weather;
            FireflyTile fireflies;
        };

        constexpr float k_wireParallax{ 1.85f };
        constexpr WeatherLayer k_streetWeather{ .48f, .4f, .65f, .8f, 10 };
        constexpr WeatherLayer k_roofWeather{ .78f, .4f, .85f, 1.6f, 20 };
        constexpr WeatherLayer k_nearWeather{ 1.15f, .2f, .95f, 2.2f, 30 };

        void drawCityWeather(const SceneFrame& frame, const FloatRect& bounds, const FloatRect& cityBounds,
            const FloatPoint travel, const SceneTheme& theme, const float cycle, const WeatherLayer& layer,
            WeatherParticles* particles = nullptr)
        {
            const WeatherEffect effect = activeWeatherEffect(theme);
            if (effect == WeatherEffect::None)
            {
                return;
            }

            const FloatRect pane = frame.canvas.clipBox();
            const FloatRect visible = FloatRect::intersection(pane, cityBounds);
            if (visible.empty())
            {
                return;
            }
            std::optional<ScopedCanvasClip> clip;
            if (visible != pane)
            {
                clip.emplace(frame.canvas, visible);
            }

            // Keep the field's period independent of the part of the city in view.
            const FloatPoint center = frame.toCanvas.transform(
                FloatPoint{ frame.width, frame.height } * .5f + travel * layer.parallax);
            const float zoom = std::sqrt(frame.toCanvas.a * frame.toCanvas.d);
            const FloatPoint tile = bounds.dimensions() * zoom;
            // At a fixed field unit of 2, the leaf drawing makes a petal 16 units long.
            constexpr float k_minPetalScale{ 4.0f / 16 };
            const float layerScale = bounds.shortSide() * zoom * layer.size / 1200.0f;
            const float scale = effect == WeatherEffect::FallingPetals
                ? std::max(layerScale, k_minPetalScale) : layerScale;
            // Include particles drifting across a tile edge. Leaves reach farthest sideways, fireflies vertically.
            const FloatRect tiles = visible.inflated(133 * scale + 1, 90 * scale + 1);
            const FloatPoint origin = center - tile * .5f;
            const float left = origin.x + std::floor((tiles.left - origin.x) / tile.x) * tile.x;
            const float top = origin.y + std::floor((tiles.top - origin.y) / tile.y) * tile.y;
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
            const IntSize grid = ((tiles.bottomRight() - FloatPoint{ left, top }) / tile).roundOut();
            const SceneFrame field = {
                frame.canvas,
                tile.x / scale,
                tile.y / scale,
                2.0f,
                Matrix3x2::Translation(left, top) * Matrix3x2::Scale(scale)
            };
            drawWeather(field, cycle, weather, particles ? &particles->weather : nullptr, grid);
            drawFireflies(field, cycle, fireflies, particles ? &particles->fireflies : nullptr, grid);
        }

        void drawCityLightning(const Avenue& street, const FloatRect& cityBounds, const SceneTheme& theme,
            const float cycle)
        {
            if (theme.hasLightning <= 0.0f)
            {
                return;
            }
            FloatRect sky = cityBounds;
            sky.bottom = street.frame.toCanvas.transform({ 0, street.horizon }).y;
            const FloatRect visible = FloatRect::intersection(sky, street.frame.canvas.clipBox());
            if (!visible.empty())
            {
                const ScopedCanvasClip clip{ street.frame.canvas, visible };
                drawLightning(SceneFrame::FromBounds(street.frame.canvas, sky), cycle,
                    Lightning{ .strength = theme.hasLightning, .color = theme.sunDisk, .fadesAtEdges = true });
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

        void drawBridgeBlock(const Avenue& avenue)
        {
            const BridgeShadow projection{ avenue };
            const float trackY = avenue.roadPoint(k_tunnelDepth, 0).y
                + trackBaseY(projection.distanceToHorizon) * projection.scale;
            drawSkylineBlock(avenue, trackY);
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

        FloatRect cameraTargets(const Avenue& layout, const FloatPoint center, const FloatPoint citySize)
        {
            // The outside walls can extend beyond the ends of the wire.
            FloatRect city = { -layout.halfWidth, 0, layout.halfWidth, layout.sceneryBounds.bottom };
            forEachBuilding(layout, 0, std::numeric_limits<float>::infinity(), [&](const Building& building) {
                const float edge = building.wallPoint(layout, building.front, building.roof, building.faceWidth).x;
                city.left = std::min(city.left, edge);
                city.right = std::max(city.right, edge);
            });
            const Matrix3x2& view = layout.frame.toCanvas;
            return FloatRect::FromPoints((view.transform(city.topLeft()) - center) / citySize,
                (view.transform(city.bottomRight()) - center) / citySize);
        }
    }

    HighWireScene::HighWireScene()
        :
        ThemedScene{ Themes::highWire }
    {
        wearTheme(themes().defaultIndex);
    }

    float HighWireScene::CameraFraming::scale() const
    {
        return zoom * k_scaleAtUnitZoom;
    }

    Matrix3x2 HighWireScene::CameraFraming::transform(const FloatPoint citySize, const Matrix3x2& pose) const
    {
        const FloatPoint center = citySize * .5f;
        return Matrix3x2::Translation(center) * Matrix3x2::Scale(scale()) * pose * Matrix3x2::Translation(-center);
    }

    FloatRect HighWireScene::CameraFraming::viewInCity(const FloatPoint citySize) const
    {
        const FloatRect unit = FloatRect::FromSize({ 1, 1 });
        const FloatPoint viewSize = citySize / cameraBounds(wideCameraBounds(unit), k_turnSideMargin).dimensions();
        const FloatRect view = FloatRect::FromCenter(citySize * .5f, viewSize * .5f);
        const Matrix3x2 camera = transform(citySize, cameraTurn(aim, view));
        return camera.inverse().mapRect(view);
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
        const float zoom = std::isfinite(storedZoom)
            ? std::clamp(storedZoom, k_minZoom, k_maxZoom) : k_defaultFraming.zoom;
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
    };

    float HighWireScene::CameraView::fitZoom() const
    {
        if (bounds.empty())
        {
            return k_minZoom;
        }
        constexpr float k_cityShare{ .96f };
        const FloatPoint fit = bounds.dimensions() / (targets.dimensions() * citySizeAtUnitZoom);
        return std::clamp(k_cityShare * std::min(fit.x, fit.y), k_minZoom, k_unitFraming.zoom);
    }

    FloatRect HighWireScene::CameraView::panBounds(const float zoom) const
    {
        const FloatPoint viewHalf = bounds.dimensions() / citySizeAtUnitZoom * (.5f / zoom);
        const FloatPoint travel = safeHalfSize - viewHalf;
        FloatRect visibleCenters = targets;
        if (zoom < k_unitFraming.zoom)
        {
            // Close the pan range as the visible span grows, keeping the street at the bottom.
            const float fit = fitZoom();
            const float share = (1 / zoom - 1 / k_unitFraming.zoom) / (1 / fit - 1 / k_unitFraming.zoom);
            const FloatPoint overview = {
                targets.centerX(),
                safeHalfSize.y - bounds.height() / (2 * fit * citySizeAtUnitZoom.y)
            };
            visibleCenters = FloatRect::FromPoints(FloatPoint::between(targets.topLeft(), overview, share),
                FloatPoint::between(targets.bottomRight(), overview, share));
        }
        const float sideLimit = std::max(0.0f, travel.x);
        visibleCenters.clipTo({ -sideLimit, -std::abs(travel.y), sideLimit, travel.y });
        return FloatRect::FromPoints(centerBeforePan - visibleCenters.bottomRight(),
            centerBeforePan - visibleCenters.topLeft());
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

    HighWireScene::CityLayers::CityLayers(const HighWireTheme theme)
        :
        lighting{ theme },
        sky{ cityLayer<drawSky>(theme, 0.5f) },
        moon{ theme },
        clouds{ theme },
        buildings{
            cityLayer<drawBuildings<0>>(theme), cityLayer<drawBuildings<1>>(theme),
            cityLayer<drawBuildings<2>>(theme), cityLayer<drawBuildings<3>>(theme),
            cityLayer<drawBuildings<4>>(theme)
        },
        bridgeBlock{ cityLayer<drawBridgeBlock>(theme) },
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
        visit(bridgeBlock);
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
        player->m_manualFraming = m_manualFraming;
        player->m_liveFraming = m_manualFraming;
        player->m_followWalker = m_followWalker;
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
        const AnimationFrame animation = {
            .time = time,
            .drawnAt = now,
            .cycle = fractionalPart(time.cycleTime),
            .followResponseRate = k_followRateAtMaxZoom * (m_liveFraming.zoom / k_maxZoom)
        };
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
        FloatRect visible = bounds;
        if (canvas.transform() == Matrix3x2::Identity() && !visible.intersectWith(canvas.clipBox()))
        {
            return;
        }
        const ScopedCanvasClip clipScope{ canvas, visible };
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

    float HighWireScene::openingViewTop(const Avenue& avenue)
    {
        const FloatPoint size = { avenue.frame.width, avenue.frame.height };
        const float top = k_defaultFraming.viewInCity(size).top;
        return avenue.sceneryBounds.centerY() + (top - size.y * .5f) / avenue.scale;
    }

    RadialGradient HighWireScene::cityVignette(const SceneFrame& frame)
    {
        // Keep the vignette at unit zoom so the wider opening view shows its darker edges.
        const FloatRect window = k_unitFraming.viewInCity({ frame.width, frame.height });
        constexpr float k_extent{ 1.6f }; // in radii from the center to a corner at unit zoom
        const FloatPoint radii = window.dimensions() * (k_extent / std::numbers::sqrt2_v<float>);
        return {
            .center = window.center(),
            .radiusX = radii.x,
            .radiusY = radii.y,
            .stops = {
                { 0, k_noColor }, { .48f / k_extent, k_noColor }, { .76f / k_extent, 0x1F000000 },
                { 1 / k_extent, 0x5C000000 }, { 1.3f / k_extent, 0x8B000000 }, { 1, k_outerVignette }
            }
        };
    }

    template<void (*drawLayer)(const Avenue&)>
    ProgressiveSceneLayer HighWireScene::cityLayer(const HighWireTheme theme, const float resolution)
    {
        static constexpr auto k_drawings = cityThemeTable([]<HighWireTheme lighting>() {
            return +[](const SceneFrame& frame) {
                drawLayer(avenueIn(frame, lighting, k_wideCameraCoverage, k_turnSideMargin));
                if constexpr (drawLayer != drawPavement)
                {
                    frame.canvas.backend()->tintCachedDrawing(cityVignette(frame), frame.canvas.transform() * frame.toCanvas);
                }
            };
        });
        return ProgressiveSceneLayer{ k_drawings[static_cast<std::size_t>(theme)], resolution };
    }

    // The street and roof particles are shared by every palette in a crossfade.
    struct HighWireScene::CityWeather
    {
        FloatRect bounds;
        bool isBlending{};
        WeatherParticles street;
        WeatherParticles roof;
    };

    void HighWireScene::drawCity(Canvas& canvas, const FloatRect& bounds, const AnimationFrame& animation)
    {
        const FloatRect wide = wideCameraBounds(bounds);
        const SceneFrame view = SceneFrame::FromBounds(canvas, cameraBounds(wide, k_turnSideMargin));
        const CameraPose& camera = m_swayPhase.pose;
        const Matrix3x2 turn = cameraTurn(m_liveFraming.aim, bounds);
        const Matrix3x2 pose = turn * Matrix3x2::Translation(camera.aim);
        const float margin = 2.0f * maxCameraTravel(bounds.dimensions()) + 1.0f;
        const auto lighting = static_cast<HighWireTheme>(m_themes.pickedIndex());
        const Avenue layout = avenueIn(view, lighting, k_wideCameraCoverage, k_turnSideMargin);
        const FloatPoint citySize = { view.width, view.height };
        const bool wasFitted = m_liveFraming.zoom == m_cameraView.fitZoom();
        m_cameraView = {
            .bounds = bounds,
            .targets = cameraTargets(layout, bounds.center(), citySize),
            .centerBeforePan = -(m_liveFraming.aim * bounds.dimensions() + camera.aim) / citySize,
            .citySizeAtUnitZoom = turn.transformExtent(citySize) * k_scaleAtUnitZoom,
            .safeHalfSize = FloatPoint{ .5f } - FloatPoint{ margin } / citySize
        };
        const float fit = m_cameraView.fitZoom();
        m_liveFraming.zoom = wasFitted ? fit : std::max(fit, m_liveFraming.zoom);
        SceneFrame frame = view.within(m_liveFraming.transform(citySize, pose));
        std::optional<float> followPanX;
        if (m_followWalker && (!m_isViewHeld || !m_lastCameraFrame))
        {
            constexpr float k_forwardShare{ .69f };
            const Matrix3x2& matrix = frame.toCanvas;
            const float halfWidth = .5f * bounds.width() / matrix.a;
            const float wireHalfWidth = layout.halfWidth * layout.scale;
            const float panLimit = std::max(0.0f, wireHalfWidth - halfWidth - margin);
            const float clearance = walkerClearance(halfWidth, layout.height * layout.scale);
            const float travel = halfWidth - clearance;
            const float lead = std::min(travel, (k_forwardShare - .5f) * bounds.width() / matrix.a);
            const float target = followTargetX(layout, animation, lead / layout.scale) * layout.scale;
            const float zoomShare = std::max(0.0f,
                (m_liveFraming.zoom - k_unitFraming.zoom) / (k_maxZoom - k_unitFraming.zoom));
            const float share = followPanShare(zoomShare, halfWidth, wireHalfWidth);
            float trackingPan = std::clamp(target * share, -panLimit, panLimit);
            const float walkerX = m_followCamera->relativeWalkerX * layout.walkHalfWidth * layout.scale;
            const float pan = keepWalkerInFrame(trackingPan, walkerX, travel, clearance);
            trackingPan = std::clamp(pan, -panLimit, panLimit);
            followPanX = -(trackingPan + m_liveFraming.aim.x * bounds.width()) / view.width;
        }
        applyZoomPan(frame, layout, bounds, followPanX, animation);
        const Matrix3x2 targetsToCanvas = frame.toCanvas * Matrix3x2::Translation(citySize * .5f)
            * Matrix3x2::Scale(citySize);
        CityWeather weather{
            .bounds = targetsToCanvas.mapRect(m_cameraView.targets),
            .isBlending = m_themes.paletteShare(m_themes.pickedIndex()) < 1.0f
        };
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
            drawCityLayers(city, frame, weather, animation, viewDetail);
        }
        drawCityWeather(frame, bounds, weather.bounds, camera.travel, m_themes.worn(), animation.cycle,
            k_nearWeather);
        m_visibleLayersReady = viewDetail.detailReady && viewDetail.deviceBuildAvailable;
    }

    void HighWireScene::drawCityLayers(CityLayers& city, const SceneFrame& frame, CityWeather& weather,
        const AnimationFrame& animation, LayerView& viewDetail)
    {
        const FloatRect& bounds = viewDetail.pane;
        const float cycle = animation.cycle;
        const CameraPose& camera = m_swayPhase.pose;
        const FloatPoint citySway = camera.travel * k_cityParallax;
        const Avenue street = avenueIn(frame, city.lighting, k_wideCameraCoverage, k_turnSideMargin);
        const FloatPoint distantShift = citySway * k_horizonParallax;
        const float bottom = street.frame.toCanvas.transform({ 0, street.horizon }).y;
        if (bottom > frame.canvas.clipBox().top)
        {
            // In a tall window the whole city can fit below the top of the cached sky.
            const float skyTop = frame.toCanvas.f;
            if (skyTop > bounds.top)
            {
                const float center = street.frame.toCanvas.e;
                const float halfWidth = skyHalfWidth(street) * street.frame.toCanvas.a;
                const FloatRect extension{ center - halfWidth, bounds.top, center + halfWidth, skyTop + 1 };
                frame.canvas.fillRectangle(FloatRect::intersection(bounds, extension),
                    SolidColor{ Color::between(cityPalette(city.lighting).skyTop,
                        k_outerVignette.fullyOpaque(), k_outerVignette.opacity()) });
            }
            city.sky.draw(frame, {}, viewDetail);
            if (isMoonlit(city.lighting))
            {
                drawNightStars(street, cycle, openingViewTop(street));
                city.moon.draw(street);
            }
            drawCityLightning(street, weather.bounds, m_themes.worn(), cycle);
        }
        city.buildings.front().draw(frame, distantShift, viewDetail);
        drawSkyHalo(street);
        city.clouds.draw(street, animation.time.seconds(cycleDuration()));
        const SceneFrame ground = roadFrame(street, citySway);
        const SceneTime signal = streetTimeAt(animation.time, k_signalCycleSeconds);
        const float signalPhase = signal.cycleTime;
        const StreetCrowd crowd = m_pedestrians.crowdAt(street, animation.time);
        drawCrosswalkReflections(street, ground, signalPhase, crowd.crosswalk.greenStart);
        const SceneFrame streetLayer = streetLayerFrame(ground, city.lighting, k_wideCameraCoverage, k_turnSideMargin);
        if (city.pavement && city.pavementBackend == frame.canvas.backend()->type())
        {
            city.pavement->draw(streetLayer, {}, viewDetail);
        }
        else
        {
            drawStreetDetails(street, ground);
        }
        drawRoadCrew(street, ground, animation.time);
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
        PedestrianDrawing people{ street, ground, crowd.people, sidewalkDepths, walkSignalBrightness(signalPhase) };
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
        city.bridgeBlock.draw(frame, citySway * (k_horizonParallax + k_tunnelDepth), viewDetail);
        drawRailwayBridge(street, bridge, projection.distanceToHorizon, trainX);
        drawCrossStreet(street, bridge, projection.distanceToHorizon, cycle);
        city.bridgeFacades.draw(streetLayer, {}, viewDetail);
        city.trafficReflections.prepare(street, ground, traffic, citySway);
        city.trafficReflections.draw(frame.canvas, 0);
        drawCityWeather(frame, bounds, weather.bounds, camera.travel, m_themes.worn(), cycle,
            k_streetWeather, weather.isBlending ? &weather.street : nullptr);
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
            forEachBuilding(street, k_buildingLayerEdges[layer], k_buildingLayerEdges[layer + 1], [&](const Building& building) {
                if (projection.reachesBuilding(building.back))
                {
                    return;
                }
                const ShopKind kind = shopPaint(city.lighting, building.index).kind;
                if (kind == ShopKind::Coffee)
                {
                    drawCoffeeSteam(street, building, layerShift, cycle);
                }
                else if (kind == ShopKind::Pets && building.isLastInRow())
                {
                    drawPuppyExpression(street, building, layerShift, shopStreetPaint(street, building),
                        cycle, cityVignette(frame));
                }
            });
            city.trafficReflections.draw(frame.canvas, layer);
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
        drawCityWeather(frame, bounds, weather.bounds, camera.travel, m_themes.worn(), cycle,
            k_roofWeather, weather.isBlending ? &weather.roof : nullptr);
        const FloatPoint wireShift = camera.travel * k_wireParallax;
        const Avenue avenue = avenueIn(frame.within(Matrix3x2::Translation(wireShift)),
            city.lighting, k_wideCameraCoverage, k_turnSideMargin);
        drawWireWalk(m_wireWalk, avenue, animation.time, cycle, -wireShift / avenue.scale);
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
        emitEvent<CameraSettingsChangedEvent>();
    }

    float HighWireScene::followTargetX(const Avenue& rooftops, const AnimationFrame& animation, const float leadDistance)
    {
        bool inTurnStepTurn{};
        const auto [bodyX, facingX] = walkerCameraPoseAt(m_wireWalk, rooftops, animation.time,
            animation.cycle, inTurnStepTurn);
        const float relativeX = bodyX / rooftops.walkHalfWidth;
        float seconds{};
        if (m_lastSceneTime)
        {
            const double cycles = static_cast<double>(animation.time.cyclesPassed) - static_cast<double>(m_lastSceneTime->cyclesPassed);
            const float cycleDelta = animation.time.cycleTime - m_lastSceneTime->cycleTime;
            seconds = static_cast<float>((cycles + cycleDelta) * k_sceneSeconds);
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
                seconds = std::chrono::duration<float>(animation.drawnAt - *m_lastCameraFrame).count();
            }

            m_followCamera->bodyX.advance(relativeX, seconds, animation.followResponseRate);
            m_followCamera->facingX.advance(facingX, seconds, animation.followResponseRate);
        }
        m_followCamera->relativeWalkerX = walkerXAt(m_wireWalk, rooftops, animation.time, animation.cycle)
            / rooftops.walkHalfWidth;
        return m_followCamera->bodyX.position * rooftops.walkHalfWidth + m_followCamera->facingX.position * leadDistance;
    }

    void HighWireScene::applyZoomPan(SceneFrame& frame, const Avenue& layout, const FloatRect& bounds,
        const std::optional<float> followPanX, const AnimationFrame& animation)
    {
        const FloatPoint citySize = { frame.width, frame.height };
        const FloatRect allowedPan = m_cameraView.panBounds(m_liveFraming.zoom);
        FloatPoint& pan = m_liveFraming.zoomPan;
        if (m_zoomCenter)
        {
            // Sway can move the optical center between a wheel event and the next frame.
            pan = m_cameraView.centerBeforePan - *m_zoomCenter;
            m_zoomCenter.reset();
        }
        pan = allowedPan.closestPoint(pan);
        if (followPanX)
        {
            if (m_startFollowFromManualPan)
            {
                m_followReturnStartsAt = animation.drawnAt;
                m_followReturnOffsetX = pan.x - *followPanX;
                m_startFollowFromManualPan = false;
            }
            pan.x = std::clamp(*followPanX + m_followReturnOffsetX * followReturnShare(animation.drawnAt),
                allowedPan.left, allowedPan.right);
            const SceneFrame pannedFrame = frame.within(Matrix3x2::Translation(pan * citySize)
                * Matrix3x2::Translation(m_swayPhase.pose.travel * k_wireParallax));
            const Avenue walkerView = avenueIn(pannedFrame, layout.theme, k_wideCameraCoverage, k_turnSideMargin);
            const float correction = followPanY(walkerView, animation, bounds) / (frame.toCanvas.d * citySize.y);
            pan.y = std::clamp(pan.y + correction, allowedPan.top, allowedPan.bottom);
        }
        frame.toCanvas = frame.toCanvas * Matrix3x2::Translation(pan * citySize);
    }

    float HighWireScene::followReturnShare(const std::chrono::steady_clock::time_point now) const
    {
        if (m_followReturnStartsAt)
        {
            const float seconds = std::chrono::duration<float>(now - *m_followReturnStartsAt).count();
            return 1 - smoothStep(0, k_followReturnSeconds, seconds);
        }
        return 0.0f;
    }

    float HighWireScene::followPanY(const Avenue& walkerView, const AnimationFrame& animation, const FloatRect& bounds)
    {
        const auto [crown, soles] = walkerVerticalSpanOnCanvas(m_wireWalk, walkerView,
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
        return L"Follow Grace as she walks along the wire";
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
        return m_followWalker;
    }

    void HighWireScene::setSwitch(const std::size_t index, const bool on)
    {
        if (index != k_followWalkerSwitch)
        {
            noReach("HighWireScene offers no such switch");
        }
        if (on != m_followWalker)
        {
            m_followWalker = on;
            m_followCamera.reset();
            m_followCorrectionY = {};
            m_startFollowFromManualPan = on && m_lastCameraFrame;
            m_followReturnStartsAt.reset();
            emitEvent<CameraSettingsChangedEvent>();
        }
    }

    std::span<const SceneGesture> HighWireScene::gestures() const
    {
        return k_gestures;
    }

    void HighWireScene::holdView(const bool held)
    {
        m_isViewHeld = held;
        if (held)
        {
            m_swayPhase.resumeFromHold = true;
        }
    }

    void HighWireScene::letGoView(FloatPoint, const FloatRect&)
    {
        holdView(false);
    }

    void HighWireScene::dragView(const FloatPoint by, const FloatRect& bounds)
    {
        if (bounds.empty() || by == FloatPoint{})
        {
            return;
        }
        setSwitch(k_followWalkerSwitch, false);
        if (m_cameraView.bounds != bounds)
        {
            const FloatPoint citySize = cameraBounds(wideCameraBounds(bounds), k_turnSideMargin).dimensions();
            const Matrix3x2 turn = cameraTurn(m_liveFraming.aim, bounds);
            m_liveFraming.zoomPan = m_liveFraming.zoomPan + by / turn.transformExtent(citySize) * (1 / m_liveFraming.scale());
            m_zoomCenter.reset();
        }
        else
        {
            const FloatPoint delta = by / m_cameraView.citySizeAtUnitZoom * (1 / m_liveFraming.zoom);
            const FloatRect limits = m_cameraView.panBounds(m_liveFraming.zoom);
            m_liveFraming.zoomPan = limits.closestPoint(m_liveFraming.zoomPan + delta);
            if (m_zoomCenter)
            {
                m_zoomCenter = m_cameraView.centerBeforePan - m_liveFraming.zoomPan;
            }
        }
        m_manualFraming = m_liveFraming;
    }

    void HighWireScene::scrollView(const float notches)
    {
        scrollViewAt(notches, m_cameraView.bounds.center());
    }

    void HighWireScene::scrollViewAt(const float notches, const FloatPoint point)
    {
        if (notches == 0)
        {
            return;
        }
        setSwitch(k_followWalkerSwitch, false);
        const float previousZoom = m_liveFraming.zoom;
        m_liveFraming.zoom = std::clamp(previousZoom * std::pow(k_zoomPerNotch, notches),
            m_cameraView.fitZoom(), k_maxZoom);
        if (m_liveFraming.zoom == previousZoom)
        {
            return;
        }
        if (!m_cameraView.bounds.empty())
        {
            const FloatPoint offset = (point - m_cameraView.bounds.center()) / m_cameraView.citySizeAtUnitZoom;
            const FloatPoint shift = offset * (1 / m_liveFraming.zoom - 1 / previousZoom);
            const FloatRect limits = m_cameraView.panBounds(m_liveFraming.zoom);
            m_liveFraming.zoomPan = limits.closestPoint(m_liveFraming.zoomPan + shift);
            m_zoomCenter = m_cameraView.centerBeforePan - m_liveFraming.zoomPan;
        }
        m_manualFraming = m_liveFraming;
        m_wheelSettlesAt = std::chrono::steady_clock::now() + std::chrono::milliseconds(100);
    }

    void HighWireScene::storeView(Dom::Section& view) const
    {
        Dom::Section& camera = view.childSection(k_cameraGroupName);
        (camera / k_cameraSwayNode).set(m_cameraSway);
        (camera / k_followWalkerNode).set(m_followWalker);
        m_manualFraming.store(camera);
    }

    void HighWireScene::restoreView(const Dom::Section& view)
    {
        const Dom::Section& camera = view.childSection(k_cameraGroupName);
        m_cameraSway = (camera / k_cameraSwayNode).get<CameraSway>();
        m_followWalker = (camera / k_followWalkerNode).get<bool>();
        m_manualFraming = CameraFraming::restored(camera);
        clearCameraMotion();
        emitEvent<CameraSettingsChangedEvent>();
    }

    bool HighWireScene::canResetCamera() const
    {
        constexpr float k_framingTolerance{ .00001f };
        return m_followWalker != k_defaultFollowWalker || m_cameraSway != k_defaultCameraSway
            || m_manualFraming.aim != k_defaultFraming.aim
            || std::abs(m_manualFraming.zoom - k_defaultFraming.zoom) > k_framingTolerance
            || std::abs(m_manualFraming.zoomPan.x - k_defaultFraming.zoomPan.x) > k_framingTolerance
            || std::abs(m_manualFraming.zoomPan.y - k_defaultFraming.zoomPan.y) > k_framingTolerance;
    }

    void HighWireScene::resetCamera()
    {
        m_cameraSway = k_defaultCameraSway;
        m_followWalker = k_defaultFollowWalker;
        m_manualFraming = k_defaultFraming;
        clearCameraMotion();
        emitEvent<CameraSettingsChangedEvent>();
    }

    void HighWireScene::clearCameraMotion()
    {
        m_liveFraming = m_manualFraming;
        m_isViewHeld = false;
        m_followCamera.reset();
        m_lastSceneTime.reset();
        m_followCorrectionY = {};
        m_startFollowFromManualPan = false;
        m_followReturnOffsetX = 0;
        m_followReturnStartsAt.reset();
        m_swayPhase = {};
        m_wheelSettlesAt = {};
        m_cameraView = {};
        m_zoomCenter.reset();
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
