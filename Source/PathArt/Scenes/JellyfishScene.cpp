module ClaFi.PathArt.JellyfishScene;

import ClaFi.PathArt.Scene;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.PathArt.SceneLayer;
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

        constexpr JellyPalette k_rose{ 0xDAFFD1DF, 0xD9BC5197, 0xBDFFAACA };
        constexpr JellyPalette k_blue{ 0xCBD2FFEF, 0xC352A9C6, 0xB184DAE8 };

        void drawJelly(const SceneFrame& frame, const float phase, const JellyPalette& colors)
        {
            const float pulse = std::cos(phase);
            const SceneFrame bell = frame.within(Matrix3x2::Scale(1 + 0.10f * pulse,
                1 - 0.08f * pulse));
            for (int i = -4; i <= 4; ++i)
            {
                const float root = 10.0f * i;
                const float length = 100 - 8.0f * std::abs(i) + 12 * std::cos(1.8f * i);
                const float sway = 12 * std::sin(phase - 0.53f * i);
                PixelPath strand;
                strand.moveTo(root, -2);
                strand.cubicTo({ root - 4, length * 0.32f }, { root + sway, length * 0.38f },
                    { root + sway, length * 0.55f });
                strand.cubicTo({ root + sway, length * 0.74f }, { root - sway, length * 0.83f },
                    { root - sway * 0.65f + 5, length });
                strokeShape(bell, strand, SolidColor{ colors.filament }, 1.3f);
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
            fillShape(bell, canopy, LinearGradient{ { -8, -59 }, { 10, 10 }, {
                { 0, colors.crown }, { 0.47f, colors.rim }, { 0.8f, colors.filament },
                { 1, colors.crown }
            } });
            PixelPath ribs;
            for (int i = -2; i <= 2; ++i)
            {
                const float x = i * 19.0f;
                ribs.moveTo(-5 + x * 0.12f, -56);
                ribs.cubicTo({ x * 0.76f, -47 }, { x * 1.13f, -25 }, { x, 2 });
            }
            strokeShape(bell, ribs, SolidColor{ colors.crown.withOpacity(0.45f) }, 1.25f);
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
        drawJelly(jelly, 1.15f, k_rose);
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
        m_backdrop.draw(frame);
        const float phase = 2 * std::numbers::pi_v<float> * time.cycleTime;
        struct Swimmer
        {
            float x;
            float y;
            float scale;
            int pulses;
            JellyPalette colors;
        };
        constexpr std::array<Swimmer, 5> k_swimmers{ {
            { 0.82f, 0.23f, 0.43f, 6, k_blue }, { 0.20f, 0.32f, 0.51f, 7, k_rose },
            { 0.33f, 0.66f, 0.86f, 8, k_blue }, { 0.79f, 0.56f, 0.68f, 9, k_blue },
            { 0.54f, 0.39f, 1.46f, 8, k_rose }
        } };
        for (const Swimmer& swimmer : k_swimmers)
        {
            const float offset = swimmer.x * 16;
            const float beat = phase * swimmer.pulses + offset;
            const float x = frame.width * swimmer.x + frame.unit * 23 * std::sin(phase + offset);
            const float y = frame.height * swimmer.y + frame.unit * (21 * std::cos(phase + offset)
                - 4.5f * swimmer.scale * std::sin(beat));
            const SceneFrame jelly = frame.within(Matrix3x2::Translation(x, y)
                * Matrix3x2::Scale(frame.unit * swimmer.scale)
                * Matrix3x2::Rotation(0.16f * std::sin(phase + offset)));
            drawJelly(jelly, beat, swimmer.colors);
        }
    }

    void JellyfishScene::drawBackdrop(const SceneFrame& frame)
    {
        const float width = frame.width / frame.unit;
        const float height = frame.height / frame.unit;
        const SceneFrame water = frame.within(Matrix3x2::Scale(frame.unit));
        fillBox(water, { 0, 0, width, height }, LinearGradient{ { 0, 0 }, { 0, height }, {
            { 0, 0xFF21626E }, { 0.40f, 0xFF123D50 }, { 1, 0xFF0A192F }
        } });
        for (int i = 0; i < 12; ++i)
        {
            const float x = width * pseudoRandom(i, 5.1f);
            const float span = 8 + 38 * pseudoRandom(i, 7.2f);
            PixelPath ray;
            ray.moveTo(x, 0);
            ray.lineTo(x + span, 0);
            ray.lineTo(x - height * 0.29f + span, height * 0.79f);
            ray.lineTo(x - height * 0.29f - span, height * 0.79f);
            ray.close();
            fillShape(water, ray, LinearGradient::Simple({ 0, 0 }, { 0, height * 0.76f },
                0x1574D8CF, 0x0074D8CF));
        }
        for (int i = 0; i < 120; ++i)
        {
            const FloatPoint speck = { width * pseudoRandom(i, 3.8f), height * pseudoRandom(i, 7) };
            fillDisc(water, speck, 0.4f + pseudoRandom(i, 2.5f), SolidColor{ 0x6576C0C4 });
        }
        for (int i = 0; i < 14; ++i)
        {
            const float x = width * i / 13;
            const float length = 13 + 30 * pseudoRandom(i, 8.2f);
            const SceneFrame root = water.within(Matrix3x2::Translation(x, height + 12));
            drawSeaFan(root, length, 8 * std::sin(2.0f * i), 4,
                i % 3 == 0 ? Color{ 0xFF35536A } : Color{ 0xFF1B3C50 });
        }
        for (int i = 0; i < 48; ++i)
        {
            const float x = width * pseudoRandom(i, 1.7f);
            const float length = 14 + 55 * pseudoRandom(i, 2.4f);
            const float lean = 8 + 12 * std::sin(i * 2.7f);
            PixelPath kelp;
            kelp.moveTo(x - 3, height);
            kelp.cubicTo({ x - 7, height - length * 0.52f }, { x + lean, height - length * 0.62f },
                { x + lean, height - length });
            kelp.cubicTo({ x + lean + 9, height - length * 0.68f }, { x, height - length * 0.28f },
                { x + 6, height });
            kelp.close();
            fillShape(water, kelp, SolidColor{ 0xFF142F42 });
        }
    }
}
