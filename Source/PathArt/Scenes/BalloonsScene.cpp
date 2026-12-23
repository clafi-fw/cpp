module ClaFi.PathArt.BalloonsScene;

import ClaFi.PathArt.Scene;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.PathArt.SceneLayer;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    using namespace ::ClaFi::Graphics;

    namespace
    {
        struct Silk
        {
            Color body;
            Color stripe;
        };

        constexpr Silk k_vermilion{ 0xFFCC503E, 0xFFFFCD76 };
        constexpr Silk k_turquoise{ 0xFF30868E, 0xFFFFE0AA };
        constexpr Silk k_plum{ 0xFF84587D, 0xFFEBA278 };

        void drawBalloon(const SceneFrame& frame, const Silk& silk, const float heat)
        {
            constexpr std::array<float, 8> k_meridians{ -1, -0.89f, -0.62f, -0.22f,
                0.22f, 0.62f, 0.89f, 1 };
            for (std::size_t i = 1; i < k_meridians.size(); ++i)
            {
                const float left = k_meridians[i - 1];
                const float right = k_meridians[i];
                PixelPath panel;
                panel.moveTo(0, -76);
                panel.cubicTo({ left * 39, -76 }, { left * 59, -56 }, { left * 59, -29 });
                panel.cubicTo({ left * 59, 0 }, { left * 25, 26 }, { left * 13, 44 });
                panel.lineTo(right * 13, 44);
                panel.cubicTo({ right * 25, 26 }, { right * 59, 0 }, { right * 59, -29 });
                panel.cubicTo({ right * 59, -56 }, { right * 39, -76 }, { 0, -76 });
                panel.close();
                const Color fabric = i % 2 == 0 ? silk.stripe : silk.body;
                const float shade = 0.06f + 0.35f * std::max(right, 0.0f);
                fillShape(frame, panel, LinearGradient{ { -10, -70 }, { 24, 45 }, {
                    { 0, Color::between(fabric, 0xFFFFDC9C, 0.32f) }, { 0.37f, fabric },
                    { 1, Color::between(fabric, 0xFF342F48, shade + 0.22f) }
                } });
            }
            PixelPath shine;
            shine.moveTo(-47, -37);
            shine.cubicTo({ -45, -52 }, { -39, -60 }, { -28, -64 });
            strokeShape(frame, shine, SolidColor{ 0x65FFF1BB }, 2.7f);
            for (int i = -1; i <= 1; i += 2)
            {
                frame.drawLine({ i * 12.0f, 44 }, { i * 7.0f, 63 },
                    SolidColor{ 0xFF664539 }, 1.9f);
                frame.drawLine({ i * 5.0f, 44 }, { i * 6.0f, 62 },
                    SolidColor{ 0xFF94724C }, 1.3f);
            }
            frame.fillRoundedRectangle({ -13, 40, 13, 45 }, 2, SolidColor{ 0xFF955A3D });
            frame.fillEllipse({ 0, 47 }, 3, 2 + 5 * heat, SolidColor{ 0xFFFFBA57 });
            frame.fillRoundedRectangle({ -9, 61, 9, 74 }, 2.8f,
                LinearGradient::Simple({ -9, 62 }, { 9, 74 }, 0xFFCE975E, 0xFF72483C));
            frame.fillRoundedRectangle({ -10, 60, 10, 64 }, 1.7f, SolidColor{ 0xFF976A4C });
            for (int i = -1; i <= 1; ++i)
            {
                frame.drawLine({ i * 4.0f - 1, 65 }, { i * 4.0f, 71 },
                    SolidColor{ 0x96F1C280 }, 1);
            }
        }

        float ridgeHeight(const float x, const float base, const float rise, const float shift)
        {
            return base + rise * (std::sin(x * 0.006f + shift)
                + 0.42f * std::cos(x * 0.014f - shift) + 0.16f * std::sin(x * 0.026f + shift));
        }

        void drawRidge(const SceneFrame& frame, const float width, const float height,
            const float base, const float rise, const float shift, const Color color)
        {
            PixelPath ridge;
            ridge.moveTo(0, height);
            for (float x = 0; x < width; x += 6)
            {
                ridge.lineTo(x, ridgeHeight(x, base, rise, shift));
            }
            ridge.lineTo(width, ridgeHeight(width, base, rise, shift));
            ridge.lineTo(width, height);
            ridge.close();
            fillShape(frame, ridge, SolidColor{ color });
        }
    }

    SceneBenchmark BalloonsScene::benchmark() const
    {
        // The two foreground burners reach full flame at different points in their seven-beat cycle.
        static constexpr std::array moments{ 3.0, 9.64 };
        return { moments };
    }

    void BalloonsScene::drawIcon(Canvas& canvas, const FloatRect& bounds) const
    {
        if (bounds.empty())
        {
            return;
        }
        const SceneFrame frame = SceneFrame::Spanning(canvas, bounds, 167);
        const SceneFrame balloon = frame.within(Matrix3x2::Translation(frame.width * 0.5f,
            frame.height * 0.5f) * Matrix3x2::Scale(frame.unit));
        drawBalloon(balloon, k_vermilion, 0.7f);
    }

    SceneReadoutColors BalloonsScene::readoutColors() const
    {
        return { .field = 0xFF426674, .series = 0xFF443550, .ink = 0xFF282C44 };
    }

    void BalloonsScene::prepare(const SceneParams& params)
    {
        m_backdrop.prepare(params);
    }

    void BalloonsScene::draw(Canvas& canvas, const FloatRect& bounds, const SceneTime time)
    {
        if (bounds.empty())
        {
            return;
        }
        const SceneFrame frame = SceneFrame::FromBounds(canvas, bounds);
        m_backdrop.draw(frame);
        const float phase = k_2Pi * time.cycleTime;
        struct Flight
        {
            float x;
            float y;
            float scale;
            Silk silk;
        };
        constexpr std::array<Flight, 5> k_flights{ {
            { 0.85f, 0.52f, 0.26f, k_vermilion }, { 0.10f, 0.57f, 0.35f, k_turquoise },
            { 0.42f, 0.45f, 0.50f, k_plum }, { 0.75f, 0.29f, 0.87f, k_turquoise },
            { 0.27f, 0.34f, 1.32f, k_vermilion }
        } };
        for (const Flight& flight : k_flights)
        {
            const float offset = flight.x * 11;
            const float x = frame.width * flight.x + frame.unit * flight.scale * 46
                * std::sin(phase + offset);
            const float y = frame.height * flight.y + frame.unit * flight.scale * 18
                * std::cos(2 * phase + offset);
            const SceneFrame balloon = frame.within(Matrix3x2::Translation(x, y)
                * Matrix3x2::Scale(frame.unit * flight.scale)
                * Matrix3x2::Rotation(0.035f * std::sin(3 * phase + offset)));
            const float heat = 0.5f + 0.5f * std::cos(phase * 7 + offset);
            drawBalloon(balloon, flight.silk, heat);
        }
    }

    void BalloonsScene::drawBackdrop(const SceneFrame& frame)
    {
        const float width = frame.width / frame.unit;
        const float height = frame.height / frame.unit;
        const SceneFrame valley = frame.within(Matrix3x2::Scale(frame.unit));
        valley.fillRectangle({ 0, 0, width, height }, LinearGradient{ { 0, 0 }, { 0, height }, {
            { 0, 0xFF85B9C3 }, { 0.36f, 0xFFFFD6AF }, { 0.63f, 0xFFFFE5AD }, { 1, 0xFFE9AD8E }
        } });
        const FloatPoint sun = { width * 0.62f, height * 0.54f };
        drawGlow(valley, sun, 101, 0x87FFF2BB);
        valley.fillCircle(sun, 30, SolidColor{ 0xFFFFF4C5 });
        for (int i = 0; i < 11; ++i)
        {
            const float x = width * pseudoRandom(i, 4.1f);
            const float y = height * (0.12f + 0.40f * pseudoRandom(i, 6.4f));
            const float span = 25 + 50 * pseudoRandom(i, 3.1f);
            PixelPath cloud;
            cloud.moveTo(x - span, y);
            cloud.quadTo({ x - span * 0.66f, y - 6 }, { x - span * 0.33f, y - 4 });
            cloud.quadTo({ x, y - 20 }, { x + span * 0.30f, y - 7 });
            cloud.quadTo({ x + span * 0.62f, y - 9 }, { x + span, y });
            cloud.close();
            fillShape(valley, cloud, SolidColor{ 0x68FFF1D2 });
        }
        drawRidge(valley, width, height, height * 0.62f, 18, 0.7f, 0xFFD6AC9A);
        drawRidge(valley, width, height, height * 0.70f, 24, 4.2f, 0xFFAE8891);
        drawRidge(valley, width, height, height * 0.76f, 23, 2.0f, 0xFF857A8C);
        drawRidge(valley, width, height, height * 0.85f, 31, 4.8f, 0xFF657785);
        const float riverX = width * 0.57f;
        const float riverY = ridgeHeight(riverX, height * 0.85f, 31, 4.8f);
        PixelPath river;
        river.moveTo(riverX, riverY);
        river.cubicTo({ riverX + 85, riverY + 6 }, { riverX - 92, riverY + 10 },
            { riverX - 65, riverY + 22 });
        river.cubicTo({ riverX - 47, riverY + 32 }, { riverX + 64, riverY + 36 },
            { riverX + 36, height });
        river.lineTo(riverX + 4, height);
        river.cubicTo({ riverX + 76, riverY + 40 }, { riverX - 58, riverY + 34 },
            { riverX - 72, riverY + 22 });
        river.cubicTo({ riverX - 95, riverY + 9 }, { riverX + 78, riverY + 6 }, { riverX, riverY });
        river.close();
        fillShape(valley, river, LinearGradient::Simple({ riverX, riverY }, { riverX, height },
            0xFFF2CAA3, 0xFF9BACAC));
        drawRidge(valley, width, height, height * 0.92f, 22, 1.4f, 0xFF3F616C);
        for (int i = 0; i < 74; ++i)
        {
            const float x = width * pseudoRandom(i, 9.3f);
            const float y = ridgeHeight(x, height * 0.92f, 22, 1.4f) + 3;
            const float size = 3 + 12 * pseudoRandom(i, 8.5f);
            PixelPath pine;
            pine.moveTo(x, y - size);
            pine.lineTo(x + size * 0.25f, y);
            pine.lineTo(x - size * 0.26f, y + 1);
            pine.close();
            fillShape(valley, pine, SolidColor{ 0xFF3F616C });
        }
    }
}
