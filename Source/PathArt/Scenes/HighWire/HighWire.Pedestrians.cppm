export module ClaFi.PathArt.HighWire.Pedestrians;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.HighWire.StreetLayout;
import ClaFi.PathArt.Scene;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt::HighWire
{
    export struct Pedestrian
    {
        int index{};
        float roadOffset{}; // in road half-widths from the center line
        float depth{};
        float stride{};
        int crossingDirection{};
        float opacity{ 1 };
        bool walkingPastDisplay{};
    };

    export struct StreetCrowd
    {
        std::vector<Pedestrian> people;
        std::vector<Pedestrian> sideStreet;
        float vehicleGreenStart{ k_earliestVehicleGreen };
        std::array<float, 6> leadStarts{}; // Early departure phases. Zero keeps the usual reaction to green.
    };

    export SceneTime streetTimeAt(SceneTime time, int cycleSeconds);

    export class PedestrianFlow
    {
    public:
        [[nodiscard]] StreetCrowd crowdAt(const Avenue&, SceneTime);
    private:
        struct Step
        {
            FloatPoint target{};
            FloatPoint position{};
            FloatPoint previous{};
            int tick{ -1 };
        };
    private:
        void advance(const Avenue&, int tick);
    private:
        std::vector<Step> m_steps{};
        std::array<float, 6> m_leadStarts{};
        int m_tick{ -1 };
        float m_depthScale{};
        float m_roadHalfWidth{};
    };

    export void drawPedestrians(const Avenue&, const SceneFrame& ground, std::span<const Pedestrian>& remainingPeople,
        float nearDepth);

    export void drawPedestriansAndLamps(const Avenue&, const SceneFrame& ground, std::span<const Pedestrian>& remainingPeople,
        float farDepth, float nearDepth);
}
