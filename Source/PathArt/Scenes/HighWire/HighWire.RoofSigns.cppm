export module ClaFi.PathArt.HighWire.RoofSigns;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.System.UiTypes;

namespace ClaFi::PathArt::HighWire
{
    export struct RooftopNeonFace
    {
        FloatPoint leftEave;
        FloatPoint rightEave;
        float leftScale;
        float rightScale;

        [[nodiscard]] FloatPoint point(float along, float height) const;
        [[nodiscard]] bool overlaps(const FloatRect& pane) const;
    };

    export RooftopNeonFace rooftopNeonFace(const Avenue&, const Building&);

    export NeonTubes rooftopNeonTubes(CityColors, const RooftopNeonFace&, int buildingIndex, FloatPoint lowerLineOffset = {});

    export NeonTube entranceArrow(CityColors, FloatPoint entrance);

    export NeonTube rooftop24(CityColors);

    export inline constexpr CitySwatch k_roofLightColor{ 0xFFFF2B28, 0xFFCC141B, 0xFFFF6420 };

    export void drawRoofLight(const SceneFrame& frame, FloatPoint center, Color emission, float radius,
        float haloScale = 4.5f);

    export void drawSkylineSigns(const SceneFrame& frame, FloatPoint leftRoof, FloatPoint rightRoof, FloatPoint entrance,
        float width, Color metal, const AtmosphericHaze&);

    export void drawRooftopNeon(const SceneFrame& frame, const RooftopNeonFace& face, Color metal, int buildingIndex,
        const AtmosphericHaze& haze);
}
