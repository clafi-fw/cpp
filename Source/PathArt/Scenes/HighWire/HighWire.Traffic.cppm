export module ClaFi.PathArt.HighWire.Traffic;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.Scene;
import ClaFi.PathArt.SceneLayer;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt::HighWire
{
    export struct CarLamps
    {
        SceneFrame car;
        float offset;
        float distance;
        bool isApproaching;
        Color emission;
        float haloRadius;
        FloatRect bounds;
        // How much of a lamp shows where the tunnel's shade hides the car.
        float presence{ 1.0f };
        std::vector<Graphics::PixelPath> clips;
        int turnSignal{};
        float headlightFlash{};
        FloatPoint lensScale{ 1, 1 };

        void draw() const;
    };

    export struct WindowReflections
    {
        struct Glass
        {
            SceneLayer end;
            SceneLayer side;
        };

        struct Direction
        {
            Glass cars;
            Glass buses;
        };

        Direction approaching;
        Direction receding;
    };

    export [[nodiscard]] WindowReflections makeWindowReflections(HighWireTheme);

    inline constexpr float k_busHalfWidth{ 7.2f };
    inline constexpr float k_carHalfWidth{ 5.9f };
    inline constexpr float k_motorcycleHalfWidth{ 3.0f };

    struct Vehicle
    {
        int index;
        bool isBus;
        float depth;
        float farBumper;
        float lateral;
        bool hasVisibleBrakeLights;
        float steeringOffset;
        int turnSignal;
        float headlightFlash;
        bool isMotorcycle{};
        float footDown{};

        [[nodiscard]] constexpr float halfWidth() const
        {
            return isMotorcycle ? k_motorcycleHalfWidth : isBus ? k_busHalfWidth : k_carHalfWidth;
        }

        [[nodiscard]] constexpr float lampOffset() const { return isMotorcycle ? 0 : halfWidth() - 1.8f; }
    };

    export struct Traffic
    {
        std::array<std::vector<Vehicle>, 6> lanes;
    };

    export class TrafficFlow
    {
    public:
        [[nodiscard]] Traffic trafficAt(const Avenue&, SceneTime signal, float greenStart,
            const std::array<float, 6>& leadStarts);
    private:
        struct Driver
        {
            int index{};
            bool isBus{};
            // Cars use scene units. Riders measure their shift as a fraction of half a lane.
            float lateralOffset{};
            float previousOffset{};
            float lateralSpeed{};
            float reaction{};
            float cruise{};
            float speedLimit{ std::numeric_limits<float>::max() };
            float acceleration{};
            float position{};
            float previous{};
            float speed{};
            float queueOffset{};
            float catchUpTime{};
            float startDelay{};
            float rollAcceleration{};
            bool isBraking{};
            bool canPass{};
            int returnLane{ -1 };
            int passedDriver{ -1 };
            bool canFlash{};
            int brakeLightTicks{};
            int heldTicks{};
            int flashTicks{};
            int signalDirection{};
            int signalTicks{};
        };

        struct LaneChange
        {
            int driver{ -1 };
            int from{};
            int to{};
            int elapsed{};
            int duration{};
        };

        struct MergeLimit
        {
            int follower{ -1 };
            float position{};
            float speed{};
        };

        struct Lane
        {
            std::vector<Driver> drivers{};
            std::minstd_rand arrivals{};
            float entryDelay{};
            int nextIndex{};
            int waitingIndex{ -1 };
            float direction{};
            float stopLine{};
            float busStopLine{};
            MergeLimit merge{};
        };
    private:
        void fill(const Avenue&, SceneTime signal);
        void admit(Lane&, int laneIndex, bool isFilling);
        void filterTraffic(int gap, int tick, float greenStart, float roadScale);
        [[nodiscard]] bool riderInWay(int from, int to, const Driver&, float duration) const;
        [[nodiscard]] float followingLimit(const Driver& leader, const Driver& follower, float direction) const;
        [[nodiscard]] float passingRoom(const Driver& car, const Driver* leader, const Lane& target,
            float duration) const;
        [[nodiscard]] LaneChange findPass(int firstLane, int greenTicks) const;
        void changeLanes(int firstLane, int tick, float greenStart);
        void advance(Lane&, int tick, float greenStart, float leadStart) const;
    private:
        std::array<Lane, 6> m_lanes{};
        std::array<Lane, 4> m_riders{};
        std::array<LaneChange, 2> m_changes{};
        std::int64_t m_cycle{};
        int m_tick{ -1 };
        float m_bodyScale{};
    };

    export void drawHeadlightBeams(const Avenue&, const SceneFrame& ground, const Traffic&);

    export void drawTraffic(const Avenue&, const SceneFrame& ground, WindowReflections&,
        const Traffic&, float farDepth, float nearDepth,
        std::vector<CarLamps>* deferredLamps = nullptr);
}
