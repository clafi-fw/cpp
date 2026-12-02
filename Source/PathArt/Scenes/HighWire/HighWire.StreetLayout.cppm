export module ClaFi.PathArt.HighWire.StreetLayout;

import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt::HighWire
{
    export inline constexpr float k_roadHalfWidth{ 95 };
    export inline constexpr float k_curbHeightFraction{ .014f };
    export inline constexpr float k_signalCrossingDistance{ .3171f };
    export inline constexpr float k_crosswalkDepthSpan{ .035f };
    export inline constexpr float k_vehicleStopGap{ 16.0f };

    export inline constexpr int k_sceneSeconds{ 40 };
    export inline constexpr int k_signalCycleSeconds{ 60 };
    export inline constexpr int k_sidewalkCycleSeconds{ 2 * k_sceneSeconds };
    export inline constexpr float k_walkStart{ 1.0f / k_signalCycleSeconds };
    export inline constexpr float k_walkHurryStart{ 10.0f / k_signalCycleSeconds };
    export inline constexpr float k_walkEnd{ 24.0f / k_signalCycleSeconds };
    export inline constexpr float k_earliestVehicleGreen{ k_walkEnd + 2.0f / k_signalCycleSeconds };
    export inline constexpr float k_amberStart{ 1 - 4.0f / k_signalCycleSeconds };

    export constexpr float roadDepthAtDistance(const float distance)
    {
        return 1 / (.48f + 7.8f * distance + 28 * distance * distance * distance);
    }

    export inline constexpr float k_signalCrossingDepth{ roadDepthAtDistance(k_signalCrossingDistance) };
    export inline constexpr float k_signalDepth{ k_signalCrossingDepth - .01f };
    export inline constexpr std::array<float, 8> k_streetLampDepths{ .101f, .126f, .158f, .201f, .345f, .47f, .67f, .96f };
    export inline constexpr Color k_streetLampLight{ 0xFFFFD59A };
    export inline constexpr Color k_crosswalkPaint{ 0xFFD4CCBE };
    export inline constexpr Color k_crosswalkLight{ 0xFFEAF4FF };
    export inline constexpr float k_crosswalkLampOffset{ .48f }; // in road half-widths
    export inline constexpr float k_crosswalkLightHalfWidth{ .76f }; // in road half-widths
    export inline constexpr float k_crosswalkLightHalfDepth{ .085f }; // as a fraction of the crossing depth
    export inline constexpr float k_crosswalkMiddle = k_signalCrossingDepth * (1 + .5f * k_crosswalkDepthSpan);
}
