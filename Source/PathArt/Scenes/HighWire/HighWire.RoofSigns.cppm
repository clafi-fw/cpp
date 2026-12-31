export module ClaFi.PathArt.HighWire.RoofSigns;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Types;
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

    // The hanging sign and the roof project the same paw onto different planes.
    export void addPawPrint(Graphics::PixelPath& pad, Graphics::PixelPath& toes, const auto& point)
    {
        pad.moveTo(point(0, -.55f));
        pad.cubicTo(point(1.6f, -.55f), point(1.85f, .9f), point(3.1f, 2));
        pad.cubicTo(point(4.6f, 3.45f), point(3.45f, 5.55f), point(1.75f, 5));
        pad.quadTo(point(0, 4.4f), point(-1.75f, 5));
        pad.cubicTo(point(-3.45f, 5.55f), point(-4.6f, 3.45f), point(-3.1f, 2));
        pad.cubicTo(point(-1.85f, .9f), point(-1.6f, -.55f), point(0, -.55f));
        pad.close();

        const auto toe = [&](const float x, const float y, const float lean) {
            toes.moveTo(point(x + lean, y - 1.28f));
            toes.cubicTo(point(x + lean + 1.22f, y - 1.28f), point(x - lean + 1.22f, y + 1.28f),
                point(x - lean, y + 1.28f));
            toes.cubicTo(point(x - lean - 1.22f, y + 1.28f), point(x + lean - 1.22f, y - 1.28f),
                point(x + lean, y - 1.28f));
            toes.close();
        };
        toe(-4.7f, -1.35f, -.48f);
        toe(-1.75f, -3.92f, -.17f);
        toe(1.75f, -3.92f, .17f);
        toe(4.7f, -1.35f, .48f);
    }

    export inline constexpr CitySwatch k_entranceArrowNeon{ 0xFF54FFDC };
    export inline constexpr CitySwatch k_hoursNeon{ 0xFFFF536D, 0xFFB4B4B4, 0xFFFFAE38 };

    export NeonTube entranceArrow(CityColors, FloatPoint entrance);

    export NeonTube rooftop24(CityColors);

    export inline constexpr CitySwatch k_roofLightColor{ 0xFFFF2B28, 0xFFCC141B, 0xFFFF6420 };

    export void drawRoofLight(const SceneFrame& frame, FloatPoint center, Color emission, float radius,
        float haloScale = 4.5f);

    export float neonSpillOpacity(const AtmosphericHaze&);

    export Color litSignMetal(Color metal, Color emission, const AtmosphericHaze&);

    export void drawSkylineSigns(const SceneFrame& frame, FloatPoint leftRoof, FloatPoint rightRoof, FloatPoint entrance,
        float width, Color metal, const AtmosphericHaze&);

    export struct RooftopSignLight
    {
        Color emblem;
        Color lettering;
        float opacity;

        void drawSpill(const SceneFrame& frame, Graphics::PixelPath pitch, FloatPoint leftRidge,
            FloatPoint rightRidge, FloatPoint downSlope) const;
    };

    export [[nodiscard]] RooftopSignLight drawRooftopNeon(const SceneFrame& frame, const RooftopNeonFace& face,
        Color metal, int buildingIndex, const AtmosphericHaze& haze);
}
