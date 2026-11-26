module ClaFi.PathArt.LighthouseScene;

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
        void fillPolygon(const SceneFrame& frame, std::initializer_list<FloatPoint> corners,
            const Brush& brush)
        {
            PixelPath path;
            path.addRoundedPolygon(corners, 0);
            fillShape(frame, path, brush);
        }

        void drawTower(const SceneFrame& frame)
        {
            const LinearGradient stone = LinearGradient::Simple({ -30, 0 }, { 30, 0 },
                0xFFFFE6BE, 0xFF798B9A);
            const LinearGradient paint = LinearGradient::Simple({ -30, 0 }, { 30, 0 },
                0xFFF27559, 0xFF813C50);
            fillPolygon(frame, { { -17, -70 }, { 17, -70 }, { 32, 68 }, { -32, 68 } }, stone);
            fillPolygon(frame, { { -19, -49 }, { 19, -49 }, { 23, -14 }, { -23, -14 } }, paint);
            fillPolygon(frame, { { -26, 15 }, { 26, 15 }, { 29, 44 }, { -29, 44 } }, paint);
            fillRoundedBox(frame, { -6, 43, 5, 68 }, 4, SolidColor{ 0xFF29354A });
            fillRoundedBox(frame, { -4, -41, 2, -30 }, 2, SolidColor{ 0xFF35394A });
            fillRoundedBox(frame, { -4, -3, 2, 7 }, 2, SolidColor{ 0xFF37485C });
            fillBox(frame, { -14, -100, 14, -76 },
                LinearGradient::Simple({ -14, -89 }, { 14, -89 }, 0xFFFFDC89, 0xFFDA805C));
            fillDisc(frame, { 0, -88 }, 6, SolidColor{ 0xFFFFF1B6 });
            for (int post = -1; post <= 1; ++post)
            {
                const float x = 13.0f * post;
                drawSegment(frame, { x, -100 }, { x, -75 }, SolidColor{ 0xFF424353 }, 2);
            }
            fillPolygon(frame, { { -21, -99 }, { -16, -104 }, { 0, -117 },
                { 16, -104 }, { 21, -99 } }, paint);
            drawSegment(frame, { 0, -120 }, { 0, -116 }, SolidColor{ 0xFFDAB18B }, 2);
            fillPolygon(frame, { { -25, -75 }, { 25, -75 }, { 18, -68 }, { -18, -68 } },
                SolidColor{ 0xFF333E51 });
            drawSegment(frame, { -24, -83 }, { 24, -83 }, SolidColor{ 0xFF5B6272 }, 2);
            for (int rail = -2; rail <= 2; ++rail)
            {
                const float x = 12.0f * rail;
                drawSegment(frame, { x, -83 }, { x, -75 }, SolidColor{ 0xFF494C5A }, 1.8f);
            }
            fillRoundedBox(frame, { -35, 65, 35, 71 }, 2, SolidColor{ 0xFF696979 });
        }

        void drawHeadland(const SceneFrame& frame, const float width, const float height)
        {
            const float ledge = width * 0.72f;
            const float base = height * 0.64f;
            fillPolygon(frame, { { ledge - 132, base + 73 }, { ledge - 101, base + 51 },
                { ledge - 78, base + 48 }, { ledge - 64, base + 20 }, { ledge - 50, base + 11 },
                { ledge - 44, base - 2 }, { ledge + 34, base - 4 }, { ledge + 58, base + 5 },
                { ledge + 91, base + 6 }, { width, base - 8 }, { width, height },
                { ledge + 63, height }, { ledge + 18, base + 109 } },
                LinearGradient::Simple({ ledge, base }, { ledge, height },
                    0xFF4C5368, 0xFF172C40));
            fillPolygon(frame, { { ledge - 101, base + 52 }, { ledge - 65, base + 21 },
                { ledge - 45, base - 2 }, { ledge + 33, base - 4 }, { ledge + 57, base + 5 },
                { ledge - 20, base + 9 }, { ledge - 37, base + 17 }, { ledge - 62, base + 28 } },
                SolidColor{ 0xFF83807C });
            for (int i = 0; i < 18; ++i)
            {
                const float x = ledge - 52 + i * 8.0f;
                const float y = base + 22 + 17 * pseudoRandom(i, 1.1f);
                drawSegment(frame, { x, y }, { x - 12, y + 19 * pseudoRandom(i, 2.1f) },
                    SolidColor{ 0x665D6679 }, 1.6f);
            }
        }
    }

    void LighthouseScene::drawIcon(Canvas& canvas, const FloatRect& bounds) const
    {
        if (bounds.empty())
        {
            return;
        }
        const SceneFrame frame = SceneFrame::Spanning(canvas, bounds, 213);
        const SceneFrame tower = frame.within(Matrix3x2::Translation(frame.width * 0.5f,
            frame.height * 0.5f + 19 * frame.unit) * Matrix3x2::Scale(frame.unit));
        fillPolygon(tower, { { -96, -99 }, { 0, -90 }, { 0, -86 }, { -96, -75 } },
            LinearGradient::Simple({ 0, -88 }, { -96, -88 }, 0xC7FFE5A0, 0x00FFE5A0));
        fillPolygon(tower, { { -67, 80 }, { -38, 69 }, { -25, 65 }, { 26, 65 },
            { 45, 68 }, { 64, 81 }, { 29, 84 }, { -31, 84 } },
            LinearGradient::Simple({ 0, 66 }, { 0, 84 }, 0xFF9A8B84, 0xFF556273));
        drawGlow(tower, { 0, -88 }, 22, 0x9BFFDB81, 0.55f);
        drawTower(tower);
    }

    SceneReadoutColors LighthouseScene::readoutColors() const
    {
        return { .field = 0xFFB8C8E6, .series = 0xFFFFD59A };
    }

    void LighthouseScene::prepare(const SceneParams& params)
    {
        m_backdrop.prepare(params);
    }

    void LighthouseScene::draw(Canvas& canvas, const FloatRect& bounds, const SceneTime time)
    {
        if (bounds.empty())
        {
            return;
        }
        const SceneFrame frame = SceneFrame::FromBounds(canvas, bounds);
        m_backdrop.draw(frame);
        const SceneFrame coast = frame.within(Matrix3x2::Scale(frame.unit));
        const float width = frame.width / frame.unit;
        const float height = frame.height / frame.unit;
        const float horizon = height * 0.67f;
        const float phase = 2 * std::numbers::pi_v<float> * time.cycleTime;
        for (int i = 0; i < 64; ++i)
        {
            const float depth = pseudoRandom(i, 2.7f);
            const float y = horizon + (height - horizon) * depth * depth;
            const float x = width * 0.26f + (pseudoRandom(i, 5.3f) - 0.5f) * (20 + 163 * depth)
                + 4 * std::sin(phase * 4 + i);
            const float length = (3 + 18 * depth) * (1 + 0.45f * std::sin(phase * 5 + i));
            drawSegment(coast, { x - length, y }, { x + length, y },
                SolidColor{ 0x85EDCCA2 }, 0.8f + 1.5f * depth);
        }
        const SceneFrame tower = coast.within(Matrix3x2::Translation(width * 0.72f,
            height * 0.64f - 70));
        const float bearing = phase * 4 + 2.65f;
        const float reach = width * 1.06f * std::cos(bearing);
        const float depth = std::sin(bearing);
        const float tip = -88 + depth * 62;
        const float spread = 5 + 35 * std::abs(std::cos(bearing));
        fillPolygon(tower, { { 0, -90 }, { reach, tip - spread }, { reach, tip + spread },
            { 0, -86 } }, LinearGradient::Simple({ 0, -88 }, { reach, tip },
                0xBFFFF4BC, 0x02FFF0C7));
        drawTower(tower);
        drawGlow(tower, { 0, -88 }, 17 + 13 * std::max(depth, 0.0f), 0xC8FFE6A3);
    }

    void LighthouseScene::drawBackdrop(const SceneFrame& frame)
    {
        const float width = frame.width / frame.unit;
        const float height = frame.height / frame.unit;
        const float horizon = height * 0.67f;
        const SceneFrame coast = frame.within(Matrix3x2::Scale(frame.unit));
        fillBox(coast, { 0, 0, width, horizon }, LinearGradient{ { 0, 0 }, { 0, horizon }, {
            { 0, 0xFF111E37 }, { 0.53f, 0xFF364762 }, { 0.88f, 0xFF997A89 }, { 1, 0xFFDCAB9A }
        } });
        for (int i = 0; i < 75; ++i)
        {
            const FloatPoint star = { width * pseudoRandom(i, 4), horizon * pseudoRandom(i, 6) * 0.79f };
            fillDisc(coast, star, 0.45f + pseudoRandom(i, 3), SolidColor{ 0xA4FBE8CD });
        }
        const FloatPoint moon = { width * 0.26f, horizon * 0.57f };
        drawGlow(coast, moon, 82, 0x4DF6D9A8);
        fillDisc(coast, moon, 24, SolidColor{ 0xFFFFE9BA });
        fillOval(coast, { moon.x - 8, moon.y + 4 }, 6, 4, SolidColor{ 0x29CDAE8E }, -0.6f);
        fillDisc(coast, { moon.x - 13, moon.y - 3 }, 3, SolidColor{ 0x20CDAE8E });
        fillDisc(coast, { moon.x + 7, moon.y - 10 }, 4, SolidColor{ 0x23CDAE8E });
        fillPolygon(coast, { { 0, horizon - 12 }, { width * 0.06f, horizon - 14 },
            { width * 0.10f, horizon - 9 }, { width * 0.16f, horizon - 8 },
            { width * 0.19f, horizon - 3 }, { width * 0.24f, horizon }, { 0, horizon } },
            SolidColor{ 0xFF918496 });
        fillBox(coast, { 0, horizon, width, height },
            LinearGradient::Simple({ 0, horizon }, { 0, height }, 0xFF817C91, 0xFF18354C));
        for (int i = 0; i < 100; ++i)
        {
            const float depth = pseudoRandom(i, 3.3f);
            const float y = horizon + (height - horizon) * depth * depth;
            const float x = width * pseudoRandom(i, 0.8f);
            drawSegment(coast, { x, y }, { x + 4 + 35 * depth, y },
                SolidColor{ 0x5C41516C }, 1 + 1.6f * depth);
        }
        drawHeadland(coast, width, height);
        const FloatPoint reef = { width * 0.72f - 150, height * 0.64f + 85 };
        fillOval(coast, { reef.x + 4, reef.y + 1 }, 43, 2.2f, SolidColor{ 0x9DBFB8B2 });
        fillPolygon(coast, { { reef.x - 30, reef.y }, { reef.x - 15, reef.y - 5 },
            { reef.x - 6, reef.y - 4 }, { reef.x + 4, reef.y - 9 },
            { reef.x + 14, reef.y - 8 }, { reef.x + 29, reef.y } }, SolidColor{ 0xFF455569 });
    }
}
