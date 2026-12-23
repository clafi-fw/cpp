export module ClaFi.PathArt.HighWire.Pedestrians;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.HighWire.StreetLayout;
import ClaFi.PathArt.Scene;
import ClaFi.PathArt.SceneHelpers;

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
    };

    export SceneTime streetTimeAt(SceneTime time, int cycleSeconds);

    export StreetCrowd streetCrowd(const Avenue&, SceneTime signal, float sidewalkCycle);

    export void drawPedestrians(const Avenue&, const SceneFrame& ground, std::span<const Pedestrian>& remainingPeople,
        float nearDepth);

    export void drawPedestriansAndLamps(const Avenue&, const SceneFrame& ground, std::span<const Pedestrian>& remainingPeople,
        float farDepth, float nearDepth);
}
