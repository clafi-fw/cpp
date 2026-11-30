module MillScene_App.Icon;

import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace MillScene_App
{
    void drawFullscreenIcon(ClaFi::DrawIconEvent& event)
    {
        const float halfSize = std::min(event.iconWidth(), event.iconHeight()) * 0.4f;
        const float cornerLength = halfSize * 0.65f;
        const ClaFi::FloatPoint center = event.iconCenter();
        ClaFi::Graphics::PixelPath path;

        for (const float x : { -1.0f, 1.0f })
        {
            for (const float y : { -1.0f, 1.0f })
            {
                const ClaFi::FloatPoint corner = {
                    center.x + x * halfSize,
                    center.y + y * halfSize,
                };
                path.moveTo(corner - ClaFi::FloatPoint{ x * cornerLength, 0.0f });
                path.lineTo(corner);
                path.lineTo(corner - ClaFi::FloatPoint{ 0.0f, y * cornerLength });
            }
        }

        event.canvas().drawPath(path, { ClaFi::Graphics::PathDrawLayer::Stroke(
            event.textRgb(ClaFi::InkGrade::Strong), event.scaledStrokeWidth(ClaFi::Thickness::Thin)) });
    }

    // A picture frame with two hills and a sun in it, drawn in the same hairline the fullscreen
    // corners and the gear are, so the strip's icons read as one set.
    void drawSceneIcon(ClaFi::DrawIconEvent& event)
    {
        using namespace ClaFi;
        using namespace ClaFi::Graphics;

        const float strokeWidth = event.scaledStrokeWidth(Thickness::Thin);
        const FloatRect& iconRect = event.iconRect();
        const float size = std::min(iconRect.width(), iconRect.height()) - strokeWidth;
        const FloatRect box = iconRect.centerRect(size);
        Canvas& canvas = event.canvas();
        const Color ink = event.textRgb(InkGrade::Strong);

        const FloatRect frame = {
            box.left + size * 0.08f,
            box.top + size * 0.08f,
            box.left + size * 0.92f,
            box.top + size * 0.92f,
        };
        canvas.drawRoundedRectangle(frame, size * 0.12f, size * 0.12f, ink, strokeWidth);

        PixelPath hills;
        hills.moveTo({ box.left + size * 0.20f, box.top + size * 0.82f });
        hills.lineTo({ box.left + size * 0.40f, box.top + size * 0.52f });
        hills.lineTo({ box.left + size * 0.54f, box.top + size * 0.68f });
        hills.lineTo({ box.left + size * 0.66f, box.top + size * 0.44f });
        hills.lineTo({ box.left + size * 0.82f, box.top + size * 0.82f });
        canvas.drawPath(hills, { PathDrawLayer::Stroke(ink, strokeWidth) });

        canvas.fillCircle({ box.left + size * 0.29f, box.top + size * 0.29f }, size * 0.05f, ink);
    }
}

namespace MillScene_App::AppIcon
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Graphics;

    namespace
    {
        // One curve of an outline, running on from where the one before it ended.
        struct Cubic
        {
            FloatPoint control1{};
            FloatPoint control2{};
            FloatPoint end{};
        };

        // The meadow the cow stands in: its radius as a share of the icon's shorter side. Wide
        // enough to hold the cow's head, and short of the blade's end, which crosses the rim.
        constexpr float k_discRadius{ 0.49f };

        // The disc's two ends, the sky's blue over the meadow's green.
        constexpr Color k_skyBlue{ 0xFF78C8FF };
        constexpr Color k_meadowGreen{ 0xFF3CA03C };

        // Where the cow's origin stands and how long its unit is, as fractions of the icon's side.
        constexpr FloatPoint k_cowOrigin{ 0.5000f, 0.5021f };
        constexpr float k_cowScale{ 0.9860f }; // the head's edge stands 0.04 inside the rim

        constexpr Color k_faceColor{ 0xFFFFFFFF };
        constexpr Color k_hornColor{ 0xFFF0E6C8 };
        constexpr Color k_hornOutlineColor{ 0xFFC9B07C };
        constexpr Color k_patchColor{ 0xFF1E1E1E };
        constexpr Color k_snoutColor{ 0xFFFFC0CB };
        constexpr Color k_nostrilColor{ 0xFF3C1E1E };
        constexpr Color k_grassColor{ 0xFF50DC50 };

        constexpr float k_nostrilRadius{ 1.0f / 32.0f };
        constexpr float k_hornOutlineWidth{ 0.012f }; // the hairline the horns carry
        constexpr float k_nostrilTop{ 0.19f };
        constexpr float k_nostrilBottom{ 0.22f };
        constexpr float k_snoutY{ 0.22f };
        constexpr float k_snoutWidth{ 0.22f };
        constexpr float k_snoutHeight{ 0.15f };
        // How far a quarter circle's handles reach, as a share of its radius.
        constexpr float k_arcHandle{ 0.5523f };

        // The grass as the outline of a round-ended stroke, which both backends draw alike.
        constexpr FloatPoint k_grassStart{ -0.0391f, 0.2702f };
        constexpr std::array<Cubic, 15> k_grass{
            Cubic{ { -0.0390f, 0.2933f }, { -0.0181f, 0.3116f }, { 0.0048f, 0.3088f } },
            Cubic{ { 0.0138f, 0.3077f }, { 0.0312f, 0.2998f }, { 0.0407f, 0.2964f } },
            Cubic{ { 0.0511f, 0.2928f }, { 0.0616f, 0.2894f }, { 0.0721f, 0.2863f } },
            Cubic{ { 0.1264f, 0.2707f }, { 0.1857f, 0.2628f }, { 0.2408f, 0.2790f } },
            Cubic{ { 0.2900f, 0.2935f }, { 0.3293f, 0.3275f }, { 0.3578f, 0.3695f } },
            Cubic{ { 0.3651f, 0.3802f }, { 0.3717f, 0.3915f }, { 0.3778f, 0.4030f } },
            Cubic{ { 0.3810f, 0.4091f }, { 0.3836f, 0.4158f }, { 0.3874f, 0.4216f } },
            Cubic{ { 0.3897f, 0.4249f }, { 0.3924f, 0.4279f }, { 0.3955f, 0.4304f } },
            Cubic{ { 0.4188f, 0.4492f }, { 0.4542f, 0.4354f }, { 0.4586f, 0.4058f } },
            Cubic{ { 0.4606f, 0.3925f }, { 0.4546f, 0.3814f }, { 0.4487f, 0.3699f } },
            Cubic{ { 0.4379f, 0.3492f }, { 0.4257f, 0.3292f }, { 0.4117f, 0.3106f } },
            Cubic{ { 0.3340f, 0.2072f }, { 0.2238f, 0.1761f }, { 0.0996f, 0.1995f } },
            Cubic{ { 0.0646f, 0.2061f }, { 0.0303f, 0.2165f }, { -0.0030f, 0.2292f } },
            Cubic{ { -0.0086f, 0.2314f }, { -0.0144f, 0.2332f }, { -0.0196f, 0.2362f } },
            Cubic{ { -0.0316f, 0.2432f }, { -0.0391f, 0.2563f }, { -0.0391f, 0.2702f } }
        };

        [[nodiscard]] Matrix3x2 cowTransform(const FloatRect& bounds);

        void addOutline(PixelPath& path, FloatPoint start, std::span<const Cubic> curves);
        void addCapsule(PixelPath& path, FloatPoint from, FloatPoint to, float radius);

        void drawMeadowDisc(Canvas&, const FloatRect& bounds);
        void drawCow(Canvas&, const Matrix3x2& transform);
    }
}

//-----------------------------------------------------------------------------

namespace MillScene_App::AppIcon
{
    void draw(Canvas& canvas, const FloatRect& bounds)
    {
        drawMeadowDisc(canvas, bounds);
        drawCow(canvas, cowTransform(bounds));
    }

    void drawIcon(DrawIconEvent& event)
    {
        draw(event.canvas(), event.iconRect());
    }

    namespace
    {
        // The cow keeps its own proportions whatever the rect: one scale serves both axes.
        Matrix3x2 cowTransform(const FloatRect& bounds)
        {
            const float scale = std::min(bounds.width(), bounds.height()) * k_cowScale;
            const FloatPoint origin = bounds.topLeft();

            return {
                scale, 0.0f,
                0.0f, scale,
                origin.x + bounds.width() * k_cowOrigin.x,
                origin.y + bounds.height() * k_cowOrigin.y
            };
        }

        void addOutline(PixelPath& path, const FloatPoint start, const std::span<const Cubic> curves)
        {
            path.moveTo(start);
            for (const Cubic& cubic : curves)
                path.cubicTo(cubic.control1, cubic.control2, cubic.end);

            path.close();
        }

        // The outline a round-ended stroke from one point to the other would cover.
        void addCapsule(PixelPath& path, const FloatPoint from, const FloatPoint to, const float radius)
        {
            const float length = std::hypot(to.x - from.x, to.y - from.y);
            const FloatPoint along = {
                (to.x - from.x) / length,
                (to.y - from.y) / length
            };
            const FloatPoint side = { -along.y, along.x };
            const FloatPoint reach = along * radius;
            const FloatPoint offset = side * radius;
            const FloatPoint handleAlong = along * (radius * k_arcHandle);
            const FloatPoint handleSide = side * (radius * k_arcHandle);

            path.moveTo(from + offset);
            path.lineTo(to + offset);
            path.cubicTo(to + offset + handleAlong, to + reach + handleSide, to + reach);
            path.cubicTo(to + reach - handleSide, to - offset + handleAlong, to - offset);
            path.lineTo(from - offset);
            path.cubicTo(from - offset - handleAlong, from - reach - handleSide, from - reach);
            path.cubicTo(from - reach + handleSide, from + offset - handleAlong, from + offset);
            path.close();
        }

        // The meadow the cow stands in, its sky above and its grass below. The ramp runs over the
        // disc's own height, so the blue and the green keep their places in any rect.
        void drawMeadowDisc(Canvas& canvas, const FloatRect& bounds)
        {
            const float side = std::min(bounds.width(), bounds.height());
            const float radius = side * k_discRadius;
            const FloatPoint center = bounds.center();

            canvas.fillCircle(center, radius, LinearGradient::Simple(
                { center.x, center.y - radius },
                { center.x, center.y + radius },
                k_skyBlue,
                k_meadowGreen));
        }

        void drawCow(Canvas& canvas, const Matrix3x2& transform)
        {
            PixelPath path;

            // Ears, which reach outside the face and are drawn under it.
            path.clear();
            path.moveTo({ -0.2f, -0.05f });
            path.quadTo({ -0.45f, -0.15f }, { -0.42f, 0.1f });
            path.lineTo({ -0.2f, 0.05f });
            path.close();
            path.moveTo({ 0.2f, -0.05f });
            path.quadTo({ 0.45f, -0.15f }, { 0.42f, 0.1f });
            path.lineTo({ 0.2f, 0.05f });
            path.close();
            canvas.drawPath(path, { PathDrawLayer::Fill(k_faceColor) }, &transform);

            // Horns, the outline of each stroked before its cream so only its outside half shows.
            path.clear();
            path.moveTo({ -0.12f, -0.3f });
            path.lineTo({ -0.18f, -0.42f });
            path.lineTo({ -0.05f, -0.38f });
            path.close();
            path.moveTo({ 0.12f, -0.3f });
            path.lineTo({ 0.18f, -0.42f });
            path.lineTo({ 0.05f, -0.38f });
            path.close();
            canvas.drawPath(
                path,
                {
                    PathDrawLayer::Stroke(k_hornOutlineColor, k_hornOutlineWidth * 2.0f),
                    PathDrawLayer::Fill(k_hornColor)
                },
                &transform);

            // The tapered face.
            path.clear();
            path.moveTo({ -0.22f, -0.35f });
            path.lineTo({ 0.22f, -0.35f });
            path.lineTo({ 0.15f, 0.25f });
            path.lineTo({ -0.15f, 0.25f });
            path.close();
            canvas.drawPath(path, { PathDrawLayer::Fill(k_faceColor) }, &transform);

            // The patch over one eye, which is what makes it read as a cow at 16 units.
            path.clear();
            path.moveTo({ -0.22f, -0.35f });
            path.quadTo({ -0.05f, -0.3f }, { 0.0f, -0.1f });
            path.lineTo({ -0.2f, 0.05f });
            path.close();
            canvas.drawPath(path, { PathDrawLayer::Fill(k_patchColor) }, &transform);

            // The snout, and the grass being munched out of the side of it.
            const float snoutTop = k_snoutY - k_snoutHeight;
            const float snoutBottom = k_snoutY + k_snoutHeight;
            path.clear();
            path.moveTo({ -k_snoutWidth, k_snoutY });
            path.quadTo({ -k_snoutWidth, snoutTop }, { k_snoutWidth, snoutTop });
            path.quadTo({ k_snoutWidth, snoutBottom }, { -k_snoutWidth, snoutBottom });
            path.close();
            canvas.drawPath(path, { PathDrawLayer::Fill(k_snoutColor) }, &transform);

            path.clear();
            for (const float x : { -0.07f, 0.07f })
                addCapsule(path, { x, k_nostrilTop }, { x, k_nostrilBottom }, k_nostrilRadius);

            canvas.drawPath(path, { PathDrawLayer::Fill(k_nostrilColor) }, &transform);

            path.clear();
            addOutline(path, k_grassStart, k_grass);
            canvas.drawPath(path, { PathDrawLayer::Fill(k_grassColor) }, &transform);
        }
    }
}
