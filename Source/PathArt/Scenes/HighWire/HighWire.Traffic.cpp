module ClaFi.PathArt.HighWire.Traffic;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.HighWire.Railway;
import ClaFi.PathArt.HighWire.StreetLayout;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi::PathArt::HighWire
{
    using namespace ::ClaFi::Graphics;

    float carLength(const bool bus, const float depth)
    {
        return (bus ? 12.0f : 5.5f) + (bus ? 23.0f : 13.0f) * std::min(depth, 1.15f);
    }

    constexpr float k_lensY{ -1.875f };

    float lensHalfWidth(const float distance)
    {
        // Widen distant lenses where each one covers a fraction of a pixel.
        return 1.15f + .35f * distance;
    }

    void CarLamps::draw() const
    {
        const Color emission = isApproaching ? Color{ 0xFFFFFBF1 } : Color{ 0xFFFF382D };
        const SolidColor light{ Color::between(emission, 0xFFA48A7A, .06f * distance)
            .withOpacity(presence) };
        const float halfWidth = lensHalfWidth(distance);
        const float halfHeight = .575f + .28f * distance;
        // The lens follows the car's perspective. Its halo spreads around the projected center.
        SceneFrame haloFrame = car;
        haloFrame.toCanvas = Matrix3x2::Identity();
        // Use the rectangle fast path when camera roll moves a lens corner by less than a tenth of a pixel.
        const float lensSkew = std::abs(car.toCanvas.b) * halfWidth + std::abs(car.toCanvas.c) * halfHeight;
        const Color haloColor = emission.withOpacity((isApproaching ? .48f : .43f) * presence);
        for (const PixelPath& clip : clips)
        {
            car.canvas.pushClip(clip);
        }
        for (const float x : { -offset, offset })
        {
            const FloatPoint center = car.toCanvas.transform({ x, k_lensY });
            drawGlow(haloFrame, center, haloRadius, haloColor);
            if (lensSkew < .1f)
            {
                const FloatPoint extent = {
                    halfWidth * std::abs(car.toCanvas.a),
                    halfHeight * std::abs(car.toCanvas.d)
                };
                fillBox(haloFrame, FloatRect::FromCenter(center, extent), light);
            }
            else
            {
                fillBox(car, { x - halfWidth, k_lensY - halfHeight, x + halfWidth, k_lensY + halfHeight }, light);
            }
        }
        for (std::size_t i = 0; i < clips.size(); ++i)
        {
            car.canvas.popClip();
        }
    }

    struct Vehicle
    {
        int index;
        bool isBus;
        float depth;

        [[nodiscard]] constexpr float halfWidth() const { return isBus ? 7.2f : 5.9f; }
    };

    struct VehicleView
    {
        FloatPoint farOffset;
        float taper;
        bool isApproaching;
        float pixelsPerUnit;
    };

    void addWheels(PixelPath& path, const Vehicle& vehicle, const VehicleView& view, const auto& point)
    {
        // A wheel lies in the side plane. Its fore-and-aft radius follows the lane into the distance.
        const float radius = vehicle.isBus ? 1.65f : 1.19f;
        const float along = std::min(.09f, .62f * radius / -view.farOffset.y);
        for (const float axle : { .15f, .84f })
        {
            const FloatPoint hub = point(vehicle.halfWidth() - .10f, axle, radius);
            const FloatPoint rim = point(vehicle.halfWidth() - .10f, axle + along, radius) - hub;
            const FloatPoint up = { 0, radius * (1 - axle * view.taper) };
            path.moveTo(hub - up);
            path.quadTo(hub - up + rim, hub + rim);
            path.quadTo(hub + up + rim, hub + up);
            path.quadTo(hub + up - rim, hub - rim);
            path.quadTo(hub - up - rim, hub - up);
            path.close();
        }
    }

    void clipLampsBehind(const std::span<CarLamps> lampsBehind, const Matrix3x2& toCanvas,
        const PixelPath& body, const float bodyTop, const float cabinTop, const auto& addCabin)
    {
        for (CarLamps& lamps : lampsBehind | std::views::reverse)
        {
            if (lamps.bounds.bottom < std::min(bodyTop, cabinTop))
            {
                break;
            }
            const auto exclude = [&](PixelPath& outline) {
                outline.transform(toCanvas);
                outline.addRect(lamps.bounds.inflated(1));
                outline.setFillRule(FillRule::EvenOdd);
            };
            // Separate holes keep the overlap between the cabin and the body opaque.
            if (lamps.bounds.bottom >= bodyTop)
            {
                exclude(lamps.clips.emplace_back(body));
            }
            if (lamps.bounds.bottom >= cabinTop)
            {
                PixelPath& cabin = lamps.clips.emplace_back();
                addCabin(cabin);
                exclude(cabin);
            }
        }
    }

    void drawVehicle(const SceneFrame& car, const Vehicle& vehicle, const VehicleView& view,
        const Color paint, const HighWireTheme theme, PixelPath& path, const std::span<CarLamps> lampsBehind)
    {
        const bool isBus = vehicle.isBus;
        const float depth = vehicle.depth;
        const float halfWidth = vehicle.halfWidth();
        const float pixelWidth = 2 * halfWidth * view.pixelsPerUnit;
        const float detail = smoothStep(34, 48, pixelWidth);
        const bool hasDetail = detail > 0;
        const float shade = avenueShadeAtDepth(depth);
        const auto inShade = [shade, theme](const Color color) {
            return ambientColor(theme, Color::between(color, k_cityShadow, shade));
        };
        const Color body = inShade(Color::between(0xFF9E7C6B, paint, std::min(.55f + depth, 1.0f)));
        const Color glass = Color::between(body, inShade(0xFF23263A), .88f);
        const Color sky = theme == HighWireTheme::Night ? Color{ 0xFF728CC0 } : Color{ 0xFFFFDBA8 };
        const Color roof = Color::between(body, sky, isBus ? .36f : .26f);
        const auto fill = [&](const Color color) {
            fillShape(car, path, SolidColor{ color });
            path.clear();
        };
        // The near bumper is the origin. Positive across faces the center of the road.
        const auto point = [&](const float across, const float along, const float height) {
            const float scale = 1 - along * view.taper;
            return view.farOffset * along + FloatPoint{ view.isApproaching ? across : -across, -height } * scale;
        };
        const auto deck = [&](const float width, const float start, const float end, const float height) {
            addQuad(path, point(-width, start, height), point(width, start, height),
                point(width, end, height), point(-width, end, height));
        };
        const auto sidePanel = [&](const float start, const float end, const float bottom, const float top) {
            addQuad(path, point(halfWidth, start, bottom), point(halfWidth, end, bottom),
                point(halfWidth, end, top), point(halfWidth, start, top));
        };

        const float shoulder = isBus ? 14.8f : 3.5f;
        const float base = isBus ? 1.05f : .67f;
        const float bottom = std::lerp(base, .13f, detail);
        const float sill = view.isApproaching ? .25f : .13f;
        const float roofStart = view.isApproaching ? .42f : .27f;
        const float roofEnd = view.isApproaching ? .73f : .58f;
        constexpr float k_roofHeight{ 7.2f };
        // Join the cabin and the lower body in one silhouette.
        if (hasDetail)
        {
            path.moveTo(point(-halfWidth + .8f, 0, bottom));
            path.lineTo(point(halfWidth - .8f, 0, bottom));
            path.quadTo(point(halfWidth, 0, bottom), point(halfWidth, .03f, bottom));
            path.lineTo(point(halfWidth, .96f, bottom));
            path.lineTo(point(halfWidth, 1, shoulder - .7f));
            path.quadTo(point(halfWidth, 1, shoulder), point(halfWidth - .8f, 1, shoulder));
            path.lineTo(point(.8f - halfWidth, 1, shoulder));
            path.quadTo(point(-halfWidth, 1, shoulder), point(-halfWidth, .95f, shoulder));
            path.lineTo(point(-halfWidth, .06f, shoulder));
            path.quadTo(point(-halfWidth, 0, shoulder), point(-halfWidth, 0, shoulder - .8f));
            path.lineTo(point(-halfWidth, 0, base + .7f));
            path.quadTo(point(-halfWidth, 0, bottom), point(-halfWidth + .8f, 0, bottom));
        }
        else
        {
            path.moveTo(point(-halfWidth, 0, base));
            path.lineTo(point(halfWidth, 0, base));
            path.lineTo(point(halfWidth, 1, base));
            path.lineTo(point(halfWidth, 1, shoulder));
            path.lineTo(point(-halfWidth, 1, shoulder));
            path.lineTo(point(-halfWidth, 0, shoulder));
        }
        path.close();
        const auto addCabin = [&](PixelPath& outline) {
            outline.moveTo(point(-5.4f, sill, shoulder - .2f));
            outline.lineTo(point(5.4f, sill, shoulder - .2f));
            outline.lineTo(point(5.4f, view.isApproaching ? .87f : .75f, shoulder - .2f));
            outline.lineTo(point(4.6f, roofEnd, k_roofHeight));
            outline.lineTo(point(-4.6f, roofEnd, k_roofHeight));
            outline.lineTo(point(-4.6f, roofStart, k_roofHeight));
            outline.close();
        };
        if (!lampsBehind.empty())
        {
            const float roll = halfWidth * std::abs(car.toCanvas.b);
            const float bodyTop = car.toCanvas.transform(point(0, 1, shoulder)).y - roll;
            const float cabinTop = isBus ? std::numeric_limits<float>::infinity()
                : car.toCanvas.transform(point(0, roofEnd, k_roofHeight)).y - roll;
            clipLampsBehind(lampsBehind, car.toCanvas, path, bodyTop, cabinTop, addCabin);
        }
        if (!isBus)
        {
            addCabin(path);
        }
        fill(Color::between(body, glass, .41f * detail));
        if (hasDetail)
        {
            fillBox(car, { .18f - halfWidth, -shoulder, halfWidth - .18f, -base }, SolidColor{ body });
        }
        const float busWindowBase = view.isApproaching ? 4.7f : 7.1f;
        if (isBus)
        {
            deck(halfWidth - .18f, .01f, .99f, shoulder);
            sidePanel(.01f, .99f, 4, 4.7f);
            fill(roof);
            deck(3.2f, .37f, .58f, shoulder);
            path.addRect({ -6.5f, -12.1f, 6.5f, -busWindowBase });
            for (int bay = 0; bay < 6; ++bay)
            {
                const float start = .025f + .16f * bay;
                sidePanel(start, start + .14f, 6, 12.1f);
            }
            if (hasDetail)
            {
                path.addRect({ -5.2f, -14.1f, 5.2f, -12.5f });
            }
        }
        else
        {
            deck(4.5f, roofStart, roofEnd, k_roofHeight);
            addQuad(path, point(-5.45f, .02f, 3.15f), point(5.45f, .02f, 3.15f),
                point(5.4f, sill, shoulder), point(-5.4f, sill, shoulder));
            fill(roof);
            addQuad(path, point(-4.95f, sill, 3.75f), point(4.95f, sill, 3.75f),
                point(4.2f, roofStart, 6.9f), point(-4.2f, roofStart, 6.9f));
            if (pixelWidth >= 18)
            {
                const float pillar = std::midpoint(roofStart, roofEnd);
                addQuad(path, point(5.32f, sill + .06f, 3.8f), point(5.32f, pillar - .02f, 3.8f),
                    point(4.65f, pillar - .02f, 6.8f), point(4.65f, roofStart + .03f, 6.8f));
                addQuad(path, point(5.32f, pillar + .02f, 3.8f), point(5.32f, view.isApproaching ? .82f : .70f, 3.8f),
                    point(4.65f, roofEnd - .02f, 6.8f), point(4.65f, pillar + .02f, 6.8f));
            }
        }
        if (hasDetail)
        {
            addWheels(path, vehicle, view, point);
            path.addRect({ -2.65f, -2.48f, 2.65f, -1.27f });
        }
        fill(glass);
        const Color cabin = theme == HighWireTheme::Night ? Color{ 0xFFE2AC74 } : sky;
        if (isBus)
        {
            // The roof hatch stays visible even when the window details are too small to draw.
            deck(2.9f, .39f, .57f, shoulder);
            fill(Color::between(glass, cabin, .34f));
        }
        if (!hasDetail)
        {
            return;
        }
        path.addRect({ -1.13f, -2.23f, 1.13f, -1.52f });
        if (isBus)
        {
            path.addRect({ -.16f, -12.1f, .16f, -busWindowBase });
            for (int bay = 0; bay < 6; ++bay)
            {
                const float start = .025f + .16f * bay;
                sidePanel(start, start + .14f, 10.1f, 12.1f);
            }
            fill(Color::between(glass, cabin, .34f * detail));
            fillBox(car, { -3.2f, -13.6f, 3.2f, -13 }, SolidColor{ Color{ 0xFFFFC67E }.withOpacity(detail) });
        }
        else
        {
            addQuad(path, point(-4.2f, roofStart, 6.9f), point(4.2f, roofStart, 6.9f),
                point(4.36f, std::lerp(roofStart, sill, .22f), 6.2f), point(-4.64f, std::lerp(roofStart, sill, .6f), 5));
            fill(Color::between(glass, sky, .23f * detail));
        }
    }

    // The integral of a linear speed ramp rounds off both braking and pulling away.
    float rampedTravelTime(const float time, const float rampTime)
    {
        const float ramp = std::clamp(time, 0.0f, rampTime);
        return .5f * ramp * ramp / rampTime + std::max(0.0f, time - rampTime);
    }

    struct LaneCar
    {
        int index;
        bool bus;
        float arrivalSeconds;
        float releaseSeconds;
        float cruiseSpeed;
        float rampTime;
        float bumperGap;
        float paceFrequency;
        float pacePhase;
        float paceSwing;
    };

    std::vector<LaneCar> makeTrafficLane(const int lane)
    {
        struct Lane
        {
            int carCount;
            float speed;
        };
        constexpr std::array<Lane, 6> k_lanes{ {
            { 20, .028f }, { 23, .032f }, { 32, .049f },
            { 31, .054f }, { 23, .030f }, { 21, .029f }
        } };
        const auto [carCount, speed] = k_lanes[lane];
        const bool busLane = lane == 0 || lane == 5;
        const bool fastLane = lane == 2 || lane == 3;
        const float firstArrival = -2.60f + 2.35f * pseudoRandom(lane, 17);
        // Spread arrivals up to amber. The next lane leader brakes for the upcoming red.
        const float headway = (k_amberStart * k_signalCycleSeconds - firstArrival) / carCount;
        float releaseSeconds = k_earliestVehicleGreen * k_signalCycleSeconds;
        std::vector<LaneCar> cars;
        cars.reserve(carCount);
        for (int place = 0; place < carCount; ++place)
        {
            const int index = lane * 32 + place;
            const bool bus = busLane && place % 6 == (lane == 0 ? 1 : 3);
            const float clearance = pseudoRandom(index, 7);
            const float gap = 1.1f + 4.4f * clearance * clearance;
            const float reaction = pseudoRandom(index, 29);
            // The lead driver can anticipate green. Each follower reacts to the car ahead.
            if (place == 0)
            {
                releaseSeconds += std::lerp(-.30f, 2.2f, reaction);
            }
            else
            {
                releaseSeconds += fastLane ? std::lerp(.25f, .85f, reaction) : std::lerp(.35f, 1.25f, reaction);
            }
            const float arrivalOffset = place == 0 ? 0.0f : .32f * (pseudoRandom(index, 3) - .5f);
            const float arrival = firstArrival + headway * (place + arrivalOffset);
            const float cruise = speed * (4.0f / 3) * (1.055f + .20f * clearance);
            const float ramp = (bus ? 1.5f : .75f) + 1.15f * pseudoRandom(index, 13);
            const float frequency = k_2Pi / (7.0f + 2.0f * pseudoRandom(index, 21));
            const float phase = k_2Pi * pseudoRandom(index, 24);
            const float swing = .17f + .14f * pseudoRandom(index, 26);
            cars.push_back({ index, bus, arrival, releaseSeconds, cruise, ramp, gap, frequency, phase, swing });
        }
        return cars;
    }

    // Invert the road projection starting at the adjacent bumper.
    float roadDistanceAtDepth(const float depth, float distance)
    {
        const float inverseDepth = 1 / depth;
        for (int step = 0; step < 3; ++step)
        {
            distance += (inverseDepth - 1 / roadDepthAtDistance(distance)) / (7.8f + 84 * distance * distance);
        }
        return distance;
    }

    float bumperSpacing(const float leaderDistance, const float direction, const bool bus, const float gap,
        const float bodyScale)
    {
        const float distance = std::clamp(leaderDistance, 0.0f, 1.0f);
        const float depth = roadDepthAtDistance(distance);
        const float body = (carLength(bus, depth) + gap) * bodyScale;
        float behind = depth * (1 - body);
        if (direction > 0)
        {
            // Here the follower's far bumper faces the leader. Its body is drawn at its near bumper's scale.
            behind = depth / (1 - body);
            behind = depth / (1 - (carLength(bus, behind) + gap) * bodyScale);
        }
        return std::abs(roadDistanceAtDepth(behind, distance) - distance);
    }

    const std::vector<LaneCar>& trafficLane(const int lane)
    {
        static const std::array k_lanes{ makeTrafficLane(0), makeTrafficLane(1), makeTrafficLane(2),
            makeTrafficLane(3), makeTrafficLane(4), makeTrafficLane(5) };
        return k_lanes[lane];
    }

    float curbLaneBrakingTime(const int bank, const float progress)
    {
        const LaneCar& lead = trafficLane(bank == 0 ? 0 : 5).front();
        return std::lerp(lead.arrivalSeconds - lead.rampTime, lead.arrivalSeconds, progress);
    }

    void forEachLaneCar(const int lane, const float phase, const float greenStart, const float bodyScale,
        const auto& visit)
    {
        const std::vector<LaneCar>& cars = trafficLane(lane);
        const float direction = lane < 3 ? -1.0f : 1.0f;
        // Leave room above the walkers' heads in the lower camera's view.
        const float nearEdge = roadDistanceAtDepth(k_signalCrossingDepth * (1 + k_crosswalkDepthSpan),
            k_signalCrossingDistance);
        const float stopLine = direction < 0
            ? -roadDistanceAtDepth(k_signalCrossingDepth * (1 - k_vehicleStopGap * bodyScale), k_signalCrossingDistance)
            : nearEdge - bumperSpacing(nearEdge, direction, cars.front().bus, k_vehicleStopGap, bodyScale);
        // Shift the drivers' reactions with the actual green, then ease back onto the timetable by amber.
        const float departureDelay = (greenStart - k_earliestVehicleGreen) * k_signalCycleSeconds
            * (1 - smoothStep(greenStart, k_amberStart, phase));
        float leader = std::numeric_limits<float>::infinity();
        bool busAhead = cars.back().bus;
        // The previous green's last car can still be ahead of the next queue.
        for (const int cycleOffset : { 1, 0, -1 })
        {
            const float seconds = (phase + cycleOffset) * k_signalCycleSeconds;
            const float departureSeconds = seconds - (cycleOffset == 0 ? departureDelay : 0);
            float stop = stopLine;
            for (std::size_t place = 0; place < cars.size(); ++place)
            {
                const LaneCar& car = cars[place];
                const bool nearerBus = direction < 0 ? busAhead : car.bus;
                if (place > 0)
                {
                    stop -= bumperSpacing(direction * stop, direction, nearerBus, car.bumperGap, bodyScale);
                }
                // Arrival is timed at the stop line. A standing queue meets the driver farther upstream.
                const float queueArrival = car.arrivalSeconds - (stopLine - stop) / car.cruiseSpeed;
                const float wait = car.releaseSeconds - queueArrival;
                float travel = seconds - queueArrival;
                if (wait > 0)
                {
                    const float ramp = std::min(wait, car.rampTime);
                    travel = rampedTravelTime(departureSeconds - car.releaseSeconds, ramp)
                        - rampedTravelTime(queueArrival - seconds, ramp);
                }
                // Integrate the change in cruising speed from the driver's own stopping position.
                const float paceChange = (std::sin(car.pacePhase + car.paceFrequency * travel) - std::sin(car.pacePhase))
                    / car.paceFrequency;
                const float freePosition = stop + car.cruiseSpeed * (travel + car.paceSwing * paceChange);
                const float spacing = bumperSpacing(direction * leader, direction, nearerBus, .55f * car.bumperGap, bodyScale);
                const float limit = leader - spacing;
                // Shrink the easing distance to zero at a stop so the leader cannot pull a waiting driver forward.
                const float catchupDistance = std::min(.28f * spacing, std::abs(freePosition - stop));
                const float blend = std::max(0.0f, catchupDistance - std::abs(limit - freePosition));
                leader = std::min(freePosition, limit);
                if (blend > 0)
                {
                    leader -= .25f * blend * blend / catchupDistance;
                }
                busAhead = car.bus;
                const float distance = direction * leader;
                if (distance >= 0 && distance < 1)
                {
                    visit(car.index, car.bus, roadDepthAtDistance(distance));
                }
            }
        }
    }

    void drawTraffic(const Avenue& avenue, const SceneFrame& ground, const float cycleTime, const float greenStart,
        const float farDepth, const float nearDepth, std::vector<CarLamps>* deferredLamps)
    {
        constexpr std::array<Color, 7> k_paint{ 0xFF804744, 0xFF9F7853, 0xFF4F4856,
            0xFFA28077, 0xFF666A76, 0xFF7D5656, 0xFF96664A };
        const float groundHeight = avenue.height - avenue.horizon;
        const float rooftopGroundHeight = groundHeight + avenue.cameraDrop;
        const float roadScale = avenue.roadHalfWidth / k_roadHalfWidth;
        const float bodyScale = avenue.roadHalfWidth / (k_roadHalfWidth * rooftopGroundHeight);
        const FloatRect clip = ground.canvas.clipBox();
        const float groundScale = ground.toCanvas.getScaleFactor();
        const float shadowEdge = avenue.horizon + groundHeight * nearestBridgeShadowDepth();
        PixelPath path;
        std::vector<Vehicle> vehicles;
        for (int lane = 0; lane < 6; ++lane)
        {
            const bool approaching = lane < 3;
            const float laneX = (lane - 2.5f) * avenue.roadHalfWidth / 3;
            const std::size_t laneStart = deferredLamps ? deferredLamps->size() : 0;
            vehicles.clear();
            forEachLaneCar(lane, cycleTime, greenStart, bodyScale, [&](const int index, const bool bus, const float depth) {
                if (depth >= farDepth && depth < nearDepth)
                {
                    vehicles.push_back({ index, bus, depth });
                }
            });
            // The approaching queue starts with the nearest car. Draw it last so its roof hides the next bumper.
            if (approaching)
            {
                std::ranges::reverse(vehicles);
            }
            for (const Vehicle& vehicle : vehicles)
            {
                const auto& [index, bus, depth] = vehicle;
                const float projectedDepth = avenue.camera.projectDepth(depth);
                const float farBumper = depth * (1 - carLength(bus, depth) * bodyScale);
                // The two projected bumpers set both the direction and the change of scale along the body.
                const float taper = 1 - avenue.camera.projectDepth(farBumper) / projectedDepth;
                if (taper <= 0)
                {
                    continue;
                }
                const float lateral = laneX + 9 * (pseudoRandom(index, 6) - .5f);
                const float scale = projectedDepth * roadScale;
                const FloatPoint bumper = {
                    lateral * projectedDepth,
                    avenue.horizon + groundHeight * projectedDepth
                };
                const FloatPoint farOffset = FloatPoint{ lateral, groundHeight } * (-taper / roadScale);
                const SceneFrame car = ground.within(Matrix3x2::Translation(bumper) * Matrix3x2::Scale(scale));
                const float pixelsPerUnit = scale * groundScale;
                // Allow for the roof and the lamp halos outside the segment joining the bumpers.
                const FloatRect footprint = FloatRect::FromPoints(car.toCanvas.transform({}),
                    car.toCanvas.transform(farOffset));
                if (!clip.intersects(footprint.inflated((bus ? 18 : 13) * pixelsPerUnit)))
                {
                    continue;
                }
                // Lamps drawn after the tunnel's shade fade in across its solid share.
                const float lampPresence = deferredLamps
                    ? smoothStep(farDepth,
                        farDepth + (k_tunnelDepth - farDepth) * k_tunnelShadeSolidShare, depth)
                    : 1.0f;
                const VehicleView view = { farOffset, taper, approaching, pixelsPerUnit };
                const std::span<CarLamps> lampsBehind = deferredLamps
                    ? std::span{ *deferredLamps }.subspan(laneStart) : std::span<CarLamps>{};
                drawVehicle(car, vehicle, view, k_paint[index % k_paint.size()], avenue.theme, path, lampsBehind);
                const float offset = vehicle.halfWidth() - 1.8f;
                const float distance = 1 - smoothStep(.06f, .45f, depth);
                const float radius = (approaching ? 4.2f : 3.6f) * lensHalfWidth(distance);
                const float haloRadius = radius * FloatPoint{ car.toCanvas.a, car.toCanvas.b }.length();
                const FloatRect bounds = FloatRect::FromPoints(car.toCanvas.transform({ -offset, k_lensY }),
                    car.toCanvas.transform({ offset, k_lensY })).inflated(haloRadius);
                if (!clip.intersects(bounds))
                {
                    continue;
                }
                const CarLamps lamps = { car, offset, distance, approaching, haloRadius, bounds, lampPresence, {} };
                // Only lights under the bridge shadow need a second pass.
                if (deferredLamps && bumper.y + (k_lensY - radius) * scale <= shadowEdge)
                {
                    deferredLamps->push_back(lamps);
                }
                else
                {
                    lamps.draw();
                }
            }
        }
    }
}
