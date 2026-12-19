module ClaFi.PathArt.HighWire.Traffic;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.HighWire.StreetLayout;
import ClaFi.PathArt.SceneHelpers;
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

    void CarLamps::draw() const
    {
        const float distance = 1 - smoothStep(.06f, .45f, depth);
        const Color emission = approaching ? Color{ 0xFFFFFBF1 } : Color{ 0xFFFF382D };
        const SolidColor light{ Color::between(emission, 0xFFA48A7A, .06f * distance)
            .withOpacity(presence) };
        // Widen distant lenses where each one covers a fraction of a pixel.
        constexpr float k_lensY{ -1.875f };
        const float halfWidth = 1.15f + .35f * distance;
        const float halfHeight = .575f + .28f * distance;
        // The lens follows the car's perspective. Its halo spreads around the projected center.
        SceneFrame haloFrame = car;
        haloFrame.toCanvas = Matrix3x2::Identity();
        const float screenScale = FloatPoint{ car.toCanvas.a, car.toCanvas.b }.length();
        const float haloRadius = (approaching ? 4.2f : 3.6f) * halfWidth * screenScale;
        const Color haloColor = emission.withOpacity((approaching ? .48f : .43f) * presence);
        for (const float x : { -offset, offset })
        {
            drawGlow(haloFrame, car.toCanvas.transform({ x, k_lensY }), haloRadius, haloColor);
            fillBox(car, { x - halfWidth, k_lensY - halfHeight, x + halfWidth, k_lensY + halfHeight }, light);
        }
    }

    void drawCar(const SceneFrame& car, const Color paint, const bool bus, const bool approaching,
        const float depth, std::vector<CarLamps>* deferredLamps, const float lampPresence, const HighWireTheme theme)
    {
        const float halfWidth = bus ? 7.2f : 5.9f;
        const float length = carLength(bus, depth);
        const float glassTop = -length * (bus ? 0.36f : 0.58f);
        const float glassBottom = -length * (bus ? 0.16f : (approaching ? 0.30f : 0.19f));
        const float shade = avenueShadeAtDepth(depth);
        const auto inShade = [shade, theme](const Color color) {
            return ambientColor(theme, Color::between(color, k_cityShadow, shade));
        };
        const Color body = inShade(Color::between(0xFF9E7C6B, paint, std::min(0.55f + depth, 1.0f)));
        const Color glass = Color::between(body, inShade(0xFF343545), 0.80f);
        const Color roof = Color::between(body, inShade(0xFFB7A182), bus ? 0.65f : 0.43f);
        fillOval(car, { 1.1f, -1 }, halfWidth + 1, 2.4f, SolidColor{ inShade(0xFF4B3C49).withOpacity(.40f) });
        fillRoundedBox(car, { -halfWidth, -length, halfWidth, 0 }, 1.9f, SolidColor{ body });
        fillRoundedBox(car, { 0.65f - halfWidth, -length, halfWidth - 0.65f, glassTop + 0.4f },
            1.5f, SolidColor{ roof });
        PixelPath pane;
        addQuad(pane, { 1.3f - halfWidth, glassTop }, { halfWidth - 1.3f, glassTop },
            { halfWidth - 0.75f, glassBottom }, { 0.75f - halfWidth, glassBottom });
        fillShape(car, pane, SolidColor{ glass });
        if (bus)
        {
            fillBox(car, { -3.1f, -length * 0.79f, 3.1f, -length * 0.67f },
                SolidColor{ Color::between(body, roof, 0.45f) });
        }
        else
        {
            fillRoundedBox(car, { 1.6f - halfWidth, -length + 1, halfWidth - 1.6f, -length * 0.83f },
                0.8f, SolidColor{ Color::between(glass, roof, 0.28f) });
        }
        const CarLamps lamps{ car, halfWidth - 1.8f, depth, approaching, lampPresence };
        if (deferredLamps)
        {
            deferredLamps->push_back(lamps);
        }
        else
        {
            lamps.draw();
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
        const float bodyScale = avenue.roadHalfWidth / (k_roadHalfWidth * rooftopGroundHeight);
        for (int lane = 0; lane < 6; ++lane)
        {
            const bool approaching = lane < 3;
            const float laneX = (lane - 2.5f) * avenue.roadHalfWidth / 3;
            const Matrix3x2 lanePerspective{ .c = .65f * laneX / rooftopGroundHeight,
                .d = groundHeight / rooftopGroundHeight };
            forEachLaneCar(lane, cycleTime, greenStart, bodyScale, [&](const int index, const bool bus, const float depth) {
                if (depth < farDepth || depth >= nearDepth)
                {
                    return;
                }
                const float projectedDepth = avenue.camera.projectDepth(depth);
                const float y = avenue.horizon + (avenue.height - avenue.horizon) * projectedDepth;
                const float x = (laneX + 9 * (pseudoRandom(index, 6) - 0.5f)) * projectedDepth;
                const float scale = projectedDepth * avenue.roadHalfWidth / k_roadHalfWidth;
                const float lengthFraction = carLength(bus, depth) * bodyScale;
                const float farBumper = depth * (1 - lengthFraction);
                const float lengthScale = avenue.camera.advance == 0 ? 1.0f
                    : (projectedDepth - avenue.camera.projectDepth(farBumper)) / (projectedDepth * lengthFraction);
                if (lengthScale <= 0)
                {
                    return;
                }
                const SceneFrame car = ground.within(Matrix3x2::Translation(x, y)
                    * Matrix3x2::Scale(scale) * lanePerspective * Matrix3x2::Scale(1, lengthScale));
                // Lamps drawn after the tunnel's shade fade in across its solid share.
                const float lampPresence = deferredLamps
                    ? smoothStep(farDepth,
                        farDepth + (k_tunnelDepth - farDepth) * k_tunnelShadeSolidShare, depth)
                    : 1.0f;
                drawCar(car, k_paint[index % k_paint.size()], bus, approaching, depth,
                    deferredLamps, lampPresence, avenue.theme);
            });
        }
    }
}
