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
        constexpr std::array k_choices{
            SceneChoice{ .name = L"Theme", .options = k_themes, .optionTooltips = k_themeTooltips,
                .optionIcons = k_themeIcons, .isLocalTheme = true },
            SceneChoice{ .name = L"Camera", .options = k_cameraPositions,
                .optionTooltips = k_cameraPositionTooltips, .showOnCanvas = true, .optionIcons = k_cameraPositionIcons,
                .combinedViewSwitch = k_splitViewSwitch },
            SceneChoice{ L"Camera sway", k_cameraSwayOptions,
                L"Adds subtle camera motion. Turn it off if you experience motion sickness." }
        };

        constexpr std::array<std::wstring_view, 1> k_switches{ L"Both" };
        constexpr std::wstring_view k_splitViewNode{ L"SplitView" };
        constexpr std::wstring_view k_themeNode{ L"Theme" };
        constexpr std::wstring_view k_cameraSwayNode{ L"CameraSway" };
        constexpr std::wstring_view k_cameraPositionNode{ L"CameraPosition" };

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

        template<void (*draw)(const Avenue&), CameraPosition position, HighWireTheme theme>
        void drawCityLayer(const SceneFrame& frame)
        {
            draw(avenueIn(frame, position, theme));
        }

        template<void (*draw)(const Avenue&)>
        SceneLayer cityLayer(const CameraPosition position, const HighWireTheme theme, const float resolution = 1.0f)
        {
            const bool night = theme == HighWireTheme::Night;
            const SceneLayer::Drawing drawing = position == CameraPosition::Rooftops
                ? (night ? drawCityLayer<draw, CameraPosition::Rooftops, HighWireTheme::Night>
                         : drawCityLayer<draw, CameraPosition::Rooftops, HighWireTheme::Sunset>)
                : (night ? drawCityLayer<draw, CameraPosition::TheAvenue, HighWireTheme::Night>
                         : drawCityLayer<draw, CameraPosition::TheAvenue, HighWireTheme::Sunset>);
            return SceneLayer{ drawing, SceneLayer::Sampling::Bilinear, resolution };
        }
    }

    struct HighWireScene::AnimationFrame
    {
        SceneTime time;
        float cycle;
        SceneTime signal;
        float sidewalkCycle;
        FloatPoint crowdViewportSize{};
        std::optional<StreetCrowd> crowd{};

        [[nodiscard]] const StreetCrowd& crowdFor(const SceneFrame& view, const Avenue&, CameraPosition);
    };

    const StreetCrowd& HighWireScene::AnimationFrame::crowdFor(const SceneFrame& view, const Avenue& street,
        const CameraPosition position)
    {
        const FloatPoint viewportSize{ view.width, view.height };
        if (!crowd || viewportSize != crowdViewportSize)
        {
            // Both cameras follow the rooftop layout's shop doors, including those outside the street view.
            crowd = streetCrowd(position == CameraPosition::Rooftops
                ? street : avenueIn(view, CameraPosition::Rooftops, street.theme), signal, sidewalkCycle);
            crowdViewportSize = viewportSize;
        }
        return *crowd;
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
        const auto theme = std::ranges::find(k_themes, name);
        if (theme == k_themes.end())
        {
            return false;
        }
        setCityTheme(static_cast<HighWireTheme>(theme - k_themes.begin()));
        return true;
    }

    template<typename Visit>
    void HighWireScene::forEachCamera(const FloatRect& bounds, Visit&& visit)
    {
        if (bounds.empty())
        {
            return;
        }
        if (m_splitView)
        {
            const float middle = std::midpoint(bounds.top, bounds.bottom);
            visit(m_rooftops, FloatRect{ bounds.left, bounds.top, bounds.right, middle });
            visit(m_street, FloatRect{ bounds.left, middle, bounds.right, bounds.bottom });
            return;
        }
        if (m_cameraProgress < 1 || m_cameraPosition == CameraPosition::Rooftops)
        {
            visit(m_rooftops, bounds);
        }
        if (m_cameraProgress > 0 || m_cameraPosition == CameraPosition::TheAvenue)
        {
            visit(m_street, bounds);
        }
    }

    void HighWireScene::prepare(const SceneParams& params)
    {
        forEachCamera(params.bounds, [&](CityLayers& city, const FloatRect& viewport) {
            SceneParams cityParams = params;
            cityParams.bounds = cameraBounds(viewport);
            city.sky.prepare(cityParams);
            for (SceneLayer& buildings : city.buildings)
            {
                buildings.prepare(cityParams);
            }
            city.bridgeFacades.prepare(cityParams);
            if (params.backend == BackendType::Direct2D)
            {
                if (!city.gpuPavement)
                {
                    city.gpuPavement.emplace(cityLayer<drawPavement>(city.position, m_theme, 0.5f));
                }
                city.gpuPavement->prepare(cityParams);
            }
            else
            {
                city.gpuPavement.reset();
            }
        });
    }

    void HighWireScene::draw(Canvas& canvas, const FloatRect& bounds, const SceneTime time)
    {
        if (bounds.empty())
        {
            return;
        }
        const auto now = std::chrono::steady_clock::now();
        if (m_lastCameraFrame && !m_warmCameraLayers && !m_splitView)
        {
            advanceCameraBlend(std::chrono::duration<float>(now - *m_lastCameraFrame).count());
        }
        const float blend = smoothStep(0, .98f, m_cameraProgress);
        AnimationFrame animation{
            .time = time,
            .cycle = fractionalPart(time.cycleTime),
            .signal = streetTimeAt(time, k_signalCycleSeconds),
            .sidewalkCycle = streetTimeAt(time, k_sidewalkCycleSeconds).cycleTime
        };
        if (m_warmCameraLayers && canvas.backend()->type() == BackendType::Direct2D)
        {
            // Prime the detailed rooftops at their widest crop before timing the camera move.
            drawCamera(m_rooftops, canvas, bounds, animation, .42f);
        }
        forEachCamera(bounds, [&](CityLayers& city, const FloatRect& viewport) {
            const bool street = city.position == CameraPosition::TheAvenue;
            const bool hidden = !m_splitView && (street ? blend == 0 : blend == 1);
            if (hidden && !m_warmCameraLayers)
            {
                return;
            }
            const float opacity = street && !m_splitView ? blend : 1.0f;
            const float cropProgress = !street && !m_splitView && !hidden ? blend : 0.0f;
            const ScopedCanvasOpacity layer{ canvas, opacity };
            drawCamera(city, canvas, viewport, animation, cropProgress);
        });
        // The first draw can build both cameras' device bitmaps before the dissolve starts.
        m_lastCameraFrame = m_warmCameraLayers ? std::chrono::steady_clock::now() : now;
        m_warmCameraLayers = false;
    }

    void HighWireScene::advanceCameraBlend(const float seconds)
    {
        const float destination = m_cameraPosition == CameraPosition::TheAvenue ? 1.0f : 0.0f;
        if (m_cameraProgress == destination && m_blendVelocity == 0)
        {
            return;
        }
        // Critical damping carries the visible blend and its velocity through a reversal.
        constexpr float k_responseRate{ 9.6f };
        const float offset = m_cameraProgress - destination;
        const float slope = m_blendVelocity + k_responseRate * offset;
        const float decay = std::exp(-k_responseRate * seconds);
        m_cameraProgress = std::clamp(destination + (offset + slope * seconds) * decay, 0.0f, 1.0f);
        m_blendVelocity = (m_blendVelocity - k_responseRate * slope * seconds) * decay;
        if (std::abs(m_cameraProgress - destination) < .0001f && std::abs(m_blendVelocity) < .001f)
        {
            settleCameraBlend();
        }
    }

    void HighWireScene::drawCamera(CityLayers& city, Canvas& canvas, const FloatRect& bounds, AnimationFrame& animation,
        const float cropProgress)
    {
        const float cycle = animation.cycle;
        const SceneFrame view = SceneFrame::FromBounds(canvas, cameraBounds(bounds));
        const CameraPose camera = cameraPose(bounds, cycle, m_cameraSway);
        const FloatPoint center{ view.width * .5f, view.height * .5f };
        SceneFrame frame = view.within(Matrix3x2::Translation(center + camera.aim)
            * Matrix3x2::Rotation(camera.roll) * Matrix3x2::Translation(-center.x, -center.y));
        if (cropProgress > 0)
        {
            const Avenue rooftops = avenueIn(frame, CameraPosition::Rooftops, m_theme);
            const float crossingY = std::lerp(rooftops.horizon, rooftops.height, k_crosswalkMiddle);
            const FloatPoint crosswalk = rooftops.frame.toCanvas.transform({ 0, crossingY });
            const FloatPoint cropCrosswalk = {
                bounds.centerX(),
                bounds.top + .80f * bounds.height()
            };
            constexpr float k_crosswalkZoom{ 3.18f };
            const float zoom = std::pow(k_crosswalkZoom, cropProgress);
            const FloatPoint shift = crosswalk * (1 - zoom) + (cropCrosswalk - crosswalk) * cropProgress;
            frame.toCanvas = Matrix3x2::Translation(shift) * Matrix3x2::Scale(zoom) * frame.toCanvas;
        }
        const FloatPoint citySway = camera.travel * .5f;
        const Avenue street = avenueIn(frame, city.position, m_theme);
        canvas.pushClip(bounds);
        if (m_theme == HighWireTheme::Night)
        {
            drawNightSky(street, cycle);
        }
        city.sky.draw(frame);
        city.buildings.front().draw(frame, citySway * k_horizonParallax);
        const SceneFrame ground = roadFrame(street, citySway);
        const SceneFrame streetLayer = streetLayerFrame(ground, city.position, m_theme);
        if (city.gpuPavement && canvas.backend()->type() == BackendType::Direct2D)
        {
            city.gpuPavement->draw(streetLayer);
        }
        else
        {
            drawStreetDetails(street, ground);
        }
        const float signalPhase = animation.signal.cycleTime;
        const StreetCrowd& crowd = animation.crowdFor(frame, street, city.position);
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
        city.bridgeFacades.draw(streetLayer);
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
            city.buildings[layer].draw(frame, layerShift);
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
            canvas.popClip();
            return;
        }
        const Avenue avenue = avenueIn(frame.within(Matrix3x2::Translation(camera.travel * 1.85f)), CameraPosition::Rooftops, m_theme);
        drawWireWalk(m_wireWalk, avenue, animation.time, cycle);
        canvas.popClip();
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
            setCameraPosition(static_cast<CameraPosition>(option));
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

    void HighWireScene::setCameraPosition(const CameraPosition position)
    {
        if (m_cameraPosition == position && !m_splitView)
        {
            return;
        }
        m_cameraPosition = position;
        if (m_splitView || !m_lastCameraFrame)
        {
            settleCameraBlend();
        }
        else
        {
            m_warmCameraLayers = m_blendVelocity == 0;
            m_lastCameraFrame = std::chrono::steady_clock::now();
        }
        m_splitView = false;
    }

    void HighWireScene::settleCameraBlend()
    {
        m_cameraProgress = m_cameraPosition == CameraPosition::TheAvenue ? 1.0f : 0.0f;
        m_blendVelocity = 0;
        m_warmCameraLayers = false;
    }

    std::span<const std::wstring_view> HighWireScene::switches() const
    {
        return k_switches;
    }

    std::wstring_view HighWireScene::switchTooltip(const std::size_t index) const
    {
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
        if (index != k_splitViewSwitch)
        {
            noReach("HighWireScene offers no such switch");
        }
        return m_splitView;
    }

    void HighWireScene::setSwitch(const std::size_t index, const bool on)
    {
        if (index != k_splitViewSwitch)
        {
            noReach("HighWireScene offers no such switch");
        }
        if (m_splitView != on)
        {
            m_splitView = on;
            settleCameraBlend();
        }
    }

    void HighWireScene::storeView(Dom::Section& view) const
    {
        (view / k_themeNode).set(m_savedTheme);
        (view / k_cameraSwayNode).set(m_cameraSway);
        (view / k_cameraPositionNode).set(m_cameraPosition);
        (view / k_splitViewNode).set(m_splitView);
    }

    void HighWireScene::restoreView(const Dom::Section& view)
    {
        m_savedTheme = (view / k_themeNode).get<HighWireTheme>();
        setCityTheme(m_savedTheme);
        m_cameraSway = (view / k_cameraSwayNode).get<CameraSway>();
        m_cameraPosition = (view / k_cameraPositionNode).get<CameraPosition>();
        m_splitView = (view / k_splitViewNode).get<bool>();
        settleCameraBlend();
        m_lastCameraFrame.reset();
    }

    Dom::Dt::Section HighWireScene::viewSchema()
    {
        return Dom::Dt::Section{
            k_name,
            Dom::Dt::Value{ k_cameraSwayNode, k_defaultCameraSway },
            Dom::Dt::Value{ k_cameraPositionNode, CameraPosition::Rooftops },
            Dom::Dt::Value{ k_splitViewNode, false },
            Dom::Dt::Value{ k_themeNode, HighWireTheme::Sunset }
        };
    }
}
