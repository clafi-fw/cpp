export module ClaFi.PathArt.HighWire.Pedestrians;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.HighWire.StreetLayout;
import ClaFi.PathArt.Scene;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt::HighWire
{
    export struct Pedestrian
    {
        struct Foot
        {
            FloatPoint offset{};
            float lift{};
        };

        int index{};
        float roadOffset{}; // in road half-widths from the center line
        float depth{};
        float stride{};
        int crossingDirection{};
        std::optional<FloatPoint> doorJamb{};
        bool walkingPastDisplay{};
        bool isWalkingAway{};
        std::array<Foot, 2> feet{};
    };

    export struct StreetCrowd
    {
        std::vector<Pedestrian> people;
        std::vector<Pedestrian> sideStreet;
        CrosswalkTraffic crosswalk{ .greenStart = k_earliestVehicleGreen };
    };

    export SceneTime streetTimeAt(SceneTime time, int cycleSeconds);

    export class PedestrianFlow
    {
    public:
        [[nodiscard]] StreetCrowd crowdAt(const Avenue&, SceneTime);
    private:
        struct FootMotion
        {
            Pedestrian::Foot previous{};
            Pedestrian::Foot current{};
            FloatPoint landingPoint{};
            FloatPoint takeoffOffset{};
            float contactDuration{ 1 };
        };

        struct Step
        {
            FloatPoint target{};
            FloatPoint position{};
            FloatPoint previous{};
            int tick{ -1 };
            FloatPoint groundPoint{};
            FloatPoint stepVelocity{};
            float stepPhase{}; // two steps per cycle
            float previousStride{};
            float stride{};
            std::array<FootMotion, 2> feet{};

            void advanceFeet(const Avenue&, int index, float depth);
        };
    private:
        void advance(const Avenue&, int tick);
    private:
        std::vector<Step> m_steps{};
        std::array<float, 6> m_leadStarts{};
        std::vector<PedestrianCrossing> m_crossings{};
        int m_trip{ -1 };
        int m_tick{ -1 };
        float m_depthScale{};
        float m_roadHalfWidth{};
    };

    export class PedestrianDrawing
    {
    public:
        PedestrianDrawing(const Avenue&, const SceneFrame& ground, std::span<const Pedestrian> people,
            std::span<const float> sidewalkDepths = {}, float walkLightBrightness = 0);
        // Draw successive depth ranges from the tunnel toward the camera.
        void draw(float nearDepth);
        void drawWithLamps(float farDepth, float nearDepth);
    private:
        struct Strip
        {
            float nearDepth;
            FloatPoint origin;
            Graphics::Bitmap pixels;
        };
    private:
        const Avenue& m_avenue;
        const SceneFrame& m_ground;
        std::span<const Pedestrian> m_people;
        float m_walkLightBrightness{};
        std::vector<Strip> m_strips{};
        std::size_t m_next{};
    };
}
