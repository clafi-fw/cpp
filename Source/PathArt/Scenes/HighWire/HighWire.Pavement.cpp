module ClaFi.PathArt.HighWire.Pavement;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.HighWire.StreetLayout;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt::HighWire
{
    using namespace ::ClaFi::Graphics;

    SceneFrame roadFrame(const Avenue& avenue, const FloatPoint sway)
    {
        const FloatPoint shift = sway * (1 / avenue.scale);
        const float length = avenue.height - avenue.horizon;
        const Matrix3x2 perspective{ .c = shift.x / length, .d = 1 + shift.y / length };
        return avenue.frame.within(Matrix3x2::Translation(shift * k_horizonParallax)
            * Matrix3x2::Translation(0, avenue.horizon) * perspective
            * Matrix3x2::Translation(0, -avenue.horizon));
    }

    SceneFrame streetLayerFrame(const SceneFrame& ground, const CameraPosition position, const HighWireTheme theme,
        const float horizontalCoverage, const float sideMargin)
    {
        // The cached street already includes the avenue's neutral scale and origin.
        SceneFrame local = ground;
        local.toCanvas = Matrix3x2::Identity();
        const Matrix3x2 avenueToLayer = avenueIn(local, position, theme, horizontalCoverage, sideMargin).frame.toCanvas;
        return ground.within(Matrix3x2::Scale(1 / avenueToLayer.a)
            * Matrix3x2::Translation(-avenueToLayer.e, -avenueToLayer.f));
    }

    LinearGradient pavementDetail(const Avenue& avenue, const auto& colorAt)
    {
        LinearGradient paint = {
            .startPoint = { 0, std::lerp(avenue.horizon, avenue.height, k_tunnelDepth) },
            .endPoint = { 0, avenue.pavementGradientBottom }
        };
        const float endDepth = (paint.endPoint.y - avenue.horizon) / (avenue.height - avenue.horizon);
        constexpr int k_intervals{ 8 };
        paint.stops.reserve(k_intervals + 1);
        for (int step = 0; step <= k_intervals; ++step)
        {
            const float position = static_cast<float>(step) / k_intervals;
            const float projected = std::lerp(k_tunnelDepth, endDepth, position);
            paint.stops.push_back({ position, colorAt(avenue.camera.worldDepth(projected), position) });
        }
        return paint;
    }

    void drawRoadMarks(const Avenue& avenue, const SceneFrame& ground)
    {
        const float base = avenue.horizon;
        const float height = avenue.height;
        const float road = avenue.roadHalfWidth;
        const float backDepth = avenue.tunnelBackDepth();
        const Color crossingPaint = avenue.theme == HighWireTheme::Night ? Color{ 0xFF8493A8 } : k_crosswalkPaint;
        const Color farPaint = Color::between(ambientColor(avenue.theme, 0xFFCEA88C), crossingPaint, .25f);
        const Color nearPaint = Color::between(ambientColor(avenue.theme, 0xFF786E74), crossingPaint, .25f);
        const Brush roadPaint = pavementDetail(avenue, [&](const float depth, const float position) {
            return avenue.streetHaze(depth).glowing(Color::between(farPaint, nearPaint, position));
        });
        PixelPath dash;
        for (int lane = -2; lane <= 2; ++lane)
        {
            const float edge = road * lane / 3;
            for (float depth = 0.06f; depth < 1.12f; depth *= 1.19f)
            {
                const float nearDepth = avenue.camera.projectDepth(lane == 0 ? depth * 1.19f : depth * 1.07f);
                if (nearDepth <= backDepth)
                {
                    continue;
                }
                const float markDepth = std::max(avenue.camera.projectDepth(depth), backDepth);
                const float farY = base + (height - base) * markDepth;
                const float nearY = base + (height - base) * nearDepth;
                dash.clear();
                addQuad(dash, { edge * markDepth, farY }, { (edge + 1.6f) * markDepth, farY },
                    { (edge + 1.6f) * nearDepth, nearY }, { edge * nearDepth, nearY });
                fillShape(ground, dash, roadPaint);
            }
        }
        const AvenueHaze haze = avenue.streetHaze(k_crosswalkMiddle);
        const float farDepth = avenue.camera.projectDepth(k_signalCrossingDepth);
        const float nearDepth = avenue.camera.projectDepth(k_signalCrossingDepth * (1 + k_crosswalkDepthSpan));
        const float farY = base + (height - base) * farDepth;
        const float nearY = base + (height - base) * nearDepth;
        PixelPath stripes;
        for (int stripe = -8; stripe < 8; ++stripe)
        {
            const float x = road * stripe / 8;
            addQuad(stripes, { x * farDepth, farY }, { (x + road / 17) * farDepth, farY },
                { (x + road / 17) * nearDepth, nearY }, { x * nearDepth, nearY });
        }
        fillShape(ground, stripes, SolidColor{ haze.glowing(crossingPaint) });
    }

    LinearGradient curbDetail(const Avenue& avenue, const Color farColor, const Color nearColor)
    {
        // The pavement already carries the street's lighting gradient. Fade the contrast
        // of curbs and joints without tinting the ground a second time.
        const Color far = ambientColor(avenue.theme, farColor);
        const Color near = ambientColor(avenue.theme, nearColor);
        return pavementDetail(avenue, [&](const float depth, const float position) {
            const AvenueHaze haze = avenue.camera.hazeAt(depth);
            const Color color = Color::between(far, near, position);
            const float opacity = haze.contrast * (1 - haze.nearTint);
            return color.withAlpha(static_cast<ColorByte>(color.alpha * opacity));
        });
    }

    void drawCurbs(const Avenue& avenue, const SceneFrame& ground)
    {
        const float road = avenue.roadHalfWidth;
        const float curbHeight = k_curbHeightFraction * road;
        const float curbBack = 1.025f * road;
        const float sidewalkBack = 1.45f * road;
        const Brush sidewalkPaint = avenue.pavementGradient(0xFFBE9B84, 0xFF211F2C);
        const Brush facePaint = curbDetail(avenue, 0xFF9B7867, 0xFF12111E);
        const Brush capPaint = curbDetail(avenue, 0xFFCEAB91, 0xFF383138);
        const Brush jointPaint = curbDetail(avenue, 0x50201C26, 0x50201C26);
        // Each curb has its own paths so their raster bounds stop at that side of the road.
        for (const int side : { -1, 1 })
        {
            const auto point = [&](const float depth, const float offset, const float elevation) {
                const float scale = avenue.camera.projectDepth(depth);
                return FloatPoint{ side * offset * scale,
                    avenue.horizon + (avenue.height - avenue.horizon - elevation) * scale };
            };
            const auto addStrip = [&](PixelPath& path, const float innerOffset, const float innerHeight,
                const float outerOffset, const float outerHeight) {
                addQuad(path, point(k_tunnelDepth, innerOffset, innerHeight), point(1, innerOffset, innerHeight),
                    point(1, outerOffset, outerHeight), point(k_tunnelDepth, outerOffset, outerHeight));
            };
            PixelPath sidewalk;
            PixelPath face;
            PixelPath cap;
            PixelPath joints;
            addStrip(sidewalk, road, curbHeight, sidewalkBack, curbHeight);
            addStrip(face, road, 0, road, curbHeight);
            addStrip(cap, road, curbHeight, curbBack, curbHeight);
            for (float distance = 1.0f; distance < 1 / k_tunnelDepth; distance += .24f)
            {
                const float depth = 1 / distance;
                const float farEdge = 1 / (distance + .008f);
                addQuad(joints, point(farEdge, road, curbHeight), point(depth, road, curbHeight),
                    point(depth, sidewalkBack, curbHeight), point(farEdge, sidewalkBack, curbHeight));
            }
            fillShape(ground, sidewalk, sidewalkPaint);
            fillShape(ground, face, facePaint);
            fillShape(ground, cap, capPaint);
            fillShape(ground, joints, jointPaint);
        }
    }

    void drawStreetDetails(const Avenue& avenue, const SceneFrame& ground)
    {
        const float base = avenue.horizon;
        const float height = avenue.height;
        const float road = avenue.roadHalfWidth;
        drawRoadMarks(avenue, ground);
        drawCurbs(avenue, ground);
        const auto lightPavement = [&](const float roadDepth, const float offset, const float width, const float length, const Color light) {
            const Color glow = avenue.streetHaze(roadDepth).glowing(light);
            const float depth = avenue.camera.projectDepth(roadDepth);
            const float radiusX = width * road * depth;
            const float radiusY = length * (height - base) * depth;
            const float y = std::lerp(base, height, depth);
            for (const int side : { -1, 1 })
            {
                drawGlow(ground, { side * offset * road * depth, y }, radiusY, glow, radiusY / radiusX);
            }
        };
        for (const float depth : k_streetLampDepths)
        {
            lightPavement(depth, .90f, .42f, .075f, k_streetLampLight.withOpacity(.29f));
        }
        lightPavement(k_crosswalkMiddle, k_crosswalkLampOffset, k_crosswalkLightHalfWidth, k_crosswalkLightHalfDepth,
            k_crosswalkLight.withOpacity(.36f));
    }
}
