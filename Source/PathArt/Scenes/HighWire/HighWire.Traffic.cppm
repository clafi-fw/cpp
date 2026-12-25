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

    struct Vehicle
    {
        int index;
        bool isBus;
        float depth;
        float farBumper;
        float lateral;
        bool hasVisibleBrakeLights;

        [[nodiscard]] constexpr float halfWidth() const { return isBus ? k_busHalfWidth : 5.9f; }
        [[nodiscard]] constexpr float lampOffset() const { return halfWidth() - 1.8f; }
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
            float lateralOffset{};
            float reaction{};
            float cruise{};
            float acceleration{};
            float position{};
            float previous{};
            float speed{};
            float queueOffset{};
            float startDelay{};
            float rollAcceleration{};
            bool isBraking{};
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
        };
    private:
        void fill(const Avenue&, SceneTime signal);
        void admit(Lane&, int laneIndex, bool isFilling);
        void advance(Lane&, int tick, float greenStart, float leadStart) const;
    private:
        std::array<Lane, 6> m_lanes{};
        std::int64_t m_cycle{};
        int m_tick{ -1 };
        float m_bodyScale{};
    };

    export void drawHeadlightBeams(const Avenue&, const SceneFrame& ground, const Traffic&);

    export void drawTraffic(const Avenue&, const SceneFrame& ground, WindowReflections&,
        const Traffic&, float farDepth, float nearDepth,
        std::vector<CarLamps>* deferredLamps = nullptr);
}
