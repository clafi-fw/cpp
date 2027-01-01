module ClaFi.PathArt.HighWire.RoofSigns;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi::PathArt::HighWire
{
    using namespace ::ClaFi::Graphics;

    RooftopNeonFace rooftopNeonFace(const Avenue& avenue, const Building& building)
    {
        const bool isRightCafe = building.index == k_rightCafeBuilding;
        const float margin = isRightCafe ? .07f : .03f;
        const float setback = isRightCafe ? 0.0f : 5.0f;
        const float scale = isRightCafe ? .60f : 1.0f;
        const float base = building.roof - (isRightCafe ? 2.5f : 0.0f);
        const float far = std::lerp(building.back, building.front, margin);
        const float near = std::lerp(building.back, building.front, 1 - margin);
        const float left = building.side < 0 ? near : far;
        const float right = building.side < 0 ? far : near;
        return {
            building.wallPoint(avenue, left, base, setback),
            building.wallPoint(avenue, right, base, setback),
            left * scale,
            right * scale
        };
    }

    FloatPoint RooftopNeonFace::point(const float along, const float height) const
    {
        const float fraction = along / 100;
        const FloatPoint eave = FloatPoint::between(leftEave, rightEave, fraction);
        return { eave.x, eave.y - height * std::lerp(leftScale, rightScale, fraction) };
    }

    bool RooftopNeonFace::overlaps(const FloatRect& pane) const
    {
        const float left = std::max(leftEave.x, pane.left);
        const float right = std::min(rightEave.x, pane.right);
        if (left >= right)
        {
            return false;
        }
        const float along = 100 / (rightEave.x - leftEave.x);
        const float start = (left - leftEave.x) * along;
        const float end = (right - leftEave.x) * along;
        const float top = std::min(point(start, k_rooftopSignHeight).y, point(end, k_rooftopSignHeight).y);
        const float bottom = std::max(point(start, 17).y, point(end, 17).y);
        return top < pane.bottom && bottom > pane.top;
    }

    void addCafeNeon(const RooftopNeonFace& face, PixelPath& cup, PixelPath& letters)
    {
        cup.moveTo(face.point(3, 34));
        cup.lineTo(face.point(22, 34));
        cup.cubicTo(face.point(21, 18), face.point(5, 18), face.point(3, 34));
        cup.close();
        cup.moveTo(face.point(22, 32));
        cup.cubicTo(face.point(31, 38), face.point(30, 25), face.point(20, 26));
        cup.moveTo(face.point(2, 20));
        cup.quadTo(face.point(13, 18), face.point(25, 20));
        cup.moveTo(face.point(12, 37));
        cup.cubicTo(face.point(18, 42), face.point(8, 42), face.point(15, 48));

        letters.moveTo(face.point(52, 40));
        letters.cubicTo(face.point(56, 48), face.point(46, 50), face.point(40, 44));
        letters.cubicTo(face.point(32, 37), face.point(27, 22), face.point(36, 20));
        letters.cubicTo(face.point(41, 18), face.point(47, 21), face.point(50, 25));
        letters.moveTo(face.point(66, 32));
        letters.cubicTo(face.point(62, 37), face.point(55, 32), face.point(53, 26));
        letters.cubicTo(face.point(50, 16), face.point(59, 18), face.point(64, 27));
        letters.lineTo(face.point(67, 34));
        letters.lineTo(face.point(64, 22));
        letters.quadTo(face.point(63, 16), face.point(70, 24));
        letters.moveTo(face.point(70, 17));
        letters.lineTo(face.point(75, 37));
        letters.cubicTo(face.point(79, 53), face.point(88, 49), face.point(82, 41));
        letters.quadTo(face.point(79, 37), face.point(75, 35));
        letters.moveTo(face.point(69, 31));
        letters.lineTo(face.point(81, 31));
        letters.moveTo(face.point(83, 27));
        letters.cubicTo(face.point(92, 28), face.point(98, 37), face.point(91, 35));
        letters.cubicTo(face.point(84, 34), face.point(79, 22), face.point(86, 20));
        letters.quadTo(face.point(91, 17), face.point(99, 25));
        letters.moveTo(face.point(89, 40));
        letters.lineTo(face.point(95, 46));
    }

    void addOpticianNeon(const RooftopNeonFace& face, PixelPath& glasses, PixelPath& letters)
    {
        for (const float lens : { 7.0f, 22.0f })
        {
            glasses.moveTo(face.point(lens - 5.8f, 36));
            glasses.quadTo(face.point(lens - 6.5f, 39), face.point(lens, 39));
            glasses.quadTo(face.point(lens + 6.5f, 39), face.point(lens + 5.8f, 36));
            glasses.cubicTo(face.point(lens + 5, 25), face.point(lens - 5, 25), face.point(lens - 5.8f, 36));
            glasses.close();
        }
        glasses.moveTo(face.point(12.8f, 36));
        glasses.quadTo(face.point(14.5f, 39), face.point(16.2f, 36));
        glasses.moveTo(face.point(1.2f, 36));
        glasses.lineTo(face.point(-1, 40));
        glasses.moveTo(face.point(27.8f, 36));
        glasses.lineTo(face.point(30, 40));

        letters.moveTo(face.point(34, 39));
        letters.cubicTo(face.point(34, 50), face.point(47, 50), face.point(47, 39));
        letters.lineTo(face.point(47, 28));
        letters.cubicTo(face.point(47, 17), face.point(34, 17), face.point(34, 28));
        letters.close();
        letters.moveTo(face.point(53, 20));
        letters.lineTo(face.point(53, 47));
        letters.lineTo(face.point(58, 47));
        letters.cubicTo(face.point(67, 47), face.point(67, 33), face.point(58, 33));
        letters.lineTo(face.point(53, 33));
        letters.moveTo(face.point(68, 47));
        letters.lineTo(face.point(80, 47));
        letters.moveTo(face.point(74, 47));
        letters.lineTo(face.point(74, 20));
        letters.moveTo(face.point(85, 47));
        letters.lineTo(face.point(85, 20));
        letters.moveTo(face.point(100, 44));
        letters.cubicTo(face.point(96, 50), face.point(90, 47), face.point(90, 39));
        letters.lineTo(face.point(90, 28));
        letters.cubicTo(face.point(90, 19), face.point(97, 17), face.point(100, 23));
    }

    void addPetsNeon(const RooftopNeonFace& face, PixelPath& paw, PixelPath& letters)
    {
        addPawPrint(paw, paw, [&](const float x, const float y) {
            return face.point(15 + 2.4f * x, 33 - 2.45f * y);
        });

        letters.moveTo(face.point(34, 20));
        letters.lineTo(face.point(34, 47));
        letters.lineTo(face.point(43, 47));
        letters.cubicTo(face.point(54, 47), face.point(54, 31), face.point(43, 31));
        letters.lineTo(face.point(34, 31));

        letters.moveTo(face.point(53, 29));
        letters.lineTo(face.point(68, 29));
        letters.cubicTo(face.point(68, 41), face.point(53, 41), face.point(53, 29));
        letters.cubicTo(face.point(53, 19), face.point(62, 18), face.point(67, 22));

        letters.moveTo(face.point(75, 44));
        letters.lineTo(face.point(75, 25));
        letters.quadTo(face.point(75, 18), face.point(82, 21));
        letters.moveTo(face.point(71, 37));
        letters.lineTo(face.point(81, 37));

        letters.moveTo(face.point(99, 35));
        letters.cubicTo(face.point(93, 40), face.point(83, 37), face.point(84, 32));
        letters.cubicTo(face.point(85, 27), face.point(99, 31), face.point(99, 25));
        letters.cubicTo(face.point(99, 19), face.point(90, 18), face.point(84, 22));
    }

    void addIceCreamNeon(const RooftopNeonFace& face, PixelPath& cone, PixelPath& scoops,
        PixelPath& topLetters, PixelPath& bottomLetters)
    {
        // Lean the cone sixty degrees toward the avenue, its tip at the street.
        constexpr float k_coneTiltRadians{ 1.047f };
        constexpr FloatPoint k_conePivot{ 16, 34 };
        const float tiltCos = std::cos(k_coneTiltRadians);
        const float tiltSin = std::sin(k_coneTiltRadians);
        const auto conePoint = [&](const float x, const float y) {
            const float dx = x - k_conePivot.x;
            const float dy = y - k_conePivot.y;
            return face.point(k_conePivot.x + dx * tiltCos + dy * tiltSin,
                k_conePivot.y - dx * tiltSin + dy * tiltCos);
        };

        cone.moveTo(conePoint(7, 32));
        cone.lineTo(conePoint(25, 32));
        cone.lineTo(conePoint(16, 16));
        cone.close();
        cone.moveTo(conePoint(9, 29));
        cone.lineTo(conePoint(17, 22));
        cone.moveTo(conePoint(14, 31));
        cone.lineTo(conePoint(21, 24));

        const auto addScoop = [&](const float centerX, const float centerY,
            const float radiusX, const float radiusY) {
            constexpr int k_steps{ 14 };
            for (int step = 0; step < k_steps; ++step)
            {
                const float angle = k_2Pi * step / k_steps;
                const FloatPoint rim = pointOnEllipse({ centerX, centerY }, { radiusX, radiusY }, angle);
                const FloatPoint point = conePoint(rim.x, rim.y);
                if (step == 0)
                {
                    scoops.moveTo(point);
                }
                else
                {
                    scoops.lineTo(point);
                }
            }
            scoops.close();
        };
        addScoop(16, 38, 9.0f, 6.0f);
        addScoop(16, 46, 5.5f, 4.5f);

        topLetters.moveTo(face.point(38, 35));
        topLetters.lineTo(face.point(38, 50));
        topLetters.moveTo(face.point(64, 48));
        topLetters.cubicTo(face.point(56, 51), face.point(47, 45), face.point(47, 42.5f));
        topLetters.cubicTo(face.point(47, 37), face.point(56, 32), face.point(64, 35));
        topLetters.moveTo(face.point(72, 35));
        topLetters.lineTo(face.point(72, 50));
        topLetters.lineTo(face.point(90, 50));
        topLetters.moveTo(face.point(72, 42.5f));
        topLetters.lineTo(face.point(87, 42.5f));
        topLetters.moveTo(face.point(72, 35));
        topLetters.lineTo(face.point(90, 35));

        bottomLetters.moveTo(face.point(46, 28.5f));
        bottomLetters.cubicTo(face.point(40, 31), face.point(34, 27), face.point(34, 23.5f));
        bottomLetters.cubicTo(face.point(34, 20), face.point(40, 16), face.point(46, 18.5f));
        bottomLetters.moveTo(face.point(50, 17));
        bottomLetters.lineTo(face.point(50, 30));
        bottomLetters.lineTo(face.point(56, 30));
        bottomLetters.cubicTo(face.point(59.5f, 30), face.point(59.5f, 24), face.point(56, 23));
        bottomLetters.lineTo(face.point(50, 23));
        bottomLetters.moveTo(face.point(54, 23));
        bottomLetters.lineTo(face.point(59, 17));
        bottomLetters.moveTo(face.point(63, 17));
        bottomLetters.lineTo(face.point(63, 30));
        bottomLetters.lineTo(face.point(73, 30));
        bottomLetters.moveTo(face.point(63, 23.5f));
        bottomLetters.lineTo(face.point(71, 23.5f));
        bottomLetters.moveTo(face.point(63, 17));
        bottomLetters.lineTo(face.point(73, 17));
        bottomLetters.moveTo(face.point(76, 17));
        bottomLetters.lineTo(face.point(81, 30));
        bottomLetters.lineTo(face.point(86, 17));
        bottomLetters.moveTo(face.point(78.2f, 23.5f));
        bottomLetters.lineTo(face.point(83.8f, 23.5f));
        bottomLetters.moveTo(face.point(88, 17));
        bottomLetters.lineTo(face.point(88, 30));
        bottomLetters.lineTo(face.point(93.5f, 22.5f));
        bottomLetters.lineTo(face.point(99, 30));
        bottomLetters.lineTo(face.point(99, 17));
    }

    NeonTubes rooftopNeonTubes(const CityColors colors, const RooftopNeonFace& face, const int buildingIndex, const FloatPoint lowerLineOffset)
    {
        const auto& tint = cityLighting(colors.theme).signTint;
        const CityMaterials& materials = colors.materials();
        if (buildingIndex == k_iceCreamRooftopBuilding)
        {
            const Color letters = tint.apply(materials.iceCreamLetters);
            NeonTubes tubes(4);
            auto& cone = tubes[0];
            auto& scoops = tubes[1];
            auto& ice = tubes[2];
            auto& cream = tubes[3];
            addIceCreamNeon(face, cone.path, scoops.path, ice.path, cream.path);
            if (lowerLineOffset != FloatPoint{})
            {
                cream.path.transform(Matrix3x2::Translation(lowerLineOffset));
            }
            cone.emission = tint.apply(materials.iceCreamCone);
            scoops.emission = tint.apply(materials.iceCreamScoops);
            ice.emission = letters;
            cream.emission = letters;
            return tubes;
        }
        NeonTubes tubes(2);
        auto& emblem = tubes.front();
        auto& letters = tubes.back();
        if (buildingIndex == k_petShopRooftopBuilding)
        {
            addPetsNeon(face, emblem.path, letters.path);
            emblem.emission = tint.apply(materials.petShopEmblem);
            letters.emission = tint.apply(materials.petShopLetters);
        }
        else if (hasCafeNeon(buildingIndex))
        {
            addCafeNeon(face, emblem.path, letters.path);
            emblem.emission = tint.apply(materials.cafeEmblem);
            letters.emission = tint.apply(materials.cafeLetters);
        }
        else
        {
            addOpticianNeon(face, emblem.path, letters.path);
            emblem.emission = tint.apply(materials.opticianEmblem);
            letters.emission = tint.apply(materials.opticianLetters);
        }
        return tubes;
    }

    void drawNeonTube(const SceneFrame& frame, const NeonTube& tube, const float scale, const AtmosphericHaze& haze)
    {
        const Color glass = haze.glowing(tube.emission);
        const Color core = haze.glowing(Color::between(tube.emission, haze.colors.materials().neonCore, .75f));
        frame.drawPath(tube.path, {
            PathDrawLayer::OuterGlow(glass.withOpacity(.18f), k_rooftopTubeGlowReach * scale, StrokeCap::Round,
                GlowFalloff::Smooth, BlendMode::Additive),
            PathDrawLayer::OuterGlow(glass.withOpacity(.32f), 4.2f * scale, StrokeCap::Round,
                GlowFalloff::Smooth, BlendMode::Additive),
            PathDrawLayer::Stroke(glass, 1.9f * scale),
            PathDrawLayer::Stroke(core, .72f * scale)
        });
    }

    NeonTube entranceArrow(const CityColors colors, const FloatPoint entrance)
    {
        constexpr FloatPoint k_tip{ 14, -3 };
        const FloatPoint aim = entrance - k_tip;
        // The shaft keeps bending clockwise on the way to the entrance.
        const FloatPoint direction = rotated(aim * (1 / aim.length()), -.14f);
        const FloatPoint normal{ direction.y, -direction.x };
        const auto point = [&](const float back, const float across) {
            return k_tip - direction * back + normal * across;
        };
        NeonTube arrow;
        arrow.emission = colors.sign(k_entranceArrowNeon);
        PixelPath& tube = arrow.path;
        tube.moveTo(k_tip);
        tube.lineTo(point(15, -13));
        tube.lineTo(point(15, -4.6f));
        tube.cubicTo(point(20, -5.7f), { -9.3f, -18 }, { -17, -19 });
        tube.lineTo(-10.25f, -35.5f);
        tube.cubicTo({ -1, -31.5f }, point(24, 5.7f), point(15, 4.6f));
        tube.lineTo(point(15, 13));
        tube.close();
        return arrow;
    }

    NeonTube rooftop24(const CityColors colors)
    {
        NeonTube digits;
        digits.emission = cityLighting(colors.theme).signTint.apply(colors.materials().hoursNeon);
        PixelPath& tube = digits.path;
        tube.moveTo(-20, -25);
        tube.cubicTo({ -19, -35 }, { -4, -35 }, { -4, -25 });
        tube.cubicTo({ -4, -20 }, { -9, -17 }, { -13, -14 });
        tube.lineTo(-20, -8);
        tube.quadTo({ -22, -6 }, { -19, -6 });
        tube.lineTo(-4, -6);
        tube.moveTo(14, -32);
        tube.lineTo(3, -16);
        tube.quadTo({ 1, -13 }, { 4, -13 });
        tube.lineTo(21, -13);
        tube.moveTo(16, -24);
        tube.lineTo(16, -6);
        return digits;
    }

    void drawRoofLight(const SceneFrame& frame, const FloatPoint center, const Color emission, const float radius,
        const float haloScale)
    {
        frame.drawGlow(center, haloScale * radius, emission.withOpacity(.43f), 1, BlendMode::Additive);
        frame.fillCircle(center, radius, SolidColor{ emission });
    }

    float neonSpillOpacity(const AtmosphericHaze& haze)
    {
        const auto& lighting = cityLighting(haze.colors.theme);
        return .24f * std::min(lighting.street.lampExposure, 1.0f) * (1 - haze.amount) * lighting.artificialLightScale;
    }

    Color litSignMetal(const Color metal, const Color emission, const AtmosphericHaze& haze)
    {
        const float intensity = .10f * cityLighting(haze.colors.theme).artificialLightScale;
        return haze(addLight(metal, LinearLight::From(emission, intensity)));
    }

    void drawSkylineSigns(const SceneFrame& frame, const FloatPoint leftRoof, const FloatPoint rightRoof,
        const FloatPoint entrance, const float width, const Color metal, const AtmosphericHaze& haze)
    {
        const float scale = width / 44;
        const float baseY = std::min(leftRoof.y, rightRoof.y) - 1.5f * scale;
        const auto drawSign = [&](const FloatPoint roof, const float halfWidth, const NeonTube& tube) {
            const FloatPoint base{ roof.x, baseY };
            const SceneFrame sign = frame.within(Matrix3x2::Translation(base) * Matrix3x2::Scale(scale));
            PixelPath rack;
            const float post = halfWidth - 5;
            const float foot = (roof.y - baseY) / scale;
            for (const float x : { -post, 0.0f, post })
            {
                rack.moveTo(x, foot);
                rack.lineTo(x, -28);
            }
            for (const float y : { -8.0f, -28.0f })
            {
                rack.moveTo(-halfWidth, y);
                rack.lineTo(halfWidth, y);
            }
            constexpr float k_reach{ 7 };
            const float radius = halfWidth + 4;
            sign.fillRectangle({ -radius, foot, radius, foot + k_reach }, RadialGradient{
                .center = { 0, foot },
                .radiusX = radius,
                .radiusY = k_reach,
                .stops = {
                    { 0, tube.emission.withOpacity(neonSpillOpacity(haze)) },
                    { 1, tube.emission.withOpacity(0) }
                }
            }, BlendMode::Additive);
            const SolidColor mount = { litSignMetal(metal, tube.emission, haze) };
            sign.drawPath(rack, mount, .85f);
            sign.drawPath(tube.path, mount, 3.4f);
            drawNeonTube(sign, tube, 1, haze);
        };
        const FloatPoint target = (entrance - FloatPoint{ leftRoof.x, baseY }) * (1 / scale);
        drawSign(leftRoof, 19, entranceArrow(haze.colors, target));
        drawSign(rightRoof, 22, rooftop24(haze.colors));
    }

    void RooftopSignLight::drawSpill(const SceneFrame& frame, PixelPath pitch, const FloatPoint leftRidge,
        const FloatPoint rightRidge, const FloatPoint downSlope) const
    {
        const FloatPoint across = rightRidge - leftRidge;
        const Matrix3x2 toRoof = {
            .a = across.x,
            .b = across.y,
            .c = downSlope.x,
            .d = downSlope.y,
            .e = leftRidge.x,
            .f = leftRidge.y
        };
        const auto spill = [&](const float center, const float radius, const Color emission) {
            return PathDrawLayer{
                .brush = RadialGradient{
                    .center = { center, 0 },
                    .radiusX = radius,
                    .radiusY = 1.3f,
                    .stops = {
                        { 0, emission.withOpacity(opacity) },
                        { .5f, emission.withOpacity(.64f * opacity) },
                        { 1, emission.withOpacity(0) }
                    }
                },
                .blendMode = BlendMode::Additive
            };
        };
        // Keep the trapezoidal outline when aligning the two gradients with the ridge.
        pitch.transform(toRoof.inverse());
        frame.drawPath(pitch, { spill(.18f, .29f, emblem), spill(.65f, .55f, lettering) }, toRoof);
    }

    RooftopSignLight drawRooftopNeon(const SceneFrame& frame, const RooftopNeonFace& face, const Color metal,
        const int buildingIndex, const AtmosphericHaze& haze)
    {
        const CityColors colors = haze.colors;
        const float scale = std::midpoint(face.leftScale, face.rightScale);
        PixelPath rack;
        for (const float post : { 6.0f, 49.0f, 94.0f })
        {
            rack.moveTo(face.point(post, k_atticHeight - 1));
            rack.lineTo(face.point(post, 39));
        }
        for (const float rail : { 19.0f, 39.0f })
        {
            rack.moveTo(face.point(1, rail));
            rack.lineTo(face.point(99, rail));
        }
        const NeonTubes tubes = rooftopNeonTubes(colors, face, buildingIndex);
        const RooftopSignLight light = {
            .emblem = buildingIndex == k_iceCreamRooftopBuilding
                ? Color::between(tubes[0].emission, tubes[1].emission, .5f) : tubes.front().emission,
            .lettering = tubes.back().emission,
            .opacity = neonSpillOpacity(haze)
        };
        const LinearGradient mount = LinearGradient::Simple(face.point(17, 29), face.point(43, 29),
            litSignMetal(metal, light.emblem, haze), litSignMetal(metal, light.lettering, haze));
        frame.drawPath(rack, mount, .85f * scale);

        const auto backing = [&](const Color color, const float width) {
            for (const NeonTube& tube : tubes)
            {
                frame.drawPath(tube.path, SolidColor{ litSignMetal(color, tube.emission, haze) }, width * scale);
            }
        };
        if (buildingIndex == k_iceCreamRooftopBuilding)
        {
            backing(colors(0xFF5C4A51), 3.2f);
        }
        else if (buildingIndex == k_petShopRooftopBuilding)
        {
            backing(colors(0xFF666C65), 3.4f);
        }
        else if (hasCafeNeon(buildingIndex))
        {
            backing(colors(0xFF965951), 3.2f);
        }
        for (const NeonTube& tube : tubes)
        {
            drawNeonTube(frame, tube, scale, haze);
        }
        return light;
    }
}
