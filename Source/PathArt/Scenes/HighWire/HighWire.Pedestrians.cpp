module ClaFi.PathArt.HighWire.Pedestrians;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.HighWire.Railway;
import ClaFi.PathArt.HighWire.StreetLayout;
import ClaFi.PathArt.HighWire.StreetLights;
import ClaFi.PathArt.Scene;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Cpu.Canvas;
import ClaFi.Core.Graphics.Cpu_Rasterizer;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi::PathArt::HighWire
{
    using namespace ::ClaFi::Graphics;

    constexpr int k_passersPerSide{ 120 };
    constexpr int k_everyNthPasser{ 3 };
    constexpr int k_runnerRoadSeconds{ 3 };
    constexpr float k_pedestrianRedSeconds = (1 - k_walkEnd + k_walkStart) * k_signalCycleSeconds;
    constexpr int k_shoppersPerBlock{ 8 };

    struct WalkEndpoint
    {
        float roadOffset{};
        float depth{};
        int buildingIndex{};
        float insideOffset{};
        std::optional<FloatPoint> jamb{};

        [[nodiscard]] bool atStreetEnd() const
        {
            return !jamb;
        }
    };

    constexpr float k_doorwayPart{ .20f };
    constexpr float k_sidewalkDepthRate{ .048f };
    constexpr float k_sidewalkClearance{ .04f };
    constexpr float k_doorApproach = k_buildingOffset - k_sidewalkClearance;
    constexpr float k_turnSeconds{ 1.25f };

    float outerWalkingLimit(const WalkEndpoint& door)
    {
        return std::abs(door.roadOffset) - k_sidewalkClearance;
    }

    float sidewalkWalkingOffset(const float widthFraction, const float outerLimit)
    {
        return std::lerp(1 + k_sidewalkClearance, outerLimit, widthFraction);
    }

    float sidewalkSpeed(const int index)
    {
        return .092f + .013f * pseudoRandom(index, 5);
    }

    float sidewalkTripSeconds(const WalkEndpoint& door, const float offset, const float depth, const float speed)
    {
        const float across = std::abs(std::abs(door.insideOffset) - offset);
        // With reciprocal-depth travel the nearest end has the greatest apparent speed.
        const float along = std::max(depth, door.depth) / std::min(depth, door.depth) - 1;
        if (door.atStreetEnd())
        {
            return across / speed + along / k_sidewalkDepthRate;
        }
        return std::max(across / (k_doorwayPart * speed), along / ((1 - k_doorwayPart) * k_sidewalkDepthRate));
    }

    Pedestrian walkFromDoor(const int index, const WalkEndpoint& door,
        const float sidewalkOffset, const float targetDepth, const float progress, const bool fromShop,
        const float doorwayPart)
    {
        const float out = std::clamp(progress / doorwayPart, 0.0f, 1.0f);
        const float along = doorwayPart < 1 ? std::clamp((progress - doorwayPart) / (1 - doorwayPart), 0.0f, 1.0f) : 0.0f;
        const float offset = std::lerp(door.insideOffset, sidewalkOffset, out);
        const bool across = progress < doorwayPart;
        const int direction = (sidewalkOffset > door.insideOffset) == fromShop ? 1 : -1;
        // Spread arrivals across the door so walkers can pass at the threshold.
        const float lane = pseudoRandom(index, 37);
        const float startDepth = door.atStreetEnd() ? door.depth * (1 + .004f + .014f * lane)
            : door.depth * (1 + .026f * (lane - .5f) * (1 - along));
        return {
            .index = index,
            .roadOffset = offset,
            .depth = 1 / std::lerp(1 / startDepth, 1 / targetDepth, along),
            .crossingDirection = across ? direction : 0,
            .doorJamb = across ? door.jamb : std::nullopt,
            .walkingPastDisplay = across,
            .isWalkingAway = fromShop ? targetDepth < door.depth : targetDepth > door.depth
        };
    }

    constexpr float pedestrianSize(const int index)
    {
        return .60f + .03f * (index % 5);
    }

    constexpr float personalRadius(const int index)
    {
        return 2.25f * pedestrianSize(index) + .18f;
    }

    struct WalkingTarget
    {
        Pedestrian person{};
        std::optional<float> roomBeforeTurn{};
    };

    using WalkingTargets = std::vector<WalkingTarget>;

    WalkingTarget walkAlongSidewalk(const int index, const WalkEndpoint& door, const float offset,
        const float depth, const float progress, const float duration, const float speed, const bool fromShop)
    {
        float doorwayPart = k_doorwayPart;
        if (door.atStreetEnd() || door.depth >= k_crosswalkMiddle)
        {
            const float across = std::abs(door.insideOffset - offset);
            // Allow enough time to walk the full length of the shop before turning the corner.
            doorwayPart = std::min(door.atStreetEnd() ? 1.0f : k_doorwayPart, across / (speed * duration));
        }
        WalkingTarget target = {
            .person = walkFromDoor(index, door, offset, depth, progress, fromShop, doorwayPart)
        };
        if (!fromShop && door.jamb && progress >= doorwayPart)
        {
            // Leave time to reach the doorway from the new path before the turn.
            target.roomBeforeTurn = (progress - doorwayPart) * duration * speed * k_roadHalfWidth;
        }
        return target;
    }

    void addShoppers(WalkingTargets& crowd, const WalkEndpoint& farDoor, const WalkEndpoint& nearDoor, const float cycle)
    {
        const float midDepth = 2 / (1 / farDoor.depth + 1 / nearDoor.depth);
        const float outerLimit = std::min(outerWalkingLimit(farDoor), outerWalkingLimit(nearDoor));
        for (int i = 0; i < k_shoppersPerBlock; ++i)
        {
            const int index = 4 * k_passersPerSide + nearDoor.buildingIndex * k_shoppersPerBlock + i;
            const float start = (i + pseudoRandom(index, 4)) / k_shoppersPerBlock;
            const float trip = 2 * fractionalPart(cycle + start);
            const bool towardTunnel = trip >= 1;
            const float offset = sidewalkWalkingOffset(pseudoRandom(index, 9), outerLimit);
            const float speed = sidewalkSpeed(index);
            const float halfTrip = std::max({ 18.0f + 1.3f * pseudoRandom(index, 3),
                sidewalkTripSeconds(farDoor, offset, midDepth, speed), sidewalkTripSeconds(nearDoor, offset, midDepth, speed) });
            // Each trip must finish behind the jamb before the return trip starts.
            constexpr float k_halfTripLimit = k_sidewalkCycleSeconds * .25f;
            const float progress = fractionalPart(trip) * k_halfTripLimit / std::min(halfTrip, k_halfTripLimit);
            if (progress >= 1)
            {
                continue;
            }
            const WalkEndpoint& door = ((progress < .5f) == towardTunnel) ? nearDoor : farDoor;
            crowd.push_back(walkAlongSidewalk(index, door,
                std::copysign(offset, door.roadOffset), midDepth, 1 - std::abs(2 * progress - 1),
                halfTrip, speed, progress < .5f));
        }
    }

    using CornerEndpoints = std::array<WalkEndpoint, 4>;

    struct Passer
    {
        float arrivalOffset{};
        int doorOffset{};
        bool prefersFirstDoor{};
        float widthFraction{};
        float speed{};
        float stripeOffset{};
        float approachSeconds{};
        float returnSeconds{};
    };

    const WalkEndpoint& passerEndpoint(const CornerEndpoints& doors, const int slot, const Passer& passer)
    {
        // Most passers on the near side use the first door after the crossing.
        return slot == 3 && passer.prefersFirstDoor ? doors[2] : doors[slot];
    }

    float cornerWalkingLimit(const CornerEndpoints& doors)
    {
        return std::min(outerWalkingLimit(doors[1]), outerWalkingLimit(doors[2]));
    }

    WalkingTarget walkByCrosswalk(const int index, const WalkEndpoint& door, const float walkingOffset,
        const float cornerOffset, const float cornerDepth, const float secondsFromCorner, const float duration,
        const float speed, const bool fromShop)
    {
        const float progress = 1 - secondsFromCorner / duration;
        const float offset = std::copysign(walkingOffset, door.roadOffset);
        WalkingTarget target = walkAlongSidewalk(index, door, offset, cornerDepth, progress, duration, speed, fromShop);
        const float turn = std::max(3.0f, 1.5f * std::abs(walkingOffset - cornerOffset) / speed);
        target.person.roadOffset = std::lerp(std::copysign(cornerOffset, door.roadOffset), target.person.roadOffset,
            smoothStep(0, turn, secondsFromCorner));
        return target;
    }

    WalkingTarget leaveCrosswalk(const int index, const WalkEndpoint& door, const float offset,
        const float depth, const float seconds, const float duration, const float speed)
    {
        // Start turning toward the shop as soon as the walker reaches the far curb.
        const float lane = std::copysign(offset, door.roadOffset);
        WalkingTarget target = walkAlongSidewalk(index, door, lane, depth, 1 - seconds / duration, duration, speed, false);
        const float turnSeconds = 2 * (offset - 1) / speed;
        if (seconds < turnSeconds)
        {
            Pedestrian& person = target.person;
            const float remaining = 1 - seconds / turnSeconds;
            person.roadOffset = std::lerp(person.roadOffset, std::copysign(1.0f, lane), remaining * remaining);
            if (remaining > .5f)
            {
                person.crossingDirection = lane > 0 ? 1 : -1;
            }
        }
        return target;
    }

    struct CrossingRoute
    {
        float entryDepth;
        float centerDepth;
        float exitDepth;
        float firstHalfLength{ 1 }; // in road half-widths
        float secondHalfLength{ 1 };

        [[nodiscard]] float length() const { return firstHalfLength + secondHalfLength; }

        [[nodiscard]] FloatPoint position(float progress, int side) const;
    };

    FloatPoint CrossingRoute::position(const float progress, const int side) const
    {
        if (entryDepth == exitDepth)
        {
            return { side * (1 - 2 * progress), entryDepth };
        }
        const float distance = std::clamp(progress, 0.0f, 1.0f) * length();
        if (distance <= firstHalfLength)
        {
            const float along = distance / firstHalfLength;
            return { side * (1 - along), 1 / std::lerp(1 / entryDepth, 1 / centerDepth, along) };
        }
        const float along = (distance - firstHalfLength) / secondHalfLength;
        return { -side * along, 1 / std::lerp(1 / centerDepth, 1 / exitDepth, along) };
    }

    CrossingRoute crossingRoute(const int index, const int side, const float stripeDepth,
        const WalkEndpoint& origin, const WalkEndpoint& destination, const float stopGapFraction, const float speed,
        const bool canTakeShortcut)
    {
        if (!canTakeShortcut)
        {
            return { stripeDepth, stripeDepth, stripeDepth };
        }
        const bool diagonalFirst = pseudoRandom(index, 41) >= .55f;
        const int queueSide = diagonalFirst ? -side : side;
        const float doorDepth = diagonalFirst ? origin.depth : destination.depth;
        if (queueSide * (doorDepth / stripeDepth - 1) < .10f)
        {
            return { stripeDepth, stripeDepth, stripeDepth };
        }
        // The straight half passes the stopped queue. The diagonal meets the curb on the open side.
        const float stripeEdge = queueSide < 0 ? k_signalCrossingDepth : k_signalCrossingDepth * (1 + k_crosswalkDepthSpan);
        const float center = stripeEdge * (1 + queueSide * stopGapFraction * std::lerp(.18f, .34f, pseudoRandom(index, 42)));
        const float along = std::min(std::abs(center / doorDepth - 1), std::lerp(.14f, .24f, pseudoRandom(index, 43)));
        const float curb = center / (1 - queueSide * along);
        const float diagonalLength = std::hypot(1.0f, along * speed / k_sidewalkDepthRate);
        if (diagonalFirst)
        {
            return { curb, center, center, diagonalLength, 1 };
        }
        return { center, center, curb, 1, diagonalLength };
    }

    float addCrosswalkPassers(WalkingTargets& crowd, const std::array<CornerEndpoints, 2>& doors,
        const int bank, const int trip, const float seconds, const float stopGapFraction,
        std::vector<PedestrianCrossing>* crossings = nullptr)
    {
        constexpr float k_waiters = k_passersPerSide * k_pedestrianRedSeconds / (k_signalCycleSeconds * k_everyNthPasser);
        constexpr float k_runnerEntry = k_signalCycleSeconds - .25f;
        constexpr float k_shortestWalkSeconds{ 7.25f };
        // A trip changes each person's place in line. Their pace and route preferences stay fixed.
        static const auto s_passers = [] {
            std::array<Passer, 4 * k_passersPerSide> passers;
            for (int index = 0; index < std::ssize(passers); ++index)
            {
                passers[index] = {
                    .arrivalOffset = .76f * pseudoRandom(index, 4),
                    .doorOffset = static_cast<int>(pseudoRandom(index, 11) > .5f),
                    .prefersFirstDoor = pseudoRandom(index, 51) < .44f,
                    .widthFraction = pseudoRandom(index, 6),
                    .speed = sidewalkSpeed(index),
                    .stripeOffset = std::lerp(.035f, .46f, pseudoRandom(index, 8)),
                    .approachSeconds = 13 + 4 * pseudoRandom(index, 9),
                    .returnSeconds = 13 + 4 * pseudoRandom(index, 3)
                };
            }
            return passers;
        }();
        const int side = bank == 0 ? -1 : 1;
        const float cornerLimit = cornerWalkingLimit(doors[bank]);
        const float oppositeLimit = cornerWalkingLimit(doors[1 - bank]);
        float lastCurbArrival = 0;
        for (int passer = 0; passer < k_passersPerSide; ++passer)
        {
            const int index = (2 * (trip % 2) + bank) * k_passersPerSide + (passer + trip / 2) % k_passersPerSide;
            const Passer& person = s_passers[index];
            const float arrival = (passer + .12f + person.arrivalOffset) * k_signalCycleSeconds / k_passersPerSide;
            const bool runner = bank == trip % 2 && passer == k_passersPerSide - 2;
            const bool arrivesOnRed = arrival < k_pedestrianRedSeconds;
            // Late walkers can share the stripes with the runner until the runner reaches the far curb.
            const float secondsToClear = k_runnerEntry + k_runnerRoadSeconds - (arrival + k_turnSeconds);
            const bool canCross = arrivesOnRed || secondsToClear >= k_shortestWalkSeconds;
            const bool crosses = runner || ((passer + 1) % k_everyNthPasser == 0 && canCross);
            if (crossings && !crosses)
            {
                continue;
            }
            const int door = 2 * ((passer + bank + trip) % 2) + person.doorOffset;
            const WalkEndpoint& origin = passerEndpoint(doors[bank], door, person);
            const WalkEndpoint& destination = passerEndpoint(doors[crosses ? 1 - bank : bank], 3 - door, person);
            const float widthFraction = person.widthFraction;
            const float alongSidewalk = sidewalkWalkingOffset(widthFraction, std::min(cornerLimit, outerWalkingLimit(origin)));
            const int rank = passer / k_everyNthPasser;
            // Through traffic passes between the queue and the shops.
            float atCurb = crosses ? 1.035f : sidewalkWalkingOffset(.63f + .37f * widthFraction, cornerLimit);
            float waitingDepth = k_crosswalkMiddle;
            if (crosses && arrivesOnRed)
            {
                // Successive arrivals fill a patch around the mouth of the crossing.
                const float radius = std::sqrt((rank + .5f) / k_waiters);
                const float angle = rank * (std::numbers::pi_v<float> * (3 - std::sqrt(5.0f)))
                    + bank + .18f * trip + .68f * (widthFraction - .5f);
                atCurb = 1.025f + radius * (.066f + .059f * std::cos(angle));
                waitingDepth += k_signalCrossingDepth * .076f * radius * std::sin(angle);
            }
            const float speed = person.speed;
            // Both groups meet near the middle of the stripes and steer past one another.
            const float stripe = person.stripeOffset * std::min(k_crosswalkDepthSpan, .28f * stopGapFraction);
            const float stripeDepth = runner ? k_crosswalkMiddle : k_crosswalkMiddle * (1 + side * stripe);
            const CrossingRoute route = crossingRoute(index, side, stripeDepth, origin, destination, stopGapFraction, speed,
                crosses && arrivesOnRed && rank >= 5);
            if (route.entryDepth != route.centerDepth)
            {
                waitingDepth = route.entryDepth;
            }
            // The group first appears at the start of its signal cycle.
            const float approach = std::min(arrival + k_walkEnd * k_signalCycleSeconds,
                std::max(person.approachSeconds, sidewalkTripSeconds(origin, alongSidewalk, waitingDepth, speed)));
            if (seconds < arrival - approach)
            {
                continue;
            }
            if (seconds < arrival)
            {
                crowd.push_back(walkByCrosswalk(index, origin, alongSidewalk, atCurb, waitingDepth,
                    arrival - seconds, approach, speed, true));
                continue;
            }
            // Keep the curbside quarter of the sidewalk free for the next arrivals.
            const float leavingLane = crosses ? .25f + .75f * widthFraction : widthFraction;
            const float leavingOffset = sidewalkWalkingOffset(leavingLane,
                std::min(crosses ? oppositeLimit : cornerLimit, outerWalkingLimit(destination)));
            const float leavingDepth = crosses ? route.exitDepth : waitingDepth;
            const float toShop = std::max(person.returnSeconds,
                sidewalkTripSeconds(destination, leavingOffset, leavingDepth, speed));
            if (!crosses)
            {
                if (seconds < arrival + toShop)
                {
                    crowd.push_back(walkByCrosswalk(index, destination, leavingOffset, atCurb, waitingDepth,
                        seconds - arrival, toShop, speed, false));
                }
                continue;
            }
            const float lateralSeconds = (atCurb - 1) / speed;
            const float depthSeconds = 1.5f * std::abs(waitingDepth - route.entryDepth)
                / (std::min(waitingDepth, route.entryDepth) * k_sidewalkDepthRate);
            const float curbSeconds = runner ? lateralSeconds : std::max({ k_turnSeconds, lateralSeconds, depthSeconds });
            const float walk = k_pedestrianRedSeconds + .10f + .55f * pseudoRandom(index, 2) + .025f * rank;
            float roadEntry = (arrivesOnRed ? walk : arrival) + curbSeconds;
            if (runner)
            {
                roadEntry = k_runnerEntry;
            }
            else if (arrivesOnRed && rank < 5 && pseudoRandom(index, 27) < .20f)
            {
                // A few walkers step off in the last second of amber, after the curb lanes clear.
                constexpr float k_vehicleRedSeconds = (1 - k_walkEnd) * k_signalCycleSeconds;
                roadEntry = k_vehicleRedSeconds - pseudoRandom(index, 28);
            }
            // Each walker takes a moment to notice the quicker walk figure, then holds a brisker pace to the curb.
            constexpr float k_hurryEntrySeconds = (1 - k_walkEnd + k_walkHurryStart) * k_signalCycleSeconds;
            const float reaction = std::lerp(.4f, 2.8f, pseudoRandom(index, 29));
            const float roadLength = route.length();
            // People who waited together match pace until the walk signal starts to hurry them.
            const float pace = pseudoRandom(index, 13);
            const float crossingTime = arrivesOnRed ? std::lerp(11.25f, 14.75f, pace)
                : std::lerp(k_shortestWalkSeconds, 17.0f, pace);
            const float usualRoadSeconds = runner ? k_runnerRoadSeconds
                : std::min(secondsToClear, .5f * roadLength * crossingTime);
            const float usualSeconds = runner ? usualRoadSeconds
                : std::min(usualRoadSeconds, std::max(0.0f, k_hurryEntrySeconds - roadEntry) + reaction);
            const float briskPace = std::lerp(1.3f, 1.6f, pseudoRandom(index, 30));
            const float roadSeconds = usualSeconds + (usualRoadSeconds - usualSeconds) / briskPace;
            if (crossings)
            {
                const float firstHalf = usualRoadSeconds * route.firstHalfLength / roadLength;
                crossings->push_back({
                    .side = side, .entry = roadEntry - (1 - k_walkEnd) * k_signalCycleSeconds,
                    .firstHalf = firstHalf, .secondHalf = usualRoadSeconds - firstHalf,
                    .usualSeconds = usualSeconds, .briskPace = briskPace
                });
                continue;
            }
            lastCurbArrival = std::max(lastCurbArrival, roadEntry + roadSeconds + k_sidewalkClearance / speed);
            const float sinceEntry = seconds - roadEntry;
            if (sinceEntry >= roadSeconds + toShop)
            {
                continue;
            }
            if (sinceEntry < -curbSeconds)
            {
                crowd.push_back({ .person = { index, side * atCurb, waitingDepth, 0, -side } });
                continue;
            }
            const float timeOnRoad = std::clamp(sinceEntry, 0.0f, roadSeconds);
            const float walkingProgress = (timeOnRoad + std::max(0.0f, timeOnRoad - usualSeconds) * (briskPace - 1)) / usualRoadSeconds;
            if (sinceEntry < roadSeconds)
            {
                const float fromCurb = std::max(0.0f, -sinceEntry);
                const float offset = 1 + speed * std::min(fromCurb, lateralSeconds);
                const FloatPoint roadPosition = route.position(walkingProgress, side);
                const float depth = std::lerp(roadPosition.y, waitingDepth, smoothStep(0, curbSeconds, fromCurb));
                const int direction = fromCurb < lateralSeconds ? -side : 0;
                crowd.emplace_back(Pedestrian{
                    .index = index,
                    .roadOffset = roadPosition.x * offset,
                    .depth = depth,
                    .crossingDirection = direction,
                    .isWalkingAway = direction == 0 && route.entryDepth < waitingDepth
                });
            }
            else
            {
                crowd.push_back(leaveCrosswalk(index, destination, leavingOffset, leavingDepth,
                    sinceEntry - roadSeconds, toShop, speed));
            }
        }
        return lastCurbArrival;
    }

    SceneTime streetTimeAt(const SceneTime time, const int cycleSeconds)
    {
        // Scene and street clocks meet again after a whole number of cycles on both clocks.
        const int blockSeconds = std::lcm(k_sceneSeconds, cycleSeconds);
        const int scenesPerBlock = blockSeconds / k_sceneSeconds;
        const std::int64_t block = time.cyclesPassed / scenesPerBlock;
        const double scenes = static_cast<double>(time.cyclesPassed % scenesPerBlock) + time.cycleTime;
        SceneTime streetTime = SceneTime::FromCycles(scenes * k_sceneSeconds / cycleSeconds);
        streetTime.cyclesPassed += block * (blockSeconds / cycleSeconds);
        return streetTime;
    }

    struct WalkingRoutes
    {
        WalkingTargets targets{};
        float greenStart{ k_earliestVehicleGreen };
        float sideStreetDepth{ 1 };
        std::size_t previousGroupEnd{};
    };

    WalkingRoutes walkingRoutes(const Avenue& avenue, const SceneTime time,
        std::vector<PedestrianCrossing>* crossings = nullptr)
    {
        const SceneTime signal = streetTimeAt(time, k_signalCycleSeconds);
        const float sidewalkCycle = streetTimeAt(time, k_sidewalkCycleSeconds).cycleTime;
        const float ground = avenue.height - avenue.horizon;
        const float curbDepthScale = ground / (ground - k_curbHeightFraction * avenue.roadHalfWidth);
        const BridgeShadow bridge{ avenue };
        std::array<std::vector<WalkEndpoint>, 2> doors;
        WalkingRoutes routes;
        routes.targets.reserve(3 * k_passersPerSide);
        forEachBuilding(avenue, k_tunnelDepth, std::numeric_limits<float>::infinity(), [&](const Building& building) {
            std::vector<WalkEndpoint>& row = doors[building.side > 0];
            if (!row.empty() && row.back().atStreetEnd())
            {
                return;
            }
            const float depth = std::lerp(building.back, building.front, k_shopDoorCenter) * curbDepthScale;
            const float jambDepth = std::lerp(building.back, building.front, k_shopDoorEnd);
            const float jambX = building.wallPoint(avenue, jambDepth, ground).x;
            // The first shops move with the road. The others follow their facade layer during camera sway.
            const float middle = std::midpoint(building.back, building.front);
            const auto edge = std::ranges::upper_bound(k_buildingLayerEdges, middle);
            const std::size_t layer = static_cast<std::size_t>(edge - k_buildingLayerEdges.begin() - 1);
            const float swayDepth = bridge.reachesBuilding(building.back) ? jambDepth : k_buildingDepths[layer];
            // Leave a full stride behind the jamb even in the far lane of the doorway.
            const float jambOffset = (jambX - avenue.roadCenterX(depth)) / (depth * avenue.roadHalfWidth);
            const WalkEndpoint door = {
                .roadOffset = building.side * building.curb / avenue.roadHalfWidth,
                .depth = depth,
                .buildingIndex = building.index,
                .insideOffset = jambOffset + building.side * .065f,
                .jamb = FloatPoint{ jambX, avenue.horizon + swayDepth * ground }
            };
            if (!row.empty() && (row.back().depth >= k_crosswalkMiddle || door.depth < k_crosswalkMiddle))
            {
                addShoppers(routes.targets, row.back(), door, sidewalkCycle);
            }
            row.push_back(door);
            if (building.facesSideStreet())
            {
                routes.sideStreetDepth = building.front * curbDepthScale;
                const float farEnd = building.side * (building.curb + building.faceWidth) / avenue.roadHalfWidth;
                row.push_back({ farEnd, routes.sideStreetDepth, building.index, farEnd });
            }
        });
        std::array<CornerEndpoints, 2> corners{};
        for (int bank = 0; bank < 2; ++bank)
        {
            const auto& row = doors[bank];
            const auto near = std::ranges::lower_bound(row, k_crosswalkMiddle, {}, &WalkEndpoint::depth);
            if (near == row.begin() || near == row.end())
            {
                return routes;
            }
            corners[bank] = { near - row.begin() >= 2 ? near[-2] : near[-1], near[-1],
                *near, near + 1 == row.end() ? *near : near[1] };
        }
        // The last runner can still be crossing when the next red starts gathering its crowd.
        constexpr int k_trips{ 2 * k_passersPerSide };
        const auto currentTrip = static_cast<int>(signal.cyclesPassed % k_trips);
        const float stopGapFraction = k_vehicleStopGap * avenue.roadHalfWidth / (k_roadHalfWidth * (avenue.height - avenue.horizon));
        if (crossings)
        {
            // Include late arrivals even before they appear on the sidewalk.
            const int trip = signal.cycleTime >= k_amberStart ? currentTrip : wrappedIndex(currentTrip - 1, k_trips);
            crossings->clear();
            for (int bank = 0; bank < 2; ++bank)
            {
                addCrosswalkPassers(routes.targets, corners, bank, trip, k_signalCycleSeconds,
                    stopGapFraction, crossings);
            }
        }
        for (const int previous : { 1, 0 })
        {
            const float seconds = (signal.cycleTime - k_walkEnd + previous) * k_signalCycleSeconds;
            const int trip = wrappedIndex(currentTrip - previous, k_trips);
            for (int bank = 0; bank < 2; ++bank)
            {
                const float lastCurbArrival = addCrosswalkPassers(routes.targets, corners, bank, trip, seconds,
                    stopGapFraction);
                if (previous == 1)
                {
                    // This group gathered at the curb during the preceding signal cycle.
                    const float clearPhase = k_walkEnd - 1 + lastCurbArrival / k_signalCycleSeconds;
                    routes.greenStart = std::max(routes.greenStart, clearPhase);
                    routes.previousGroupEnd = routes.targets.size();
                }
            }
        }
        return routes;
    }

    constexpr int k_stepsPerSecond{ 30 };
    constexpr int k_signalTicks = k_signalCycleSeconds * k_stepsPerSecond;
    constexpr int k_walkEndTick = static_cast<int>(k_walkEnd * k_signalTicks);
    constexpr int k_lastCrossingTick = k_walkEndTick + k_runnerRoadSeconds * k_stepsPerSecond;
    constexpr int k_amberTick = static_cast<int>(k_amberStart * k_signalTicks);
    constexpr int k_sceneTicks = k_sceneSeconds * k_stepsPerSecond;
    constexpr int k_routeTicks = 2 * k_passersPerSide * k_signalCycleSeconds * k_stepsPerSecond;
    static_assert(k_routeTicks % k_sceneTicks == 0 && k_routeTicks % (k_sidewalkCycleSeconds * k_stepsPerSecond) == 0);

    struct Walker
    {
        int index{};
        FloatPoint target{};
        FloatPoint position{};
        FloatPoint previous{};
        FloatPoint velocity{};
        FloatPoint avoidance{};
        FloatPoint returnStep{};
        float radius{};
        float mobility{};
        float crowding{};
        bool canAccelerate{};
        FloatRect bounds{};
        float stopDistance{};
    };

    using Walkers = std::vector<Walker>;

    void keepOnRoute(Walker& walker)
    {
        walker.position.x = std::clamp(walker.position.x, walker.bounds.left, walker.bounds.right);
        walker.position.y = std::clamp(walker.position.y, walker.bounds.top, walker.bounds.bottom);
        if (walker.stopDistance > 0)
        {
            // A diagonal can extend past the queue once it clears the rider at the center line.
            const float top = -walker.stopDistance - std::max(0.0f, walker.position.x - 10);
            const float bottom = walker.stopDistance + std::max(0.0f, -walker.position.x - 10);
            walker.position.y = std::clamp(walker.position.y, top, bottom);
        }
    }

    constexpr float k_contactRange{ 9 };
    constexpr float k_contactRangeSquared = k_contactRange * k_contactRange;

    void noticeNeighbor(Walker& walker, const FloatPoint offset, const float width)
    {
        // Ease back only as the gap opens on the side of the original path.
        if (walker.returnStep.dot(offset) > 0)
        {
            walker.returnStep *= smoothStep(width * width, k_contactRangeSquared, offset.lengthSquared());
        }
        if (walker.canAccelerate && walker.velocity.dot(offset) > 0)
        {
            const float across = walker.velocity.cross(offset);
            if (across * across < width * width * walker.velocity.lengthSquared())
            {
                walker.canAccelerate = false;
            }
        }
    }

    void leavePassingRoom(Walker& first, Walker& second, const float clearance)
    {
        const FloatPoint relative = first.velocity - second.velocity;
        const float speedSquared = relative.lengthSquared();
        if (speedSquared < 1)
        {
            return;
        }
        // A faster walker needs time to pull alongside before overtaking.
        const float alignment = first.velocity.dot(second.velocity);
        const bool onSidewalk = std::abs(first.target.x) > k_roadHalfWidth && std::abs(second.target.x) > k_roadHalfWidth;
        const bool overtaking = onSidewalk && alignment > 0
            && 2 * alignment * alignment > first.velocity.lengthSquared() * second.velocity.lengthSquared();
        const float lookAhead = overtaking ? 1.1f : .52f;
        const FloatPoint offset = first.position - second.position;
        const float seconds = -offset.dot(relative) / speedSquared;
        if (seconds <= 0 || seconds >= lookAhead)
        {
            return;
        }
        const FloatPoint closest = offset + relative * seconds;
        if (closest.lengthSquared() >= clearance * clearance)
        {
            return;
        }
        // Both walkers choose the same passing convention in a head-on encounter.
        const FloatPoint normal = FloatPoint{ -relative.y, relative.x } / std::sqrt(speedSquared);
        const float lateral = normal.dot(closest);
        const float gap = (lateral < -.1f ? -clearance : clearance) - lateral;
        const FloatPoint turn = normal * (gap * (1 - seconds / lookAhead) * .28f);
        float share = first.mobility / (first.mobility + second.mobility);
        if (overtaking)
        {
            share = first.velocity.lengthSquared() > second.velocity.lengthSquared() ? .85f : .15f;
        }
        first.avoidance += turn * share;
        second.avoidance -= turn * (1 - share);
    }

    float separateWalkers(Walker& first, Walker& second, const float spacing)
    {
        const FloatPoint offset = first.position - second.position;
        if (offset.lengthSquared() > (spacing + 1) * (spacing + 1))
        {
            return 0;
        }
        // A runner can pass the closest point between two simulation steps.
        const FloatPoint start = first.previous - second.previous;
        const FloatPoint change = offset - start;
        const float travel = change.lengthSquared();
        const float clearance = spacing - .3f;
        const bool hasPassed = travel > 1 && start.lengthSquared() > clearance * clearance
            && offset.dot(change) > 0;
        const FloatPoint middle = (start + offset) * .5f;
        // At a fixed post the walker must first clear the base at the end of the step.
        const bool atPost = first.mobility == 0 || second.mobility == 0;
        const bool isCloseBetweenSteps = hasPassed && middle.lengthSquared() < clearance * clearance
            && (!atPost || offset.lengthSquared() >= spacing * spacing);
        const FloatPoint separation = isCloseBetweenSteps ? middle : offset;
        const float gap = isCloseBetweenSteps ? clearance : spacing;
        const float squared = separation.lengthSquared();
        if (squared >= gap * gap)
        {
            return 0;
        }
        const float distance = std::sqrt(squared);
        const FloatPoint direction = distance > .0001f ? separation / distance : FloatPoint{ 0, 1 };
        const float overlap = (gap - distance) * (isCloseBetweenSteps ? 2 : 1);
        const FloatPoint shift = direction * (1.25f * overlap / (first.mobility + second.mobility));
        first.position += shift * first.mobility;
        second.position -= shift * second.mobility;
        keepOnRoute(first);
        keepOnRoute(second);
        return overlap;
    }

    struct Neighbors
    {
        Walker* first{};
        Walker* second{};
        float spacing{};
    };

    void measureCrowding(Walkers& walkers)
    {
        // Count each pair once, with less weight near the edge of the neighborhood.
        for (auto current = walkers.begin(); current != walkers.end(); ++current)
        {
            if (current->mobility == 0)
            {
                continue;
            }
            for (auto other = current + 1; other != walkers.end(); ++other)
            {
                const FloatPoint distance = other->position - current->position;
                if (distance.y > k_contactRange)
                {
                    break;
                }
                const float squared = distance.lengthSquared();
                if (squared < k_contactRangeSquared && other->mobility > 0)
                {
                    const float weight = 1 - squared / k_contactRangeSquared;
                    current->crowding += weight;
                    other->crowding += weight;
                }
            }
            current->crowding = smoothStep(2, 7, current->crowding);
        }
    }

    void makeRoom(Walkers& walkers)
    {
        std::ranges::sort(walkers, {}, [](const Walker& walker) {
            return walker.position.y;
        });
        measureCrowding(walkers);
        std::vector<Neighbors> neighbors;
        neighbors.reserve(3 * walkers.size());
        for (auto current = walkers.begin(); current != walkers.end(); ++current)
        {
            for (auto other = current + 1; other != walkers.end(); ++other)
            {
                const FloatPoint distance = other->position - current->position;
                if (distance.y > 13)
                {
                    break;
                }
                if (std::abs(distance.x) > 18 || current->mobility + other->mobility == 0)
                {
                    continue;
                }
                // In a crowd, close up to shoulder width. Keep full clearance around fixed posts.
                const float crowding = current->mobility > 0 && other->mobility > 0
                    ? std::max(current->crowding, other->crowding) : 0;
                const float spacing = (current->radius + other->radius) * std::lerp(1.0f, .67f, crowding);
                const float margin = std::lerp(1.15f, .12f, crowding);
                leavePassingRoom(*current, *other, spacing + margin);
                if (distance.lengthSquared() < k_contactRangeSquared)
                {
                    const float width = spacing + std::min(.5f, margin);
                    noticeNeighbor(*current, distance, width);
                    noticeNeighbor(*other, distance * -1.0f, width);
                    neighbors.push_back({ &*current, &*other, spacing });
                }
            }
        }
        for (Walker& walker : walkers)
        {
            if (walker.canAccelerate)
            {
                walker.position += walker.velocity * (.14f / k_stepsPerSecond);
            }
            constexpr float k_maxSideStep{ .32f };
            const float amount = walker.avoidance.lengthSquared();
            if (amount > k_maxSideStep * k_maxSideStep)
            {
                walker.avoidance = walker.avoidance * (k_maxSideStep / std::sqrt(amount));
            }
            walker.position += amount > 0 ? walker.avoidance : walker.returnStep;
            keepOnRoute(walker);
        }

        // Resolve the fixed posts last so a neighbor cannot push someone into a post.
        std::ranges::partition(neighbors, [](const Neighbors& pair) {
            return pair.first->mobility > 0 && pair.second->mobility > 0;
        });
        // A step away from one neighbor can bring a second within reach.
        constexpr int k_maxPasses{ 48 };
        for (int pass = 0; pass < k_maxPasses; ++pass)
        {
            float deepest = 0;
            for (const auto& [first, second, spacing] : neighbors)
            {
                deepest = std::max(deepest, separateWalkers(*first, *second, spacing));
            }
            if (deepest < .01f)
            {
                break;
            }
        }
    }

    constexpr float k_maxDetour{ 18 };

    FloatRect walkingBounds(const Walker& walker, const std::span<const float> lamps, const float sideStreet)
    {
        const FloatPoint target = walker.target;
        const float wall = k_buildingOffset * k_roadHalfWidth - walker.radius;
        FloatRect bounds = {
            std::min(-wall, target.x),
            target.y - k_maxDetour,
            std::max(wall, target.x),
            target.y + k_maxDetour
        };
        // Ease around the corner before turning along the side-street windows.
        if (target.x < 0 && target.y > sideStreet - k_maxDetour)
        {
            bounds.top = std::min(target.y, sideStreet) - 2 * std::max(0.0f, target.x + wall)
                - std::max(0.0f, sideStreet - target.y);
        }
        // A walker keeps the pavement until their scheduled step off the curb.
        const float toCurb = std::abs(target.x) - k_roadHalfWidth;
        float inner = k_roadHalfWidth + std::min(walker.radius, toCurb + std::min(0.0f, toCurb));
        // The gap between a lamp base and the curb is too narrow to pass.
        const float clearance = k_streetLampPostOffset * k_roadHalfWidth + k_streetLampBaseHalfWidth + walker.radius + .5f;
        for (const float lamp : lamps)
        {
            inner = std::lerp(inner, clearance, smoothStep(13, 4, std::abs(lamp - walker.position.y)));
        }
        if (target.x < 0)
        {
            bounds.right = std::min(bounds.right, -inner);
        }
        else
        {
            bounds.left = std::max(bounds.left, inner);
        }
        // A diagonal can extend past the stop line on the open half of the road.
        if (toCurb < 0)
        {
            const float limit = std::max(.7f * k_vehicleStopGap, std::abs(target.y)) + k_maxDetour * smoothStep(-10, 0, toCurb);
            bounds.top = std::max(bounds.top, -limit);
            bounds.bottom = std::min(bounds.bottom, limit);
        }
        return bounds;
    }

    FloatPoint pedestrianBase(const Avenue& avenue, const float roadOffset, const float depth)
    {
        const float onCurb = std::clamp((std::abs(roadOffset) - 1) * 40, 0.0f, 1.0f);
        const float curbHeight = onCurb * k_curbHeightFraction * avenue.roadHalfWidth;
        return avenue.roadPoint(depth, roadOffset * avenue.roadHalfWidth, curbHeight);
    }

    float pedestrianScale(const Avenue& avenue, const int index, const float depth)
    {
        return depth * avenue.roadHalfWidth / k_roadHalfWidth * pedestrianSize(index);
    }

    void PedestrianFlow::Step::advanceFeet(const Avenue& avenue, const int index, const float depth)
    {
        const FloatPoint base = pedestrianBase(avenue, position.x / k_roadHalfWidth, depth);
        if (tick < 0)
        {
            groundPoint = base;
            stepPhase = 2 * pseudoRandom(index, 17);
            for (FootMotion& foot : feet)
            {
                foot.landingPoint = base;
            }
            return;
        }

        // A step along the avenue appears shorter than one across the road.
        constexpr FloatPoint k_stepSpan{ 4.5f, 2.4f };
        const float scale = pedestrianScale(avenue, index, depth);
        const FloatPoint travel = (base - groundPoint) / scale;
        groundPoint = base;
        const FloatPoint steps = travel / k_stepSpan;
        stepVelocity = FloatPoint::between(stepVelocity, steps * k_stepsPerSecond, .35f);
        const float speed = std::sqrt(stepVelocity.lengthSquared());

        constexpr float k_slowPace{ 1.65f };
        constexpr float k_briskPace{ 3.35f };
        const float reach = std::min(1.0f, speed / k_slowPace);
        const FloatPoint span = stepVelocity / std::max(speed, k_slowPace) * k_stepSpan;

        // A runner covers the rest of the step in the air once the leg reaches full extension.
        const float maxCadence = std::min(5.2f, k_briskPace + .16f * std::max(0.0f, speed - k_briskPace));
        const float contact = maxCadence / std::max(maxCadence, speed);
        const float distance = std::sqrt(steps.lengthSquared());
        const float progress = std::min(distance / std::max(.4f, reach), maxCadence / k_stepsPerSecond);
        stepPhase = 2 * fractionalPart(.5f * (stepPhase + progress));
        previousStride = stride;
        stride = reach * (1 + .4f * (1 - contact)) * std::sin(std::numbers::pi_v<float> * (stepPhase - .5f * contact));

        for (int i = 0; i < 2; ++i)
        {
            FootMotion& foot = feet[i];
            foot.previous = foot.current;
            const float elapsed = 2 * fractionalPart(.5f * (stepPhase + i));
            if (elapsed < progress)
            {
                foot.contactDuration = contact;
                foot.landingPoint = base + span * ((.5f - elapsed / contact) * scale);
            }

            // A turn can bring the leg to full extension before the scheduled lift.
            constexpr float k_maxReach{ .55f };
            const FloatPoint planted = (foot.landingPoint - base) / scale;
            if (elapsed < foot.contactDuration && (planted / k_stepSpan).lengthSquared() <= k_maxReach * k_maxReach)
            {
                foot.current = { planted, 0 };
            }
            else
            {
                const float previousElapsed = elapsed - progress;
                if (elapsed < foot.contactDuration)
                {
                    foot.contactDuration = previousElapsed;
                    foot.takeoffOffset = foot.previous.offset;
                }
                else if (previousElapsed < foot.contactDuration)
                {
                    const float airborne = (elapsed - foot.contactDuration) / progress;
                    foot.takeoffOffset = planted + travel * airborne;
                }
                const float swing = (elapsed - foot.contactDuration) / (2 - foot.contactDuration);
                const float lift = 4 * swing * (1 - swing) * reach;
                foot.current = {
                    .offset = FloatPoint::between(foot.takeoffOffset, span * .5f, smoothStep(0, 1, swing)),
                    .lift = lift * (.78f + .8f * (1 - foot.contactDuration))
                };
            }
            const float limit = k_maxReach * reach;
            const float extensionSquared = (foot.current.offset / k_stepSpan).lengthSquared();
            if (extensionSquared > limit * limit)
            {
                foot.current.offset *= limit / std::sqrt(extensionSquared);
            }
        }
    }

    void PedestrianFlow::advance(const Avenue& avenue, const int tick)
    {
        const int previous = wrappedIndex(tick - 1, k_routeTicks);
        const SceneTime sample = SceneTime::FromCycles(static_cast<double>(tick) / k_sceneTicks);
        const WalkingRoutes routes = walkingRoutes(avenue, sample);
        Walkers walkers;
        walkers.reserve(routes.targets.size() + 2);
        // Logarithmic depth keeps a stride proportional to the walker at every distance.
        const auto along = [&](const float depth) {
            return m_depthScale * std::log(depth / k_crosswalkMiddle);
        };
        const float sideStreet = along(routes.sideStreetDepth);
        const int phaseTick = tick % k_signalTicks;
        const float stopDistance = -along(k_signalCrossingDepth) + k_riderStopGap - 1;
        // The signal posts are fixed. Walkers can pass on either side of each one.
        for (const float side : { -1.0f, 1.0f })
        {
            const FloatPoint base = {
                side * k_signalPostOffset * k_roadHalfWidth,
                along(k_signalDepth)
            };
            walkers.push_back({
                .index = -1,
                .position = base,
                .previous = base,
                .radius = k_signalBaseHalfWidth + .12f,
                .bounds = { base.x, base.y, base.x, base.y }
            });
        }
        std::array<float, k_streetLampDepths.size()> lamps{};
        std::ranges::transform(k_streetLampDepths, lamps.begin(), along);
        for (const auto& [person, roomBeforeTurn] : routes.targets)
        {
            const auto index = static_cast<std::size_t>(person.index);
            if (index >= m_steps.size())
            {
                m_steps.resize(index + 1);
            }
            const Step& last = m_steps[index];
            const FloatPoint target = {
                person.roadOffset * k_roadHalfWidth,
                along(person.depth)
            };
            Walker walker = {
                .index = person.index,
                .target = target,
                .position = target,
                .previous = last.tick == previous ? last.position : target,
                .radius = personalRadius(person.index),
                .mobility = 1
            };
            if (last.tick == previous)
            {
                walker.velocity = (target - last.target) * k_stepsPerSecond;
                // Pick up speed only after landing on the opposite sidewalk.
                walker.canAccelerate = !person.walkingPastDisplay && target.x * person.crossingDirection > k_roadHalfWidth;
                const FloatPoint detour = last.position - last.target;
                // Catch up faster than the sideways drift back. At a stop, close the whole gap.
                const float speedSquared = walker.velocity.lengthSquared();
                const FloatPoint alongRoute = speedSquared > 0
                    ? walker.velocity * (detour.dot(walker.velocity) / speedSquared) : detour;
                walker.position += detour - alongRoute * .04f;
                constexpr float k_lateralReturnRate{ 1.0f / 3 };
                walker.returnStep = (alongRoute - detour) * (k_lateralReturnRate / k_stepsPerSecond);
                // When a queue has pushed someone off course, look ahead along the path back.
                if (detour.lengthSquared() > k_maxDetour * k_maxDetour)
                {
                    walker.velocity = (walker.position - last.position) * k_stepsPerSecond;
                }
            }
            if (std::abs(target.x) < k_roadHalfWidth)
            {
                walker.stopDistance = stopDistance - walker.radius;
            }
            walker.bounds = walkingBounds(walker, lamps, sideStreet);
            if (person.doorJamb || roomBeforeTurn)
            {
                // Stay in the assigned lane inside the arch. Leave room to sidestep on the pavement.
                const float room = std::max(0.0f, k_doorApproach * k_roadHalfWidth - std::abs(target.x))
                    + roomBeforeTurn.value_or(0);
                walker.bounds.intersectWith({ target.x - room, target.y - room, target.x + room, target.y + room });
            }
            keepOnRoute(walker);
            walkers.push_back(walker);
        }
        makeRoom(walkers);
        for (const Walker& walker : walkers)
        {
            if (walker.index >= 0)
            {
                Step& step = m_steps[walker.index];
                if (step.tick != previous)
                {
                    step = {};
                }
                step.previous = step.tick < 0 ? walker.position : walker.previous;
                step.position = walker.position;
                step.target = walker.target;
                step.advanceFeet(avenue, walker.index, k_crosswalkMiddle * std::exp(step.position.y / m_depthScale));
                step.tick = tick;
            }
        }
        if (phaseTick == k_amberTick)
        {
            m_leadStarts = {};
        }
        // By the end of the walk signal even the late runner has stepped onto the road.
        if (phaseTick >= k_walkEndTick && phaseTick <= k_lastCrossingTick)
        {
            float rightward = k_roadHalfWidth;
            float leftward = -k_roadHalfWidth;
            for (std::size_t i = 0; i < routes.previousGroupEnd; ++i)
            {
                const Pedestrian& person = routes.targets[i].person;
                if (person.crossingDirection == 0 || person.walkingPastDisplay)
                {
                    continue;
                }
                const float x = m_steps[person.index].position.x;
                const float radius = personalRadius(person.index);
                if (person.crossingDirection > 0)
                {
                    rightward = std::min(rightward, x - radius);
                }
                else
                {
                    leftward = std::max(leftward, x + radius);
                }
            }
            // One of the two inside lanes in each direction gets an impatient lead driver.
            const int cycle = tick / k_signalTicks;
            const int approaching = pseudoRandom(cycle, 71) < .5f ? 1 : 2;
            const int receding = pseudoRandom(cycle, 72) < .5f ? 3 : 4;
            constexpr float k_laneWidth = k_roadHalfWidth / 3;
            const float phase = static_cast<float>(phaseTick) / k_signalTicks;
            for (const int lane : { approaching, receding })
            {
                const float edge = (lane - 3) * k_laneWidth;
                if (m_leadStarts[lane] == 0 && leftward <= edge && rightward >= edge + k_laneWidth)
                {
                    m_leadStarts[lane] = phase;
                }
            }
        }
        m_tick = tick;
    }

    StreetCrowd PedestrianFlow::crowdAt(const Avenue& avenue, const SceneTime time)
    {
        const double ticks = (time.cyclesPassed % (k_routeTicks / k_sceneTicks) + static_cast<double>(time.cycleTime))
            * k_sceneTicks;
        const int lower = static_cast<int>(ticks);
        const int upper = (lower + 1) % k_routeTicks;
        const float fraction = static_cast<float>(ticks - lower);
        const float depthScale = k_roadHalfWidth * (avenue.height - avenue.horizon) / avenue.roadHalfWidth;
        // Bound the work on a seek. Rebuild the same short approach on a resize.
        constexpr int k_warmupSteps{ 12 };
        if (m_tick < 0 || wrappedIndex(upper - m_tick, k_routeTicks) > k_warmupSteps
            || m_depthScale != depthScale || m_roadHalfWidth != avenue.roadHalfWidth)
        {
            m_steps.clear();
            m_trip = -1;
            m_depthScale = depthScale;
            m_roadHalfWidth = avenue.roadHalfWidth;
            m_leadStarts = {};
            const int phaseTick = upper % k_signalTicks;
            m_tick = wrappedIndex(upper - k_warmupSteps, k_routeTicks);
            if (phaseTick >= k_walkEndTick && phaseTick < k_amberTick)
            {
                // A seek past the crossing still needs the departures that set vehicle positions.
                const int cycleStart = upper - phaseTick;
                const int first = cycleStart + k_walkEndTick - k_warmupSteps;
                const int last = cycleStart + std::min(phaseTick, k_lastCrossingTick);
                for (int tick = first; tick <= last; ++tick)
                {
                    advance(avenue, tick);
                }
                if (upper - m_tick > k_warmupSteps)
                {
                    m_steps.clear();
                    m_tick = upper - k_warmupSteps;
                }
            }
        }
        while (m_tick != upper)
        {
            advance(avenue, (m_tick + 1) % k_routeTicks);
        }

        const int trip = (lower + k_signalTicks - k_amberTick) / k_signalTicks;
        const WalkingRoutes routes = walkingRoutes(avenue, time, trip == m_trip ? nullptr : &m_crossings);
        m_trip = trip;
        StreetCrowd crowd;
        crowd.people.reserve(routes.targets.size());
        crowd.crosswalk.greenStart = routes.greenStart;
        crowd.crosswalk.leadStarts = m_leadStarts;
        crowd.crosswalk.crossings = m_crossings;
        for (const WalkingTarget& target : routes.targets)
        {
            Pedestrian& person = crowd.people.emplace_back(target.person);
            // A detour on the pavement can carry a walker in front of the jamb before the turn.
            if (std::abs(person.roadOffset) < k_doorApproach)
            {
                person.doorJamb.reset();
            }
            if (static_cast<std::size_t>(person.index) >= m_steps.size())
            {
                continue;
            }
            const Step& step = m_steps[person.index];
            if (step.tick != upper && step.tick != lower)
            {
                continue;
            }
            const float share = step.tick == upper ? fraction : 1;
            const FloatPoint point = step.tick == upper
                ? step.previous + (step.position - step.previous) * fraction : step.position;
            person.roadOffset = point.x / k_roadHalfWidth;
            person.depth = k_crosswalkMiddle * std::exp(point.y / m_depthScale);
            person.stride = std::lerp(step.previousStride, step.stride, share);
            for (std::size_t i = 0; i < person.feet.size(); ++i)
            {
                const FootMotion& foot = step.feet[i];
                person.feet[i] = {
                    .offset = FloatPoint::between(foot.previous.offset, foot.current.offset, share),
                    .lift = std::lerp(foot.previous.lift, foot.current.lift, share)
                };
            }
        }
        // Past the corner, the nearest block can hide a walker on the side street.
        const auto sideStreet = std::ranges::partition(crowd.people, [&](const Pedestrian& person) {
            return person.roadOffset >= -k_buildingOffset || !person.walkingPastDisplay || person.depth < routes.sideStreetDepth;
        });
        crowd.sideStreet.assign(sideStreet.begin(), sideStreet.end());
        crowd.people.erase(sideStreet.begin(), sideStreet.end());
        std::ranges::sort(crowd.people, {}, &Pedestrian::depth);
        std::ranges::sort(crowd.sideStreet, {}, &Pedestrian::depth);
        return crowd;
    }

    float crosswalkIllumination(const Pedestrian& person)
    {
        const float relativeDepth = person.depth / k_crosswalkMiddle;
        const float along = (relativeDepth - 1) / k_crosswalkLightHalfDepth;
        if (std::abs(along) >= 1)
        {
            return 0;
        }
        const float offset = person.roadOffset * relativeDepth;
        const auto lightFrom = [&](const float lampOffset) {
            const float across = (offset - lampOffset) / k_crosswalkLightHalfWidth;
            return std::max(0.0f, 1 - across * across - along * along);
        };
        return std::min(1.0f, lightFrom(-k_crosswalkLampOffset) + lightFrom(k_crosswalkLampOffset));
    }

    float walkSignalIllumination(const Pedestrian& person)
    {
        const float offset = person.roadOffset;
        if (offset <= 0 || offset >= k_signalPostOffset)
        {
            return 0;
        }
        const float depth = person.depth / k_crosswalkMiddle;
        const float across = smoothStep(0, .35f, offset) * smoothStep(k_signalPostOffset, .94f, offset);
        return across * smoothStep(.65f, .78f, depth) * smoothStep(1, .87f, depth);
    }

    enum class Outfit
    {
        Jacket,
        Overcoat,
        Pullover,
        Skirt,
        Hoodie,
        Puffer
    };

    struct WalkingStyle
    {
        Outfit outfit{ Outfit::Jacket };
        float shoulder{ 1.5f };
        float hip{ -3.8f };
        float legWidth{ 1 };
        float sleeveWidth{ .9f };
        float armSwing{ 1.45f };
        float bounce{ .23f };
    };

    constexpr WalkingStyle walkingStyle(const int index)
    {
        // Every third passer crosses. Keep the repeats out of step with that group.
        switch (index % 11)
        {
            case 1:
            case 6:
                return {
                    .outfit = Outfit::Overcoat, .shoulder = 1.48f, .hip = -4.1f,
                    .legWidth = .94f, .sleeveWidth = .96f, .armSwing = 1.1f, .bounce = .16f
                };
            case 2:
            case 4:
                return {
                    .outfit = Outfit::Pullover, .shoulder = 1.33f, .hip = -3.9f,
                    .legWidth = .88f, .sleeveWidth = .81f, .armSwing = 1.62f, .bounce = .29f
                };
            case 3:
            case 9:
                return {
                    .outfit = Outfit::Skirt, .shoulder = 1.29f, .hip = -4.0f,
                    .legWidth = .76f, .sleeveWidth = .78f, .armSwing = 1.21f, .bounce = .2f
                };
            case 5:
            case 10:
                return {
                    .outfit = Outfit::Hoodie, .shoulder = 1.5f, .hip = -3.6f,
                    .legWidth = 1.02f, .sleeveWidth = .99f, .armSwing = 1.54f, .bounce = .31f
                };
            case 8:
                return {
                    .outfit = Outfit::Puffer, .shoulder = 1.62f, .hip = -3.55f,
                    .legWidth = 1.1f, .sleeveWidth = 1.18f, .armSwing = 1.28f, .bounce = .19f
                };
            default:
                return {};
        }
    }

    void drawWalkingLegs(const SceneFrame& figure, const Pedestrian& person, const WalkingStyle& style,
        const SolidColor trousers, const SolidColor shoes, const bool isDetailed)
    {
        const float direction = static_cast<float>(person.crossingDirection);
        const bool isInProfile = person.crossingDirection != 0;
        const float spread = isInProfile ? .12f : .65f;
        for (int i = 0; i < 2; ++i)
        {
            const Pedestrian::Foot& pose = person.feet[i];
            const FloatPoint hip = {
                (2 * i - 1) * spread,
                style.hip
            };
            const FloatPoint foot = {
                hip.x + pose.offset.x,
                pose.offset.y - pose.lift
            };
            if (isInProfile && pose.lift > 0 && isDetailed)
            {
                const FloatPoint knee = {
                    std::midpoint(hip.x, foot.x) + direction * pose.lift,
                    std::midpoint(hip.y, foot.y)
                };
                figure.drawLine(hip, knee, trousers, style.legWidth);
                figure.drawLine(knee, foot, trousers, style.legWidth);
            }
            else
            {
                figure.drawLine(hip, foot, trousers, style.legWidth);
            }
            if (isDetailed)
            {
                const float center = foot.x + .28f * direction;
                const float width = isInProfile ? .43f : .15f;
                figure.drawLine({ center - width, foot.y + .15f }, { center + width, foot.y + .15f }, shoes, .71f);
            }
        }
    }

    enum class HeadStyle
    {
        Crop,
        Bob,
        Ponytail,
        KnitCap,
        BaseballCap,
        LongHair,
        Bun
    };

    void drawWalkerHead(const SceneFrame& head, const Pedestrian& person, const SolidColor hair,
        const SolidColor skin, const SolidColor hat)
    {
        const float direction = static_cast<float>(person.crossingDirection);
        const bool isInProfile = person.crossingDirection != 0;
        constexpr std::array k_heads{ HeadStyle::Crop, HeadStyle::Bob, HeadStyle::Ponytail, HeadStyle::KnitCap,
            HeadStyle::BaseballCap, HeadStyle::LongHair, HeadStyle::Bun };
        const HeadStyle headStyle = k_heads[person.index % k_heads.size()];
        if (headStyle == HeadStyle::Bob || headStyle == HeadStyle::LongHair)
        {
            const float length = headStyle == HeadStyle::Bob ? 1.26f : 1.95f;
            const float back = -.38f * direction;
            head.fillRoundedRectangle({ back - 1.06f, -.94f, back + 1.06f, length }, .74f, hair);
        }
        else if (headStyle == HeadStyle::Ponytail)
        {
            const float back = isInProfile ? -direction : 1;
            head.drawLine({ .68f * back, -.5f }, { 1.53f * back, .68f }, hair, .82f);
            head.drawLine({ 1.53f * back, .68f }, { 1.78f * back, .78f }, hair, .56f);
        }
        head.drawLine({ 0, -.2f }, { 0, .1f }, hair, 2.0f);
        if (isInProfile || !person.isWalkingAway)
        {
            const float brow = .38f * direction;
            head.drawLine({ brow, 0 }, { brow, .4f }, skin, 1.49f);
            if (headStyle != HeadStyle::KnitCap && headStyle != HeadStyle::BaseballCap)
            {
                const float fringe = headStyle == HeadStyle::Crop ? -.75f : -.52f;
                head.drawLine({ -.42f, -.61f }, { .42f, fringe }, hair, 1.04f);
            }
        }
        if (headStyle == HeadStyle::KnitCap)
        {
            head.drawLine({ -.28f, -.64f }, { .28f, -.64f }, hat, 1.55f);
            head.drawLine({ -.96f, -.25f }, { .96f, -.25f }, hat, .47f);
            head.fillCircle({ 0, -1.48f }, .32f, hat);
        }
        else if (headStyle == HeadStyle::BaseballCap)
        {
            head.drawLine({ -.38f, -.62f }, { .38f, -.62f }, hat, 1.3f);
            const float brim = .72f * direction;
            head.drawLine({ brim - .94f, -.25f }, { brim + .94f, -.25f }, hat, .37f);
        }
        else if (headStyle == HeadStyle::Bun)
        {
            head.fillCircle({ -.79f * direction, -1.07f }, .59f, hair);
        }
    }

    // Include the runner's stride, carried bags and the shadow at a display.
    const FloatRect k_footprint{ -5, -11, 5, 3 };

    void drawPedestrian(const SceneFrame& figure, const Pedestrian& person, const FloatRect footprint,
        const Avenue& avenue, const float walkLightBrightness)
    {
        std::optional<ScopedCanvasClip> clip;
        if (footprint != k_footprint)
        {
            PixelPath opening;
            opening.addRect(footprint);
            clip.emplace(figure.canvas, opening, &figure.toCanvas);
        }
        constexpr std::array<CitySwatch, 12> k_coats{ 0xFF315962, 0xFF98483C, 0xFF4E435F, 0xFFBA8353,
            0xFF465D7B, 0xFF79384A, 0xFF535D48, 0xFFB5947B, 0xFF353D54, 0xFF507B78, 0xFFA96560, 0xFF766488 };
        constexpr std::array<CitySwatch, 5> k_trousers{ 0xFF413B45, 0xFF3B4B63, 0xFF67554A, 0xFF302E3C, 0xFF525563 };
        constexpr std::array<CitySwatch, 6> k_hair{ 0xFF2C2533, 0xFF513835, 0xFFAD7B4B, 0xFF753D33, 0xFF37303B, 0xFF998782 };
        constexpr std::array<CitySwatch, 5> k_skin{ 0xFFB97652, 0xFF835040, 0xFFE0A17A, 0xFF975C48, 0xFFD59069 };
        const CityColors colors = { avenue.theme };
        const float windowLight = smoothStep(k_crosswalkMiddle, k_streetLampDepths.back(), person.depth)
            * .48f * smoothStep(.83f, 1.30f, person.roadOffset);
        const float whiteLight = std::max(crosswalkIllumination(person), windowLight);
        const float signalLight = walkLightBrightness > 0
            ? .63f * walkLightBrightness * walkSignalIllumination(person) : 0;
        const float illumination = std::max(whiteLight, .45f * signalLight);
        const float shade = avenueShadeAtDepth(person.depth) * (1 - illumination);
        const AtmosphericHaze haze = avenue.streetHaze(person.depth);
        const auto surfaceColor = [&](const Color color, const float exposure) {
            const Color shaded = Color::between(color, colors.materials().cityShadow, shade);
            const Color lit = Color::between(ambientColor(avenue.theme, shaded), shaded, illumination);
            Color surface = Color::between(lit, colors(k_crosswalkLight), exposure * whiteLight);
            if (signalLight > 0)
            {
                surface.blend(colors(k_walkSignalGreen), signalLight * exposure);
            }
            return haze(surface);
        };
        const int index = person.index;
        WalkingStyle style = walkingStyle(index);
        const float build = std::lerp(.89f, 1.12f, pseudoRandom(index, 23));
        style.shoulder *= build;
        style.legWidth *= build;
        style.sleeveWidth *= build;
        const bool isDetailed = figure.toCanvas.getScaleFactor() > 1.4f;
        const bool isInProfile = person.crossingDirection != 0;
        const bool isByShop = person.walkingPastDisplay;
        const float direction = static_cast<float>(person.crossingDirection);
        const SolidColor trousers = { surfaceColor(colors(k_trousers[(index / 3) % k_trousers.size()]), .07f) };
        const SolidColor shoes = { surfaceColor(colors(0xFF302938), .03f) };
        if (isByShop || windowLight > 0)
        {
            const float shadow = isByShop ? .48f : windowLight;
            figure.fillEllipse({ 0, .28f }, 2.45f, .52f,
                SolidColor{ colors.materials().cityShadow.withOpacity(shadow) });
        }
        drawWalkingLegs(figure, person, style, trousers, shoes, isDetailed);

        const bool hasSkirt = style.outfit == Outfit::Skirt;
        const bool hasCoat = style.outfit == Outfit::Overcoat;
        const bool hasPack = style.outfit == Outfit::Hoodie || (style.outfit == Outfit::Pullover && index % 4 == 0);
        const bool hasBriefcase = style.outfit == Outfit::Jacket && index % 4 >= 2;
        const bool hasShoppingBag = !hasPack && index % 8 == 1;
        const float airborne = std::min(person.feet[0].lift, person.feet[1].lift);
        const float bob = style.bounce * std::abs(person.stride) - .6f * airborne;
        const float top = style.hip - 3.17f + bob;
        const float shoulder = style.shoulder * (isInProfile ? .76f : 1);
        const float bottom = style.hip + bob + (hasCoat ? 1.99f : hasSkirt ? .12f : .65f);
        const Color coat = colors(k_coats[(index + index / 12) % k_coats.size()]);
        const Color hem = surfaceColor(coat, .12f);
        Brush coatBrush = SolidColor{ hem };
        if (illumination > 0)
        {
            const float highlight = signalLight * shoulder;
            coatBrush = LinearGradient::Simple({ highlight, top }, { -highlight, bottom }, surfaceColor(coat, .48f), hem);
        }
        const SolidColor sleeves = { surfaceColor(Color::between(coat, colors(0xFF2A2330), .3f), .22f) };
        const SolidColor accent = { surfaceColor(colors(k_coats[(index / 4 + 3) % k_coats.size()]), .26f) };
        const SolidColor leather = { surfaceColor(index % 2 == 0 ? colors(0xFF43323A) : colors(0xFF844E34), .1f) };
        const SolidColor skin = { surfaceColor(colors(k_skin[(index + index / 7) % k_skin.size()]), .38f) };
        const SolidColor hair = { surfaceColor(colors(k_hair[(index + index / 8) % k_hair.size()]), .19f) };

        const float swing = person.stride * (isInProfile ? direction : person.isWalkingAway ? 1 : -1);
        const float lean = direction * (hasPack ? .27f : .13f) * std::abs(swing);
        const auto drawArm = [&](const int side) {
            const bool isCarrying = (hasBriefcase || hasShoppingBag) && side == 1;
            const float reach = (isCarrying ? .33f : style.armSwing) * swing;
            const float start = lean + side * shoulder * (isInProfile ? .14f : .81f);
            const float wrist = isInProfile ? start - side * reach : side * (shoulder + .14f) - .16f * reach;
            const float lift = isInProfile ? .28f * reach * reach : .3f * side * reach;
            const FloatPoint hand = { wrist + .21f * direction, top + 3.42f - lift };
            const FloatPoint arm = { start, top + .92f };
            if (isCarrying)
            {
                const float width = isInProfile ? (hasBriefcase ? 1.08f : .83f) : .59f;
                const float height = hasBriefcase ? 2.05f : 2.47f;
                const SolidColor bag = hasBriefcase ? leather : accent;
                figure.drawLine(hand, { hand.x - .42f * width, hand.y + .65f }, leather, .21f);
                figure.drawLine(hand, { hand.x + .42f * width, hand.y + .65f }, leather, .21f);
                figure.fillRoundedRectangle({ hand.x - width, hand.y + .56f, hand.x + width, hand.y + height }, .18f, bag);
            }
            if (isDetailed)
            {
                const float bend = style.outfit == Outfit::Pullover ? .63f : .35f;
                const FloatPoint elbow = { .5f * (arm.x + hand.x) - bend * direction, top + 2.29f - .26f * lift };
                figure.drawLine(arm, elbow, sleeves, style.sleeveWidth);
                figure.drawLine(elbow, FloatPoint::between(elbow, hand, .8f), sleeves, style.sleeveWidth * .92f);
                figure.fillCircle(hand, .33f, skin);
            }
            else
            {
                figure.drawLine(arm, hand, sleeves, style.sleeveWidth);
            }
        };
        if (isInProfile)
        {
            drawArm(-1);
        }
        figure.fillRoundedRectangle({ -shoulder, top, shoulder, bottom }, std::min(shoulder, .95f), coatBrush);
        if (hasSkirt || hasCoat)
        {
            const float waist = top + 2.24f;
            const float edge = hasSkirt ? bottom + 1.96f : bottom;
            const float flare = shoulder + .22f + .46f * std::abs(swing);
            PixelPath folds;
            folds.moveTo(-shoulder, waist);
            folds.lineTo(shoulder, waist);
            folds.quadTo({ shoulder, edge - 1 }, { flare, edge });
            folds.quadTo({ 0, edge + .38f }, { -flare, edge });
            folds.quadTo({ -shoulder, edge - 1 }, { -shoulder, waist });
            folds.close();
            figure.fillPath(folds, hasSkirt ? Brush{ trousers } : coatBrush);
            if (hasCoat)
            {
                figure.drawLine({ -.28f * shoulder, top + .3f }, { -.69f * shoulder, top + 1.94f }, accent, .55f);
                figure.drawLine({ -.8f * shoulder, top + .28f }, { .8f * shoulder, top + .28f }, accent, .73f);
            }
        }
        else if (style.outfit == Outfit::Hoodie)
        {
            const float hood = -.5f * direction;
            figure.drawLine({ hood - .58f, top + .4f }, { hood + .58f, top + .4f }, sleeves, 1.64f);
        }
        else if (style.outfit == Outfit::Puffer && isDetailed)
        {
            for (const float seam : { 1.2f, 2.04f, 2.88f })
            {
                figure.drawLine({ .13f - shoulder, top + seam }, { shoulder - .13f, top + seam }, sleeves, .18f);
            }
        }
        else if (style.outfit == Outfit::Jacket && !isInProfile && !person.isWalkingAway)
        {
            figure.drawLine({ -.58f, top + .27f }, { 0, top + 1.68f }, sleeves, .45f);
            figure.drawLine({ .58f, top + .27f }, { 0, top + 1.68f }, sleeves, .45f);
        }
        if (hasPack)
        {
            if (isInProfile || person.isWalkingAway)
            {
                const float center = -direction * (shoulder + .22f);
                const float width = isInProfile ? .68f : 1.18f;
                figure.fillRoundedRectangle({ center - width, top + .64f, center + width, top + 3.61f }, .57f, leather);
                if (isDetailed)
                {
                    figure.fillRoundedRectangle({ center - .8f * width, top + 2, center + .8f * width, top + 3.39f }, .35f, accent);
                }
            }
            else
            {
                for (const int side : { -1, 1 })
                {
                    figure.drawLine({ side * shoulder * .62f, top + .26f }, { side * shoulder * .72f, top + 2.37f }, leather, .39f);
                }
            }
        }
        if (!isInProfile)
        {
            drawArm(-1);
        }
        drawArm(1);
        const SceneFrame head = figure.within(Matrix3x2::Translation(.36f * direction + lean, top - .8f));
        drawWalkerHead(head, person, hair, skin, accent);
    }

    struct ProjectedPedestrian
    {
        const Pedestrian& person;
        Matrix3x2 transform;
        FloatRect footprint;
    };

    struct CrowdStrip
    {
        float nearDepth{};
        IntRect bounds{};
        std::vector<ProjectedPedestrian> people{};
        Bitmap pixels{};
    };

    void paintCrowdStrip(CrowdStrip& strip, const Avenue& avenue, const float walkLightBrightness)
    {
        const IntRect whole = IntRect::FromSize(strip.bounds.dimensions());
        const FloatPoint origin = strip.bounds.topLeft().toFloat();
        const Cpu::HeldRasterClip heldClip{};
        Canvas canvas{ std::make_unique<Cpu::CpuBackend>(whole.dimensions()) };
        canvas.beginPaint(nullptr, whole);
        const SceneFrame frame = SceneFrame::FromBounds(canvas, whole.toFloat()).within(
            Matrix3x2::Translation(-origin.x, -origin.y));
        for (const auto& [person, transform, footprint] : strip.people)
        {
            drawPedestrian(frame.within(transform), person, footprint, avenue, walkLightBrightness);
        }
        Bitmap* pixels = nullptr;
        canvas.endPaint(nullptr, whole, pixels);
        strip.pixels = std::move(*pixels);
    }

    void projectPeople(const Avenue& avenue, const SceneFrame& ground, std::span<const Pedestrian>& remainingPeople,
        const float nearDepth, const auto& visit)
    {
        while (!remainingPeople.empty() && remainingPeople.front().depth < nearDepth)
        {
            const Pedestrian& person = remainingPeople.front();
            remainingPeople = remainingPeople.subspan(1);
            const FloatPoint base = pedestrianBase(avenue, person.roadOffset, person.depth);
            const float scale = pedestrianScale(avenue, person.index, person.depth);
            const SceneFrame figure = avenue.uprightAt(ground, base, scale);
            FloatRect footprint = k_footprint;
            if (person.doorJamb)
            {
                // The near jamb hides the part of the walker still inside the shop.
                const FloatPoint jamb = ground.toCanvas.transform(*person.doorJamb);
                const float edge = figure.toCanvas.inverse().transform(jamb).x;
                if (person.roadOffset < 0)
                {
                    footprint.left = std::max(footprint.left, edge);
                }
                else
                {
                    footprint.right = std::min(footprint.right, edge);
                }
            }
            if (!footprint.empty() && isVisible(figure, footprint))
            {
                visit(person, figure, footprint);
            }
        }
    }

    PedestrianDrawing::PedestrianDrawing(const Avenue& avenue, const SceneFrame& ground,
        const std::span<const Pedestrian> people, const std::span<const float> sidewalkDepths,
        const float walkLightBrightness)
        :
        m_avenue{ avenue },
        m_ground{ ground },
        m_people{ people },
        m_walkLightBrightness{ walkLightBrightness }
    {
        Canvas& canvas = avenue.frame.canvas;
        if (canvas.transform() != Matrix3x2::Identity()
            || (canvas.backend()->type() == BackendType::Cpu && Cpu::g_rasterBuffers.hasActiveClip))
        {
            return;
        }
        constexpr int k_stripWidth = 160;
        const int columns = (canvas.width() + k_stripWidth - 1) / k_stripWidth;
        const IntRect screen = IntRect::FromSize(canvas.size());
        std::vector<float> depths{ std::numeric_limits<float>::infinity() };
        if (!sidewalkDepths.empty())
        {
            depths.push_back(k_tunnelDepth);
            depths.push_back(k_signalDepth);
            depths.insert(depths.end(), sidewalkDepths.begin(), sidewalkDepths.end());
            depths.insert(depths.end(), k_streetLampDepths.begin(), k_streetLampDepths.end());
            std::ranges::sort(depths);
        }
        std::vector<CrowdStrip> strips;
        // Keep the original breaks at facades, lights and the tunnel. All layers can be painted
        // in parallel before the first one is needed.
        for (const float nearDepth : depths)
        {
            const std::size_t first = strips.size();
            projectPeople(avenue, ground, m_people, nearDepth, [&](const Pedestrian& person, const SceneFrame& figure,
                const FloatRect footprint) {
                IntRect area = figure.toCanvas.mapRect(footprint).inflated(1).roundedOut();
                if (!area.intersectWith(screen))
                {
                    return;
                }
                if (strips.size() == first)
                {
                    strips.resize(first + columns);
                }
                // Keep the same depth order on both sides of a boundary. Each pixel belongs to one strip.
                for (int i = area.left / k_stripWidth; i * k_stripWidth < area.right; ++i)
                {
                    CrowdStrip& strip = strips[first + i];
                    strip.nearDepth = nearDepth;
                    const int left = i * k_stripWidth;
                    strip.bounds.unionWith({
                        std::max(area.left, left),
                        area.top,
                        std::min(area.right, left + k_stripWidth),
                        area.bottom
                    });
                    strip.people.push_back({ person, figure.toCanvas, footprint });
                }
            });
        }
        std::erase_if(strips, [](const CrowdStrip& strip) {
            return strip.people.empty();
        });
        if (strips.empty())
        {
            return;
        }
        // Start the busiest strips first without changing the order in which they are drawn.
        std::vector<CrowdStrip*> order;
        order.reserve(strips.size());
        for (CrowdStrip& strip : strips)
        {
            order.push_back(&strip);
        }
        std::ranges::sort(order, std::greater{}, [](const CrowdStrip* strip) {
            return strip->people.size();
        });
        spreadOverCores(static_cast<int>(order.size()), [&](const int i) {
            paintCrowdStrip(*order[i], avenue, m_walkLightBrightness);
        });
        m_strips.reserve(strips.size());
        for (CrowdStrip& strip : strips)
        {
            m_strips.push_back({ strip.nearDepth, strip.bounds.topLeft().toFloat(), std::move(strip.pixels) });
        }
    }

    void PedestrianDrawing::draw(const float nearDepth)
    {
        while (m_next < m_strips.size() && m_strips[m_next].nearDepth <= nearDepth)
        {
            Strip& strip = m_strips[m_next++];
            m_avenue.frame.canvas.drawPixelView(strip.pixels.pixelView(strip.origin));
        }
        // Draw directly when a transform or path clip prevents a pixel-for-pixel copy.
        projectPeople(m_avenue, m_ground, m_people, nearDepth, [&](const Pedestrian& person, const SceneFrame& figure,
            const FloatRect footprint) {
            drawPedestrian(figure, person, footprint, m_avenue, m_walkLightBrightness);
        });
    }

    void PedestrianDrawing::drawWithLamps(const float farDepth, const float nearDepth)
    {
        for (const float depth : k_streetLampDepths)
        {
            if (depth < farDepth || depth >= nearDepth)
            {
                continue;
            }
            draw(depth);
            drawStreetLamps(m_avenue, m_ground, depth);
        }
        draw(nearDepth);
    }
}
