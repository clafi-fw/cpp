module ClaFi.PathArt.JellyfishScene;

import ClaFi.PathArt.BlowingDustEffect;
import ClaFi.PathArt.Scene;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.PathArt.SceneLayer;
import ClaFi.PathArt.Types;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    using namespace ::ClaFi::Graphics;

    namespace
    {
        struct JellyPalette
        {
            Color crown;
            Color rim;
            Color filament;
        };

        constexpr JellyPalette k_rose{ 0xDAFFD1DF, 0xD9D88BB5, 0xBDFFAACA };
        constexpr JellyPalette k_blue{ 0xCBD2FFEF, 0xC352A9C6, 0xB184DAE8 };
        constexpr JellyPalette k_littleBlue{ 0xE2DBFFFF, 0xE13698B6, 0xD173E7F1 };
        constexpr float k_turn{ 2 * std::numbers::pi_v<float> };
        constexpr SceneTheme k_waterTheme{
            .skyTop = 0xFF245564, .skyBottom = 0xFF183F52, .airHaze = 0.67f
        };
        constexpr float k_shoalParallax{ 0.27f };
        constexpr float k_siblingParallax{ 0.45f };
        constexpr float k_motherRestParallax{ 0.51f };
        constexpr float k_familyParallax{ 0.72f };
        constexpr float k_youngestScale{ 0.54f };

        struct PlantBed
        {
            float parallax;
            float floorShare;
            float relief;
            float clumpSpacing;
            float bladeHeight;
            float seed;
            Color blades;
            Color rock;
        };

        constexpr PlantBed k_farBed{ 0.16f, 0.80f, 13, 30, 71, 2.4f, 0xFF174E51, 0xFF103A48 };
        constexpr PlantBed k_fanBed{ 0.43f, 0.91f, 18, 54, 59, 5.1f, 0xFF246261, 0xFF123948 };
        constexpr PlantBed k_nearBed{ 0.94f, 1.00f, 17, 77, 106, 8.3f, 0xFF164747, 0xFF102C37 };

        struct SwimPose
        {
            FloatPoint position;
            float tilt;
        };

        // Each pose is four seconds from the next, including the last pose back to the first.
        [[nodiscard]] SwimPose swimPoseAt(const std::span<const SwimPose> route, const float seconds)
        {
            const float progress = std::fmod(std::max(seconds, 0.0f) / 4, static_cast<float>(route.size()));
            const std::size_t index = static_cast<std::size_t>(progress);
            const float t = progress - static_cast<float>(index);
            const SwimPose& before = route[(index + route.size() - 1) % route.size()];
            const SwimPose& from = route[index];
            const SwimPose& to = route[(index + 1) % route.size()];
            const SwimPose& after = route[(index + 2) % route.size()];
            const float blend = t * t * (3 - 2 * t);
            const float outgoing = 0.5f * t * (1 - t) * (1 - t);
            const float incoming = -0.5f * t * t * (1 - t);
            const float turn = std::remainder(to.tilt - from.tilt, k_turn);
            const float previousTurn = std::remainder(from.tilt - before.tilt, k_turn);
            const float nextTurn = std::remainder(after.tilt - to.tilt, k_turn);
            return {
                from.position * (1 - blend) + to.position * blend
                    + (to.position - before.position) * outgoing + (after.position - from.position) * incoming,
                from.tilt + turn * blend + (previousTurn + turn) * outgoing + (turn + nextTurn) * incoming
            };
        }

        [[nodiscard]] SwimPose motherAt(const FloatPoint home, const FloatPoint shellOpening, const float seconds)
        {
            const FloatPoint besideSon = shellOpening + FloatPoint{ -199, -92 };
            const FloatPoint crossing = besideSon - home;
            const std::array<SwimPose, 20> route = { {
                { home, -0.55f }, { home, -0.55f }, { home, -0.55f }, { home, -0.55f },
                { home + FloatPoint{ -15, -5 }, -0.73f }, { home + FloatPoint{ -30, -10 }, -0.89f },
                { home + FloatPoint{ -39, -7 }, -0.86f }, { home + FloatPoint{ -38, -1 }, -0.54f },
                { home + FloatPoint{ -30, 4 }, 1.94f }, { home + FloatPoint{ -26, 7 }, 2.01f },
                { home + crossing * 0.47f, 2.05f }, { besideSon, 1.90f },
                { besideSon, 1.90f }, { besideSon + FloatPoint{ -11, -5 }, -0.66f },
                { home + crossing * 0.61f, -0.98f }, { home + crossing * 0.21f, -0.89f },
                { home, -0.55f }, { home, -0.55f }, { home, -0.55f }, { home, -0.55f }
            } };
            return swimPoseAt(route, seconds);
        }

        [[nodiscard]] SwimPose youngestAt(const FloatPoint home, const FloatPoint shellOpening, const float seconds)
        {
            const FloatPoint nest = home + FloatPoint{ 170, 68 };
            const FloatPoint crossing = shellOpening - nest;
            const auto lookingInside = [&](const FloatPoint offset) -> SwimPose {
                return { shellOpening + offset, std::atan2(-offset.x, offset.y) };
            };
            const std::array<SwimPose, 28> route = { {
                { nest, -0.48f }, { nest, -0.48f }, { nest, -0.48f }, { nest, 1.22f },
                { nest + crossing * 0.24f, 2.04f }, { nest + crossing * 0.66f, 2.14f },
                lookingInside({ -65, -39 }), lookingInside({ -53, -37 }),
                lookingInside({ -32, -46 }), lookingInside({ -16, -70 }),
                lookingInside({ 13, -94 }), lookingInside({ 45, -89 }),
                lookingInside({ 61, -63 }), lookingInside({ 40, -57 }),
                lookingInside({ 5, -68 }), lookingInside({ -29, -54 }),
                lookingInside({ -43, -36 }), lookingInside({ -34, -38 }),
                lookingInside({ -39, -38 }), { shellOpening + FloatPoint{ -34, -44 }, -2.68f },
                { shellOpening + FloatPoint{ -42, -42 }, -1.02f }, { shellOpening + FloatPoint{ -54, -44 }, -0.90f },
                { nest + crossing * 0.61f, -0.98f }, { nest + crossing * 0.21f, -0.86f },
                { nest, -0.48f }, { nest, -0.48f }, { nest, -0.48f }, { nest, -0.48f }
            } };
            return swimPoseAt(route, seconds);
        }

        [[nodiscard]] float signalLight(const float seconds, const float firstFlash)
        {
            return std::max(bump(seconds, firstFlash, 0.56f),
                0.85f * bump(seconds, firstFlash + 2.16f, 0.72f));
        }

        void drawJelly(const SceneFrame& frame, const float phase, const JellyPalette& colors,
            const float light)
        {
            const float contraction = 0.5f + 0.5f * std::sin(phase + 0.65f * std::sin(phase));
            const float bellWidth = 1.12f - 0.29f * contraction;
            const SceneFrame body = frame.within(Matrix3x2::Translation(0, -12 * contraction));
            const SceneFrame bell = body.within(Matrix3x2::Scale(bellWidth, 0.91f + 0.23f * contraction));
            if (light > 0.005f)
            {
                fillOval(bell, { -2, -24 }, 116, 103, RadialGradient{
                    .center = {}, .radiusX = 116, .radiusY = 103,
                    .stops = { { 0, colors.crown.withOpacity(0.76f * light) },
                        { 0.42f, colors.filament.withOpacity(0.37f * light) },
                        { 0.74f, colors.filament.withOpacity(0.10f * light) },
                        { 1, colors.filament.withOpacity(0) } }
                });
            }
            for (int i = -4; i <= 4; ++i)
            {
                const float root = 10.0f * i;
                const float length = 100 - 8.0f * std::abs(i) + 12 * std::cos(1.8f * i);
                const float wave = phase - 0.38f * i;
                const float midX = root + 7 * std::sin(wave - 1.0f);
                const float tipX = root + 17 * std::sin(wave - 2.5f);
                const float tipY = length + 8 * std::sin(phase - 0.7f);
                PixelPath strand;
                strand.moveTo(root * bellWidth, -2);
                strand.cubicTo({ root * bellWidth, length * 0.24f }, { midX, length * 0.38f },
                    { midX, length * 0.55f });
                strand.cubicTo({ midX, length * 0.74f }, { tipX - 4, tipY - 13 }, { tipX, tipY });
                strokeShape(body, strand, SolidColor{ colors.filament }, 1.3f);
            }
            for (int i = -1; i <= 1; ++i)
            {
                const float x = i * 15.0f;
                const float curl = 6 * std::sin(phase - i * 1.4f);
                PixelPath arm;
                arm.moveTo(x - 5, -10);
                arm.cubicTo({ x - 15, 10 }, { x + 7, 18 }, { x - 3 + curl, 29 });
                arm.cubicTo({ x - 18 + curl, 42 }, { x + 6, 53 }, { x - 3, 68 + i * 5.0f });
                arm.cubicTo({ x + 15, 52 }, { x - 2 + curl, 46 }, { x + 9 + curl, 35 });
                arm.cubicTo({ x + 20 + curl, 22 }, { x + 2, 11 }, { x + 6, -10 });
                arm.close();
                fillShape(bell, arm, LinearGradient::Simple({ x, -9 }, { x, 68 },
                    colors.rim, colors.filament.withOpacity(0.20f)));
            }

            PixelPath canopy;
            canopy.moveTo(-55, 0);
            canopy.cubicTo({ -59, -21 }, { -39, -57 }, { -6, -59 });
            canopy.cubicTo({ 31, -64 }, { 56, -30 }, { 55, 0 });
            canopy.cubicTo({ 42, 10 }, { 30, 2 }, { 19, 7 });
            canopy.cubicTo({ 5, 13 }, { -4, 5 }, { -17, 7 });
            canopy.cubicTo({ -32, 10 }, { -42, 8 }, { -55, 0 });
            canopy.close();
            const Color shadow = Color::between(colors.rim, colors.crown, 0.32f);
            const Color rim = Color::between(shadow, colors.crown.fullyOpaque(), light);
            fillShape(bell, canopy, LinearGradient{ { -8, -59 }, { 10, 10 }, {
                { 0, colors.crown }, { 0.47f, rim }, { 0.8f, colors.filament },
                { 1, colors.crown }
            } });
            PixelPath ribs;
            for (int i = -2; i <= 2; ++i)
            {
                const float x = i * 19.0f;
                ribs.moveTo(-5 + x * 0.12f, -56);
                ribs.cubicTo({ x * 0.76f, -47 }, { x * 1.13f, -25 }, { x, 2 });
            }
            strokeShape(bell, ribs, SolidColor{ colors.crown.withOpacity(0.45f + 0.55f * light) },
                1.25f + light);
            PixelPath highlight;
            highlight.moveTo(-43, -28);
            highlight.cubicTo({ -39, -40 }, { -29, -50 }, { -17, -52 });
            strokeShape(bell, highlight, SolidColor{ colors.crown.withOpacity(0.72f) }, 2.8f);
            for (int i = 0; i < 4; ++i)
            {
                const float angle = 0.25f * std::numbers::pi_v<float>
                    + i * 0.5f * std::numbers::pi_v<float>;
                const FloatPoint organ = { -3 + 7 * std::cos(angle), -29 + 4 * std::sin(angle) };
                fillOval(bell, organ, 5.5f, 2.7f, SolidColor{ colors.crown.withOpacity(0.44f) },
                    0.65f * std::sin(2 * angle));
            }
            PixelPath lip;
            lip.moveTo(-54, -2);
            lip.cubicTo({ -28, -11 }, { 27, -10 }, { 54, -2 });
            strokeShape(bell, lip, SolidColor{ colors.crown }, 2.3f);
            for (int i = 0; i < 27; ++i)
            {
                const float x = (pseudoRandom(i, 3.4f) - 0.5f) * 83;
                const float y = -13 + 0.003f * x * x - 9 * pseudoRandom(i, 5.1f);
                fillDisc(bell, { x, y }, 0.75f + 0.85f * pseudoRandom(i, 1.2f),
                    SolidColor{ colors.crown });
            }
        }

        [[nodiscard]] float reefFloor(const PlantBed& bed, const float x, const float height)
        {
            return height * bed.floorShare + bed.relief
                * (std::sin(x * 0.009f + bed.seed) + 0.42f * std::cos(x * 0.022f - bed.seed));
        }

        [[nodiscard]] float lightAtShell(const SwimPose& jelly, const float scale, const float flash,
            const FloatPoint opening)
        {
            const FloatPoint bell = jelly.position + FloatPoint{ std::sin(jelly.tilt), -std::cos(jelly.tilt) } * (34 * scale);
            const float distance = std::hypot(bell.x - opening.x, bell.y - opening.y);
            return smoothStep(40 + 210 * scale, 22, distance) * std::lerp(0.42f, 1.0f, flash);
        }

        void drawWhelk(const SceneFrame& shell, const float roseLight, const float blueLight, const float inspection)
        {
            const LinearGradient glaze{ { 30, -52 }, { -33, -8 }, {
                { 0, 0xFFCCB9A8 }, { 0.28f, 0xFFB59D9C }, { 0.57f, 0xFF96888F },
                { 0.80f, 0xFF746F7B }, { 1, 0xFF54616B }
            } };
            const auto drawWhorl = [&](const FloatPoint shoulder, const float scale) {
                const SceneFrame coil = shell.within(Matrix3x2::Translation(shoulder) * Matrix3x2::Scale(scale));
                PixelPath whorl;
                whorl.moveTo(-26, -8);
                whorl.cubicTo({ -27, -18 }, { -17, -25 }, { -11, -23 });
                whorl.quadTo({ -4, -26 }, { 2, -20 });
                whorl.quadTo({ 13, -23 }, { 17, -14 });
                whorl.quadTo({ 28, -15 }, { 28, -4 });
                whorl.cubicTo({ 28, 8 }, { 12, 16 }, { -7, 13 });
                whorl.cubicTo({ -24, 11 }, { -32, 3 }, { -26, -8 });
                whorl.close();
                fillShape(coil, whorl, LinearGradient{ { 17, -16 }, { -18, 8 }, {
                    { 0, 0xFFD0BCA9 }, { 0.34f, 0xFFBAA29B }, { 0.68f, 0xFF978D93 }, { 1, 0xFF616A76 }
                } });
                PixelPath suture;
                suture.moveTo(-25, -12);
                suture.cubicTo({ -17, -2 }, { 9, 0 }, { 24, -10 });
                strokeShape(coil, suture, SolidColor{ 0x763C5260 }, 3.6f);
                PixelPath ridge;
                ridge.moveTo(-23, -12);
                ridge.cubicTo({ -12, -3 }, { 9, -3 }, { 20, -9 });
                strokeShape(coil, ridge, LinearGradient::Simple({ -23, -10 }, { 22, -9 },
                    0x0075878A, 0x91BCB6A8), 1.3f);
            };
            drawWhorl({ -9, -107 }, 0.19f);
            drawWhorl({ -8, -99 }, 0.38f);
            drawWhorl({ -7, -86 }, 0.61f);
            drawWhorl({ -5, -68 }, 0.92f);

            PixelPath body;
            body.moveTo(-35, -52);
            body.quadTo({ -43, -65 }, { -31, -71 });
            body.quadTo({ -21, -79 }, { -14, -67 });
            body.quadTo({ -1, -78 }, { 7, -65 });
            body.quadTo({ 22, -72 }, { 27, -57 });
            body.quadTo({ 43, -57 }, { 44, -40 });
            body.cubicTo({ 46, -15 }, { 17, 0 }, { 12, 15 });
            body.quadTo({ 8, 26 }, { 20, 33 });
            body.quadTo({ 14, 38 }, { 5, 33 });
            body.cubicTo({ -8, 28 }, { -5, 13 }, { -18, 8 });
            body.cubicTo({ -43, 0 }, { -54, -30 }, { -35, -52 });
            body.close();
            fillShape(shell, body, glaze);
            for (int i = 0; i < 3; ++i)
            {
                const float x = -30 + i * 19.0f;
                const float y = -65 + i * 1.8f;
                PixelPath fold;
                fold.moveTo(x - 6, y + 9);
                fold.quadTo({ x - 5, y - 10 }, { x + 3, y - 3 });
                fold.cubicTo({ x + 11, y + 6 }, { x - 1, -34 }, { x + 8, -16 });
                fold.cubicTo({ x - 6, -33 }, { x + 2, y + 11 }, { x - 6, y + 9 });
                fold.close();
                fillShape(shell, fold, LinearGradient::Simple({ x - 7, y }, { x + 8, y + 7 },
                    0x66768489, 0x839D9692));
            }
            PixelPath bands;
            bands.moveTo(-38, -57);
            bands.cubicTo({ -31, -42 }, { -2, -40 }, { 23, -55 });
            bands.moveTo(-43, -37);
            bands.cubicTo({ -37, -23 }, { -24, -18 }, { -8, -20 });
            bands.moveTo(-38, -20);
            bands.quadTo({ -24, -9 }, { -10, -10 });
            strokeShape(shell, bands, SolidColor{ 0x79526069 }, 2.1f, StrokeCap::Round);
            PixelPath thread;
            thread.moveTo(-37, -60);
            thread.cubicTo({ -30, -45 }, { -2, -43 }, { 22, -57 });
            strokeShape(shell, thread, LinearGradient::Simple({ -36, -57 }, { 18, -55 },
                0x005B7077, 0x86B6B0A1), 1.4f, StrokeCap::Round);
            PixelPath mouth;
            mouth.moveTo(26, -56);
            mouth.cubicTo({ 44, -55 }, { 46, -38 }, { 36, -22 });
            mouth.cubicTo({ 24, -4 }, { 4, 9 }, { 12, 26 });
            mouth.cubicTo({ -2, 15 }, { -11, 2 }, { -9, -15 });
            mouth.cubicTo({ -7, -33 }, { 21, -35 }, { 26, -56 });
            mouth.close();
            const float light = roseLight + blueLight;
            const float strength = std::min(light, 1.0f);
            fillShape(shell, mouth, LinearGradient{ { -8, -28 }, { 38, -10 }, {
                { 0, Color::between(0xFF3D3549, 0xFF806F84, strength) },
                { 0.39f, Color::between(0xFF59465B, 0xFFAA91A0, strength) },
                { 0.68f, Color::between(0xFF886870, 0xFFCCB4B1, strength) },
                { 1, Color::between(0xFFA88E87, 0xFFE1D1BF, strength) }
            } });
            const Color reflection = Color::between(k_rose.filament, k_littleBlue.filament,
                blueLight * blueLight / std::max(roseLight * roseLight + blueLight * blueLight, 0.000001f));
            if (strength > 0.005f)
            {
                fillShape(shell, mouth, RadialGradient{
                    .center = { 29 - 12 * inspection, -31 + 8 * inspection },
                    .radiusX = 32 + 4 * inspection, .radiusY = 41,
                    .stops = { { 0, reflection.withOpacity((0.40f + 0.24f * inspection) * strength) },
                        { 0.48f, reflection.withOpacity((0.21f + 0.12f * inspection) * strength) },
                        { 1, reflection.withOpacity(0) } }
                });
                PixelPath sheen;
                sheen.moveTo(30, -52);
                sheen.cubicTo({ 41, -48 }, { 42, -35 }, { 33, -23 });
                sheen.quadTo({ 26, -13 }, { 21, -10 });
                sheen.cubicTo({ 33, -25 }, { 43, -42 }, { 30, -52 });
                sheen.close();
                fillShape(shell, sheen, LinearGradient{ { 32, -52 }, { 26, -15 }, {
                    { 0, reflection.withOpacity(0) }, { 0.40f, reflection.withOpacity(0.48f * strength) },
                    { 1, reflection.withOpacity(0) }
                } });
            }
            PixelPath lip;
            lip.moveTo(26, -55);
            lip.cubicTo({ 22, -35 }, { -7, -33 }, { -9, -15 });
            lip.quadTo({ -15, 8 }, { 12, 26 });
            strokeShape(shell, lip, LinearGradient{ { 23, -49 }, { 0, 16 }, {
                { 0, Color::between(0xFFC4ACA4, reflection.fullyOpaque(), 0.72f * strength) },
                { 0.53f, Color::between(0xFF9C8991, reflection.fullyOpaque(), 0.32f * strength) },
                { 1, 0xFF665F70 }
            } }, 1.9f, StrokeCap::Round);
        }

        void drawSwimmer(const SceneFrame& plane, const SwimPose& pose, const float scale,
            const float beat, const JellyPalette& colors, const float light)
        {
            const SceneFrame jelly = plane.within(Matrix3x2::Translation(pose.position)
                * Matrix3x2::Rotation(pose.tilt) * Matrix3x2::Scale(scale));
            drawJelly(jelly, beat, colors, light);
        }

        [[nodiscard]] JellyPalette hazedPalette(const JellyPalette& colors, const float parallax)
        {
            return { k_waterTheme.hazed(colors.crown, parallax), k_waterTheme.hazed(colors.rim, parallax),
                k_waterTheme.hazed(colors.filament, parallax) };
        }

        [[nodiscard]] FloatPoint restingDrift(const float phase, const float offset, const FloatPoint reach)
        {
            return {
                reach.x * (0.78f * std::sin(2 * phase + offset) + 0.22f * std::sin(3 * phase - offset)),
                reach.y * (0.75f * std::cos(3 * phase + offset) + 0.25f * std::sin(phase - 2 * offset))
            };
        }

        void drawSiblings(const SceneFrame& plane, const FloatPoint home, const SwimPose& mother,
            const SwimPose& youngest, const float seconds, const float phase)
        {
            struct Sibling
            {
                FloatPoint restingOffset;
                FloatPoint warningOffset;
                FloatPoint greetingOffset;
                float warningTilt;
                float scale;
                JellyPalette colors;
            };
            constexpr std::array<Sibling, 3> k_siblings{ {
                { { 64, -103 }, { 20, -106 }, { 109, -78 }, -2.96f, 0.50f, k_blue },
                { { -139, 90 }, { -102, 47 }, { -43, 102 }, 1.10f, 0.58f, k_blue },
                { { -137, -50 }, { -101, -66 }, { -96, -52 }, 2.14f, 0.52f, k_rose }
            } };
            for (int i = 0; i < static_cast<int>(k_siblings.size()); ++i)
            {
                const Sibling& sibling = k_siblings[i];
                const float delay = i * 1.05f;
                const float drift = phase + i * 2.1f;
                const FloatPoint roaming = restingDrift(phase, i * 2.1f, { 48, 34 });
                const FloatPoint rest = home + sibling.restingOffset + roaming;
                const FloatPoint toBrother = youngest.position - rest;
                const float glance = smoothStep(14 + delay, 18 + delay, seconds)
                    * smoothStep(23 + delay, 20 + delay, seconds);
                const float watchingTilt = std::lerp(-0.25f + 0.25f * std::cos(drift),
                    std::atan2(toBrother.x, -toBrother.y), glance);
                const float warn = smoothStep(19 + delay, 23 + delay, seconds) * smoothStep(33, 28, seconds);
                const float greet = smoothStep(55 + delay, 60 + delay, seconds) * smoothStep(68, 64, seconds);
                FloatPoint position = rest + (mother.position + sibling.warningOffset + roaming * 0.20f - rest) * warn;
                position += (mother.position + sibling.greetingOffset + roaming * 0.20f - position) * greet;
                const float warning = signalLight(seconds, 23.5f + delay);
                const float greeting = signalLight(seconds, 60.0f + delay);
                const float tilt = std::lerp(watchingTilt, sibling.warningTilt, warn) + 0.48f * greet;
                drawSwimmer(plane, { position, tilt }, sibling.scale, phase * (22 + 3 * i) + i * 1.8f,
                    hazedPalette(sibling.colors, k_siblingParallax), std::max(warning, 0.93f * greeting));
            }
        }

        struct FamilyPose
        {
            FloatPoint home;
            SwimPose mother;
            SwimPose youngest;
            float motherLight;
            float youngestLight;
            float inspection;
        };

        [[nodiscard]] FamilyPose familyAt(const FloatPoint center,
            const FloatPoint shellOpening, const float phase, const float seconds, const float familySeconds)
        {
            const FloatPoint home = center + FloatPoint{ 13 * std::sin(phase * 2), 9 * std::cos(phase * 3) };
            SwimPose mother = motherAt(home + restingDrift(phase, 1.3f, { 37, 26 }), shellOpening, familySeconds);
            SwimPose youngest = youngestAt(home + restingDrift(phase, 4.8f, { 46, 31 }), shellOpening, seconds);
            const FloatPoint crossing = shellOpening - home;
            const float heading = std::atan2(crossing.x, -crossing.y) - 2.10f;
            const float returning = smoothStep(51, 54, familySeconds) * smoothStep(64, 60, familySeconds);
            mother.tilt += heading * (returning + smoothStep(28, 32, familySeconds) * smoothStep(44, 40, familySeconds));
            youngest.tilt += heading * (returning + smoothStep(11, 16, seconds) * smoothStep(24, 21, seconds));
            mother.position.y += 4 * std::sin(phase * 4 + 0.6f);
            youngest.position.y += 5 * std::sin(phase * 5 - 1.0f);
            const float call = signalLight(familySeconds, 32.5f);
            const float motherSpeaks = signalLight(familySeconds, 45.0f);
            const float sonAnswers = signalLight(familySeconds, 46.2f);
            const float inspection = std::max({
                bump(seconds, 29.3f, 0.72f),
                0.74f * bump(seconds, 39.8f, 0.85f),
                0.88f * bump(seconds, 47.2f, 0.62f),
                0.68f * bump(seconds, 59.6f, 0.90f),
                0.82f * bump(seconds, 70.8f, 0.70f)
            });
            return { home, mother, youngest, std::max(call, motherSpeaks), std::max(inspection, sonAnswers), inspection };
        }

        void drawSeaFan(const SceneFrame& frame, const float length, const float bend,
            const int forks, const Color color)
        {
            PixelPath stem;
            stem.moveTo(0, 0);
            stem.quadTo({ 0, -length * 0.48f }, { bend, -length });
            strokeShape(frame, stem, SolidColor{ color }, 0.07f * length);
            if (forks > 0)
            {
                const SceneFrame tip = frame.within(Matrix3x2::Translation(bend, -length));
                drawSeaFan(tip.within(Matrix3x2::Rotation(-0.39f)), length * 0.72f,
                    -length * 0.12f, forks - 1, color);
                drawSeaFan(tip.within(Matrix3x2::Rotation(0.49f)), length * 0.66f,
                    length * 0.09f, forks - 1, color);
            }
        }

        void drawReefFish(const SceneFrame& fish, const float tail, const LinearGradient& scales,
            const SolidColor& silver, const SolidColor& eye)
        {
            PixelPath body;
            body.moveTo(12, 0);
            body.quadTo({ 5, -6 }, { -7, -1.2f });
            body.lineTo(-14, -4.4f + tail);
            body.lineTo(-11, tail);
            body.lineTo(-14, 4.4f + tail);
            body.lineTo(-7, 1.2f);
            body.quadTo({ 4, 6 }, { 12, 0 });
            body.close();
            fillShape(fish, body, scales);
            drawSegment(fish, { -5, 0.5f }, { 7, 0 }, silver, 0.8f);
            fillDisc(fish, { 8, -0.5f }, 0.85f, eye);
        }

        void drawPassingShoal(const SceneFrame& water, const float width, const float height,
            const float cycleTime)
        {
            const float crossing = (cycleTime - 0.065f) / 0.22f;
            if (crossing <= 0 || crossing >= 1)
                return;
            const float leadX = std::lerp(width + 48, -148.0f, crossing);
            const LinearGradient scales = LinearGradient::Simple({ 0, -3 }, { 0, 4 },
                k_waterTheme.hazed(0xFF307384, k_shoalParallax),
                k_waterTheme.hazed(0xFFB5E4D9, k_shoalParallax));
            const SolidColor silver{ k_waterTheme.hazed(0xFFC9EFE1, k_shoalParallax) };
            const SolidColor eye{ k_waterTheme.hazed(0xFF173949, k_shoalParallax) };
            for (int i = 0; i < 9; ++i)
            {
                const float beat = k_turn * 29 * cycleTime + i * 2.1f;
                const float x = leadX + 11.5f * i + 2.5f * std::sin(beat);
                const float depth = 0.20f + 0.10f * smoothStep(0, 1, x / width);
                const float y = height * depth + (pseudoRandom(i, 2.7f) - 0.5f) * 55;
                const float size = 0.7f + 0.5f * pseudoRandom(i, 4.1f);
                const float slope = 0.10f * height / width * 6 * crossing * (1 - crossing);
                const SceneFrame fish = water.within(Matrix3x2::Translation(x, y)
                    * Matrix3x2::Rotation(std::atan(slope)) * Matrix3x2::Scale(-size, size));
                const float tail = 2.6f * std::sin(beat);
                drawReefFish(fish, tail, scales, silver, eye);
            }
        }

        void drawWreck(const SceneFrame& wreck, const bool eyesOpen)
        {
            PixelPath hull;
            hull.moveTo(-109, -40);
            hull.quadTo({ -87, -30 }, { -53, -28 });
            hull.lineTo(-34, -26);
            hull.lineTo(-22, -15);
            hull.lineTo(-16, -24);
            hull.lineTo(-9, -16);
            hull.lineTo(1, -25);
            hull.quadTo({ 42, -24 }, { 85, -36 });
            hull.lineTo(99, -42);
            hull.quadTo({ 90, -15 }, { 60, 2 });
            hull.quadTo({ 7, 18 }, { -69, 3 });
            hull.quadTo({ -96, -8 }, { -109, -40 });
            hull.close();
            hull.moveTo(-97, -36);
            hull.lineTo(-98, -49);
            hull.lineTo(-63, -46);
            hull.lineTo(-58, -29);
            hull.close();
            PixelPath masts;
            masts.moveTo(-48, -26);
            masts.lineTo(-61, -73);
            masts.moveTo(19, -25);
            masts.lineTo(37, -119);
            masts.moveTo(82, -32);
            masts.lineTo(122, -62);
            PixelPath spars;
            spars.moveTo(-75, -55);
            spars.lineTo(-38, -66);
            spars.moveTo(1, -74);
            spars.lineTo(54, -90);
            spars.moveTo(21, -98);
            spars.lineTo(48, -103);
            PixelPath stays;
            stays.moveTo(-84, -38);
            stays.quadTo({ -66, -49 }, { -61, -72 });
            stays.quadTo({ -25, -54 }, { 36, -116 });
            stays.quadTo({ 45, -68 }, { 86, -34 });
            stays.moveTo(34, -104);
            stays.quadTo({ 7, -53 }, { -15, -24 });
            const LinearGradient timber{ { 0, -117 }, { 0, 7 }, {
                { 0, 0x081C394A }, { 0.62f, 0x0C1C394A }, { 1, 0x051C394A }
            } };
            // Both rows sit sixteen units above the curved lower edge of the hull.
            constexpr FloatPoint k_peekingPort{ -59, -11.1f };
            constexpr std::array<FloatPoint, 6> k_portholes{ {
                { -74, -15.3f }, k_peekingPort, { -44, -8.8f },
                { 35, -8.4f }, { 50, -11.3f }, { 65, -17.0f }
            } };
            PixelPath portholes;
            for (const FloatPoint center : k_portholes)
                addEllipse(portholes, center, 4.6f, 4.6f);
            constexpr std::array<FloatPoint, 5> k_hazeOffsets{ { {}, { -1.5f, -0.5f },
                { 1.5f, 0.5f }, { -0.5f, 1.5f }, { 0.5f, -1.5f } } };
            for (const FloatPoint offset : k_hazeOffsets)
            {
                const SceneFrame mist = wreck.within(Matrix3x2::Translation(offset));
                fillShape(mist, hull, timber);
                fillShape(mist, portholes, SolidColor{ 0x06163140 });
                strokeShape(mist, masts, timber, 4.1f);
                strokeShape(mist, spars, timber, 2.6f);
                strokeShape(mist, stays, SolidColor{ 0x071C394A }, 1.2f);
            }
            if (eyesOpen)
            {
                for (const float x : { -1.1f, 1.1f })
                {
                    const FloatPoint eye = k_peekingPort + FloatPoint{ x, -0.35f };
                    drawGlow(wreck, eye, 1.0f, 0x2B72A19F);
                    fillDisc(wreck, eye, 0.38f, SolidColor{ 0x6681A5A1 });
                }
            }
        }

        void drawCirclingFish(const SceneFrame& water, const float orbit, const float phase, const SolidColor& silhouette)
        {
            const float facing = std::cos(orbit);
            const float towardViewer = std::sin(orbit);
            const float x = 84 * towardViewer;
            const float y = 25 * std::sin(2 * orbit);
            const float pitch = 0.53f * facing * std::cos(2 * orbit);
            const float size = 1.26f + 0.14f * facing;
            const float beat = std::sin(phase * 49);
            const SceneFrame fish = water.within(Matrix3x2::Translation(18 + x, -80 + y)
                * Matrix3x2::Rotation(pitch) * Matrix3x2::Scale(size));
            PixelPath tail;
            tail.moveTo(-8 * facing, -1.5f);
            tail.quadTo({ -13 * facing, -1 }, { -17 * facing + 1.6f * beat, -6 });
            tail.quadTo({ -20 * facing + 1.6f * beat, 0 }, { -17 * facing + 1.6f * beat, 6 });
            tail.quadTo({ -12 * facing, 2 }, { -8 * facing, 1.5f });
            tail.close();
            fillShape(fish, tail, silhouette);
            PixelPath dorsal;
            dorsal.moveTo(6 * facing, -5.5f);
            dorsal.quadTo({ 2 * facing, -10.6f }, { -7 * facing, -9.5f });
            dorsal.lineTo(-8 * facing, -4.5f);
            dorsal.close();
            fillShape(fish, dorsal, silhouette);
            const float flank = 12.5f * facing;
            const float thickness = 3.0f * towardViewer;
            fillOval(fish, {}, std::hypot(flank, thickness), 8.0f, silhouette);
        }

        void drawReefRock(const SceneFrame& water, const FloatPoint foot, const float width,
            const float height, const float shoulder, const Color top, const Color base)
        {
            const SceneFrame rock = water.within(Matrix3x2::Translation(foot) * Matrix3x2::Scale(width, height));
            PixelPath stone;
            stone.moveTo(-1, 0);
            stone.quadTo({ -1.03f, -0.23f }, { -0.72f, -0.51f });
            stone.quadTo({ -0.44f, -1.06f }, { shoulder, -0.94f });
            stone.quadTo({ 0.53f, -0.93f }, { 0.63f, -0.66f });
            stone.quadTo({ 0.98f, -0.49f }, { 1, -0.07f });
            stone.quadTo({ 0.63f, 0.14f }, { 0.03f, 0.10f });
            stone.quadTo({ -0.68f, 0.13f }, { -1, 0 });
            stone.close();
            fillShape(rock, stone, LinearGradient::Simple({ -0.33f, -0.90f }, { 0.12f, 0.1f }, top, base));
            PixelPath face;
            face.moveTo(shoulder, -0.91f);
            face.quadTo({ 0.43f, -0.94f }, { 0.62f, -0.64f });
            face.quadTo({ 0.80f, -0.51f }, { 0.89f, -0.30f });
            face.quadTo({ 0.58f, -0.59f }, { 0.27f, -0.55f });
            face.close();
            fillShape(rock, face, SolidColor{ base.withOpacity(0.31f) });
        }

        void drawScallop(const SceneFrame& bed, const FloatPoint hinge, const FloatPoint size,
            const float tilt, const Color lip)
        {
            const SceneFrame sand = bed.within(Matrix3x2::Translation(hinge));
            fillOval(sand, { 0, -0.10f * size.y }, size.x * 0.83f, size.y * 0.20f, SolidColor{ 0x49102835 });
            const SceneFrame shell = sand.within(Matrix3x2::Rotation(tilt) * Matrix3x2::Scale(size.x, size.y));
            const auto rim = [](const float angle) -> FloatPoint {
                return { std::sin(angle), -std::cos(angle) };
            };
            constexpr int k_ribs{ 7 };
            constexpr float k_step{ 2.44f / k_ribs };
            PixelPath valve;
            valve.moveTo(-0.25f, 0.03f);
            valve.lineTo(-0.28f, -0.18f);
            valve.lineTo(-0.18f, -0.15f);
            valve.quadTo({ -0.58f, -0.16f }, rim(-1.22f));
            PixelPath ridges;
            for (int i = 0; i < k_ribs; ++i)
            {
                const float angle = -1.22f + (i + 0.5f) * k_step;
                const FloatPoint crest = rim(angle);
                valve.quadTo(crest * 1.17f, rim(angle + 0.5f * k_step));
                ridges.moveTo(crest * 0.12f);
                ridges.quadTo(rim(angle - 0.06f) * 0.72f, crest * 1.045f);
                ridges.quadTo(rim(angle + 0.025f) * 0.76f, crest * 0.12f);
                ridges.close();
            }
            valve.quadTo({ 0.58f, -0.16f }, { 0.18f, -0.15f });
            valve.lineTo(0.28f, -0.18f);
            valve.lineTo(0.25f, 0.03f);
            valve.close();
            const Color shade = Color::between(lip, k_fanBed.rock, 0.69f);
            fillShape(shell, valve, LinearGradient::Simple({ -0.2f, -0.93f }, { 0.08f, 0.03f }, lip, shade));
            fillShape(shell, ridges, SolidColor{ Color::between(lip, 0xFFDBCBB3, 0.32f).faded(0.72f) });
        }

        [[nodiscard]] float currentMargin(const float width)
        {
            return std::max(56.0f, 0.08f * width); // room for the nearest halo and the camera sway
        }

        [[nodiscard]] float currentTravel(const float width, const float parallax)
        {
            return 1.8f * (width + 2 * currentMargin(width)) * parallax;
        }

        void drawDisturbedSand(const SceneFrame& sand, const float strokes, const int bout,
            const Color silt, const float driftPerStroke)
        {
            for (int stroke = 0; stroke < 6; ++stroke)
            {
                const int seed = bout * 6 + stroke;
                const float load = pseudoRandom(seed, 4.7f);
                const float sinceScoop = strokes - (0.87f + 0.5f * stroke + 0.08f * load);
                const float lifetime = 1.28f + 0.78f * load;
                constexpr float k_releaseDuration{ 0.52f };
                if (sinceScoop <= 0 || sinceScoop > lifetime + k_releaseDuration)
                    continue;
                const float side = stroke % 2 == 0 ? 1.0f : -1.0f;
                const float drift = 9 + 17 * pseudoRandom(seed, 8.1f);
                const float roll = k_turn * pseudoRandom(seed, 1.8f);
                for (int puff = 0; puff < 14; ++puff)
                {
                    const float trail = puff / 13.0f;
                    const float sinceRelease = sinceScoop - k_releaseDuration * trail;
                    const float age = sinceRelease / lifetime;
                    if (age <= 0 || age >= 1)
                        continue;
                    const int lobe = seed * 14 + puff;
                    const float eddy = pseudoRandom(lobe, 3.2f);
                    const float curl = std::sin(7 * age + roll) - std::sin(roll);
                    const FloatPoint center = {
                        side * (19 + 14 * age + (3 + 6 * age) * curl)
                            + driftPerStroke * sinceRelease + age * (drift + 9 * std::sin(8 * trail + 3 * age)),
                        -5 - age * (42 + 23 * load) + 4 * age * std::sin(9 * trail + roll)
                    };
                    const float radius = 2.7f + age * (14 + 12 * eddy) + 2.5f * (1 - trail);
                    const float opacity = (0.08f + 0.075f * load) * smoothStep(0, 0.15f, age)
                        * (1 - smoothStep(0.32f, 1, age));
                    fillOval(sand, center, radius, radius * 0.72f, RadialGradient{
                        .center = {}, .radiusX = radius, .radiusY = radius * 0.72f,
                        .stops = { { 0, silt.faded(opacity) }, { 0.52f, silt.faded(0.43f * opacity) },
                            { 1, silt.withOpacity(0) } }
                    });
                }
            }
        }

        void drawDiggingCrab(const SceneFrame& reef, const float width, const float height,
            const float cycleTime, const Color ground, const Color blades, const Color silt)
        {
            const float elapsed = 4 * cycleTime;
            const float cycle = fractionalPart(elapsed);
            const int bout = static_cast<int>(elapsed) % 4;
            const float direction = bout % 2 == 0 ? 1.0f : -1.0f;
            const float departure = width * 0.40f - 46 * direction;
            const float destination = width * 0.40f + 46 * direction;
            const float crossing = smoothStep(0, 0.26f, cycle);
            const float walking = smoothStep(0, 0.04f, cycle) * smoothStep(0.26f, 0.22f, cycle);
            const float stride = 6 * k_turn * crossing;
            const float settled = smoothStep(0.26f, 0.36f, cycle) * smoothStep(0.99f, 0.91f, cycle);
            const float digging = smoothStep(0.29f, 0.38f, cycle) * smoothStep(0.90f, 0.82f, cycle);
            const float buried = smoothStep(0.42f, 0.73f, cycle) * smoothStep(0.96f, 0.84f, cycle);
            const float digCycle = cycle - 0.22f;
            const float strokes = 5 * digCycle + 0.11f * std::sin(k_turn * digCycle) + 0.06f * std::sin(3 * k_turn * digCycle);
            const float beat = k_turn * strokes;
            const auto sandAt = [&](const float x) {
                return reef.within(Matrix3x2::Translation(x, reefFloor(k_farBed, x, height) + 1) * Matrix3x2::Scale(0.84f));
            };
            const SceneFrame sand = sandAt(destination);
            const SolidColor silhouette{ k_waterTheme.hazed(0xFF362C2E, k_farBed.parallax) };
            const SolidColor clawTip{ k_waterTheme.hazed(0xFF503733, k_farBed.parallax) };
            PixelPath apron;
            apron.moveTo(-39, 3);
            apron.quadTo({ -25, -5 }, { -15, -3 });
            apron.quadTo({ 2, -7 }, { 15, -2 });
            apron.quadTo({ 30, -1 }, { 39, 5 });
            apron.quadTo({ 14, 12 }, { -13, 9 });
            apron.quadTo({ -29, 10 }, { -39, 3 });
            apron.close();
            fillShape(sand, apron, LinearGradient::Simple({ -2, -4 }, { 0, 10 }, blades.faded(0.35f * settled), ground.withOpacity(0)));
            fillOval(sand, { 0, 0 }, 21, 4, SolidColor{ ground.faded(0.65f * settled) });
            const float driftPerStroke = currentTravel(width, k_farBed.parallax) / (20 * 0.84f);
            drawDisturbedSand(sandAt(departure), strokes + 5, (bout + 3) % 4, silt, driftPerStroke);
            drawDisturbedSand(sand, strokes, bout, silt, driftPerStroke);
            const SceneFrame footing = sandAt(std::lerp(departure, destination, crossing));
            const float bob = walking * std::cos(2 * stride) + digging * std::cos(beat);
            const SceneFrame crab = footing.within(Matrix3x2::Translation(0, -7 + 7 * buried + bob));
            for (float side : { -1.0f, 1.0f })
            {
                const float scoop = side * digging * std::sin(beat);
                PixelPath legs;
                for (int i = 0; i < 3; ++i)
                {
                    const float spread = i * 3.5f;
                    const float step = stride + k_turn * (i / 3.0f + side * 0.25f);
                    const float reach = direction * walking * 4.5f * std::sin(step);
                    const float lift = walking * 3.5f * std::max(0.0f, std::cos(step));
                    legs.moveTo(side * 9, -2 + i * 1.5f);
                    legs.lineTo(side * (17 + spread) + 0.5f * reach, -4 + i * 2.5f + scoop - 0.5f * lift);
                    legs.lineTo(side * (22 + spread) + reach, 4 + i * 1.2f - scoop + 2 * walking - lift);
                }
                strokeShape(crab, legs, silhouette, 1.7f, StrokeCap::Round);
                const FloatPoint claw = { side * (19 + 3 * scoop), -8 - 7 * scoop };
                drawSegment(crab, { side * 9, -2 }, claw, silhouette, 2.7f);
                const SceneFrame pincer = crab.within(Matrix3x2::Translation(claw) * Matrix3x2::Scale(side * 1.18f, 1.18f));
                PixelPath fingers;
                fingers.moveTo(-3, 1);
                fingers.quadTo({ -7, -4 }, { -2, -8 });
                fingers.quadTo({ -2, -5 }, { 1, -3 });
                fingers.quadTo({ 4, -4 }, { 4, -9 });
                fingers.quadTo({ 10, -2 }, { 4, 2 });
                fingers.quadTo({ 0, 5 }, { -3, 1 });
                fingers.close();
                fillShape(pincer, fingers, clawTip);
                drawSegment(crab, { side * 5, -5 }, { side * 7, -11 }, silhouette, 1.6f);
                fillDisc(crab, { side * 7, -11 }, 1.5f, silhouette);
            }
            PixelPath back;
            back.moveTo(-14, -4);
            back.quadTo({ -11, -10 }, { 0, -9 });
            back.quadTo({ 11, -10 }, { 14, -4 });
            back.quadTo({ 11, 4 }, { 0, 5 });
            back.quadTo({ -11, 4 }, { -14, -4 });
            back.close();
            fillShape(crab, back, silhouette);
            PixelPath sandLip;
            sandLip.moveTo(-30, 5);
            sandLip.quadTo({ -18, 1 }, { -12, 2 });
            sandLip.quadTo({ -3, 5 - 3 * buried }, { 6, 3 - 3 * buried });
            sandLip.quadTo({ 15, 0 }, { 24, 3 });
            sandLip.lineTo(32, 6);
            sandLip.quadTo({ 1, 12 }, { -30, 5 });
            sandLip.close();
            fillShape(sand, sandLip, LinearGradient::Simple({ 0, 1 }, { 0, 9 }, ground.faded(settled), ground.withOpacity(0)));
        }

        [[nodiscard]] float clumpSpacing(const PlantBed& bed, const float width)
        {
            return std::max(bed.clumpSpacing, width / 96);
        }

        [[nodiscard]] float clumpX(const PlantBed& bed, const float spacing, const int i)
        {
            return (i + 0.82f * pseudoRandom(i, bed.seed)) * spacing;
        }

        [[nodiscard]] float clearingBetweenPlants(const PlantBed& bed, const float width, const float nearX)
        {
            const float spacing = clumpSpacing(bed, width);
            const int i = static_cast<int>(nearX / spacing);
            const float left = clumpX(bed, spacing, i - 1);
            const float center = clumpX(bed, spacing, i);
            const float right = clumpX(bed, spacing, i + 1);
            return center - left > right - center ? 0.5f * (left + center) : 0.5f * (center + right);
        }

        void drawPlantBed(const SceneFrame& water, const float width, const float height,
            const float cycleTime, const PlantBed& bed)
        {
            const Color leafColor = k_waterTheme.hazed(bed.blades, bed.parallax);
            const Color rockColor = k_waterTheme.hazed(bed.rock, bed.parallax);
            const float shelfY = height * bed.floorShare;
            const Color rootColor = Color::between(leafColor, rockColor, 0.74f);
            const Color shelfBase = Color::between(rockColor, 0xFF0A2034, 0.28f);
            PixelPath shelf;
            shelf.moveTo(-64, height + 40);
            const float shelfStep = std::max(16.0f, width / 160);
            for (float x = -64; x < width + 64; x += shelfStep)
                shelf.lineTo(x, reefFloor(bed, x, height));
            shelf.lineTo(width + 64, reefFloor(bed, width + 64, height));
            shelf.lineTo(width + 64, height + 40);
            shelf.close();
            fillShape(water, shelf, LinearGradient::Simple({ 0, shelfY - bed.relief },
                { 0, shelfY + 44 }, rootColor, shelfBase));
            if (bed.parallax == k_farBed.parallax)
            {
                drawDiggingCrab(water, width, height, cycleTime, rootColor, leafColor, shelfBase);
                const float fishX = width * 0.62f;
                const FloatPoint reef = { fishX, reefFloor(bed, fishX, height) - 7 };
                const float orbitScale = std::clamp(width / 1250, 0.60f, 0.79f);
                const float phase = k_turn * cycleTime;
                const Color scales = k_waterTheme.hazed(0xFF323A3A, bed.parallax);
                drawCirclingFish(water.within(Matrix3x2::Translation(reef) * Matrix3x2::Scale(orbitScale)),
                    phase * 3 + 0.7f, phase, SolidColor{ scales });
            }
            ScatteredShapes blades{ water, LinearGradient::Simple({ 0, shelfY - bed.bladeHeight * 0.72f },
                { 0, shelfY + bed.relief * 0.4f }, leafColor, rootColor) };
            const Color foldColor = k_waterTheme.hazed(Color::between(bed.blades, 0xFF68A696, 0.33f), bed.parallax);
            ScatteredShapes folds{ water, SolidColor{ foldColor.faded(0.72f) } };
            const float spacing = clumpSpacing(bed, width);
            const int clumps = static_cast<int>(std::ceil(width / spacing));
            if (bed.parallax >= k_fanBed.parallax)
            {
                const Color top = k_waterTheme.hazed(0xFF536B6B, bed.parallax);
                const Color base = Color::between(rockColor, leafColor, 0.24f);
                for (int i = 1; i < clumps; i += 4)
                {
                    const float x = 0.5f * (clumpX(bed, spacing, i) + clumpX(bed, spacing, i + 1));
                    const float radius = 17 + 27 * pseudoRandom(i, bed.seed + 11);
                    const float shoulder = 0.42f * pseudoRandom(i, bed.seed + 14) - 0.35f;
                    drawReefRock(water, { x, reefFloor(bed, x, height) + 4 }, radius,
                        radius * (0.40f + 0.38f * pseudoRandom(i, bed.seed + 12)), shoulder, top, base);
                    const float toe = x - radius;
                    drawReefRock(water, { toe, reefFloor(bed, toe, height) + 5 }, radius * 0.42f,
                        radius * 0.21f, -shoulder, top, base);
                }
            }
            for (int i = -2; i <= clumps + 2; ++i)
            {
                const float x = clumpX(bed, spacing, i);
                const float root = reefFloor(bed, x, height) + 4;
                const float crown = bed.bladeHeight * (0.32f + 0.9f * pseudoRandom(i, bed.seed + 2));
                const float wave = k_turn * 3 * cycleTime - 0.009f * x + bed.seed;
                const float surge = bump(cycleTime, 0.10f + 0.15f * std::clamp(x / width, 0.0f, 1.0f), 0.04f);
                for (int j = -2; j <= 2; ++j)
                {
                    const float length = crown * (1 - 0.14f * std::abs(j))
                        * (0.65f + 0.45f * pseudoRandom(i * 5 + j, bed.seed));
                    const float foot = x + j * (1.3f + 3.9f * bed.parallax);
                    const float lean = length * (j * 0.19f + 0.17f * std::sin(wave + j * 0.32f) + 0.45f * surge);
                    const float breadth = length * (0.032f + 0.047f * bed.parallax);
                    const FloatPoint waist = {
                        foot + 0.32f * lean + 0.105f * length * std::sin(wave + j),
                        root - 0.50f * length
                    };
                    const FloatPoint tip = { foot + lean, root - length + 0.20f * std::abs(lean) };
                    const float curl = length * (0.09f * j + 0.18f * std::sin(wave + 1.8f * j));
                    PixelPath& blade = blades.next();
                    blade.moveTo(foot - 1, root);
                    blade.quadTo({ foot - breadth, root - 0.24f * length }, { waist.x - breadth, waist.y });
                    blade.cubicTo({ waist.x - breadth + curl, waist.y - 0.22f * length },
                        { tip.x - curl, tip.y + 0.14f * length }, tip);
                    blade.cubicTo({ tip.x - 0.75f * curl, tip.y + 0.18f * length },
                        { waist.x + breadth + curl, waist.y - 0.18f * length }, { waist.x + breadth, waist.y });
                    blade.quadTo({ foot + breadth, root - 0.24f * length }, { foot + 1, root });
                    blade.close();
                    if (j % 2 == 0 && bed.parallax >= k_fanBed.parallax)
                    {
                        PixelPath& fold = folds.next();
                        fold.moveTo(waist);
                        fold.cubicTo({ waist.x + breadth + curl, waist.y - 0.18f * length },
                            { tip.x - 0.75f * curl, tip.y + 0.18f * length }, tip);
                        fold.cubicTo({ tip.x - 0.85f * curl, tip.y + 0.18f * length },
                            { waist.x + curl, waist.y - 0.16f * length }, waist);
                        fold.close();
                    }
                }
            }
            blades.draw();
            folds.draw();

            ScatteredShapes pebbles{ water, SolidColor{ Color::between(rockColor, leafColor, 0.42f) } };
            for (int i = -1; i <= clumps; ++i)
            {
                const float x = (i + pseudoRandom(i, bed.seed + 8)) * spacing;
                const float reach = (2 + 8 * bed.parallax) * (0.35f + pseudoRandom(i, bed.seed + 9));
                const float y = reefFloor(bed, x, height) + 2 + reach * 0.37f;
                addEllipse(pebbles.next(), { x, y }, reach, reach * 0.27f);
            }
            pebbles.draw();
        }

        void drawSeaFans(const SceneFrame& water, const float width, const float height, const float phase)
        {
            const float spacing = std::max(82.0f, width / 13);
            const int count = static_cast<int>(std::ceil(width / spacing));
            for (int i = 0; i <= count; ++i)
            {
                const float x = spacing * i;
                const float length = 13 + 30 * pseudoRandom(i, 8.2f);
                const float tilt = 0.055f * std::sin(phase * 2 - x * 0.01f);
                const SceneFrame root = water.within(Matrix3x2::Translation(x, reefFloor(k_fanBed, x, height) + 5)
                    * Matrix3x2::Rotation(tilt));
                const Color color = i % 3 == 0 ? Color{ 0xFF35536A } : Color{ 0xFF1B3C50 };
                drawSeaFan(root, length, 8 * std::sin(2.0f * i), 4, k_waterTheme.hazed(color, k_fanBed.parallax));
            }
        }

        void drawLeafyKelp(const SceneFrame& water, const FloatPoint root, const float length,
            const float lean, const float phase)
        {
            const float sway = 0.13f * std::sin(phase * 2 - root.x * 0.008f);
            const auto stalk = [&](const float t) -> FloatPoint {
                return root + FloatPoint{
                    length * t * (lean + sway * t + 0.072f * std::sin(5 * t + phase * 2)),
                    -length * t
                };
            };
            PixelPath stem;
            stem.moveTo(root);
            PixelPath leaves;
            for (int i = 1; i <= 12; ++i)
            {
                const float t = i / 13.0f;
                const FloatPoint joint = stalk(t);
                stem.lineTo(joint);
                const float side = i % 2 == 0 ? 1.0f : -1.0f;
                const float span = length * (0.25f - 0.15f * t) * (0.8f + 0.2f * std::sin(i * 3.8f));
                const float curl = std::sin(phase * 3 + t * 5 + root.x * 0.01f);
                const FloatPoint tip = joint + FloatPoint{ side * span, -span * (0.62f + 0.22f * curl) };
                leaves.moveTo(joint);
                leaves.cubicTo(joint + FloatPoint{ side * span * 0.23f, -2 },
                    tip + FloatPoint{ -side * span * 0.30f, span * 0.55f }, tip);
                leaves.quadTo(joint + FloatPoint{ side * span * 0.44f, -span * 0.68f }, joint);
                leaves.close();
            }
            stem.lineTo(stalk(1.0f));
            strokeShape(water, stem, SolidColor{ k_waterTheme.hazed(0xFF1F514E, k_nearBed.parallax) }, 2.8f);
            fillShape(water, leaves, LinearGradient::Simple(stalk(1.0f), root,
                k_waterTheme.hazed(0xFF437568, k_nearBed.parallax), k_waterTheme.hazed(0xFF193E42, k_nearBed.parallax)));
        }

        void drawKelpRibbon(const SceneFrame& bed, const FloatPoint foot, const float length,
            const float lean, const float phase)
        {
            const float sway = length * 0.085f * std::sin(phase * 2);
            const FloatPoint waist = foot + FloatPoint{ lean * 0.30f + sway, -length * 0.51f };
            const FloatPoint tip = foot + FloatPoint{ lean + 1.4f * sway, -length };
            const float breadth = length * 0.035f;
            PixelPath blade;
            blade.moveTo(foot.x - 3, foot.y);
            blade.cubicTo(foot + FloatPoint{ -breadth, -0.25f * length },
                waist + FloatPoint{ -2 * breadth, 0.12f * length }, waist);
            blade.cubicTo(waist + FloatPoint{ 3 * breadth, -0.20f * length },
                tip + FloatPoint{ -2 * breadth, 0.09f * length }, tip);
            blade.cubicTo(tip + FloatPoint{ -0.5f * breadth, 0.12f * length },
                waist + FloatPoint{ 4 * breadth, -0.21f * length }, waist + FloatPoint{ breadth, 0 });
            blade.cubicTo(waist + FloatPoint{ -0.4f * breadth, 0.15f * length },
                foot + FloatPoint{ breadth, -0.22f * length }, foot + FloatPoint{ 3, 0 });
            blade.close();
            fillShape(bed, blade, LinearGradient{ tip, foot, {
                { 0, 0xFF487B6F }, { 0.35f, 0xFF336663 }, { 0.55f, 0xFF285554 }, { 1, 0xFF193E42 }
            } });
        }

        struct ParticleLayer
        {
            float parallax;
            int count;
            float radius;
            float seed;
            float opacity;
            bool softFocus;
        };

        constexpr ParticleLayer k_farParticles{ 0.14f, 85, 0.92f, 1.7f, 0.65f, false };
        constexpr ParticleLayer k_midParticles{ 0.49f, 47, 1.55f, 4.2f, 0.46f, false };
        constexpr ParticleLayer k_nearParticles{ 1.0f, 19, 3.7f, 7.6f, 0.36f, true };

        void drawParticles(const SceneFrame& water, const float width, const float height,
            const float cycleTime, const ParticleLayer& layer)
        {
            const Color tint = k_waterTheme.hazed(0xFFC6E7D8, layer.parallax).withOpacity(layer.opacity);
            const float marginX = currentMargin(width);
            constexpr float k_verticalMargin{ 48 }; // room for the eddies and the camera sway
            SceneFrame current = water.within(Matrix3x2::Translation(-marginX, -k_verticalMargin));
            current.width = width + 2 * marginX;
            current.height = height + 2 * k_verticalMargin;
            current.unit = 0.5f * layer.radius;
            ScatteredShapes grains{ current, SolidColor{ tint } };
            const float travel = currentTravel(width, layer.parallax);
            drawBlowingDust(current, cycleTime, layer.count, layer.seed, travel,
                [&](const FloatPoint center, const float age, const int i) {
                    const float fade = smoothStep(0, 0.09f, age) * smoothStep(1, 0.88f, age);
                    const float radius = layer.radius * (0.50f + 0.85f * pseudoRandom(i, layer.seed + 4)) * fade;
                    if (radius < 0.12f)
                        return;
                    if (layer.softFocus)
                    {
                        fillOval(current, center, radius, radius * 0.86f, RadialGradient{
                            .center = {}, .radiusX = radius, .radiusY = radius * 0.86f,
                            .stops = { { 0, tint }, { 0.44f, tint.faded(0.62f) }, { 1, tint.withOpacity(0) } }
                        });
                    }
                    else
                    {
                        const float radiusY = radius * (0.74f + 0.18f * std::sin(k_turn * age));
                        addEllipse(grains.next(), center, radius, radiusY);
                    }
                });
            grains.draw();
        }
    }

    SceneBenchmark JellyfishScene::benchmark() const
    {
        // The passing shoal, the illuminated shell inspection, and the mother and young flashing by the shell.
        static constexpr std::array moments{ 18.0, 39.5, 77.0 };
        return { moments };
    }

    void JellyfishScene::drawIcon(Canvas& canvas, const FloatRect& bounds) const
    {
        if (bounds.empty())
        {
            return;
        }
        const SceneFrame frame = SceneFrame::Spanning(canvas, bounds, 173);
        const SceneFrame jelly = frame.within(Matrix3x2::Translation(frame.width * 0.5f,
            frame.height * 0.5f) * Matrix3x2::Scale(frame.unit) * Matrix3x2::Rotation(0.20f)
            * Matrix3x2::Translation(0, -25));
        drawJelly(jelly, 3.0f, k_rose, 0);
    }

    SceneReadoutColors JellyfishScene::readoutColors() const
    {
        return { .field = 0xFF9ACFD4, .series = 0xFFFFB9D4 };
    }

    void JellyfishScene::prepare(const SceneParams& params)
    {
        m_backdrop.prepare(params);
    }

    void JellyfishScene::draw(Canvas& canvas, const FloatRect& bounds, const SceneTime time)
    {
        if (bounds.empty())
        {
            return;
        }
        const SceneFrame frame = SceneFrame::FromBounds(canvas, bounds);
        canvas.pushClip(bounds);
        m_backdrop.draw(frame);
        const float cycleTime = time.cycleTime;
        const float phase = k_turn * cycleTime;
        const float width = frame.width / frame.unit;
        const float height = frame.height / frame.unit;
        const SceneFrame water = frame.within(Matrix3x2::Scale(frame.unit));
        const FloatPoint sway = {
            27 * std::sin(phase) + 7 * std::sin(2 * phase + 0.6f),
            7 * std::cos(phase * 2 - 0.3f) + 2 * std::sin(phase)
        };
        const auto waterAt = [&](const float parallax) {
            return water.within(Matrix3x2::Translation(sway * parallax));
        };
        const auto drawBedLights = [&](const PlantBed& bed, const float top, const float bottom,
            const int count, const float size, const float seed) {
            constexpr Color k_glow{ 0xFFC9FFEA };
            const Color tint = Color::between(k_waterTheme.hazed(k_glow, bed.parallax), k_glow, 0.55f);
            const float margin = currentMargin(width);
            SceneFrame layer = waterAt(bed.parallax).within(Matrix3x2::Translation(-margin, height * top));
            layer.width = width + 2 * margin;
            layer.height = height * (bottom - top);
            layer.unit = size;
            drawBlowingDust(layer, cycleTime, count, seed, currentTravel(width, bed.parallax),
                [&](const FloatPoint center, const float age, const int) {
                    const float fade = smoothStep(0, 0.06f, age) * smoothStep(1, 0.94f, age);
                    drawGlow(layer, center, 15 * size, tint.faded(0.5f * fade));
                });
        };
        const float wreckX = width * 0.68f;
        const FloatPoint keel = { wreckX, reefFloor(k_farBed, wreckX, height) - 12 };
        const float wreckScale = std::clamp(width / 600, 1.08f, 1.85f);
        const float seconds = std::chrono::duration<float>{ k_cycle }.count() * cycleTime;
        const double elapsedSeconds = static_cast<double>(time.cyclesPassed) * k_cycle.count() + seconds;
        drawWreck(waterAt(0.035f).within(Matrix3x2::Translation(keel) * Matrix3x2::Scale(wreckScale)
            * Matrix3x2::Rotation(0.10f)), peekingEyesOpen(elapsedSeconds));
        drawBedLights(k_farBed, 0.14f, 0.64f, 4, 0.83f, 3.8f);
        drawPlantBed(waterAt(k_farBed.parallax), width, height, cycleTime, k_farBed);
        drawParticles(waterAt(k_farParticles.parallax), width, height, cycleTime, k_farParticles);
        drawPassingShoal(waterAt(k_shoalParallax), width, height, cycleTime);
        drawBedLights(k_fanBed, 0.24f, 0.74f, 3, 1.14f, 7.1f);
        const SceneFrame fanBed = waterAt(k_fanBed.parallax);
        drawPlantBed(fanBed, width, height, cycleTime, k_fanBed);
        const SceneFrame family = waterAt(k_familyParallax);
        drawSeaFans(fanBed, width, height, phase);
        const float leftScallopX = clearingBetweenPlants(k_nearBed, width, width * 0.32f);
        const float rightScallopX = clearingBetweenPlants(k_nearBed, width, width * 0.60f);
        drawScallop(fanBed, { leftScallopX, reefFloor(k_fanBed, leftScallopX, height) + 12 },
            { 21, 17 }, -0.24f, k_waterTheme.hazed(0xFFC39687, k_fanBed.parallax));
        drawScallop(fanBed, { rightScallopX, reefFloor(k_fanBed, rightScallopX, height) + 15 },
            { 16, 11 }, 0.17f, k_waterTheme.hazed(0xFFB7AA88, k_fanBed.parallax));
        const float spacing = clumpSpacing(k_nearBed, width);
        const float nearShell = width - 142;
        int clump = static_cast<int>(nearShell / spacing);
        if (clumpX(k_nearBed, spacing, clump) > nearShell)
            --clump;
        const float clearing = 0.5f * (clumpX(k_nearBed, spacing, clump) + clumpX(k_nearBed, spacing, clump + 1));
        const float shellX = std::min(width - 126, clearing);
        const FloatPoint shellBase = { shellX, reefFloor(k_fanBed, shellX, height) - 15 };
        const Matrix3x2 shell = Matrix3x2::Translation(shellBase) * Matrix3x2::Scale(-1, 1) * Matrix3x2::Rotation(-0.91f);
        const FloatPoint opening = shell.transform({ 18, -22 });
        const float familySeconds = seconds - std::chrono::duration<float>{ k_extraAtShell }.count();
        const FamilyPose pose = familyAt({ width * 0.395f, height * 0.35f }, opening, phase, seconds, familySeconds);
        const float approach = smoothStep(36, 44, familySeconds) * smoothStep(64, 52, familySeconds);
        const float motherParallax = std::lerp(k_motherRestParallax, k_familyParallax, approach);
        const float motherScale = std::lerp(0.94f, 1.22f, approach);
        const JellyPalette motherColors = hazedPalette(k_rose, std::lerp(k_motherRestParallax, 1.0f, approach));
        const FloatPoint openingFromMother = opening + sway * (k_familyParallax - motherParallax);
        drawSiblings(waterAt(k_siblingParallax), pose.home, pose.mother, pose.youngest, familySeconds, phase);
        drawWhelk(family.within(shell), lightAtShell(pose.mother, motherScale, pose.motherLight, openingFromMother),
            lightAtShell(pose.youngest, k_youngestScale, pose.youngestLight, opening), pose.inspection);
        drawReefRock(family, shellBase + FloatPoint{ 40, 32 }, 61, 34, -0.22f,
            k_waterTheme.hazed(0xFF516B6D, k_familyParallax), k_waterTheme.hazed(0xFF173944, k_familyParallax));
        drawParticles(waterAt(k_midParticles.parallax), width, height, cycleTime, k_midParticles);
        drawSwimmer(waterAt(motherParallax), pose.mother, motherScale, phase * 32 + 0.7f, motherColors, pose.motherLight);
        const float extraStrokes = k_turn * 3 * smoothStep(12, 24, seconds);
        drawSwimmer(family, pose.youngest, k_youngestScale, phase * 34 + extraStrokes, k_littleBlue, pose.youngestLight);
        drawBedLights(k_nearBed, 0.50f, 0.87f, 2, 1.52f, 1.4f);
        const SceneFrame nearBed = waterAt(k_nearBed.parallax);
        drawPlantBed(nearBed, width, height, cycleTime, k_nearBed);
        const float kelpX = std::min(0.061f * width, 86.0f);
        const float kelpHeight = std::clamp(0.52f * height, 300.0f, 435.0f);
        drawKelpRibbon(nearBed, { kelpX + 2, reefFloor(k_nearBed, kelpX + 2, height) + 4 },
            kelpHeight * 1.07f, 57, phase + 1.4f);
        drawKelpRibbon(nearBed, { kelpX - 11, reefFloor(k_nearBed, kelpX - 11, height) + 3 },
            kelpHeight * 0.81f, -18, phase - 0.7f);
        drawLeafyKelp(nearBed, { kelpX - 26, reefFloor(k_nearBed, kelpX - 26, height) + 4 },
            kelpHeight * 0.84f, -0.13f, phase + 0.54f);
        drawLeafyKelp(nearBed, { kelpX, reefFloor(k_nearBed, kelpX, height) + 4 },
            kelpHeight, 0.10f, phase);
        drawLeafyKelp(nearBed, { kelpX + 41, reefFloor(k_nearBed, kelpX + 41, height) + 4 },
            kelpHeight * 0.70f, 0.24f, phase - 0.78f);
        drawParticles(waterAt(k_nearParticles.parallax), width, height, cycleTime, k_nearParticles);
        canvas.popClip();
    }

    void JellyfishScene::drawBackdrop(const SceneFrame& frame)
    {
        const float width = frame.width / frame.unit;
        const float height = frame.height / frame.unit;
        const SceneFrame water = frame.within(Matrix3x2::Scale(frame.unit));
        fillBox(water, { 0, 0, width, height }, LinearGradient{ { 0, 0 }, { 0, height }, {
            { 0, 0xFF286975 }, { 0.42f, 0xFF194757 }, { 0.78f, 0xFF295666 }, { 1, 0xFF163548 }
        } });
        const float hazeWidth = width * 0.68f;
        const float hazeHeight = height * 0.32f;
        fillOval(water, { width * 0.58f, height * 0.70f }, hazeWidth, hazeHeight, RadialGradient{
            .center = {}, .radiusX = hazeWidth, .radiusY = hazeHeight,
            .stops = { { 0, 0x183E9E9F }, { 1, 0x003E9E9F } }
        });
        for (int i = 0; i < 10; ++i)
        {
            const float x = (width + height * 0.24f) * pseudoRandom(i, 5.1f);
            const float span = 10 + 48 * pseudoRandom(i, 7.2f);
            const float reach = height * (0.82f + 0.25f * pseudoRandom(i, 3.4f));
            fillOval(water, { x, -0.14f * height }, span, reach, RadialGradient{
                .center = {}, .radiusX = span, .radiusY = reach,
                .stops = { { 0, 0x2678D9CA }, { 0.63f, 0x1678D9CA }, { 1, 0x0078D9CA } }
            }, 0.26f);
        }
    }
}
