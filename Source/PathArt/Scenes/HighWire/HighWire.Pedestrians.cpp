module ClaFi.PathArt.HighWire.Pedestrians;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.HighWire.StreetLayout;
import ClaFi.PathArt.HighWire.StreetLights;
import ClaFi.PathArt.HighWire.Traffic;
import ClaFi.PathArt.Scene;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi::PathArt::HighWire
{
    using namespace ::ClaFi::Graphics;

    constexpr float sidewalkCadence(const int index)
    {
        return (43.0f + index % 9) / k_sidewalkCycleSeconds;
    }

    float pedestrianStride(const int index, const float cycle, const float extraStrides = 0)
    {
        const float strides = cycle * k_sidewalkCycleSeconds * sidewalkCadence(index) + extraStrides;
        return std::sin(k_2Pi * (strides + pseudoRandom(index, 17)));
    }

    constexpr int k_passersPerSide{ 120 };
    constexpr int k_everyNthPasser{ 3 };
    constexpr float k_pedestrianRedSeconds = (1 - k_walkEnd + k_walkStart) * k_signalCycleSeconds;
    constexpr int k_shoppersPerBlock{ 8 };

    struct ShopDoor
    {
        float roadOffset{};
        float depth{};
        int buildingIndex{};
        bool facesCamera{};

        [[nodiscard]] float threshold() const
        {
            return facesCamera ? roadOffset : roadOffset + std::copysign(.012f, roadOffset);
        }
    };

    constexpr float k_doorwayPart{ .20f };
    constexpr float k_sidewalkDepthRate{ .048f };
    constexpr float k_sidewalkClearance{ .04f };
    constexpr float k_turnSeconds{ 1.25f };
    constexpr float k_displayStepLength{ 4.5f };

    float outerWalkingLimit(const ShopDoor& door)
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

    float sidewalkTripSeconds(const ShopDoor& door, const float offset, const float depth, const float speed)
    {
        const float across = std::abs(std::abs(door.threshold()) - offset);
        // With reciprocal-depth travel the nearest end has the greatest apparent speed.
        const float along = std::max(depth, door.depth) / std::min(depth, door.depth) - 1;
        if (door.facesCamera)
        {
            return across / speed + along / k_sidewalkDepthRate;
        }
        return std::max(across / (k_doorwayPart * speed), along / ((1 - k_doorwayPart) * k_sidewalkDepthRate));
    }

    Pedestrian walkFromDoor(const int index, const float stride, const ShopDoor& door,
        const float sidewalkOffset, const float targetDepth, const float progress, const float doorwayPart = k_doorwayPart)
    {
        const float out = std::clamp(progress / doorwayPart, 0.0f, 1.0f);
        const float along = doorwayPart < 1 ? std::clamp((progress - doorwayPart) / (1 - doorwayPart), 0.0f, 1.0f) : 0.0f;
        const float inside = door.threshold();
        const float offset = std::lerp(inside, sidewalkOffset, out);
        const float fade = smoothStep(0, .037f, std::abs(inside - offset));
        const float lane = door.facesCamera ? door.depth * (1 + fade * (.003f + .015f * pseudoRandom(index, 37)))
            : door.depth;
        return {
            .index = index,
            .roadOffset = offset,
            .depth = 1 / std::lerp(1 / lane, 1 / targetDepth, along),
            .stride = stride,
            .opacity = fade
        };
    }

    constexpr float pedestrianSize(const int index)
    {
        return .60f + .03f * (index % 5);
    }

    void walkPastDisplay(Pedestrian& person, const ShopDoor& door, const bool fromShop)
    {
        person.walkingPastDisplay = true;
        person.crossingDirection = (person.roadOffset > door.threshold()) == fromShop ? 1 : -1;
        // Measure the step along the window so the planted foot stays on the pavement.
        const float distance = person.crossingDirection * person.roadOffset * k_roadHalfWidth / pedestrianSize(person.index);
        person.stride = 1 - 2 * fractionalPart(distance / k_displayStepLength + pseudoRandom(person.index, 17));
    }

    Pedestrian walkAlongSidewalk(const int index, const float stride, const ShopDoor& door, const float offset,
        const float depth, const float progress, const float duration, const float speed, const bool fromShop)
    {
        if (!door.facesCamera && (door.roadOffset < 0 || door.depth < k_crosswalkMiddle))
        {
            return walkFromDoor(index, stride, door, offset, depth, progress);
        }
        const float across = std::abs(door.threshold() - offset);
        const float doorwayPart = std::min(door.facesCamera ? .5f : k_doorwayPart, across / (speed * duration));
        Pedestrian person = walkFromDoor(index, stride, door, offset, depth, progress, doorwayPart);
        if (progress < doorwayPart)
        {
            walkPastDisplay(person, door, fromShop);
        }
        return person;
    }

    void addSideStreetShoppers(std::vector<Pedestrian>& crowd, const ShopDoor& door, const float farEnd, const float cycle)
    {
        for (int i = 0; i < k_shoppersPerBlock; ++i)
        {
            const int index = 4 * k_passersPerSide + (door.buildingIndex + 1) * k_shoppersPerBlock + i;
            const float start = (i + pseudoRandom(index, 4)) / k_shoppersPerBlock;
            const float trip = 2 * fractionalPart(cycle + start);
            const float seconds = fractionalPart(trip) * (.5f * k_sidewalkCycleSeconds);
            const float progress = seconds * sidewalkSpeed(index) * .68f / std::abs(farEnd - door.roadOffset);
            if (progress >= 1)
            {
                continue;
            }
            const bool fromShop = trip < 1;
            Pedestrian person = walkFromDoor(index, 0, door, farEnd, door.depth, fromShop ? progress : 1 - progress, 1);
            walkPastDisplay(person, door, fromShop);
            crowd.push_back(person);
        }
        std::ranges::sort(crowd, {}, &Pedestrian::depth);
    }

    void addShoppers(std::vector<Pedestrian>& crowd, const ShopDoor& farDoor, const ShopDoor& nearDoor, const float cycle)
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
            const float progress = fractionalPart(trip) * k_sidewalkCycleSeconds / (4 * halfTrip);
            if (progress >= 1)
            {
                continue;
            }
            const ShopDoor& door = ((progress < .5f) == towardTunnel) ? nearDoor : farDoor;
            crowd.push_back(walkAlongSidewalk(index, pedestrianStride(index, cycle), door,
                std::copysign(offset, door.roadOffset), midDepth, 1 - std::abs(2 * progress - 1),
                halfTrip, speed, progress < .5f));
        }
    }

    using CornerDoors = std::array<ShopDoor, 4>;

    const ShopDoor& passerDoor(const CornerDoors& doors, const int slot, const int index)
    {
        // Most passers on the near side use the first door after the crossing.
        return slot == 3 && pseudoRandom(index, 51) < .44f ? doors[2] : doors[slot];
    }

    float cornerWalkingLimit(const CornerDoors& doors)
    {
        return std::min(outerWalkingLimit(doors[1]), outerWalkingLimit(doors[2]));
    }

    Pedestrian walkByCrosswalk(const int index, const float stride, const ShopDoor& door, const float walkingOffset,
        const float cornerOffset, const float cornerDepth, const float secondsFromCorner, const float duration,
        const float speed, const bool fromShop)
    {
        const float progress = 1 - secondsFromCorner / duration;
        const float offset = std::copysign(walkingOffset, door.roadOffset);
        Pedestrian person = walkAlongSidewalk(index, stride, door, offset, cornerDepth, progress, duration, speed, fromShop);
        const float turn = std::max(k_turnSeconds, 1.5f * std::abs(walkingOffset - cornerOffset) / speed);
        person.roadOffset = std::lerp(std::copysign(cornerOffset, door.roadOffset), person.roadOffset,
            smoothStep(0, turn, secondsFromCorner));
        return person;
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
        const ShopDoor& origin, const ShopDoor& destination, const float stopGapFraction, const float speed,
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

    float addCrosswalkPassers(std::vector<Pedestrian>& crowd, const std::array<CornerDoors, 2>& doors,
        const int bank, const int trip, const float cycle, const float seconds, const float stopGapFraction)
    {
        constexpr float k_runnerEntry = k_signalCycleSeconds - .25f;
        constexpr float k_runnerRoadSeconds{ 3 };
        constexpr float k_shortestWalkSeconds{ 7.25f };
        const int side = bank == 0 ? -1 : 1;
        const float cornerLimit = cornerWalkingLimit(doors[bank]);
        const float oppositeLimit = cornerWalkingLimit(doors[1 - bank]);
        float lastCurbArrival = 0;
        for (int passer = 0; passer < k_passersPerSide; ++passer)
        {
            const int index = (2 * (trip % 2) + bank) * k_passersPerSide + (passer + trip / 2) % k_passersPerSide;
            const float arrival = (passer + .12f + .76f * pseudoRandom(index, 4)) * k_signalCycleSeconds / k_passersPerSide;
            const bool runner = bank == trip % 2 && passer == k_passersPerSide - 2;
            const bool arrivesOnRed = arrival < k_pedestrianRedSeconds;
            // Late walkers can share the stripes with the runner until the runner reaches the far curb.
            const float secondsToClear = k_runnerEntry + k_runnerRoadSeconds - (arrival + k_turnSeconds);
            const bool canCross = arrivesOnRed || secondsToClear >= k_shortestWalkSeconds;
            const bool crosses = runner || ((passer + 1) % k_everyNthPasser == 0 && canCross);
            const int door = 2 * ((passer + bank + trip) % 2) + static_cast<int>(pseudoRandom(index, 11) > .5f);
            const ShopDoor& origin = passerDoor(doors[bank], door, index);
            const ShopDoor& destination = passerDoor(doors[crosses ? 1 - bank : bank], 3 - door, index);
            const float widthFraction = pseudoRandom(index, 6);
            const float alongSidewalk = sidewalkWalkingOffset(widthFraction, std::min(cornerLimit, outerWalkingLimit(origin)));
            const int rank = passer / k_everyNthPasser;
            float atCurb = crosses ? 1.035f : sidewalkWalkingOffset(widthFraction, cornerLimit);
            float waitingDepth = k_crosswalkMiddle;
            if (crosses && arrivesOnRed)
            {
                // Successive arrivals fill a patch around the mouth of the crossing.
                constexpr float k_waiters = k_passersPerSide * k_pedestrianRedSeconds / (k_signalCycleSeconds * k_everyNthPasser);
                const float radius = std::sqrt((rank + .5f) / k_waiters);
                const float angle = rank * (std::numbers::pi_v<float> * (3 - std::sqrt(5.0f))) + bank + .18f * trip;
                atCurb = 1.025f + radius * (.094f + .077f * std::cos(angle));
                waitingDepth += k_signalCrossingDepth * .048f * radius * std::sin(angle);
            }
            const float speed = sidewalkSpeed(index);
            const float stripe = (bank == 0 ? .04f : .52f) + .43f * pseudoRandom(index, 8);
            const float stripeDepth = runner ? k_crosswalkMiddle : k_signalCrossingDepth * (1 + k_crosswalkDepthSpan * stripe);
            const CrossingRoute route = crossingRoute(index, side, stripeDepth, origin, destination, stopGapFraction, speed,
                crosses && arrivesOnRed && rank >= 5);
            if (route.entryDepth != route.centerDepth)
            {
                waitingDepth = route.entryDepth;
            }
            // The group first appears at the start of its signal cycle.
            const float approach = std::min(arrival + k_walkEnd * k_signalCycleSeconds,
                std::max(13 + 4 * pseudoRandom(index, 9), sidewalkTripSeconds(origin, alongSidewalk, waitingDepth, speed)));
            if (seconds < arrival - approach)
            {
                continue;
            }
            const float stride = pedestrianStride(index, cycle);
            if (seconds < arrival)
            {
                crowd.push_back(walkByCrosswalk(index, stride, origin, alongSidewalk, atCurb, waitingDepth,
                    arrival - seconds, approach, speed, true));
                continue;
            }
            const float leavingOffset = sidewalkWalkingOffset(widthFraction,
                std::min(crosses ? oppositeLimit : cornerLimit, outerWalkingLimit(destination)));

            const float leavingDepth = route.entryDepth == route.exitDepth ? waitingDepth : route.exitDepth;
            const float toShop = std::max(13 + 4 * pseudoRandom(index, 3),
                sidewalkTripSeconds(destination, leavingOffset, leavingDepth, speed));
            if (!crosses)
            {
                if (seconds < arrival + toShop)
                {
                    crowd.push_back(walkByCrosswalk(index, stride, destination, leavingOffset, atCurb, waitingDepth,
                        seconds - arrival, toShop, speed, false));
                }
                continue;
            }
            const float lateralSeconds = (atCurb - 1) / speed;
            const float depthSeconds = 1.5f * std::abs(waitingDepth - route.entryDepth)
                / (std::min(waitingDepth, route.entryDepth) * k_sidewalkDepthRate);
            const float curbSeconds = runner ? lateralSeconds : std::max({ k_turnSeconds, lateralSeconds, depthSeconds });
            const float walk = k_pedestrianRedSeconds + .10f + .65f * pseudoRandom(index, 2) + .04f * rank;
            float roadEntry = (arrivesOnRed ? walk : arrival) + curbSeconds;
            if (runner)
            {
                roadEntry = k_runnerEntry;
            }
            else if (arrivesOnRed && rank < 5 && pseudoRandom(index, 27) < .20f)
            {
                // A few walkers step off as the car beside their curb slows for the light.
                constexpr float k_vehicleRedSeconds = (1 - k_walkEnd) * k_signalCycleSeconds;
                roadEntry = k_vehicleRedSeconds + curbLaneBrakingTime(bank, std::lerp(.35f, .75f, pseudoRandom(index, 28)));
            }
            // Each walker takes a moment to notice the quicker walk figure, then holds a brisker pace to the curb.
            constexpr float k_hurryEntrySeconds = (1 - k_walkEnd + k_walkHurryStart) * k_signalCycleSeconds;
            const float reaction = std::lerp(.4f, 2.8f, pseudoRandom(index, 29));
            const float roadLength = route.length();
            const float usualRoadSeconds = runner ? k_runnerRoadSeconds
                : std::min(secondsToClear, .5f * roadLength * std::lerp(k_shortestWalkSeconds, 17.0f, pseudoRandom(index, 13)));
            const float usualSeconds = runner ? usualRoadSeconds
                : std::min(usualRoadSeconds, std::max(0.0f, k_hurryEntrySeconds - roadEntry) + reaction);
            const float briskPace = std::lerp(1.3f, 1.6f, pseudoRandom(index, 30));
            const float roadSeconds = usualSeconds + (usualRoadSeconds - usualSeconds) / briskPace;
            lastCurbArrival = std::max(lastCurbArrival, roadEntry + roadSeconds + lateralSeconds);
            const float sinceEntry = seconds - roadEntry;
            if (sinceEntry >= roadSeconds + curbSeconds + toShop)
            {
                continue;
            }
            if (sinceEntry < -curbSeconds)
            {
                crowd.push_back({ index, side * atCurb, waitingDepth, 0, -side });
                continue;
            }
            const float timeOnRoad = std::clamp(sinceEntry, 0.0f, roadSeconds);
            const float walkingProgress = (timeOnRoad + std::max(0.0f, timeOnRoad - usualSeconds) * (briskPace - 1)) / usualRoadSeconds;
            const float cadence = sidewalkCadence(index);
            const float crossingStrides = runner ? 1.24f * usualRoadSeconds + 2.2f : cadence * roadLength / speed;
            const float movingStride = pedestrianStride(index, cycle, walkingProgress * crossingStrides - timeOnRoad * cadence);
            if (sinceEntry < roadSeconds + curbSeconds)
            {
                const float fromCurb = std::abs(sinceEntry - timeOnRoad);
                const float offset = 1 + speed * std::min(fromCurb, lateralSeconds);
                const FloatPoint roadPosition = route.position(walkingProgress, side);
                const float sidewalkDepth = sinceEntry < 0 ? waitingDepth : leavingDepth;
                const float depth = std::lerp(roadPosition.y, sidewalkDepth, smoothStep(0, curbSeconds, fromCurb));
                const int direction = fromCurb < lateralSeconds ? -side : 0;
                const float sprint = runner ? smoothStep(0, .12f, std::min(sinceEntry, roadSeconds - sinceEntry)) : 0;
                crowd.push_back({ index, roadPosition.x * offset, depth,
                    movingStride * (1 + .4f * sprint), direction });
            }
            else
            {
                crowd.push_back(walkByCrosswalk(index, movingStride, destination, leavingOffset, atCurb, leavingDepth,
                    sinceEntry - roadSeconds - curbSeconds, toShop, speed, false));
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

    StreetCrowd streetCrowd(const Avenue& avenue, const SceneTime signal, const float sidewalkCycle)
    {
        std::array<std::vector<ShopDoor>, 2> doors;
        StreetCrowd crowd;
        crowd.people.reserve(2 * k_passersPerSide);
        forEachBuilding(avenue, k_tunnelDepth, std::numeric_limits<float>::infinity(), [&](const Building& building) {
            std::vector<ShopDoor>& row = doors[building.side > 0];
            if (!row.empty() && row.back().facesCamera)
            {
                return;
            }
            const ShopDoor door = {
                building.side * building.curb / avenue.roadHalfWidth,
                std::lerp(building.back, building.front, k_shopDoorCenter),
                building.index
            };
            if (!row.empty() && (row.back().depth >= k_crosswalkMiddle || door.depth < k_crosswalkMiddle))
            {
                addShoppers(crowd.people, row.back(), door, sidewalkCycle);
            }
            row.push_back(door);
            if (building.facesSideStreet())
            {
                const float endDoor = building.curb + k_shopDoorCenter * building.faceWidth;
                const float ground = avenue.height - avenue.horizon;
                const float depth = building.front * ground / (ground - k_curbHeightFraction * avenue.roadHalfWidth);
                row.push_back({ building.side * endDoor / avenue.roadHalfWidth, depth, building.index, true });
                const float farEnd = building.side * (building.curb + building.faceWidth) / avenue.roadHalfWidth;
                addSideStreetShoppers(crowd.sideStreet, row.back(), farEnd, sidewalkCycle);
            }
        });
        std::array<CornerDoors, 2> corners{};
        for (int bank = 0; bank < 2; ++bank)
        {
            const auto& row = doors[bank];
            const auto near = std::ranges::lower_bound(row, k_crosswalkMiddle, {}, &ShopDoor::depth);
            if (near == row.begin() || near == row.end())
            {
                std::ranges::sort(crowd.people, {}, &Pedestrian::depth);
                return crowd;
            }
            corners[bank] = { near - row.begin() >= 2 ? near[-2] : near[-1], near[-1],
                *near, near + 1 == row.end() ? *near : near[1] };
        }
        // The last runner can still be crossing when the next red starts gathering its crowd.
        constexpr int k_trips{ 2 * k_passersPerSide };
        const auto currentTrip = static_cast<int>(signal.cyclesPassed % k_trips);
        const float stopGapFraction = k_vehicleStopGap * avenue.roadHalfWidth / (k_roadHalfWidth * (avenue.height - avenue.horizon));
        for (const int previous : { 1, 0 })
        {
            const float seconds = (signal.cycleTime - k_walkEnd + previous) * k_signalCycleSeconds;
            const int trip = wrappedIndex(currentTrip - previous, k_trips);
            for (int bank = 0; bank < 2; ++bank)
            {
                const float lastCurbArrival = addCrosswalkPassers(crowd.people, corners, bank, trip, sidewalkCycle, seconds,
                    stopGapFraction);
                if (previous == 1)
                {
                    // This group gathered at the curb during the preceding signal cycle.
                    const float clearPhase = k_walkEnd - 1 + lastCurbArrival / k_signalCycleSeconds;
                    crowd.vehicleGreenStart = std::max(crowd.vehicleGreenStart, clearPhase);
                }
            }
        }
        std::ranges::sort(crowd.people, {}, &Pedestrian::depth);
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

    void drawPedestrian(const SceneFrame& figure, const Pedestrian& person, const HighWireTheme theme, const auto& haze)
    {
        constexpr std::array<Color, 8> k_coats{ 0xFF375057, 0xFF894B43, 0xFF474257, 0xFF926B48,
            0xFF4F5B6F, 0xFF693E4A, 0xFF53584F, 0xFFAB8C76 };
        constexpr std::array<Color, 4> k_heads{ 0xFF42353D, 0xFF6E5048, 0xFF3D3238, 0xFF8D6A56 };
        const float windowLight = smoothStep(k_crosswalkMiddle, k_streetLampDepths.back(), person.depth)
            * .48f * smoothStep(.83f, 1.30f, person.roadOffset);
        const float illumination = std::max(crosswalkIllumination(person), windowLight);
        const float shade = avenueShadeAtDepth(person.depth) * (1 - illumination);
        const auto surfaceColor = [&](const Color color, const float exposure) {
            const Color shaded = Color::between(color, k_cityShadow, shade);
            const Color lit = Color::between(ambientColor(theme, shaded), shaded, illumination);
            return haze(Color::between(lit, k_crosswalkLight, exposure * illumination)).withOpacity(person.opacity);
        };
        const bool inProfile = person.crossingDirection != 0;
        const bool byShop = person.walkingPastDisplay;
        const float stepX = person.stride * (inProfile ? 1.85f : .35f);
        const float stepY = person.stride * (inProfile ? .25f : .85f);
        const SolidColor trousers = { surfaceColor(0xFF413B45, .07f) };
        if (byShop || windowLight > 0)
        {
            const float shadow = byShop ? .48f : windowLight;
            figure.fillEllipse({ 0, .28f }, 2.45f, .52f, SolidColor{ k_cityShadow.withOpacity(shadow * person.opacity) });
        }
        if (byShop)
        {
            const float direction = static_cast<float>(person.crossingDirection);
            const float planted = direction * .5f * k_displayStepLength * person.stride;
            const float lift = 1 - person.stride * person.stride;
            const FloatPoint knee = { -.5f * planted + direction * lift, -2.0f };
            const FloatPoint foot = { -planted - direction * .65f * lift, -.78f * lift };
            figure.drawLine({ 0, -3.8f }, { planted, 0 }, trousers, 1.05f);
            figure.drawLine({ 0, -3.8f }, knee, trousers, 1.05f);
            figure.drawLine(knee, foot, trousers, 1.05f);
        }
        else
        {
            figure.drawLine({ -.6f - stepX, -stepY }, { -.6f, -3.8f }, trousers, 1.05f);
            figure.drawLine({ .6f, -3.8f }, { .6f + stepX, stepY }, trousers, 1.05f);
        }
        const float bob = .28f * std::abs(person.stride);
        const float shoulder = inProfile ? 1.20f : 1.55f;
        const Color coat = k_coats[person.index % k_coats.size()];
        const Color hem = surfaceColor(coat, .12f);
        Brush coatBrush = SolidColor{ hem };
        if (illumination > 0)
        {
            coatBrush = LinearGradient::Simple({ 0, -7.0f + bob }, { 0, -2.9f + bob }, surfaceColor(coat, .48f), hem);
        }
        figure.fillRoundedRectangle({ -shoulder, -7.0f + bob, shoulder, -2.9f + bob }, 1.15f, coatBrush);
        const SolidColor sleeves = { surfaceColor(Color::between(coat, 0xFF3D353E, .23f), .24f) };
        for (const int side : { -1, 1 })
        {
            const float reach = byShop ? .56f + .95f * std::abs(stepX) : shoulder - .8f * stepX;
            const float hand = byShop ? -3.50f + .24f * std::abs(stepX) : -3.95f - side * .4f * stepY;
            figure.drawLine({ side * .65f * shoulder, -6.05f + bob }, { side * reach, hand + bob }, sleeves, 1.0f);
        }
        figure.fillEllipse({ .46f * person.crossingDirection, -7.8f + bob }, 1.18f, 1.35f,
            SolidColor{ surfaceColor(k_heads[person.index % k_heads.size()], .44f) });
    }

    SceneFrame crosswalkIconFrame(Canvas& canvas, const FloatRect& bounds)
    {
        const SceneFrame frame = SceneFrame::Spanning(canvas, bounds, 13);
        return frame.within(Matrix3x2::Translation(frame.width * .5f, frame.height * .5f)
            * Matrix3x2::Scale(frame.unit));
    }

    void drawIconCrosswalk(const SceneFrame& group)
    {
        PixelPath stripes;
        for (int stripe = -2; stripe <= 2; ++stripe)
        {
            const float farX = 1.9f * stripe + .4f;
            const float nearX = 2.4f * stripe - .4f;
            addQuad(stripes, { farX - .45f, 2.5f }, { farX + .45f, 2.5f },
                { nearX + .64f, 5.7f }, { nearX - .64f, 5.7f });
        }
        group.drawGlow({ 0, 4.1f }, 2.3f, k_crosswalkLight.withOpacity(.42f), .36f);
        group.drawPath(stripes, SolidColor{ k_crosswalkLight.withOpacity(.30f) }, .5f);
        group.fillPath(stripes, LinearGradient::Simple({ 0, 2.5f }, { 0, 5.7f }, k_crosswalkPaint, k_crosswalkLight));
    }

    void drawStreetIcon(Canvas& canvas, const FloatRect& bounds)
    {
        if (bounds.empty())
        {
            return;
        }
        const SceneFrame group = crosswalkIconFrame(canvas, bounds);
        drawIconCrosswalk(group);
        drawPedestrian(group.within(Matrix3x2::Translation(-2.7f, 2.9f) * Matrix3x2::Scale(.92f)),
            { .index = 1, .roadOffset = -.90f, .depth = k_signalCrossingDepth, .stride = .78f, .crossingDirection = 1 },
            HighWireTheme::Sunset, std::identity{});
        drawPedestrian(group.within(Matrix3x2::Translation(2.3f, 4.1f)),
            { .index = 4, .roadOffset = .85f, .depth = k_signalCrossingDepth, .stride = -.82f, .crossingDirection = -1 },
            HighWireTheme::Sunset, std::identity{});
    }

    void drawPedestrians(const Avenue& avenue, const SceneFrame& ground, std::span<const Pedestrian>& remainingPeople,
        const float nearDepth)
    {
        while (!remainingPeople.empty() && remainingPeople.front().depth < nearDepth)
        {
            const Pedestrian& person = remainingPeople.front();
            remainingPeople = remainingPeople.subspan(1);
            if (person.opacity == 0)
            {
                continue;
            }
            const float onCurb = std::clamp((std::abs(person.roadOffset) - 1) * 40, 0.0f, 1.0f);
            const float curbHeight = onCurb * k_curbHeightFraction * avenue.roadHalfWidth;
            const float depth = avenue.camera.projectDepth(person.depth);
            const float x = person.roadOffset * avenue.roadHalfWidth * depth;
            const float y = std::lerp(avenue.horizon, avenue.height - curbHeight, depth);
            const float scale = depth * avenue.roadHalfWidth / k_roadHalfWidth * pedestrianSize(person.index);
            const SceneFrame figure = avenue.uprightAt(ground, { x, y }, scale);
            drawPedestrian(figure, person, avenue.theme, avenue.streetHaze(person.depth));
        }
    }

    void drawPedestriansAndLamps(const Avenue& avenue, const SceneFrame& ground, std::span<const Pedestrian>& remainingPeople,
        const float farDepth, const float nearDepth)
    {
        for (const float lampDepth : k_streetLampDepths)
        {
            if (lampDepth < farDepth || lampDepth >= nearDepth)
            {
                continue;
            }
            drawPedestrians(avenue, ground, remainingPeople, lampDepth);
            const AvenueHaze haze = avenue.streetHaze(lampDepth);
            const float depth = avenue.camera.projectDepth(lampDepth);
            const float scale = depth * avenue.roadHalfWidth / k_roadHalfWidth;
            const float y = std::lerp(avenue.horizon, avenue.height - k_curbHeightFraction * avenue.roadHalfWidth, depth);
            for (const int side : { -1, 1 })
            {
                const float x = side * 1.035f * avenue.roadHalfWidth * depth;
                const SceneFrame post = avenue.uprightAt(ground, { x, y }, scale);
                const StreetPole pole = streetPole(post, .575f, side, haze);
                const StreetPole base = streetPole(post, 1.12f, side, haze);
                PixelPath mast;
                mast.moveTo(0, -1.5f);
                mast.lineTo(0, -28);
                mast.quadTo({ 0, -33 }, { -5.0f * side, -34 });
                mast.lineTo(-13.0f * side, -35.5f);
                post.drawPath(mast, pole.brush, 2 * pole.halfWidth);
                post.fillRoundedRectangle({ -base.halfWidth, -3.4f, base.halfWidth, 0 }, .4f, base.brush);
                drawLuminaire(post.within(Matrix3x2::Translation(-13.0f * side, -35)), 3.3f, k_streetLampLight, haze);
            }
        }
        drawPedestrians(avenue, ground, remainingPeople, nearDepth);
    }
}
