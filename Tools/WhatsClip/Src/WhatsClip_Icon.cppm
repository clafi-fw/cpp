export module ClaFi.Tools.WhatsClip.Icon;

import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::Tools::WhatsClip::AppIcon
{
    using namespace ::ClaFi::Graphics;

    // The application's own mark, stretched onto the rect it is given so it touches all four
    // sides. It takes no color from the theme: this icon stands on a task bar and a title bar
    // the framework does not paint, so it carries its own palette and has to hold on a light
    // ground and a dark one alike.
    export void draw(Canvas&, const FloatRect& bounds);

    // The same mark shaped as a DrawIconFunc, so a control can take it as a property. It
    // reads the rect off the event and nothing else - there is no ink here to take from
    // the theme.
    export void drawIcon(DrawIconEvent&);
}

namespace ClaFi::Tools::WhatsClip::AppIcon
{
    namespace
    {
        constexpr float k_epsilon{ 0.0001f };

#include "../../Artwork/Paper.inl"

        // A run across a leaf, from one fraction of its height to another. Inset pulls the ends
        // in from the leaf's sides, which is what turns a band into a line of content.
        struct Band
        {
            float from;
            float to;
            Color color;
            float inset;
            float topRadius;
            float bottomRadius;
        };

        enum class Rendering
        {
            Swatch,
            Paper
        };

        struct Extent
        {
            float left;
            float top;
            float width;
            float height;
        };

        constexpr Color k_sky{ 0xFF4FA8D8 };
        constexpr Color k_periwinkle{ 0xFF7C8FE3 };
        constexpr Color k_amber{ 0xFFE5813C };
        constexpr Color k_leafUpper{ 0xFFA3B9DA };
        constexpr Color k_leafLower{ 0xFF8CA4C9 };
        constexpr Color k_paperBack{ 0xFFE9EEF6 };
        constexpr Color k_paperFront{ 0xFFF7FAFD };
        constexpr Color k_paperEdge{ 0xFF9DA9C0 };
        constexpr Color k_frameColor{ 0xFF3A3A44 };
        constexpr Color k_frameEdgeColor{ 0xFFF4F5F8 };

        constexpr std::array<Band, 2> k_backBands{
            Band{ .from = 0.00f, .to = 0.45f, .color = k_leafUpper, .topRadius = k_backLeaf.radius },
            Band{ .from = 0.45f, .to = 1.00f, .color = k_leafLower, .bottomRadius = k_backLeaf.radius }
        };

        constexpr std::array<Band, 3> k_frontBands{
            Band{ .from = 0.00f, .to = 0.34f, .color = k_sky, .topRadius = k_frontLeaf.radius },
            Band{ .from = 0.34f, .to = 0.67f, .color = k_periwinkle },
            Band{ .from = 0.67f, .to = 1.00f, .color = k_amber, .bottomRadius = k_frontLeaf.radius }
        };

        constexpr float k_lineRadius{ 0.02f };

        constexpr std::array<Band, 2> k_backLines{
            Band{ .from = 0.20f, .to = 0.29f, .color = k_periwinkle, .inset = 0.14f,
                  .topRadius = k_lineRadius, .bottomRadius = k_lineRadius },
            Band{ .from = 0.40f, .to = 0.49f, .color = k_sky, .inset = 0.14f,
                  .topRadius = k_lineRadius, .bottomRadius = k_lineRadius }
        };

        constexpr std::array<Band, 3> k_frontLines{
            Band{ .from = 0.17f, .to = 0.27f, .color = k_sky, .inset = 0.12f,
                  .topRadius = k_lineRadius, .bottomRadius = k_lineRadius },
            Band{ .from = 0.39f, .to = 0.49f, .color = k_periwinkle, .inset = 0.12f,
                  .topRadius = k_lineRadius, .bottomRadius = k_lineRadius },
            Band{ .from = 0.61f, .to = 0.71f, .color = k_amber, .inset = 0.12f,
                  .topRadius = k_lineRadius, .bottomRadius = k_lineRadius }
        };

        constexpr std::array<Leaf, 2> k_leaves{ k_backLeaf, k_frontLeaf };

        constexpr FloatPoint k_glassCenter{ 0.445f, 0.505f };
        // The leaves carry no edge of their own. This one is the light value, so it states the
        // silhouette on a middle or dark ground and gives way on a light one.
        constexpr float k_leafEdgeWidth{ 0.020f };
        // Full magnification at the middle of the lens, falling off with the square of the radius
        // to exactly 1 at its rim - so the edge of the disc meets the world outside it without a
        // step, and the last of the content compresses into a thin band the way real glass does.
        constexpr float k_magnification{ 1.45f };

        [[nodiscard]] float lensDistance(const FloatPoint point)
        {
            return distanceBetweenPoints(point, k_glassCenter);
        }

        [[nodiscard]] std::array<FloatPoint, 4> quadOf(const std::array<FloatPoint, 4>& leaf, const Band&);
#include "../../Artwork/Magnifier.inl"
        [[nodiscard]] Extent designExtent();
        [[nodiscard]] Matrix3x2 fitTo(const FloatRect& bounds);


        void fillBand(Canvas&, const Matrix3x2&, bool throughLens, const std::array<FloatPoint, 4>& leaf, const Band&);
        void drawLeafShape(Canvas&, const Matrix3x2&, bool throughLens, const Leaf&, const PathDrawLayer&);
        void drawLeaves(Canvas&, const Matrix3x2&, Rendering);
    }
}

//-----------------------------------------------------------------------------

namespace ClaFi::Tools::WhatsClip::AppIcon
{
    void draw(Canvas& canvas, const FloatRect& bounds)
    {
        const Matrix3x2 transform = fitTo(bounds);

        drawLeaves(canvas, transform, Rendering::Swatch);

        // What the glass shows is not a magnified copy of what is under it - it is the same
        // leaves drawn as paper, cut to the disc. The clip is the only thing that keeps the
        // second drawing inside the first.
        PixelPath lens;
        lens.drawCircle(k_glassCenter, k_lensRadius);
        canvas.pushClip(lens, &transform);
        drawLeaves(canvas, transform, Rendering::Paper);
        canvas.popClip();

        drawGlass(canvas, transform);
    }

    void drawIcon(DrawIconEvent& event)
    {
        draw(event.canvas(), event.iconRect());
    }

    namespace
    {
        std::array<FloatPoint, 4> quadOf(const std::array<FloatPoint, 4>& leaf, const Band& band)
        {
            const FloatPoint topLeft = FloatPoint::between(leaf[0], leaf[3], band.from);
            const FloatPoint topRight = FloatPoint::between(leaf[1], leaf[2], band.from);
            const FloatPoint bottomRight = FloatPoint::between(leaf[1], leaf[2], band.to);
            const FloatPoint bottomLeft = FloatPoint::between(leaf[0], leaf[3], band.to);

            if (band.inset < k_epsilon)
                return { topLeft, topRight, bottomRight, bottomLeft };

            return {
                FloatPoint::between(topLeft, topRight, band.inset),
                FloatPoint::between(topRight, topLeft, band.inset),
                FloatPoint::between(bottomRight, bottomLeft, band.inset),
                FloatPoint::between(bottomLeft, bottomRight, band.inset)
            };
        }

        // Everything drawn, measured in design space: both leaves' offset corners and the hairline
        // on them, the ring's outer edge and the round cap on the end of the tail. It is what the
        // mark is stretched from, and it is settled at compile time because none of it moves.
        Extent designExtent()
        {
            constexpr float outer = k_glassRadius + k_glassWidth * 0.5f + k_frameEdgeWidth;
            float left = k_glassCenter.x - outer;
            float top = k_glassCenter.y - outer;
            float right = k_glassCenter.x + outer;
            float bottom = k_glassCenter.y + outer;

            const auto take = [&left, &top, &right, &bottom](const float x, const float y)
            {
                left = std::min(left, x);
                top = std::min(top, y);
                right = std::max(right, x);
                bottom = std::max(bottom, y);
            };

            for (const Leaf& leaf : k_leaves)
            {
                const std::array<FloatPoint, 4> base{
                    FloatPoint{ leaf.left, leaf.top },
                    FloatPoint{ leaf.right, leaf.top },
                    FloatPoint{ leaf.right, leaf.bottom },
                    FloatPoint{ leaf.left, leaf.bottom }
                };
                for (std::size_t index = 0; index < base.size(); ++index)
                {
                    const float cornerX = base[index].x + leaf.offsets[index].x;
                    const float cornerY = base[index].y + leaf.offsets[index].y;
                    take(cornerX - k_leafEdgeWidth * 0.5f, cornerY - k_leafEdgeWidth * 0.5f);
                    take(cornerX + k_leafEdgeWidth * 0.5f, cornerY + k_leafEdgeWidth * 0.5f);
                }
            }

            for (const FloatPoint& corner : tailQuad())
            {
                take(corner.x - k_frameEdgeWidth, corner.y - k_frameEdgeWidth);
                take(corner.x + k_frameEdgeWidth, corner.y + k_frameEdgeWidth);
            }

            return { left, top, right - left, bottom - top };
        }

        Matrix3x2 fitTo(const FloatRect& bounds)
        {
            // Settled once. Nothing in the drawing moves, so the bounds it is stretched from do not.
            static const Extent s_design = designExtent();

            return Matrix3x2::FromExtent({ s_design.left, s_design.top },
                { s_design.width, s_design.height }, bounds);
        }

        void fillBand(Canvas& canvas, const Matrix3x2& transform, const bool throughLens,
            const std::array<FloatPoint, 4>& leaf, const Band& band)
        {
            PixelPath path;
            const std::array<float, 4> radii = {
                band.topRadius, band.topRadius, band.bottomRadius, band.bottomRadius
            };
            if (throughLens)
            {
                PathSink sink{ path };
                traceRoundedPolygon(sink, quadOf(leaf, band), radii);
            }
            else
                path.addRoundedPolygon(quadOf(leaf, band), radii);
            canvas.drawPath(path, { PathDrawLayer::Fill(band.color) }, &transform);
        }

        void drawLeafShape(Canvas& canvas, const Matrix3x2& transform, const bool throughLens,
            const Leaf& leaf, const PathDrawLayer& layer)
        {
            PixelPath path;
            if (throughLens)
            {
                PathSink sink{ path };
                traceRoundedPolygon(sink, cornersOf(leaf), { &leaf.radius, 1 });
            }
            else
                path.addRoundedPolygon(cornersOf(leaf), leaf.radius);
            canvas.drawPath(path, { layer }, &transform);
        }

        void drawLeaves(Canvas& canvas, const Matrix3x2& transform, const Rendering rendering)
        {
            const std::array<FloatPoint, 4> back = cornersOf(k_backLeaf);
            const std::array<FloatPoint, 4> front = cornersOf(k_frontLeaf);

            if (rendering == Rendering::Swatch)
            {
                // A leaf takes its edge before the next covers it, so the front one draws the seam.
                for (const Band& band : k_backBands)
                    fillBand(canvas, transform, false, back, band);

                drawLeafShape(canvas, transform, false, k_backLeaf, PathDrawLayer::Stroke(k_frameEdgeColor, k_leafEdgeWidth));

                for (const Band& band : k_frontBands)
                    fillBand(canvas, transform, false, front, band);

                drawLeafShape(canvas, transform, false, k_frontLeaf, PathDrawLayer::Stroke(k_frameEdgeColor, k_leafEdgeWidth));

                return;
            }

            // The back leaf and its content go down before the front leaf covers them. A line
            // drawn after would run across the sheet standing over it.
            drawLeafShape(canvas, transform, true, k_backLeaf, PathDrawLayer::Fill(k_paperBack));
            for (const Band& band : k_backLines)
                fillBand(canvas, transform, true, back, band);

            drawLeafShape(canvas, transform, true, k_backLeaf, PathDrawLayer::Stroke(k_paperEdge, k_paperEdgeWidth));
            drawLeafShape(canvas, transform, true, k_frontLeaf, PathDrawLayer::Fill(k_paperFront));
            drawLeafShape(canvas, transform, true, k_frontLeaf, PathDrawLayer::Stroke(k_paperEdge, k_paperEdgeWidth));

            for (const Band& band : k_frontLines)
                fillBand(canvas, transform, true, front, band);
        }

    }
}
