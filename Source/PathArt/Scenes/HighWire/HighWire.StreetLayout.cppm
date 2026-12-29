export module ClaFi.PathArt.HighWire.StreetLayout;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt::HighWire
{
    export inline constexpr float k_roadHalfWidth{ 95 };
    export inline constexpr float k_curbHeightFraction{ .014f };
    export inline constexpr float k_signalCrossingDistance{ .15f };
    export inline constexpr float k_crosswalkDepthSpan{ .035f };
    export inline constexpr float k_vehicleStopGap{ 16.0f };
    export inline constexpr float k_stopLineOffset = .75f * k_vehicleStopGap;
    export inline constexpr float k_riderStopGap = k_stopLineOffset - 3;

    export inline constexpr int k_sceneSeconds{ 40 };
    export inline constexpr int k_signalCycleSeconds{ 60 };
    export inline constexpr int k_sidewalkCycleSeconds{ 2 * k_sceneSeconds };
    export inline constexpr float k_walkStart{ 1.0f / k_signalCycleSeconds };
    export inline constexpr float k_walkHurryStart{ 10.0f / k_signalCycleSeconds };
    export inline constexpr float k_walkEnd{ 19.0f / k_signalCycleSeconds };
    export inline constexpr float k_earliestVehicleGreen{ k_walkEnd + 2.0f / k_signalCycleSeconds };
    export inline constexpr float k_amberStart{ 1 - 4.0f / k_signalCycleSeconds };

    // Each half of a diagonal can take a different time to walk.
    export struct PedestrianCrossing
    {
        int side{};
        float entry{};
        float firstHalf{};
        float secondHalf{};
        float usualSeconds{};
        float briskPace{};
    };

    export struct CrosswalkTraffic
    {
        float greenStart{};
        std::array<float, 6> leadStarts{};
        std::vector<PedestrianCrossing> crossings{};
    };

    export constexpr float roadDepthAtDistance(const float distance)
    {
        return 1 / (.48f + 7.8f * distance + 28 * distance * distance * distance);
    }

    export inline constexpr float k_signalCrossingDepth{ roadDepthAtDistance(k_signalCrossingDistance) };
    inline constexpr float k_signalDistance = k_signalCrossingDistance + .0075f;
    export inline constexpr float k_signalDepth{ roadDepthAtDistance(k_signalDistance) };

    export inline constexpr auto k_streetLampDepths = [] {
        // The crossing gantry takes one place in each row of evenly spaced poles.
        constexpr float k_spacing{ .087f };
        constexpr int k_farLamps{ 5 };
        constexpr int k_nearLamps{ 1 };
        std::array<float, k_farLamps + k_nearLamps> depths{};
        std::size_t next = 0;
        for (int pole = k_farLamps; pole >= -k_nearLamps; --pole)
        {
            if (pole != 0)
            {
                depths[next++] = roadDepthAtDistance(k_signalDistance + pole * k_spacing);
            }
        }
        return depths;
    }();

    export inline constexpr float k_signalPostOffset{ 1.08f }; // in road half-widths
    export inline constexpr float k_signalBaseHalfWidth{ 1.7f };
    export inline constexpr float k_streetLampBaseHalfWidth{ 1.12f };
    export inline constexpr float k_streetLampPostOffset{ 1.035f }; // in road half-widths
    export inline constexpr float k_streetLampReach{ 13 };
    export inline constexpr float k_streetLampHeight{ 35 };
    export inline constexpr float k_streetLampHalfWidth{ 3.3f };
    export inline constexpr float k_crosswalkLampHeight{ 39 };
    export inline constexpr float k_crosswalkLampHalfWidth{ 3.7f };
    export inline constexpr CitySwatch k_streetLampLight{ 0xFFFFD59A };
    export inline constexpr CitySwatch k_crosswalkPaint{ 0xFFD4CCBE };
    export inline constexpr CitySwatch k_crosswalkLight{ 0xFFEAF4FF };
    export inline constexpr float k_crosswalkLampOffset{ .48f }; // in road half-widths
    export inline constexpr float k_crosswalkLightHalfWidth{ .90f }; // in road half-widths
    export inline constexpr float k_crosswalkLightHalfDepth{ .12f }; // as a fraction of the crossing depth
    export inline constexpr float k_crosswalkMiddle = k_signalCrossingDepth * (1 + .5f * k_crosswalkDepthSpan);
}
