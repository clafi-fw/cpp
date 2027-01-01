module ClaFi.PathArt.HighWire.Walker;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.HighWire.Buildings;
import ClaFi.PathArt.HighWire.Choreography;
import ClaFi.PathArt.HighWire.StreetLayout;
import ClaFi.PathArt.Scene;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Cpu_PathPainter;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi::PathArt::HighWire
{
    using namespace ::ClaFi::Graphics;

    namespace
    {
        [[nodiscard]] float hipOffset(const WalkerPose& pose)
        {
            return rotated({ 1.7f, -5.5f }, pose.hipYaw).x;
        }
    }

    constexpr float k_hipHeight{ 68 };
    constexpr float k_crownHeight{ 143 };

    // One switch for the A-line and waist: false restores the longer bodice and wider skirt.
    constexpr bool k_narrowerSilhouette{ false };
    constexpr float k_waistY{ k_narrowerSilhouette ? -89.5f : -87.0f };
    constexpr float k_chestY{ -101 };
    constexpr float k_ankleHeight{ 3 };
    constexpr float k_legSegmentLength{ 35 };

    constexpr float k_walkHeight{ 670.0f };
    constexpr float k_maxWalkHalfWidth{ k_walkHeight * 8 / 9 };
    constexpr float k_figureHeightShare{ .00074f };
    constexpr float k_walkScale{ k_walkHeight * k_figureHeightShare };
    constexpr float k_turnShare{ .38f };

    struct WireSpan
    {
        FloatPoint leftAnchor;
        FloatPoint rightAnchor;
        float sag;
        float thickness;
        float leftDeflection{};
        float rightDeflection{};
    };

    float windTremor(const float cycle, const int vibrationsPerCycle)
    {
        const float gustAge = fractionalPart(7 * cycle);
        const float remaining = 1 - gustAge;
        const float gust = smoothStep(0, 0.07f, gustAge) * remaining * remaining;
        const float angle = k_2Pi * cycle;
        const float amplitude = 0.3f + gust * (1.35f + 0.3f * std::sin(2 * angle));
        return amplitude * std::sin(vibrationsPerCycle * angle + 0.55f * std::sin(3 * angle));
    }

    // A point load changes the wire's slope at the contact and leaves both anchors fixed.
    float pointLoadSag(const float along, const float contact)
    {
        return std::min(along, contact) * (1 - std::max(along, contact));
    }

    constexpr float k_backlightRadius{ 3.375f * k_moonHaloRadius };
    constexpr float k_rimReach{ 1.65f };
    constexpr float k_highlightWidth{ 1.05f };
    constexpr float k_shadedRimShare{ .17f };
    constexpr CitySwatch k_walkerShadow{ 0xFF0C0E20 };

    struct Backlight
    {
        FloatPoint centerOnCanvas{};
        float radiusInFigure{};
        Color rimColor{};
        Color shadowColor{};
        float exposure{};
        bool moonlit{};
        CityColors colors{};

        [[nodiscard]] bool hasRim() const
        {
            return !rimColor.isTransparent() || !shadowColor.isTransparent();
        }

        [[nodiscard]] Color highlightColor() const { return rimColor.faded(.25f); }
        [[nodiscard]] Color shade(Color base) const;
        [[nodiscard]] FloatPoint lightDirection(const SceneFrame& frame, FloatPoint point) const;
        void drawRimGlow(const SceneFrame& frame, const PixelPath& contour) const;
        void drawRim(const SceneFrame& frame, const PixelPath& outline, const PixelPath* edge = nullptr,
            const PixelPath* shadowOutline = nullptr, float shadowReach = k_rimReach,
            std::optional<float> hemTop = {}) const;
    };

    Color Backlight::shade(const Color base) const
    {
        if (exposure <= 0)
        {
            return Color::between(base, colors(k_walkerShadow).withAlpha(base.alpha), -exposure);
        }
        // Lift the midtones most, preserving the dark ink and the brightest highlights.
        const auto lift = [&](const ColorByte channel) {
            return static_cast<ColorByte>(channel + exposure * channel * (1 - channel / 255.0f) + .5f);
        };
        return { lift(base.red), lift(base.green), lift(base.blue), base.alpha };
    }

    FloatPoint Backlight::lightDirection(const SceneFrame& frame, const FloatPoint point) const
    {
        // The figure turns and the feet mirror independently. Project the light into each part's frame.
        const FloatPoint delta = frame.toCanvas.inverse().transform(centerOnCanvas) - point;
        // Ease the offset through zero as each part crosses the center of the disk.
        const float diskRadius = radiusInFigure * (k_sunRadius / k_backlightRadius);
        return delta / std::max({ 1.0f, diskRadius, delta.length() });
    }

    void Backlight::drawRimGlow(const SceneFrame& frame, const PixelPath& contour) const
    {
        const FloatPoint source = frame.toCanvas.inverse().transform(centerOnCanvas);
        // The glow fades with distance from the contour and from the disk.
        frame.drawPath(contour, { PathDrawLayer{
            .geometry = { .mode = PathRenderMode::OuterGlow, .strokeWidth = 2.65f, .falloff = GlowFalloff::Smooth },
            .brush = RadialGradient{
                .center = source,
                .radiusX = radiusInFigure,
                .radiusY = radiusInFigure,
                .stops = {
                    { 0, rimColor.faded(.46f) }, { .20f, rimColor.faded(.31f) },
                    { .50f, rimColor.faded(.20f) }, { 1, rimColor.faded(k_shadedRimShare) }
                }
            },
            .blendMode = BlendMode::Additive
        } });
    }

    void Backlight::drawRim(const SceneFrame& frame, const PixelPath& outline, const PixelPath* edge,
        const PixelPath* shadowOutline, const float shadowReach, const std::optional<float> hemTop) const
    {
        if (!hasRim())
        {
            return;
        }

        const PixelPath& silhouette = shadowOutline ? *shadowOutline : outline;
        const auto bounds = silhouette.controlBounds();
        if (!bounds)
        {
            return;
        }
        const FloatPoint direction = lightDirection(frame, bounds->center());
        const ScopedCanvasClip clip{ frame.canvas, outline, &frame.toCanvas };
        PixelPath outside = silhouette;
        outside.setFillRule(FillRule::EvenOdd);
        constexpr float k_hemShadowReach{ 12 };
        const float maxShadowReach = hemTop && !shadowColor.isTransparent() ? k_hemShadowReach : shadowReach;
        outside.addRect(bounds->inflated(3 * maxShadowReach));
        if (!shadowColor.isTransparent())
        {
            // Move the cutout toward the light to shade the opposite edge inside the silhouette.
            if (hemTop)
            {
                const Color clear = shadowColor.withAlpha(0);
                const auto drawSkirtShadow = [&](const float reach, std::vector<GradientStop> stops) {
                    const FloatPoint offset = direction * (.58f * reach);
                    frame.drawPath(outside, { PathDrawLayer{
                        .geometry = { .mode = PathRenderMode::Shadow, .strokeWidth = reach, .falloff = GlowFalloff::Smooth },
                        .brush = LinearGradient{
                            { 0, k_waistY - offset.y }, { 0, *hemTop - offset.y }, std::move(stops)
                        }
                    } }, Matrix3x2::Translation(offset));
                };
                drawSkirtShadow(shadowReach, { { 0, shadowColor }, { .5f, clear } });
                drawSkirtShadow(5, { { 0, clear }, { .5f, shadowColor }, { 1, clear } });
                drawSkirtShadow(k_hemShadowReach, { { .5f, clear }, { 1, shadowColor } });
            }
            else
            {
                frame.drawPath(outside, { PathDrawLayer::Shadow(shadowColor, shadowReach) },
                    Matrix3x2::Translation(direction * (.58f * k_rimReach)));
            }
        }
        if (rimColor.isTransparent())
        {
            return;
        }

        const PixelPath& contour = edge ? *edge : outline;
        drawRimGlow(frame, contour);
        // The shifted cutout limits each highlight to the edge facing the light.
        const auto drawHighlight = [&](const float width, const Brush& brush) {
            const Matrix3x2 cutout = frame.toCanvas * Matrix3x2::Translation(direction * -width);
            const ScopedCanvasClip litEdge{ frame.canvas, outside, &cutout };
            frame.drawPath(contour, { PathDrawLayer{
                .geometry = { .mode = PathRenderMode::OuterGlow, .strokeWidth = width },
                .brush = brush,
                .blendMode = BlendMode::Additive
            } });
        };
        const Color highlight = highlightColor();
        if (!hemTop)
        {
            drawHighlight(k_highlightWidth, SolidColor{ highlight });
            return;
        }
        constexpr float k_hemWidth{ 2 * k_highlightWidth };
        const FloatPoint waist = { 0, k_waistY };
        const FloatPoint hem = { 0, *hemTop - k_hemWidth };
        const Color clear = highlight.withAlpha(0);
        drawHighlight(k_highlightWidth, LinearGradient::Simple(waist, hem, highlight, clear));
        const float peakShare = moonlit ? .70f : 1.0f;
        const FloatPoint peak = FloatPoint::between(waist, hem, peakShare);
        drawHighlight(k_hemWidth, LinearGradient::Simple(waist, peak, clear, highlight.faded(peakShare)));
    }

    struct Neckline
    {
        FloatPoint left;
        FloatPoint right;
    };

    Neckline necklineAt(const float chestYaw)
    {
        const float profile = std::cos(chestYaw);
        const float width = 1 + .43f * std::abs(std::sin(chestYaw));
        return { { (-4 - profile) * width, -113.5f + .5f * profile },
                 { (4 - profile) * width, -113.5f - .5f * profile } };
    }

    void drawDress(const SceneFrame& torso, const float angle, const Matrix3x2& waistBend,
                   const Matrix3x2& chestBend, const WalkerPose& pose,
                   const Neckline& neckline, const WirePass& pass, const float seconds, const HighWireTheme theme,
                   const Backlight& backlight)
    {
        const float yaw = pose.chestYaw;
        const Matrix3x2 upperBend = waistBend * chestBend;
        const auto bodiceAt = [&](const float x, const float y) {
            const float shoulder = smoothStep(0, 22, k_waistY - y);
            const float front = std::abs(std::sin(yaw));
            const FloatPoint point = { x * (1 + 0.43f * front * shoulder), y };
            const float bendShare = smoothStep(0, 9, k_waistY - y);
            const FloatPoint waistPoint = FloatPoint::between(point, waistBend.transform(point), bendShare);
            const float chestShare = smoothStep(-94, -110, y);
            return FloatPoint::between(waistPoint, upperBend.transform(point), chestShare);
        };
        struct Ring
        {
            float yaw;
            float spin;
            float drift;
        };
        const auto ring = [&](const WalkerPose& cloth, float age) {
            const float previousYaw = pass.poseAt(seconds - (age + .52f)).hipYaw;
            return Ring{
                cloth.hipYaw,
                std::remainder(cloth.hipYaw - previousYaw, k_2Pi) / 1.11f,
                .50f * (cloth.bodyX - pose.bodyX)
            };
        };
        const Ring hip = ring(pose, 0);
        const Ring knee = ring(pass.poseAt(seconds - .26f), .26f);
        const Ring hem = ring(pass.poseAt(seconds - .57f), .57f);
        const float upperTurn = std::remainder(knee.yaw - hip.yaw, k_2Pi);
        const float lowerTurn = std::remainder(hem.yaw - knee.yaw, k_2Pi);
        const auto atDepth = [&](float v) {
            const Ring& a = v < .5f ? hip : knee;
            const Ring& b = v < .5f ? knee : hem;
            const float t = v < .5f ? 2 * v : 2 * v - 1;
            return Ring{
                a.yaw + t * (v < .5f ? upperTurn : lowerTurn),
                std::lerp(a.spin, b.spin, t),
                std::lerp(a.drift, b.drift, t)
            };
        };
        const auto mix = [](FloatPoint a, FloatPoint b, float t) {
            return FloatPoint::between(a, b, t);
        };
        const auto quad = [&](FloatPoint a, FloatPoint b, FloatPoint c, float t) {
            return mix(mix(a, b, t), mix(b, c, t), t);
        };
        const auto cubic = [&](FloatPoint a, FloatPoint b, FloatPoint c, FloatPoint d, float t) {
            return mix(quad(a, b, c, t), quad(b, c, d, t), t);
        };
        const float billow = smoothStep(.15f, .85f, .5f - .5f * std::cos(angle));
        const float gustEnvelope = .5f + .5f * std::sin(.5f * angle + 1.7f);
        const float waveAmplitude = billow * (4.2f + 2.0f * gustEnvelope);
        constexpr float k_edgeWidth{ .08f };
        const auto leftEdgeBase = [&](float u, float v) {
            if (v < .24f)
            {
                return quad({ -6, k_waistY }, { -11, -79 }, { -14, -70 }, v / .24f);
            }
            if (v < .67f)
            {
                return quad({ -14, -70 }, { -21, -52 }, { -31, -41 }, (v - .24f) / .43f);
            }
            const float t = (v - .67f) / .33f;
            const FloatPoint relaxed = quad({ -31, -41 }, { -39, -32.2f }, { -56, -28 }, t);
            const FloatPoint raised = v < .86f
                ? cubic({ -31, -41 }, { -38, -35 }, { -38, -39 }, { -47, -37 }, (v - .67f) / .19f)
                : quad({ -47, -37 }, { -50, -30 }, { -56, -28 }, (v - .86f) / .14f);
            const FloatPoint outline = cubic({ -31, -41 }, { -38, -33.3f }, { -48, -38 }, { -56, -28 }, t);
            const float edgeShare = smoothStep(k_edgeWidth, 0, u);
            return mix(relaxed, mix(raised, outline, edgeShare), billow);
        };
        const auto rightEdge = [&](float v) {
            if (v < .57f)
            {
                return cubic({ 7, k_waistY }, { 9, -78 }, { 10, -67 }, { 13, -56 }, v / .57f);
            }
            return quad({ 13, -56 }, { 16, -43 }, { 21, -32 }, (v - .57f) / .43f);
        };
        const auto hemEdge = [&](float u) {
            if (u < .21f)
            {
                return cubic({ -56, -28 }, { -49, -25 }, { -46, -17 }, { -40, -18 }, u / .21f);
            }
            if (u < .44f)
            {
                return quad({ -40, -18 }, { -32, -23 }, { -22, -20 }, (u - .21f) / .23f);
            }
            if (u < .75f)
            {
                return cubic({ -22, -20 }, { -13, -20 }, { -10, -28 }, { 2, -29 }, (u - .44f) / .31f);
            }
            return cubic({ 2, -29 }, { 9, -28 }, { 14, -36 }, { 21, -32 }, (u - .75f) / .25f);
        };
        struct SkirtRow
        {
            Ring cloth;
            float depth;
            float heading;
            float drop;
            float loose;
            float arch;
            FloatPoint wave;
            FloatPoint left;
            FloatPoint right;
        };
        const auto rowAt = [&](float v) {
            const Ring cloth = atDepth(v);
            const float arch = std::sin(std::numbers::pi_v<float> * v);
            const float wave = waveAmplitude * arch * std::sin(k_2Pi * v - 1.75f * angle + .6f);
            return SkirtRow{
                .cloth = cloth,
                .depth = v,
                .heading = std::cos(cloth.yaw),
                .drop = smoothStep(0, 1, v),
                .loose = smoothStep(.30f, 1, v),
                .arch = arch,
                .wave = { .2f * wave, -wave },
                .left = leftEdgeBase(k_edgeWidth, v),
                .right = rightEdge(v)
            };
        };
        const auto drape = [&](float u, const SkirtRow& row) {
            const FloatPoint left = u < k_edgeWidth ? leftEdgeBase(u, row.depth) : row.left;
            FloatPoint p = mix(left + row.wave, row.right, u) +
                (hemEdge(u) - mix({ -56, -28 }, { 21, -32 }, u)) * row.drop;
            if constexpr (k_narrowerSilhouette)
            {
                p.x *= 1 - .10f * row.drop;
            }
            return p;
        };
        // The belt follows the hips. Lower rings retain the previous heading and translation longer.
        const float hipSwing = std::abs(std::sin(pose.hipYaw));
        const auto freeSurface = [&](float u, const SkirtRow& row) {
            const Ring& cloth = row.cloth;
            const float loose = row.loose;
            const float heading = row.heading;
            const float turned = .5f * (1 - heading);
            FloatPoint p = drape(u, row);
            float windX = p.x;
            if (turned != 0)
            {
                const FloatPoint other = drape(1 - u, row);
                windX = std::lerp(p.x, other.x, turned);
                p = mix(p, { -other.x, other.y }, turned);
            }
            const float downwind = std::clamp((18 - windX) / 74, 0.0f, 1.0f);
            const float fullness = smoothStep(-86, -22, p.y) * (.26f + .74f * downwind);
            const float delay = .9f * row.drop + 1.75f * downwind;
            const float gust = std::sin(3 * angle - delay);
            const float ripple = std::sin(6 * angle - 2.7f * delay);
            const float flare = std::abs(cloth.spin);
            const float span = (u - .5f) * 2;
            const float sweep = 5 * cloth.spin + cloth.drift;
            const float liftedEdge = .55f * flare + .45f * span * cloth.spin;
            return FloatPoint {
                p.x + loose * (sweep + 5 * span * flare) +
                    4.6f * row.arch * span * hipSwing -
                    heading * fullness * (4.4f * gust + ripple),
                p.y - 10 * loose * liftedEdge - 1.8f * loose * flare * std::sin(cloth.yaw + 4 * u) -
                    fullness * (6.4f * gust + 2.2f * ripple)
            };
        };
        struct LegLine
        {
            FloatPoint hip;
            FloatPoint knee;
            FloatPoint ankle;
        };
        const float hipAcross = hipOffset(pose);
        const float rootHeight = 1.4f - .56f * std::max(pose.farFoot.lift, pose.nearFoot.lift);
        const auto legLine = [&](const WalkerFoot& foot, float hipX) {
            const float c = std::cos(foot.yaw);
            const FloatPoint h{ hipX, -68 };
            const FloatPoint a{ foot.ballX - pose.bodyX - 8.6f * c, -rootHeight - 3 - foot.lift - foot.rock };
            const FloatPoint delta = a - h;
            const float length = delta.length();
            const float bend = std::sqrt(std::max(0.0f, 35 * 35 - length * length * .25f)) *
                               (.32f + .12f * foot.lift / 7) * c * (1 - pose.standing);
            return LegLine{ h, mix(h, a, .5f) + FloatPoint{ delta.y, -delta.x } * (bend / length), a };
        };
        const LegLine legs[] = { legLine(pose.farFoot, hipAcross), legLine(pose.nearFoot, -hipAcross) };
        const auto clearance = [&](const FloatPoint edge, float side) {
            float push = 0;
            for (const LegLine& leg : legs)
            {
                const bool thigh = edge.y < leg.knee.y;
                const FloatPoint a = thigh ? leg.hip : leg.knee;
                const FloatPoint b = thigh ? leg.knee : leg.ankle;
                const float t = std::clamp((edge.y - a.y) / (b.y - a.y), 0.0f, 1.0f);
                const float radius = thigh ? std::lerp(7.1f, 4.6f, t) : std::lerp(4.6f, 2.3f, t);
                const float penetration = side * (std::lerp(a.x, b.x, t) - edge.x) + radius;
                push = std::max(push, penetration);
            }
            return side * push * smoothStep(-79, -68, edge.y);
        };
        const auto skirtEdge = [&](float u, float v) {
            FloatPoint p = freeSurface(u, rowAt(v));
            p.x += clearance(p, u == 0 ? -1.0f : 1.0f);
            return p;
        };
        // All pleats at a given depth share the same clearance over the advancing thigh.
        struct FittedRow
        {
            SkirtRow row;
            float leftPush;
            float rightPush;
        };
        const auto fittedRowAt = [&](float v) {
            const SkirtRow row = rowAt(v);
            return FittedRow{
                row,
                clearance(freeSurface(0, row), -1),
                clearance(freeSurface(1, row), 1)
            };
        };
        const auto surface = [&](float u, const FittedRow& fitted) {
            FloatPoint p = freeSurface(u, fitted.row);
            p.x += fitted.leftPush * (1 - u) * (1 - u) + fitted.rightPush * u * u;
            return p;
        };

        const float leftProfile = (1 - std::cos(yaw)) * .5f;
        const auto edge = [&](float x, float y, float leftX, float leftY) {
            return bodiceAt(std::lerp(x, leftX, leftProfile), std::lerp(y, leftY, leftProfile));
        };
        const FloatPoint leftNeck = upperBend.transform(neckline.left);
        const FloatPoint rightNeck = upperBend.transform(neckline.right);
        const FloatPoint scoop = bodiceAt(0, -110);
        // Only the outside edge catches the rim. The neckline lies against the skin.
        PixelPath silhouette;
        silhouette.moveTo(rightNeck);
        silhouette.cubicTo(edge(7, -110, 8.6f, -111), edge(12, -105, 10, -106), edge(10, -100, 10, -103));
        silhouette.quadTo(edge(7, -92, 7, -96), skirtEdge(1, 0));
        constexpr int sideSteps = 30;
        constexpr int edgeSteps = 56;
        for (int i = 1; i <= sideSteps; ++i)
        {
            silhouette.lineTo(skirtEdge(1, static_cast<float>(i) / sideSteps));
        }
        const FittedRow hemRow = fittedRowAt(1);
        float hemTop = silhouette.currentPoint().y;
        for (int i = 1; i <= edgeSteps; ++i)
        {
            const FloatPoint point = surface(1 - static_cast<float>(i) / edgeSteps, hemRow);
            hemTop = std::min(hemTop, point.y);
            silhouette.lineTo(point);
        }
        for (int i = 1; i <= sideSteps; ++i)
        {
            silhouette.lineTo(skirtEdge(0, 1 - static_cast<float>(i) / sideSteps));
        }

        silhouette.quadTo(edge(-7, -96, -7, -92), edge(-10, -103, -10, -100));
        silhouette.cubicTo(edge(-10, -106, -12, -105), edge(-8.6f, -111, -7, -110), leftNeck);
        PixelPath dress = silhouette;
        dress.quadTo(scoop, rightNeck);
        dress.close();
        const float heading = std::cos(yaw);
        struct Fabric
        {
            Color bodice, waist, skirt, hem;
            Color upperPleat, middlePleat, lowerPleat;
            Color lining;
        };
        static constexpr Fabric k_night{
            0xFF483D58, 0xFF826D98, 0xEAB19DC9, 0xD3DFD2E8,
            0x193C3953, 0x56574B70, 0x78695B82, 0xFF5C4E70
        };
        static constexpr std::array<Fabric, k_cityThemeCount> k_fabrics{ {
            { // Sunset
                0xFF4D353A, 0xFF80503F, 0xEABA6B45, 0xB9D58252,
                0x19644340, 0x5669423B, 0x786E443B, 0xFF75483D
            },
            k_night, k_night,
            { // Dawn
                0xFF50243E, 0xFF8F3A62, 0xEAC05D80, 0xD3ED879E,
                0x19542D46, 0x5661354D, 0x7878314A, 0xFF74304B
            },
            { // Midday
                0xFF172E51, 0xFF175880, 0xEA127B96, 0xD337A0AA,
                0x19131D40, 0x56133356, 0x78123857, 0xFF114465
            },
            { // Twilight
                0xFF703572, 0xFFB05D73, 0xEAE7957D, 0xE6FFDA9D,
                0x1967386A, 0x56A55661, 0x78BA6962, 0xFF863F5E
            },
            { // Snowfall
                0xFF401F37, 0xFF821938, 0xEAAF2544, 0xD3DD4658,
                0x19501B30, 0x5666162E, 0x78771931, 0xFF66142B
            },
            { // Vintage Noir
                0xFF42040B, 0xFF850610, 0xF5AE101D, 0xE2E22C32,
                0x1931080D, 0x56570008, 0x7860000C, 0xFF51010A
            },
            { // Toxic Waste
                0xFF491814, 0xFFB3380D, 0xF4FF7410, 0xE7FFCD36,
                0x193E1108, 0x56892F08, 0x78BA3B00, 0xFF973408
            },
            { // Moonlit Avenue
                0xFF05090E, 0xFF0A1118, 0xFB121B23, 0xF31E2931,
                0x3305070C, 0x70060B10, 0x9E0B1218, 0xFF0C131B
            }
        } };
        const Fabric& fabric = k_fabrics[static_cast<std::size_t>(theme)];
        const Color bodice = backlight.shade(fabric.bodice);
        torso.fillPath(dress, LinearGradient{
            { -10 * heading, -112 },
            { 2 * heading, -20 },
            {
                { 0, bodice }, { .43f, backlight.shade(fabric.waist) },
                { .78f, backlight.shade(fabric.skirt) }, { 1, backlight.shade(fabric.hem) }
            }
        });
        // Project the same fabric pleats around each ring; they narrow as they pass around its side.
        constexpr int k_pleats{ 6 };
        constexpr int k_rowIntervals{ 24 };
        constexpr int k_rowCount{ k_rowIntervals + 1 };
        std::array<FittedRow, k_rowCount> pleatRows{};
        std::array<float, k_rowCount> twist{};
        const float wind = .08f * std::sin(3 * angle);
        for (int i = 0; i < k_rowCount; ++i)
        {
            const float v = .035f + .95f * i / k_rowIntervals;
            pleatRows[i] = fittedRowAt(v);
            twist[i] = .16f * std::sin(3 * v) * v + wind * v * v;
        }
        const Brush pleatShading = LinearGradient{ { 0, -86 }, { 0, -20 }, {
            { 0, backlight.shade(fabric.upperPleat) },
            { .48f, backlight.shade(fabric.middlePleat) },
            { 1, backlight.shade(fabric.lowerPleat) }
        } };
        PixelPath fold;
        std::array<FloatPoint, k_rowCount> returnEdge{};
        for (int pleat = 0; pleat < k_pleats; ++pleat)
        {
            const float longitude = k_2Pi * (static_cast<float>(pleat) + .5f) / k_pleats;
            const float twistShare = std::cos(longitude);
            const float widthScale = 1 + .18f * std::sin(longitude);
            int visibleRows = 0;
            const auto drawFold = [&] {
                if (visibleRows > 1)
                {
                    for (int j = visibleRows - 1; j >= 0; --j)
                    {
                        fold.lineTo(returnEdge[j]);
                    }
                    fold.close();
                    torso.fillPath(fold, pleatShading);
                }
                fold.clear();
                visibleRows = 0;
            };
            for (int i = 0; i < k_rowCount; ++i)
            {
                const FittedRow& fitted = pleatRows[i];
                const float phase = longitude + fitted.row.cloth.yaw + twistShare * twist[i];
                const float facing = std::cos(phase);
                if (facing <= .07f)
                {
                    if (visibleRows > 0)
                    {
                        drawFold();
                    }
                    continue;
                }
                const float front = facing * smoothStep(.07f, .32f, facing);
                const float halfWidth = .75f * (.014f + .046f * fitted.row.depth) * front * widthScale;
                const float center = .5f + .485f * std::sin(phase);
                const FloatPoint left = surface(center - halfWidth, fitted);
                if (visibleRows == 0)
                {
                    fold.moveTo(left);
                }
                else
                {
                    fold.lineTo(left);
                }
                returnEdge[visibleRows] = surface(center + halfWidth, fitted);
                ++visibleRows;
            }
            drawFold();
        }
        // A sliver of lining shows on the side lifted by the turn, then disappears as the skirt settles.
        const float flare = std::abs(hem.spin);
        const Color liningColor = backlight.shade(fabric.lining).withOpacity(.51f * flare);
        if (!liningColor.isTransparent())
        {
            PixelPath underside;
            underside.moveTo(surface(0, hemRow));
            for (int i = 1; i <= edgeSteps; ++i)
            {
                underside.lineTo(surface(static_cast<float>(i) / edgeSteps, hemRow));
            }
            for (int i = edgeSteps; i >= 0; --i)
            {
                const float u = static_cast<float>(i) / edgeSteps;
                const float side = (2 * u - 1) * hem.spin;
                const float width = (.046f * flare + .041f * side) * std::sin(std::numbers::pi_v<float> * u);
                underside.lineTo(surface(u, fittedRowAt(1 - width)));
            }
            underside.close();
            torso.fillPath(underside, SolidColor{ liningColor });
        }

        {
            const ScopedCanvasClip clip{ torso.canvas, dress, &torso.toCanvas };
            const Color trim = Color::between(bodice, 0xFF000000, .10f);
            PixelPath collar;
            collar.moveTo(leftNeck);
            collar.quadTo(scoop, rightNeck);
            torso.drawPath(collar, SolidColor{ trim }, .84f);

            const Color rim = backlight.rimColor;
            const Color clear = rim.withAlpha(0);
            const auto skirtGlow = [&](const float reach, std::vector<GradientStop> stops) {
                return PathDrawLayer{
                    .geometry = { .mode = PathRenderMode::OuterGlow, .strokeWidth = reach, .falloff = GlowFalloff::Smooth },
                    .brush = LinearGradient{ { 0, k_waistY }, { 0, hemTop }, std::move(stops) },
                    .blendMode = BlendMode::Additive
                };
            };
            torso.drawPath(silhouette, {
                skirtGlow(7, { { 0, clear }, { .5f, rim.faded(.14f) }, { 1, clear } }),
                skirtGlow(28, { { .4f, clear }, { 1, rim.faded(.26f) } })
            });
        }
        backlight.drawRim(torso, dress, &silhouette, nullptr, k_rimReach, hemTop);
    }

    void drawEye(const SceneFrame& frame, const FloatPoint inner, const FloatPoint outer,
        const float side, const float heading, const float blink, const Backlight& backlight)
    {
        const CityColors colors = backlight.colors;
        const float width = side * (outer.x - inner.x);
        const float visibility = smoothStep(.36f, 1.85f, width);
        if (visibility <= 0)
        {
            return;
        }

        const float height = std::min(1.0f, width / 3.70f);
        const auto ink = [&](const Color color, const float opacity = 1.0f) {
            return SolidColor{ backlight.shade(color).withOpacity(opacity * visibility) };
        };
        const auto point = [&](float across, float down) {
            return FloatPoint::between(inner, outer, across) + FloatPoint{ 0, down };
        };
        const auto lid = [&](float across, float closed, float open) {
            return point(across, height * std::lerp(closed, open, blink));
        };
        const FloatPoint upperInner = lid(.24f, .72f, -2.05f);
        const FloatPoint upperOuter = lid(.72f, .86f, -2.00f);
        const FloatPoint lowerInner = lid(.24f, .72f, 1.28f);
        const FloatPoint lowerOuter = lid(.72f, .86f, 1.55f);
        if (blink > 0)
        {
            PixelPath eye;
            eye.moveTo(inner);
            eye.cubicTo(upperInner, upperOuter, outer);
            eye.cubicTo(lowerOuter, lowerInner, inner);
            eye.close();
            const auto eyeWhite = [&](const Color base, const float moonlight) {
                const Color shaded = backlight.shade(base);
                const bool hasMoonlight = backlight.moonlit && colors.theme != HighWireTheme::MoonlitAvenue;
                const Color white = hasMoonlight ? Color::between(shaded, colors(0xFFF2F8FF), moonlight) : shaded;
                return white.withOpacity(visibility);
            };
            frame.fillPath(eye, LinearGradient::Simple(point(.5f, -1.4f), point(.5f, .8f),
                eyeWhite(colors(0xFFBD9E98), .36f), eyeWhite(colors(0xFFFFEFDA), .56f)));

            // The lids slide over the iris as she blinks.
            const ScopedCanvasClip lids{ frame.canvas, eye, &frame.toCanvas };
            const FloatPoint center = point(.48f + .19f * side * heading, -.33f * height);
            const float radius = std::min(1.52f - .32f * heading * heading, .30f * width);
            frame.fillEllipse(center, radius, 1.52f, ink(colors(0xFF39212C)));
            frame.fillEllipse(center, .85f * radius, 1.29f, LinearGradient::Simple({ 0, -.85f }, { 0, 1.20f },
                ink(colors(0xFF43202D)).color, ink(colors(0xFFFFBE58)).color));
            frame.fillEllipse(center, .56f * radius, .85f, ink(colors(0xFF211824)));

            // The figure reverses at the end of the wire. The light stays on the same side.
            const float lightOffset = std::copysign(radius, frame.toCanvas.a);
            frame.fillEllipse(center - FloatPoint{ .34f * lightOffset, .39f }, .22f * radius, .33f, ink(colors(0xFFFFFBEC)));
            frame.fillEllipse(center + FloatPoint{ .39f * lightOffset, .70f }, .10f * radius, .15f, ink(colors(0xFFFFDF9A)));
        }

        const float wing = .13f * (1 - std::max(0.0f, side * heading));
        PixelPath lashes;
        lashes.moveTo(inner);
        lashes.cubicTo(upperInner, upperOuter, outer);
        lashes.quadTo(point(1 + wing, -.38f * height), point(1 + wing, -.94f * height));
        lashes.quadTo(lid(1.04f, -.32f, -.66f), lid(.97f, -.24f, -.81f));
        lashes.quadTo(lid(1.02f, -.48f, -.98f), lid(1.04f, -.90f, -1.29f));
        lashes.quadTo(lid(.95f, -.03f, -.89f), lid(.80f, .12f, -1.46f));
        lashes.cubicTo(lid(.52f, .40f, -2.56f), lid(.16f, .38f, -2.40f), inner);
        lashes.close();
        frame.fillPath(lashes, ink(colors(0xFF30202B)));

        PixelPath lowerLid;
        lowerLid.moveTo(inner);
        lowerLid.cubicTo(lowerInner, lowerOuter, outer);
        frame.drawPath(lowerLid, ink(colors(0xFF492934), .56f), .13f);

        PixelPath brow;
        brow.moveTo(point(.06f, -2.78f));
        brow.cubicTo(point(.39f, -3.39f), point(.82f, -3.10f), point(1.02f, -2.16f));
        brow.quadTo(point(.62f, -2.85f), point(.12f, -2.30f));
        brow.quadTo(point(.01f, -2.20f), point(.06f, -2.78f));
        brow.close();
        frame.fillPath(brow, ink(colors(0xFF412A32), .87f));
    }

    constexpr float k_bunRadiusX{ 6 };
    constexpr float k_bunRadiusY{ 5.3f };

    struct HeadRim
    {
        PixelPath face;
        PixelPath hair;
        PixelPath edge;
        PixelPath shadowOutline;
    };

    // Trace one silhouette so the face and hair share a rim without outlining their common edge.
    [[nodiscard]] HeadRim headOutline(const PixelPath& neck, const PixelPath& face, const PixelPath& ridge,
        const PixelPath& hair, const PixelPath& bun, const bool mirrored, const bool bunInFront, const float jawShare)
    {
        const auto contour = [](const PixelPath& path, const bool reverse, PixelPath* clip = nullptr) {
            Cpu::BakedPixelPath baked;
            baked.bake(path, Cpu::CurveQuality::VeryHigh);
            std::vector<FloatPoint> points;
            points.reserve(baked.points().size());
            for (const auto& point : baked.points())
            {
                if (points.empty() || point.coord != points.back())
                {
                    points.push_back(point.coord);
                }
            }
            if (reverse)
            {
                std::ranges::reverse(points);
            }
            // The common winding keeps overlapping parts of a layer inside its clip.
            if (clip)
            {
                clip->moveTo(points.front());
                for (std::size_t i = 1; i < points.size(); ++i)
                {
                    clip->lineTo(points[i]);
                }
                clip->close();
            }
            return points;
        };
        // Follow the contours clockwise, starting on the neck below the jaw.
        HeadRim rim;
        const std::array contours = {
            contour(neck, mirrored), contour(face, false, &rim.face), contour(ridge, mirrored, &rim.face),
            contour(hair, !mirrored, &rim.hair), contour(bun, false, bunInFront ? &rim.hair : nullptr)
        };
        std::size_t part = 0;
        std::size_t edge = 1;
        FloatPoint start = contours[0].front();
        rim.edge.moveTo(start);
        rim.shadowOutline.moveTo(start);
        const float jawY = std::lerp(-118.0f, -120.3f, jawShare);
        const float throatY = std::lerp(-121.0f, -117.45f, jawShare);
        // Allow a crossing between successive vertices. A degenerate outline must not stall the scene.
        std::size_t vertices = 0;
        for (const auto& points : contours)
        {
            vertices += points.size();
        }
        for (std::size_t remaining = 2 * vertices; remaining > 0; --remaining)
        {
            const FloatPoint step = contours[part][edge] - start;
            float fraction = 1;
            std::size_t nextPart = part;
            std::size_t nextEdge = edge + 1;
            for (std::size_t i = 0; i < contours.size(); ++i)
            {
                if (i == part)
                {
                    continue;
                }
                // Follow the other contour at the first crossing into its interior.
                const auto& other = contours[i];
                for (std::size_t j = 1; j < other.size(); ++j)
                {
                    const FloatPoint across = other[j] - other[j - 1];
                    const float area = across.cross(step);
                    if (area <= 0)
                    {
                        continue;
                    }
                    const FloatPoint delta = other[j - 1] - start;
                    const float along = across.cross(delta);
                    const float through = step.cross(delta);
                    if (along >= 0 && along <= fraction * area && through >= 0 && through < area)
                    {
                        fraction = along / area;
                        nextPart = i;
                        nextEdge = j;
                    }
                }
            }
            const FloatPoint end = nextPart == part ? contours[part][edge] : start + step * fraction;

            const bool throat = part == 0 && (mirrored ? start.x < 0 : start.x > 0);
            const auto clearance = [&](const FloatPoint point) {
                if (part == 1)
                {
                    return jawY - point.y;
                }
                return throat ? point.y - throatY : 1.0f;
            };
            const float a = clearance(start);
            const float b = clearance(end);
            if (a > 0 || b > 0)
            {
                const FloatPoint from = a >= 0 ? start : FloatPoint::between(start, end, a / (a - b));
                const FloatPoint to = b >= 0 ? end : FloatPoint::between(start, end, a / (a - b));
                if (rim.edge.currentPoint() != from)
                {
                    // Close the shadow cutout outside the gap so the broad shadow clears the jaw.
                    const FloatPoint last = rim.edge.currentPoint();
                    const FloatPoint gap = from - last;
                    const FloatPoint corner = mirrored ? FloatPoint{ from.x, last.y } : FloatPoint{ last.x, from.y };
                    rim.shadowOutline.lineTo(corner + FloatPoint{ gap.y, -gap.x } * .5f);
                    rim.shadowOutline.lineTo(from);
                    rim.edge.moveTo(from);
                }
                rim.edge.lineTo(to);
                rim.shadowOutline.lineTo(to);
            }
            start = end;
            part = nextPart;
            edge = nextEdge;
            if (edge == contours[part].size())
            {
                if (part == 0)
                {
                    rim.shadowOutline.close();
                    return rim;
                }
                edge = 1;
            }
        }
        return {};
    }

    [[nodiscard]] HeadRim drawFaceAndNeck(const SceneFrame& frame, const PixelPath& neck, const PixelPath& hair,
        const FloatPoint bunCenter, const float heading, const float facingViewer, const float blink, const Color skin,
        const Backlight& backlight)
    {
        const auto project = [&](float across, float forward, float y) {
            return FloatPoint{ across * facingViewer + forward * heading, y };
        };

        // The projected edges of each horizontal ellipse trace both sides of the face at every yaw.
        const auto section = [&](float halfWidth, float rear, float forward, float y) {
            const float middle = .5f * (forward + rear) * heading;
            const float radius = std::hypot(halfWidth * facingViewer, .5f * (forward - rear) * heading);
            return std::pair{ FloatPoint{ middle - radius, y }, FloatPoint{ middle + radius, y } };
        };

        // The cheek comes forward as the chin and mouth turn away from the silhouette.
        const float front = std::max(0.0f, facingViewer);
        const float turn = 2 * heading * front;
        const float oblique = turn * turn;
        const auto [leftBrow, rightBrow] = section(10.85f, -7.3f, 12, -131.5f);
        const auto [leftTemple, rightTemple] = section(10.75f, -7.1f, 11.8f, -129.8f);
        const auto [leftSocket, rightSocket] = section(10.3f, -6.4f, 11.6f - .35f * oblique, -127.9f);
        const auto [leftCheek, rightCheek] = section(9.5f, -5.2f, 11.44f + .3f * oblique, -126.14f);
        const auto [leftJaw, rightJaw] = section(8.1f, -3.2f - 1.8f * oblique, 11.32f + .35f * oblique, -123.25f);
        const FloatPoint chin = project(0, 10.05f - 1.9f * oblique, -118.15f - .65f * oblique);
        const auto [leftChin, rightChin] = section(4.3f, 1.2f + 1.55f * oblique, 11.57f - 1.25f * oblique, chin.y);

        PixelPath face;
        face.moveTo(leftBrow);
        face.cubicTo({ leftBrow.x, -138 }, { rightBrow.x, -138 }, rightBrow);
        face.cubicTo(rightTemple, rightSocket, rightCheek);
        face.cubicTo(rightJaw, rightChin, chin);
        face.cubicTo(leftChin, leftJaw, leftCheek);
        face.cubicTo(leftSocket, leftTemple, leftBrow);
        face.close();

        const auto mouth = [&](float depth, float y) {
            return project(0, depth - 1.3f * oblique, y);
        };
        const FloatPoint lipSeam = mouth(12.05f, -122.25f - .3f * oblique);
        constexpr float k_bridgeDepth{ 11.65f };
        const FloatPoint noseTip = project(0, 14.35f, -125.95f);
        const FloatPoint noseBase = project(0, 12.35f - .66f * oblique, -125.12f);

        // The projected ridge forms the silhouette wherever it extends beyond the cheek.
        PixelPath ridge;
        ridge.moveTo(project(0, 12, -131.5f));
        ridge.quadTo(project(0, k_bridgeDepth, -129.2f), project(0, 14.1f, -126.55f));
        ridge.quadTo(project(0, 14.55f, -126.1f), noseTip);
        ridge.quadTo(project(0, 14.16f, -125.55f), noseBase);
        ridge.quadTo(mouth(11.9f, -124.55f), mouth(12.4f, -123.3f));
        ridge.quadTo(mouth(12.85f, -122.65f), lipSeam);
        ridge.quadTo(mouth(12.35f, -121.35f), mouth(11.48f, -121));
        ridge.quadTo(mouth(10.95f, -120.55f), mouth(10.8f, -119.9f));
        ridge.lineTo(project(0, 7, -119.9f));
        ridge.lineTo(project(0, 7, -131.5f));
        ridge.close();

        const float jawShare = smoothStep(.4f, .9f, std::abs(heading));
        HeadRim head;
        if (backlight.hasRim())
        {
            PixelPath bun;
            bun.addCubicEllipse(bunCenter, k_bunRadiusX, k_bunRadiusY);
            const bool bunInFront = facingViewer < 0;
            head = headOutline(neck, face, ridge, hair, bun, heading < 0, bunInFront, jawShare);
            if (!bunInFront)
            {
                backlight.drawRim(frame, bun, &head.edge, &head.shadowOutline);
            }
        }

        // The face covers the top of the neck rim, right up to the jaw.
        frame.fillPath(neck, LinearGradient::Simple({ 0, -120.7f }, { 0, -114.8f },
            Color::between(skin, backlight.shade(backlight.colors(0xFF49343D)), .40f * (1 - smoothStep(0, .65f, -facingViewer))), skin));
        backlight.drawRim(frame, neck);

        const auto complexion = LinearGradient::Simple({ 0, -126.5f }, { 0, chin.y },
            skin, Color::between(skin, backlight.shade(backlight.colors(0xFF412731)), .13f * front));
        frame.fillPath(face, complexion);
        frame.fillPath(ridge, complexion);

        // Both rims narrow from the chin to a fine line where the jaw crosses the neck.
        const FloatPoint direction = backlight.lightDirection(frame, chin);
        const float jawExposure = std::clamp(direction.x * heading + direction.y, k_shadedRimShare, 1.0f);
        const Color jawLight = backlight.highlightColor().faded(jawExposure);
        for (const auto& [color, blendMode] : { std::pair{ backlight.shadowColor, BlendMode::SourceOver },
            std::pair{ jawLight, BlendMode::Additive } })
        {
            if (jawShare == 0 || color.isTransparent())
            {
                continue;
            }
            const ScopedCanvasClip clip{ frame.canvas, face, &frame.toCanvas };
            const Color rim = color.faded(.9f * jawShare);
            const Color clear = rim.withAlpha(0);
            const auto jawGlow = [&](const float width, std::vector<GradientStop> stops) {
                return PathDrawLayer{
                    .geometry = { .mode = PathRenderMode::OuterGlow, .strokeWidth = width },
                    .brush = RadialGradient{
                        .center = chin,
                        .radiusX = 13.0f * std::abs(heading),
                        .radiusY = 5.0f,
                        .stops = std::move(stops)
                    },
                    .blendMode = blendMode
                };
            };
            frame.drawPath(face, {
                jawGlow(1.55f, { { 0, rim }, { .3f, rim.faded(.57f) }, { .55f, clear } }),
                jawGlow(.95f, { { 0, clear }, { .3f, rim.faded(.4f) }, { .55f, rim.faded(.58f) }, { 1, clear } })
            });
        }

        const float noseVisibility = smoothStep(.2f, .74f, facingViewer);
        if (noseVisibility > 0)
        {
            const Color shadow = Color::between(skin, backlight.shade(backlight.colors(0xFF382632)), .55f);
            const FloatPoint bridge = project(0, 10.82f, -128.8f);
            const FloatPoint tip = project(0, 13.36f, -126.08f);
            const FloatPoint radius{ .25f, 0 };
            // The far nostril disappears behind the tip as the nose turns into profile.
            const auto wing = [&](float side) {
                return FloatPoint::between(project(side * 1.38f, 11.12f, -125.6f),
                    tip + FloatPoint{ side * .08f, .37f }, smoothStep(.12f, .68f, side * heading));
            };
            const FloatPoint left = wing(-1);
            const FloatPoint right = wing(1);
            PixelPath nose;
            nose.moveTo(bridge);
            nose.cubicTo(project(-.14f, 11.14f, -127.18f), tip - radius + FloatPoint{ 0, -.68f }, tip - radius);
            nose.quadTo(FloatPoint::between(tip - radius, left, .16f) + FloatPoint{ 0, .38f }, left);
            nose.quadTo(FloatPoint::between(left, noseBase, .64f) + FloatPoint{ 0, .22f }, noseBase);
            nose.quadTo(FloatPoint::between(right, noseBase, .64f) + FloatPoint{ 0, .22f }, right);
            nose.quadTo(FloatPoint::between(tip + radius, right, .16f) + FloatPoint{ 0, .38f }, tip + radius);
            nose.cubicTo(tip + radius + FloatPoint{ 0, -.68f }, project(.14f, 11.14f, -127.18f), bridge);
            nose.close();
            frame.fillPath(nose, LinearGradient::Simple(bridge, noseBase,
                shadow.withOpacity(.18f * noseVisibility), shadow.withOpacity(.7f * noseVisibility)));
        }

        const float lipVisibility = smoothStep(-.18f, 0, facingViewer);
        if (lipVisibility > 0)
        {
            const auto corner = [&](float side) {
                const float visible = smoothStep(-.1f, .65f, 1.65f * facingViewer - .48f * side * heading);
                const FloatPoint edge = project(3.28f * side, 9.7f - .15f * oblique, lipSeam.y - .03f - .12f * front);
                return side * (edge.x - lipSeam.x) > 0 ? FloatPoint::between(lipSeam, edge, visible) : lipSeam;
            };
            const FloatPoint left = corner(-1);
            const FloatPoint right = corner(1);
            const auto upperLip = [&](FloatPoint edge) {
                const float curve = smoothStep(0, 1.5f, std::abs(edge.x - lipSeam.x));
                return FloatPoint::between(edge, lipSeam, .64f) + FloatPoint{ 0, -.2f - .25f * front * curve };
            };
            PixelPath lips;
            lips.moveTo(left);
            lips.quadTo(upperLip(left), lipSeam);
            lips.quadTo(upperLip(right), right);
            lips.quadTo(lipSeam + FloatPoint{ 0, .86f + .67f * front }, left);
            lips.close();
            // Match the profile color even as the shading beneath the lips changes.
            const Color lipstick = Color::between(skin, backlight.shade(backlight.colors(0xFF382632)), .34f);
            frame.fillPath(lips, SolidColor{ lipstick.withOpacity(lipVisibility) });
        }

        constexpr float k_eyeY = -128.77f;
        for (const float side : { -1.0f, 1.0f })
        {
            const float farSide = std::max(0.0f, side * heading);
            const float foreshortening = farSide * farSide;
            const auto eyePoint = [&](float across, float forward, float y) {
                if (farSide > 0)
                {
                    // Foreshorten the far eye against the bridge of the nose.
                    const float eyeDepth = std::lerp(forward, 10.5f, .8f * foreshortening);
                    const float x = across * facingViewer + eyeDepth * farSide;
                    return FloatPoint{ side * std::max(x, k_bridgeDepth * farSide), y };
                }

                // The near lid ends at the tangent to the socket as she turns away.
                const float depth = forward * facingViewer - side * across * heading;
                if (depth > 0)
                {
                    return project(side * across, forward, y);
                }
                return FloatPoint{ std::copysign(std::hypot(across, forward), heading), y };
            };
            const FloatPoint inner = eyePoint(1.98f, 9.78f, k_eyeY + .20f);
            const float temple = 7.36f - (farSide > 0 ? 0 : .70f * oblique);
            const FloatPoint outer = eyePoint(temple, 6.45f, k_eyeY - .16f);
            drawEye(frame, inner, outer, side, heading, blink, backlight);
        }
        if (backlight.hasRim())
        {
            Backlight faceLight = backlight;
            faceLight.shadowColor = backlight.shadowColor.faded(.60f);
            faceLight.drawRim(frame, head.face, &head.edge, &head.shadowOutline, 2.30f);
        }
        return head;
    }

    void drawHead(const SceneFrame& upper, const Neckline& neckline, const float yaw, const float breeze,
                  const float profileTilt, const float stabilize, const float blink, const Color skin,
                  const Backlight& backlight, const Backlight& hairLight)
    {
        const CityColors colors = backlight.colors;
        const float c = std::cos(yaw);
        const float side = c >= 0 ? 1.0f : -1.0f;
        const float profile = smoothStep(0, 1, std::abs(c));
        const float center = .5f * (neckline.left.x + neckline.right.x);
        const float shift = center - 1.8f * c;
        // The next pass mirrors the figure, so the tilt must reverse during the turn.
        const float tilt = profileTilt * c;
        const Matrix3x2 headTilt = Matrix3x2::Translation(0, -113.5f) * Matrix3x2::RotationDeg(tilt) *
                                   Matrix3x2::Translation(0, 113.5f);
        const Matrix3x2 steady = Matrix3x2::Translation(0, -113.5f) * Matrix3x2::RotationDeg(stabilize) *
                                 Matrix3x2::Translation(0, 113.5f);
        const SceneFrame f = upper.within(Matrix3x2::Translation(shift, 0) * headTilt * steady);
        const FloatPoint offset{ shift, 0 };
        const FloatPoint nape = (side > 0 ? neckline.left : neckline.right) - offset;
        const FloatPoint throat = (side > 0 ? neckline.right : neckline.left) - offset;
        const auto point = [&](float sx, float sy, float fx, float fy) {
            return FloatPoint{ side * std::lerp(fx, sx, profile), std::lerp(fy, sy, profile) };
        };
        const float facingViewer = std::sin(yaw);
        const float front = std::max(0.0f, facingViewer);
        const float back = std::max(0.0f, -facingViewer);
        const float bunX = -12.6f * c;
        const float bunY = -125.8f - 6.4f * front * front;
        const FloatPoint bunCenter = { bunX, bunY };
        // Two long S-curves and one short nape wisp make the chignon.
        if (std::abs(c) > .2f)
        {
            const auto addStrand = [&](PixelPath& strand, const int i) {
                const float length = i == 0 ? 16.4f : 13.2f;
                const float lift = 4.4f + .7f * i;
                const float drop = 1.9f + .5f * i;
                strand.moveTo(bunX - .8f * c, bunY - 1.2f + 1.4f * i);
                strand.cubicTo({ bunX - 4.6f * c, bunY - lift + 1.4f * i },
                               { bunX - 9.6f * c, bunY + drop + 1.4f * i },
                               { bunX - length * c, bunY - .4f + 1.7f * i + breeze * .25f });
            };
            const auto addNapeWisp = [&](PixelPath& wisp) {
                wisp.moveTo(bunX - 3.2f * c, bunY + 2.0f);
                wisp.quadTo({ bunX - 5.2f * c, bunY + 5.0f },
                            { bunX - 4.4f * c, bunY + 7.8f + breeze * .15f });
            };
            if (!backlight.rimColor.isTransparent())
            {
                // One glow behind all three strands keeps their dark centers clear where they overlap.
                PixelPath strands;
                addStrand(strands, 0);
                addStrand(strands, 1);
                addNapeWisp(strands);
                Backlight strandLight = backlight;
                strandLight.rimColor = backlight.rimColor.faded(.5f);
                strandLight.drawRimGlow(f, strands);
                const FloatPoint strandOffset = strandLight.lightDirection(f, bunCenter) * .27f;
                f.drawPath(strands, { PathDrawLayer::OuterGlow(strandLight.highlightColor(), k_highlightWidth,
                    StrokeCap::Round, GlowFalloff::Linear, BlendMode::Additive) }, Matrix3x2::Translation(strandOffset));
            }
            for (int i = 0; i < 2; ++i)
            {
                PixelPath strand;
                addStrand(strand, i);
                f.drawPath(strand, SolidColor{ hairLight.shade(colors(0xFF5A3E41)) }, .72f - .08f * i);
            }
            PixelPath napeWisp;
            addNapeWisp(napeWisp);
            f.drawPath(napeWisp, SolidColor{ hairLight.shade(colors(0xFF4A343C)) }, .5f);
        }
        const Color bun = hairLight.shade(colors({ 0xFF44313A, 0xFF1F1F1F, 0xFF19231A }));
        f.fillEllipse(bunCenter, k_bunRadiusX, k_bunRadiusY, SolidColor{ bun });
        PixelPath neck;
        neck.moveTo(nape);
        neck.quadTo(point(-.1f, -116.6f, -3.5f, -116.3f), point(-4.6f, -123.3f, -4.85f, -123.3f));
        neck.lineTo(point(6.2f, -123.3f, 4.85f, -123.3f));
        neck.quadTo(point(3.35f, -116.0f, 3.5f, -116.3f), throat);
        neck.lineTo(throat + FloatPoint{ 0, 5 });
        neck.lineTo(nape + FloatPoint{ 0, 5 });
        neck.close();

        const float threeQuarterView = 2 * c * facingViewer;
        const FloatPoint farEdge = point(12, -134, 11.5f, -128.7f) +
            FloatPoint{ side * .54f * threeQuarterView * threeQuarterView, 0 };
        PixelPath hair;
        hair.moveTo(farEdge);
        hair.cubicTo(point(6, -146, 12, -147.2f), point(-5, -143, -12, -147.2f),
                     point(-8.5f, -136, -11.5f, -128.7f));
        if (back > 0)
        {
            const auto hairline = [&](float x, float y, float rearX, float rearY) {
                return FloatPoint{
                    side * std::lerp(x, rearX, back),
                    std::lerp(y, rearY, back),
                };
            };
            const FloatPoint napeCenter = {
                -5.2f * c * (1 - back),
                -122 + 3.9f * back,
            };
            const FloatPoint temple = {
                c + 8 * side * back * (2 - back),
                -132 + 11 * back * back,
            };
            hair.quadTo(hairline(-12, -132, -11.5f, -124), hairline(-13, -126, -8, -121));
            hair.quadTo(hairline(-11, -120, -4.5f, -118.1f), napeCenter);
            hair.quadTo(hairline(0, -125, 4.5f, -118.1f), temple);
            hair.quadTo(hairline(7, -131.6f, 11.5f, -124), farEdge);
        }
        else
        {
            const auto farFringe = [&](float x, float y) {
                return FloatPoint::between({ side * x, y }, farEdge, profile);
            };
            const FloatPoint part = FloatPoint::between({ -2.8f, -134.6f }, farEdge, profile);
            hair.quadTo(point(-12, -132, -11.5f, -127.5f), point(-13, -126, -10.6f, -126));
            hair.quadTo(point(-11, -120, -10, -127.4f), point(-5.2f, -122, -9.9f, -129.4f));
            hair.quadTo(point(0, -125, -9.7f, -131.1f), point(1, -132, -8.7f, -132.4f));
            hair.quadTo(point(7, -131.6f, -5.4f, -132.9f - .8f * side), part);
            hair.quadTo(farFringe(5.4f, -132.9f + .8f * side), farFringe(8.7f, -132.4f));
            hair.quadTo(farFringe(9.7f, -131.1f), farFringe(9.9f, -129.4f));
            hair.quadTo(farFringe(10, -127.4f), farFringe(10.6f, -126));
            hair.quadTo(farFringe(11.5f, -127.5f), farEdge);
        }
        hair.close();
        const HeadRim rim = drawFaceAndNeck(f, neck, hair, bunCenter, c, facingViewer, blink, skin, backlight);
        f.fillPath(hair, SolidColor{ hairLight.shade(colors({ 0xFF382C35, 0xFF141414, 0xFF101712 })) });

        if (back > 0)
        {
            f.fillEllipse(bunCenter, k_bunRadiusX, k_bunRadiusY,
                SolidColor{ bun.withOpacity(smoothStep(0, .75f, back)) });
        }
        if (backlight.hasRim())
        {
            backlight.drawRim(f, rim.hair, &rim.edge, &rim.shadowOutline);
        }
    }

    void drawArm(const SceneFrame& frame, const float side, const float yaw, const float opening, const float sway,
        const Color skin, const Backlight& backlight)
    {
        const float c = std::cos(yaw);
        const float front = std::abs(std::sin(yaw));
        const float lead = (1 + side * c) * 0.5f;
        const float shoulderX = std::lerp(4.2f, 11.5f, front);
        const float elbowX = 22 + 8 * front + 2.5f * opening;
        const float wristX = 40 + 13 * front + 4 * opening;
        const float elbowY = std::lerp(-89.5f, -96.3f, lead) - 4.0f * opening + 0.5f * side * sway;
        const float wristY = std::lerp(-77.5f, -107.5f, lead) - 8 * opening + 1.3f * side * sway;
        const auto atSide = [&](float x, float y) {
            return FloatPoint{ side * x, y };
        };
        const float handSlope = .4f * (wristY - elbowY) / (wristX - elbowX) + .22f;
        const auto atWrist = [&](float x, float y) {
            return atSide(wristX + x, wristY + x * handSlope + y);
        };
        PixelPath arm;
        arm.moveTo(atSide(shoulderX - 4.8f, -109.7f));
        arm.quadTo(atSide(shoulderX, -110.8f), atSide(shoulderX + 5.2f, -106.2f));
        arm.quadTo(atSide(elbowX - 4, elbowY - 2.7f), atSide(elbowX, elbowY - 1.7f));
        arm.cubicTo(atSide(elbowX + 3.8f, elbowY - .7f), atWrist(-4.5f, -1.5f), atWrist(0, -1.5f));
        // A relaxed hand with a broad palm and a thumb, so it still reads at a small size.
        arm.cubicTo(atWrist(1.8f, -1.7f), atWrist(5.4f, -1.85f), atWrist(7.4f, -1.3f));
        arm.cubicTo(atWrist(8.8f, -.9f), atWrist(9.9f, -.35f), atWrist(10.2f, -.05f));
        arm.cubicTo(atWrist(9.5f, .55f), atWrist(8.4f, 1.0f), atWrist(7.0f, 1.25f));
        arm.cubicTo(atWrist(5.9f, 1.45f), atWrist(4.9f, 1.5f), atWrist(4.2f, 1.9f));
        arm.cubicTo(atWrist(3.5f, 2.35f), atWrist(2.7f, 2.3f), atWrist(2.2f, 1.8f));
        arm.quadTo(atWrist(1.2f, 1.55f), atWrist(0, 1.55f));
        arm.cubicTo(atWrist(-4, .8f), atSide(elbowX + 6, elbowY + 4.1f), atSide(elbowX - .8f, elbowY + 2.8f));
        arm.quadTo(atSide(shoulderX + .5f, -99.5f), atSide(shoulderX - 5.2f, -104.8f));
        arm.close();
        frame.fillPath(arm, SolidColor{ skin });
        backlight.drawRim(frame, arm);
    }

    void drawLeg(const SceneFrame& world, const WalkerFoot& foot, const FloatPoint worldHip,
                 const float floorAtBall, const float worldGrade, const float standing, const Color skinColor,
                 const Backlight& backlight)
    {
        const SolidColor skin{ skinColor };
        const float heading = std::cos(foot.yaw);
        const float front = std::abs(std::sin(foot.yaw));
        const float side = heading >= 0 ? 1.0f : -1.0f;
        const SceneFrame frame = world.within(Matrix3x2::Translation(foot.ballX, 0) * Matrix3x2::Scale(side, 1));
        const FloatPoint hip{ (worldHip.x - foot.ballX) * side, worldHip.y };
        const float profile = std::abs(heading);
        const float heelX = -k_soleLength * profile;
        const float ground = floorAtBall + heelX * worldGrade * side;
        const float swing = std::clamp(foot.lift / k_footClearance, 0.0f, 1.0f);
        const float behind = smoothStep(1.5f, 9.0f, (worldHip.x - foot.ballX) * side);
        const float heelOff = 3.2f * behind * (1 - swing) * profile;
        const FloatPoint ankle = { heelX, ground - 3 - foot.lift - foot.rock - heelOff };
        const FloatPoint legAxis = ankle - hip;
        const float dist = legAxis.length();
        const float bend = std::sqrt(std::max(0.0f, 35 * 35 - dist * dist * 0.25f)) *
                           (0.32f + 0.12f * foot.lift / 7) * profile * (1 - standing);
        const FloatPoint knee = FloatPoint::between(hip, ankle, 0.5f)
            + FloatPoint{ legAxis.y, -legAxis.x } * (bend / dist);
        const float slope = legAxis.x / legAxis.y;
        PixelPath leg;
        leg.moveTo(hip.x - 5.8f, hip.y);
        leg.quadTo({ hip.x - 5.1f + 12 * slope, hip.y + 12 }, { knee.x - 3.6f, knee.y });
        leg.cubicTo({ knee.x - 4.6f + 7 * slope, knee.y + 7 }, { ankle.x - 1.8f - 7 * slope, ankle.y - 7 },
                    { ankle.x - 1.6f, ankle.y + 1.6f });
        leg.quadTo({ ankle.x, ankle.y + 2 }, { ankle.x + 1.7f, ankle.y + 1.55f });
        leg.quadTo({ knee.x + 2.1f + 5 * slope, knee.y + 5 }, { knee.x + 3.8f, knee.y });
        leg.quadTo({ hip.x + 7 + 14 * slope, hip.y + 14 }, { hip.x + 5.8f, hip.y });
        leg.close();
        frame.fillPath(leg, skin);
        backlight.drawRim(frame, leg);
        const float heelY = ground - foot.lift - foot.rock - heelOff;
        const float toeY = floorAtBall - 0.55f * foot.lift;
        const float left = std::min(heelX - 1.7f, -1.3f - .95f * front);
        const float right = std::max(heelX + 1.7f, 1.35f + .95f * front);
        const float toeX = right + .18f * profile;
        const auto soleAt = [&](float x) {
            const float u = (heelX - x) * heelX / std::max(2.0f, heelX * heelX);
            const float sideSole = std::lerp(heelY, toeY, std::clamp(u, 0.0f, 1.0f));
            const float along = std::clamp((x - heelX) / std::max(1.0f, toeX - heelX), 0.0f, 1.0f);
            const float arch = .9f * std::sin(std::numbers::pi_v<float> * along) * swing * profile;
            return std::lerp(toeY, sideSole, smoothStep(0.08f, 0.28f, std::abs(profile))) - arch;
        };
        const float leftSole = soleAt(left);
        const float rightSole = soleAt(right);
        PixelPath sole;
        sole.moveTo(heelX - 1.45f, ankle.y - 1.85f);
        sole.quadTo({ std::lerp(heelX, left, .65f), leftSole - 2.0f }, { left, leftSole - .8f });
        sole.quadTo({ left - .1f, leftSole }, { left + .9f, leftSole });
        sole.lineTo(right - .8f, rightSole);
        sole.quadTo({ right + .08f, rightSole + .05f }, { toeX, rightSole + .05f });
        sole.quadTo({ toeX - .1f, rightSole - .7f }, { right - .2f, rightSole - .9f });
        sole.quadTo({ std::lerp(heelX, right, .6f), rightSole - 2.2f }, { heelX + 1.45f, ankle.y - 1.85f });
        // The fill closes the sole. The open outline keeps the rim off the ankle joint.
        frame.fillPath(sole, skin);
        backlight.drawRim(frame, sole);
    }

    template<typename GroundHeight>
    FloatPoint walkerBodyOrigin(const WalkerPose& pose, const float hipAcross, const GroundHeight& height)
    {
        float bodyHeight = height(pose.bodyX) + 1.4f - .56f * (pose.farFoot.lift + pose.nearFoot.lift);
        float bodyX = pose.bodyX;
        if (pose.standing > 0)
        {
            const float farHeel = pose.farFoot.ballX - k_soleLength;
            const float nearHeel = pose.nearFoot.ballX - k_soleLength;
            const FloatPoint far = { farHeel - hipAcross, height(farHeel) - k_ankleHeight };
            const FloatPoint near = { nearHeel + hipAcross, height(nearHeel) - k_ankleHeight };
            const FloatPoint stance = near - far;
            const float width = stance.length();
            const float rise =
                std::sqrt(std::max(0.0f, 4 * k_legSegmentLength * k_legSegmentLength - .25f * width * width));
            const FloatPoint pelvis =
                FloatPoint::between(far, near, .5f) +
                FloatPoint{ stance.y, -stance.x } * (std::copysign(rise, stance.x) / width);
            bodyHeight = std::lerp(bodyHeight, pelvis.y + k_hipHeight, pose.standing);
            bodyX = std::lerp(bodyX, pelvis.x, pose.standing);
        }
        return { bodyX, bodyHeight };
    }

    template<typename GroundHeight>
    void drawWalkerFigure(const SceneFrame& figure, const WirePass& pass, const WalkerPose& pose,
        const float seconds, const float angle, const HighWireTheme theme, const GroundHeight& height,
        const Backlight& backlight)
    {
        const float hipAcross = hipOffset(pose);
        const auto [bodyX, bodyHeight] = walkerBodyOrigin(pose, hipAcross, height);
        const auto grade = [&](const WalkerFoot& foot) {
            return (height(foot.ballX + 1) - height(foot.ballX - 1)) * .5f;
        };
        const float farGrade = grade(pose.farFoot);
        const float nearGrade = grade(pose.nearFoot);
        const float farHeight = height(pose.farFoot.ballX);
        const float nearHeight = height(pose.nearFoot.ballX);
        const float footReach = std::max(std::abs(pose.farFoot.ballX - bodyX), std::abs(pose.nearFoot.ballX - bodyX));
        const float heelDrop = k_soleLength * std::max(std::abs(farGrade), std::abs(nearGrade));
        const float footRise = std::max(std::abs(farHeight - bodyHeight), std::abs(nearHeight - bodyHeight)) + heelDrop;
        // A steep wire can put the leg controls outside the usual stride.
        if (footReach < k_strideLength && footRise < .5f * k_hipHeight)
        {
            // Leave room on both sides for the hem during a turn.
            FloatRect figureBounds = { -320, -176, 320, 64 };
            figureBounds.offset(bodyX, bodyHeight);
            if (!isVisible(figure, figureBounds))
            {
                return;
            }
        }
        struct Skin
        {
            Color legs, arms, face;
        };
        constexpr Skin k_day{ 0xFF966754, 0xFF7B554F, 0xFF744F49 };
        constexpr Skin k_night{ 0xFFAA8582, 0xFFAA8787, 0xFFA38386 };
        constexpr Skin k_vintageNoir{ 0xFFABABAB, 0xFFA0A0A0, 0xFFC1C1C1 };
        constexpr Skin k_toxicWaste{ 0xFFA59569, 0xFFA69470, 0xFFB7A378 };
        constexpr Skin k_moonlitAvenue{ 0xFF282127, 0xFF271C1C, 0xFF362527 };
        constexpr Skin k_twilight{ 0xFFF9C49C, 0xFFFFD1AD, 0xFFF0B596 };
        constexpr std::array<Skin, k_cityThemeCount> k_skin{
            k_day, k_night, k_night, k_day, k_day, k_twilight, k_day, k_vintageNoir, k_toxicWaste, k_moonlitAvenue
        };
        const Skin& base = k_skin[static_cast<std::size_t>(theme)];
        const Skin skin = {
            backlight.shade(base.legs),
            backlight.shade(base.arms),
            backlight.shade(base.face)
        };
        drawLeg(figure, pose.farFoot, { bodyX + hipAcross, bodyHeight - k_hipHeight }, farHeight,
            farGrade, pose.standing, skin.legs, backlight);
        drawLeg(figure, pose.nearFoot, { bodyX - hipAcross, bodyHeight - k_hipHeight }, nearHeight,
            nearGrade, pose.standing, skin.legs, backlight);
        const SceneFrame torso = figure.within(Matrix3x2::Translation(bodyX, bodyHeight));
        const Matrix3x2 lean = Matrix3x2::Translation(0, k_waistY) * Matrix3x2::RotationDeg(pose.lean) *
                               Matrix3x2::Translation(0, -k_waistY);
        const float chestAngle = -.6f * pose.lean;
        const Matrix3x2 chestBend = Matrix3x2::Translation(0, k_chestY) * Matrix3x2::RotationDeg(chestAngle) *
                                    Matrix3x2::Translation(0, -k_chestY);
        const Matrix3x2 upperBend = lean * chestBend;
        const SceneFrame upper = torso.within(upperBend);
        const float sway = (pose.strideArmSway + std::sin(3 * angle - .4f) +
            pose.standing * .55f * std::sin(5 * angle - .4f)) * std::cos(pose.chestYaw);
        drawArm(upper, -1, pose.chestYaw, pose.opening, sway, skin.arms, backlight);
        drawArm(upper, 1, pose.chestYaw, pose.opening, sway, skin.arms, backlight);
        const Neckline neckline = necklineAt(pose.chestYaw);
        const float blink = dormerEyeOpening(fractionalPart(angle / (4 * k_2Pi) - 4.0f / k_sceneSeconds) *
            k_sceneSeconds);
        Backlight hairAndDressLight = backlight;
        if (!isMoonlit(theme))
        {
            hairAndDressLight.exposure -= .25f;
        }
        drawHead(upper, neckline, pose.headYaw, 2.25f * std::sin(4 * angle),
            -1.2f, -.4f * pose.lean, blink, skin.face, backlight, hairAndDressLight);
        drawDress(torso, angle, lean, chestBend, pose, neckline, pass, seconds, theme, hairAndDressLight);
    }

    float loadedWireHeight(const WireSpan& wire, const WalkerPose& pose, const float direction, const float x)
    {
        const float span = wire.rightAnchor.x - wire.leftAnchor.x;
        const float u = (x - wire.leftAnchor.x) / span;
        const auto deflect = [&](const WalkerFoot& foot) {
            return foot.load * pointLoadSag(u, (direction * foot.ballX - wire.leftAnchor.x) / span);
        };
        return std::lerp(wire.leftAnchor.y, wire.rightAnchor.y, u) +
            4 * wire.sag * std::lerp(deflect(pose.farFoot) + deflect(pose.nearFoot), u * (1 - u), .12f);
    }

    void drawWireRim(const SceneFrame& world, const WireSpan& wire, const PixelPath& cable, const Backlight& backlight)
    {
        if (backlight.rimColor.isTransparent())
        {
            return;
        }
        const FloatPoint depth = { 0, wire.thickness };
        PixelPath surface = cable;
        surface.lineBy(depth);
        // The cable starts with a move. Its quadratic spans keep their controls when reversed.
        const std::vector<PathCommand>& commands = cable.commands();
        for (std::size_t i = commands.size() - 1; i > 0; --i)
        {
            const FloatPoint start = i == 1 ? wire.leftAnchor : commands[i - 1].p2;
            surface.quadTo(commands[i].p1 + depth, start + depth);
        }
        surface.close();
        const Matrix3x2 top = Matrix3x2::Translation(0, -.5f * wire.thickness);
        const Matrix3x2 topToCanvas = world.toCanvas * top;
        const ScopedCanvasClip clip{ world.canvas, surface, &topToCanvas };

        const FloatPoint source = world.toCanvas.inverse().transform(backlight.centerOnCanvas);
        const float span = wire.rightAnchor.x - wire.leftAnchor.x;
        const Matrix3x2 toPixels = world.canvas.transform() * world.toCanvas;
        const float reach = .66f * wire.thickness;
        // Spread a subpixel rim over one pixel so it cannot fall between sample rows.
        const float radius = std::max(reach, 1 / toPixels.transformVector({ 0, 1 }).length());
        const Color rim = backlight.rimColor.withOpacity(reach / radius);
        world.drawPath(cable, { PathDrawLayer{
            .geometry = { .mode = PathRenderMode::OuterGlow, .strokeWidth = radius },
            .brush = RadialGradient{
                .center = source,
                .radiusX = .25f * span,
                .radiusY = .40f * span,
                .stops = {
                    { 0, rim }, { .20f, rim.faded(.86f) }, { .53f, rim.faded(.36f) },
                    { .82f, rim.faded(.06f) }, { 1, rim.withAlpha(0) }
                }
            },
            .blendMode = BlendMode::Additive
        } }, top);
    }

    void drawWalker(const SceneFrame& world, const WireSpan& wire, const WirePass& pass, const WalkerPose& pose,
                    const float seconds, const float angle, const float direction, const HighWireTheme theme,
                    const Backlight& backlight)
    {
        const auto worldHeight = [&](float x) {
            return loadedWireHeight(wire, pose, direction, x);
        };
        FloatPoint spanStart = wire.leftAnchor;
        PixelPath cable;
        cable.moveTo(spanStart);
        const auto addSpan = [&](float x, float wiggle) {
            FloatPoint spanEnd{ x, worldHeight(x) };
            float midX = (spanStart.x + x) * .5f;
            cable.quadTo({ midX, 2 * (worldHeight(midX) + wiggle) - .5f * (spanStart.y + spanEnd.y) }, spanEnd);
            spanStart = spanEnd;
        };
        addSpan(std::min(direction * pose.farFoot.ballX, direction * pose.nearFoot.ballX), wire.leftDeflection);
        addSpan(std::max(direction * pose.farFoot.ballX, direction * pose.nearFoot.ballX), 0);
        addSpan(wire.rightAnchor.x, wire.rightDeflection);
        const Color cableColor = isMoonlit(theme) ? backlight.colors({ 0xFF11162D, 0xFF0B0B0B, 0xFF020B07 }) : 0xFF544044;
        world.drawPath(cable, SolidColor{ cableColor }, wire.thickness);
        drawWireRim(world, wire, cable, backlight);

        const auto topOfWire = [&](const float x) {
            return worldHeight(direction * x) - .5f * wire.thickness;
        };
        drawWalkerFigure(world.within(Matrix3x2::Scale(direction, 1)), pass, pose, seconds, angle, theme,
            topOfWire, backlight);
    }

    void drawRooftopsIcon(Canvas& canvas, const FloatRect& bounds)
    {
        if (bounds.empty())
        {
            return;
        }
        const SceneFrame frame = SceneFrame::Spanning(canvas, bounds, 164);
        const SceneFrame figure = frame.within(Matrix3x2::Translation(frame.width * 0.5f,
            frame.height * 0.5f + frame.unit * 68) * Matrix3x2::Scale(frame.unit));
        figure.fillCircle({ 0, -64 }, 65, SolidColor{ 0xFFFFCC8D });
        const WirePass pass;
        WalkerPose pose = pass.poseAt(0);
        pose.standing = 1;
        drawWalker(figure, { { -70, -8 }, { 70, -8 }, 8, 3 }, pass, pose, 0, 0, 1, HighWireTheme::Sunset, {});
    }

    struct WalkStart
    {
        double cycle{};
        std::uint32_t passNumber{};
        float position{};
    };

    struct WalkRange
    {
        float halfWidth;
        float extension;
    };

    struct WalkBlock
    {
        WalkBlock(WalkRange range, float sunCenterX, std::optional<WalkStart> start,
            std::uint32_t blockNumber = 0, std::int64_t blockCycles = 0);

        WalkRange range;
        std::optional<WalkStart> start;
        std::uint32_t block;
        std::int64_t cyclesPerBlock;
        std::array<WirePass, 96> passes;
    };

    WalkBlock::WalkBlock(const WalkRange range, const float sunCenterX, const std::optional<WalkStart> start,
        const std::uint32_t blockNumber, const std::int64_t blockCycles)
        :
        range{ range },
        start{ start },
        block{ blockNumber },
        cyclesPerBlock{ blockCycles }
    {
        const float strideCount = std::round(range.halfWidth / k_strideLength);
        const float halfWidth = std::min(k_maxWalkHalfWidth, strideCount * k_strideLength * k_walkScale);
        const float turnDistance = k_turnShare * halfWidth / k_walkScale + range.extension;
        constexpr float k_shortOfSun{ k_sunRadius / k_walkScale + .5f * k_strideLength };
        const float sunX = std::clamp(sunCenterX / k_walkScale, -turnDistance, turnDistance);
        const auto passCount = static_cast<std::uint32_t>(passes.size());
        const std::uint32_t firstPass = block * passCount + (start ? start->passNumber : 0);
        // Center whole strides between the two limits. A resize keeps the foot already on the wire.
        const float spanInStrides = std::round(2 * turnDistance / k_strideLength);
        const float strideOrigin = start ? start->position : -.5f * spanInStrides * k_strideLength;
        const auto turnPoint = [&](float x) {
            // On a short crossing a fractional stride can double the length of the middle step.
            if (start || range.extension > 0 || halfWidth < k_maxWalkHalfWidth)
            {
                return strideOrigin + std::round((x - strideOrigin) / k_strideLength) * k_strideLength;
            }
            return x;
        };
        const auto startingPoint = [&](std::uint32_t number) {
            const bool rightward = (number & 1u) == 0;
            const float limit = rightward ? -turnDistance : turnDistance;
            const float near = rightward ? std::max(limit, sunX - k_shortOfSun - k_strideLength)
                : std::min(limit, sunX + k_shortOfSun + k_strideLength);
            return turnPoint(std::lerp(limit, near, passVariation(number + 42u)));
        };
        float position = start && block == 0 ? start->position : startingPoint(firstPass);
        double elapsed = 0;
        for (std::size_t index = 0; index < passes.size(); ++index)
        {
            const std::uint32_t number = firstPass + static_cast<std::uint32_t>(index);
            const bool rightward = (number & 1u) == 0;
            const float direction = rightward ? 1.0f : -1.0f;
            const float near = std::max(direction * position + k_strideLength, direction * sunX - k_shortOfSun);
            const float target = index + 1 == passes.size() ? startingPoint(firstPass + passCount)
                : turnPoint(direction * std::lerp(near, std::max(near, turnDistance), passVariation(number + 43u)));
            WirePass& pass = passes[index];
            pass = walkingPass(number, direction * position, direction * target);
            elapsed += pass.walkSeconds + k_pivotSeconds;
            pass.endTime = elapsed;
            position = target;
        }
        // Whole scene cycles let the clock seek directly to a fresh set of passes in either direction.
        if (cyclesPerBlock == 0)
        {
            cyclesPerBlock = std::llround(elapsed / k_sceneSeconds);
        }
    }

    struct WireWalk
    {
        std::shared_ptr<const WalkBlock> plan;
        WalkRange range;
        float shift{};
        std::shared_ptr<const WirePass> shortenedPass{};
        std::optional<WalkStart> nextStart{};
    };

    static std::shared_ptr<const WireWalk> resizeWalk(const WireWalk& walk, const WalkRange range,
        const WirePass& pass, const float seconds, const float direction, const std::uint32_t passNumber,
        const double turnEndCycle)
    {
        const WirePass& current = walk.shortenedPass ? *walk.shortenedPass : pass;
        const WalkerPose pose = current.poseAt(seconds);
        const WalkerFoot& support = pose.farFoot.load > pose.nearFoot.load ? pose.farFoot : pose.nearFoot;
        // The ball of the supporting foot keeps its place between the two wire anchors.
        const float contact = direction * support.ballX;
        const float shift = range.halfWidth == walk.range.halfWidth ? walk.shift
            : (walk.shift + contact) * (range.halfWidth / walk.range.halfWidth) - contact;
        auto shortenedPass = walk.shortenedPass;
        if (seconds < current.walkSeconds)
        {
            const float limit = k_turnShare * range.halfWidth + range.extension - direction * shift;
            shortenedPass.reset();
            if (pass.turnX() > limit)
            {
                auto shorter = std::make_shared<WirePass>(pass);
                shorter->turnBefore(seconds, limit);
                shortenedPass = std::move(shorter);
            }
        }
        const WirePass& finish = shortenedPass ? *shortenedPass : pass;
        const double cyclesPerSecond = walk.plan->cyclesPerBlock / walk.plan->passes.back().endTime;
        const WalkStart nextStart = {
            turnEndCycle - (pass.walkSeconds - finish.walkSeconds) * cyclesPerSecond,
            passNumber + 1,
            shift + direction * finish.turnX(),
        };
        return std::make_shared<const WireWalk>(walk.plan, range, shift, shortenedPass, nextStart);
    }

    struct Crossing
    {
        FloatPoint leftAnchor;
        FloatPoint rightAnchor;
        FloatPoint origin;
        float scale;
        const WirePass& pass;
        float seconds;
        float direction;
    };

    static Crossing crossingAt(std::shared_ptr<const WireWalk>& walk, const Avenue& avenue,
        const SceneTime time, const float cycle)
    {
        const float figureScale = std::min(avenue.height * k_figureHeightShare, 0.75f);
        const float extension = (avenue.halfWidth - avenue.walkHalfWidth) / figureScale;
        const float insetStrides = std::abs(avenue.layoutWidth - avenue.height) < .001f ? 2.0f
            : avenue.layoutWidth > avenue.height ? 3.0f : 1.0f;
        const WalkRange range = {
            avenue.walkHalfWidth / figureScale,
            std::max(0.0f, extension - insetStrides * k_strideLength)
        };
        const double now = static_cast<double>(time.cyclesPassed) + cycle;
        const auto startWalk = [&](WalkRange rangeAtTurn, std::optional<WalkStart> start) {
            const auto plan = std::make_shared<const WalkBlock>(rangeAtTurn, sunPosition(avenue).x, start);
            return std::make_shared<const WireWalk>(plan, rangeAtTurn);
        };
        if (!walk || (walk->plan->start && now < walk->plan->start->cycle))
        {
            walk = startWalk(range, std::nullopt);
        }
        else if (walk->nextStart && now >= walk->nextStart->cycle)
        {
            walk = startWalk(walk->range, walk->nextStart);
        }
        const double startCycle = walk->plan->start ? walk->plan->start->cycle : 0;
        const double elapsedCycles = now - startCycle;
        const std::int64_t blockCycles = walk->plan->cyclesPerBlock;
        const auto blockNumber = static_cast<std::int64_t>(std::floor(elapsedCycles / blockCycles));
        const auto block = static_cast<std::uint32_t>(blockNumber);
        const double cycleInBlock = elapsedCycles - static_cast<double>(blockNumber) * blockCycles;
        if (walk->plan->block != block)
        {
            const auto plan = std::make_shared<const WalkBlock>(walk->plan->range, sunPosition(avenue).x,
                walk->plan->start, block, blockCycles);
            walk = std::make_shared<const WireWalk>(plan, walk->range);
        }
        const auto& plan = *walk->plan;
        const auto& passes = plan.passes;
        const double elapsed = cycleInBlock / blockCycles * passes.back().endTime;
        const auto pass = std::ranges::upper_bound(passes, elapsed, {}, &WirePass::endTime);
        const float seconds = static_cast<float>(elapsed - (pass == passes.begin() ? 0 : std::prev(pass)->endTime));
        const auto passNumber = static_cast<std::uint32_t>(block * passes.size() + std::distance(passes.begin(), pass))
            + (plan.start ? plan.start->passNumber : 0);
        const float direction = (passNumber & 1u) == 0 ? 1.0f : -1.0f;
        if (std::abs(walk->range.halfWidth - range.halfWidth) > .001f ||
            std::abs(walk->range.extension - range.extension) > .001f)
        {
            const double turnEndCycle = startCycle + (blockNumber + pass->endTime / passes.back().endTime) * blockCycles;
            walk = resizeWalk(*walk, range, *pass, seconds, direction, passNumber, turnEndCycle);
        }
        constexpr float k_wireCenterHeightFraction{ .456f };
        const FloatPoint leftAnchor = avenue.anchorAt(-1, k_wireCenterHeightFraction);
        const FloatPoint rightAnchor = avenue.anchorAt(1, k_wireCenterHeightFraction);
        const FloatPoint origin = { walk->shift * figureScale, avenue.height * k_wireCenterHeightFraction };
        const WirePass& current = walk->shortenedPass ? *walk->shortenedPass : *pass;
        return { leftAnchor, rightAnchor, origin, figureScale, current, seconds, direction };
    }

    WalkerCameraPose walkerCameraPoseAt(std::shared_ptr<const WireWalk>& walk, const Avenue& avenue,
        const SceneTime time, const float cycle)
    {
        bool inTurnStepTurn{};
        return walkerCameraPoseAt(walk, avenue, time, cycle, inTurnStepTurn);
    }

    WalkerCameraPose walkerCameraPoseAt(std::shared_ptr<const WireWalk>& walk, const Avenue& avenue,
        const SceneTime time, const float cycle, bool& inTurnStepTurn)
    {
        const Crossing crossing = crossingAt(walk, avenue, time, cycle);
        if (crossing.seconds < crossing.pass.walkSeconds)
        {
            const float x = crossing.pass.forwardXAt(crossing.seconds, inTurnStepTurn);
            return { crossing.origin.x + crossing.direction * crossing.scale * x, crossing.direction };
        }
        inTurnStepTurn = false;
        const WalkerPose pose = crossing.pass.poseAt(crossing.seconds);
        return {
            crossing.origin.x + crossing.direction * crossing.scale * pose.bodyX,
            crossing.direction * std::cos(pose.headYaw),
        };
    }

    float walkerXAt(std::shared_ptr<const WireWalk>& walk, const Avenue& avenue, const SceneTime time, const float cycle)
    {
        const Crossing crossing = crossingAt(walk, avenue, time, cycle);
        return crossing.origin.x + crossing.direction * crossing.scale * crossing.pass.poseAt(crossing.seconds).bodyX;
    }

    float walkerCameraTargetXAt(std::shared_ptr<const WireWalk>& walk, const Avenue& avenue, const SceneTime time,
        const float cycle, const float leadDistance)
    {
        const auto [bodyX, facingX] = walkerCameraPoseAt(walk, avenue, time, cycle);
        return bodyX + facingX * leadDistance;
    }

    static WireSpan wireForCrossing(const Crossing& crossing, const float cycle)
    {
        const float thickness = 1.35f / crossing.scale;
        const FloatPoint left = (crossing.leftAnchor - crossing.origin) * (1 / crossing.scale);
        const FloatPoint right = (crossing.rightAnchor - crossing.origin) * (1 / crossing.scale);
        // The crossing origin sets the loaded height at midspan, independently of the roofs.
        const float sag = -std::midpoint(left.y, right.y);
        return {
            left,
            right,
            sag,
            thickness,
            thickness * windTremor(cycle, 147),
            thickness * windTremor(cycle - 0.008f, 169)
        };
    }

    std::pair<float, float> walkerVerticalSpanOnCanvas(std::shared_ptr<const WireWalk>& walk, const Avenue& avenue,
        const SceneTime time, const float cycle)
    {
        const Crossing crossing = crossingAt(walk, avenue, time, cycle);
        const WalkerPose pose = crossing.pass.poseAt(crossing.seconds);
        const WireSpan wire = wireForCrossing(crossing, cycle);
        const auto topOfWire = [&](const float x) {
            return loadedWireHeight(wire, pose, crossing.direction, crossing.direction * x) - .5f * wire.thickness;
        };
        const Matrix3x2 figure = avenue.frame.toCanvas * Matrix3x2::Translation(crossing.origin) *
            Matrix3x2::Scale(crossing.direction * crossing.scale, crossing.scale);
        const float hipAcross = hipOffset(pose);
        const FloatPoint body = walkerBodyOrigin(pose, hipAcross, topOfWire);
        const float crown = figure.transform(body + FloatPoint{ 0, -k_crownHeight }).y;
        const auto sole = [&](const WalkerFoot& foot) {
            return figure.transform({ foot.ballX, topOfWire(foot.ballX) - .55f * foot.lift }).y;
        };
        return { crown, std::max(sole(pose.farFoot), sole(pose.nearFoot)) };
    }

    void drawWireWalk(std::shared_ptr<const WireWalk>& walk, const Avenue& avenue,
        const SceneTime time, const float cycle, const FloatPoint skyOffset)
    {
        const Crossing crossing = crossingAt(walk, avenue, time, cycle);
        const SceneFrame figure = avenue.frame.within(Matrix3x2::Translation(crossing.origin)
            * Matrix3x2::Scale(crossing.scale));
        const WireSpan wire = wireForCrossing(crossing, cycle);
        const WalkerPose pose = crossing.pass.poseAt(crossing.seconds);
        const FloatPoint source = sunPosition(avenue) + skyOffset;
        const float x = crossing.direction * pose.bodyX;
        const float y = loadedWireHeight(wire, pose, crossing.direction, x);
        const FloatPoint onWire = crossing.origin + FloatPoint{ x, y } * crossing.scale;
        // The midday sun crosses the upper body. In the other skies the disk lies below the wire.
        const float crown = onWire.y - k_crownHeight * crossing.scale;
        const FloatPoint nearest{ onWire.x, std::clamp(source.y, crown, onWire.y) };
        const float strength = smoothStep(k_backlightRadius, .72f * k_sunRadius, (source - nearest).length());
        const bool moonlit = isMoonlit(avenue.theme);
        const CityColors colors = { avenue.theme };
        const bool isMoonlitAvenue = avenue.theme == HighWireTheme::MoonlitAvenue;
        const bool night = usesBlueMoonlight(avenue.theme);
        const bool twilight = avenue.theme == HighWireTheme::Twilight;
        const Color moonRim = twilight ? 0xFFFFE6C6 : colors({ 0xFFB5E2FF, 0xFFF9F9F9, 0xFFC7FF81 });
        const float moonExposure = isMoonlitAvenue ? std::lerp(-.48f, -.78f, strength * strength)
            : night || twilight ? std::lerp(-.30f, -.50f, strength * strength) : -.30f * strength;
        const auto& palette = cityPalette(avenue.theme);
        const bool warmSun = avenue.theme == HighWireTheme::Dawn || avenue.theme == HighWireTheme::Sunset;
        const Color sunRim = warmSun ? Color::between(palette.sunGlow, palette.sunDisk, .65f) : palette.sunDisk;
        const float sunExposure = std::lerp(.665f, .30f, strength * strength);
        const Color rim = isMoonlitAvenue
            ? palette.sunDisk.withOpacity(std::lerp(.32f, .13f, strength))
            : (moonlit ? moonRim : sunRim).withOpacity(std::lerp(.65f, .78f, strength));
        // Keep some daylight on the figure even as she crosses the sun.
        const Backlight backlight{
            avenue.frame.toCanvas.transform(source),
            k_backlightRadius / crossing.scale,
            rim,
            colors(k_walkerShadow).withOpacity(.34f * smoothStep(.65f, .10f, strength)),
            moonlit ? moonExposure : sunExposure,
            moonlit,
            colors
        };
        drawWalker(figure, wire, crossing.pass, pose, crossing.seconds, 4 * k_2Pi * cycle,
            crossing.direction, avenue.theme, backlight);
    }
}
