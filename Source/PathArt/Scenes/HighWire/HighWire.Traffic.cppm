export module ClaFi.PathArt.HighWire.Traffic;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.HighWire.StreetLayout;
import ClaFi.PathArt.Scene;
import ClaFi.PathArt.SceneLayer;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Canvas;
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
        Color signalGlow{};
        Color signalLens{};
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
            SceneLayer paintSpill;
        };

        struct Set
        {
            Direction approaching;
            Direction receding;
        };

        struct SourceImages
        {
            Graphics::Bitmap windshield{};
            Graphics::Bitmap bodyPaint{};
            Graphics::Bitmap busEnd{};
            Graphics::Bitmap busSide{};
        };

        Set cpu;
        Set device;
        SourceImages approaching{};
        SourceImages receding{};

        void prepare(Graphics::BackendType, std::stop_token);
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
        float riderSpeed{};
        FloatPoint widthAxis{ 1, 0 };
        float lean{};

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
        [[nodiscard]] Traffic trafficAt(const Avenue&, SceneTime signal, const CrosswalkTraffic&);
    private:
        struct RiderPath
        {
            // Lateral positions are in road units measured outward from the double line.
            float start{};
            float target{};
            float startPosition{};
            float steeringDistance{};
            int lane{};
            int gap{};
            int leadTicks{};
            bool isArriving{ true };
            bool hasCrossedLine{};
            bool isPassing{};
            bool isCommitted{};
        };

        struct Driver
        {
            int index{};
            bool isBus{};
            bool blocksCurb{};
            float lateralOffset{};
            RiderPath path{};
            float reaction{};
            float cruise{};
            float acceleration{};
            float position{};
            float previous{};
            float speed{};
            float queueOffset{};
            float catchUpTime{};
            float startDelay{};
            float rollAcceleration{};
            bool isBraking{};
            bool canChangeLanes{};
            int returnLane{ -1 };
            int passedDriver{ -1 };
            bool canFlash{};
            int brakeLightTicks{};
            int heldTicks{};
            int flashTicks{};
            int signalDirection{};
            int signalTicks{};

            [[nodiscard]] int turnSignal() const;
        };

        struct PassingRoom
        {
            float ahead{};
            bool canOvertake{};
            int yieldingDriver{ -1 };
            float yieldSpeed{};

            [[nodiscard]] bool isClear() const { return ahead > 0 && yieldingDriver < 0; }
        };

        struct LaneChange
        {
            int driver{ -1 };
            int from{};
            int to{};
            int elapsed{};
            int steeringStart{};
            int duration{};
            float startPosition{};
            float steeringDistance{};
            int yieldingDriver{ -1 };
            float yieldSpeed{};
            bool isOvertaking{};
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
            float farDistance{};
            float stopLine{};
            float busStopLine{};
            float crosswalkExit{};
            MergeLimit merge{};

            [[nodiscard]] float entryPosition() const { return direction < 0 ? -farDistance : 0; }
            [[nodiscard]] float exitPosition() const { return direction < 0 ? 0 : farDistance; }
        };
    private:
        void fill(const Avenue&, SceneTime signal);
        void admit(Lane&, int laneIndex, bool isFilling, float roadScale);
        void stopAtAmber(Lane&) const;
        void advanceCars(Lane&, int tick, float greenStart, float leadStart) const;
        void filterTraffic(int side, float seconds, const std::vector<PedestrianCrossing>&, float roadScale);
        [[nodiscard]] bool canCrossCenter(int side, const Driver&, float seconds, float roadScale) const;
        [[nodiscard]] bool riderInWay(int from, const Driver&, float duration, float wait = 0) const;
        [[nodiscard]] float followingLimit(const Driver& leader, const Driver& follower, float direction) const;
        [[nodiscard]] PassingRoom passingRoom(const Driver& car, const Driver* leader, const Lane& target,
            float duration) const;
        [[nodiscard]] LaneChange findLaneChange(int firstLane, int greenTicks) const;
        void changeLanes(int firstLane, int tick, float greenStart);
        void advance(Lane&, std::span<const int> riderStops = {}, int tick = 0, float greenStart = 0,
            bool hasEarlyStart = false) const;
    private:
        std::array<Lane, 6> m_lanes{};
        std::array<Lane, 2> m_riders{};
        std::array<LaneChange, 2> m_changes{};
        std::int64_t m_cycle{};
        int m_tick{ -1 };
        float m_bodyScale{};
    };

    export void drawHeadlightBeams(const Avenue&, const SceneFrame& ground, const Traffic&);

    export class TrafficReflections
    {
    public:
        void prepare(const Avenue&, const SceneFrame& ground, const Traffic&, FloatPoint citySway,
            const Graphics::Matrix3x2& device, const IntRect& clip);
        void draw(Graphics::Canvas&, std::size_t layer) const;
    private:
        struct Facade
        {
            Building building;
            std::size_t layer{};
            FloatRect bounds{};
            Graphics::Bitmap mask{};
            Graphics::Bitmap roadPaint{};
            FloatRect paintBounds{};
            Graphics::Bitmap reflection{};
            IntRect area{};
        };
    private:
        void layoutWindows(const Avenue&);
    private:
        FloatPoint m_layoutSize{};
        std::vector<Facade> m_facades{};
        std::array<std::unique_ptr<Graphics::Canvas>, 2> m_canvases{};
    };

    export class TrafficDrawing
    {
    public:
        void draw(const Avenue&, const SceneFrame& ground, WindowReflections&,
            const Traffic&, float farDepth, float nearDepth, std::vector<CarLamps>* deferredLamps = nullptr,
            const std::function<void()>& drawBehind = {});
    private:
        IntSize m_surfaceSize{};
        std::vector<std::unique_ptr<Graphics::Canvas>> m_canvases{};
    };
}
