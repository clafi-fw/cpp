module Themes_App.AppIcon;

import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Icons.RowIcons;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace Themes_App::AppIcon
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Graphics;

    namespace
    {
        using Corners = std::array<FloatPoint, 4>;
        using CornerRadii = std::array<float, 4>;

        // WhatsClip's leaf: each corner carries a fixed offset, so no two sides are quite parallel.
        struct Leaf
        {
            float left{};
            float top{};
            float right{};
            float bottom{};
            float radius{};
            Corners offsets{};
        };

        // From a fraction of the leaf's height to its foot, so bands overlap and no seam shows.
        struct Band
        {
            float from{};
            Color color{};
        };

        struct Drop
        {
            FloatPoint center{};
            float radius{};
        };

        struct Extent
        {
            float left{};
            float top{};
            float width{};
            float height{};
        };

        constexpr Color k_outlineColor{ 0xFF9B9BA2 };
        constexpr Color k_edgeColor{ 0xFFF4F5F8 };
        constexpr Color k_keylineColor{ 0xFF3A3A44 };
        constexpr float k_outlineWidth{ 0.020f };   // the line round each leaf
        constexpr float k_edgeWidth{ 0.020f };      // the light line round the blot
        constexpr float k_keylineWidth{ 0.020f };   // the dark line inside the blot's light one

        // Grays on the line from the keyline color to the edge color, lightest at the top band.
        constexpr Color k_backUpper{ 0xFFF4F5F8 };
        constexpr Color k_backLower{ 0xFFE1E2E6 };
        constexpr Color k_frontUpper{ 0xFFECEDF0 };
        constexpr Color k_frontMiddle{ 0xFFD9D9DE };
        constexpr Color k_frontLower{ 0xFFC6C6CB };

        constexpr Leaf k_backLeaf{
            .left = 0.05f,
            .top = 0.07f,
            .right = 0.55f,
            .bottom = 0.75f,
            .radius = 0.085f,
            .offsets = { FloatPoint{ 0.008f, -0.005f }, FloatPoint{ -0.006f, 0.008f },
                         FloatPoint{ 0.005f, 0.006f }, FloatPoint{ -0.007f, -0.004f } }
        };

        constexpr Leaf k_frontLeaf{
            .left = 0.40f,
            .top = 0.27f,
            .right = 0.95f,
            .bottom = 0.90f,
            .radius = 0.095f,
            .offsets = { FloatPoint{ -0.007f, 0.006f }, FloatPoint{ 0.009f, -0.005f },
                         FloatPoint{ -0.005f, -0.008f }, FloatPoint{ 0.006f, 0.005f } }
        };

        constexpr std::array<Band, 2> k_backBands{
            Band{ .from = 0.00f, .color = k_backUpper },
            Band{ .from = 0.45f, .color = k_backLower }
        };

        constexpr std::array<Band, 3> k_frontBands{
            Band{ .from = 0.00f, .color = k_frontUpper },
            Band{ .from = 0.34f, .color = k_frontMiddle },
            Band{ .from = 0.67f, .color = k_frontLower }
        };

        // WhatsClip's box, tail included, so the leaves land on the same pixels in every mark.
        constexpr Extent k_markBox{ .left = 0.033f, .top = 0.055f, .width = 0.936f, .height = 0.8834f };

        // The blot, as the controls of a closed quadratic B-spline.
        constexpr std::array<FloatPoint, 48> k_outline{
            FloatPoint{ 0.3614f, 0.2417f }, FloatPoint{ 0.4003f, 0.2602f }, FloatPoint{ 0.4403f, 0.2603f },
            FloatPoint{ 0.4809f, 0.2505f }, FloatPoint{ 0.5219f, 0.2568f }, FloatPoint{ 0.5607f, 0.2681f },
            FloatPoint{ 0.5960f, 0.2929f }, FloatPoint{ 0.6366f, 0.2894f }, FloatPoint{ 0.6785f, 0.2899f },
            FloatPoint{ 0.7041f, 0.3280f }, FloatPoint{ 0.6931f, 0.3674f }, FloatPoint{ 0.6922f, 0.4106f },
            FloatPoint{ 0.7258f, 0.4363f }, FloatPoint{ 0.7647f, 0.4515f }, FloatPoint{ 0.7745f, 0.4969f },
            FloatPoint{ 0.7442f, 0.5259f }, FloatPoint{ 0.7052f, 0.5420f }, FloatPoint{ 0.6907f, 0.5828f },
            FloatPoint{ 0.6682f, 0.6160f }, FloatPoint{ 0.6452f, 0.6506f }, FloatPoint{ 0.6479f, 0.6935f },
            FloatPoint{ 0.6155f, 0.7253f }, FloatPoint{ 0.5742f, 0.7128f }, FloatPoint{ 0.5393f, 0.6956f },
            FloatPoint{ 0.4937f, 0.7025f }, FloatPoint{ 0.4713f, 0.7347f }, FloatPoint{ 0.4614f, 0.7768f },
            FloatPoint{ 0.4228f, 0.7977f }, FloatPoint{ 0.3821f, 0.7856f }, FloatPoint{ 0.3616f, 0.7465f },
            FloatPoint{ 0.3770f, 0.7067f }, FloatPoint{ 0.3806f, 0.6669f }, FloatPoint{ 0.3489f, 0.6350f },
            FloatPoint{ 0.3161f, 0.6146f }, FloatPoint{ 0.2711f, 0.6174f }, FloatPoint{ 0.2480f, 0.5768f },
            FloatPoint{ 0.2746f, 0.5410f }, FloatPoint{ 0.2743f, 0.5007f }, FloatPoint{ 0.2459f, 0.4674f },
            FloatPoint{ 0.2054f, 0.4586f }, FloatPoint{ 0.1722f, 0.4325f }, FloatPoint{ 0.1664f, 0.3895f },
            FloatPoint{ 0.1922f, 0.3551f }, FloatPoint{ 0.2333f, 0.3472f }, FloatPoint{ 0.2742f, 0.3636f },
            FloatPoint{ 0.3114f, 0.3417f }, FloatPoint{ 0.3042f, 0.2962f }, FloatPoint{ 0.3207f, 0.2589f }
        };

        constexpr std::array<Drop, 3> k_drops{
            Drop{ .center = FloatPoint{ 0.2379f, 0.2485f }, .radius = 0.0327f },
            Drop{ .center = FloatPoint{ 0.6560f, 0.7976f }, .radius = 0.0436f },
            Drop{ .center = FloatPoint{ 0.4942f, 0.1689f }, .radius = 0.0417f }
        };

        // The sweep's anchors, a sixth of the circle apart, each as saturated as sRGB allows.
        constexpr std::array<Color, 6> k_rainbow{
            Color{ 0xFFFC0035 },
            Color{ 0xFFF27700 },
            Color{ 0xFFF4C100 },
            Color{ 0xFF00B959 },
            Color{ 0xFF00AAEB },
            Color{ 0xFF9654FF }
        };

        constexpr std::size_t k_sweepSteps{ 72 };
        constexpr std::size_t k_stepsPerAnchor{ k_sweepSteps / k_rainbow.size() };
        constexpr float k_wedgeAngle{ k_2Pi / static_cast<float>(k_sweepSteps) };
        // The first wedge, red, centered straight up.
        constexpr float k_sweepStart{ -k_2Pi * 0.25f - k_wedgeAngle * 0.5f };
        constexpr FloatPoint k_sweepCenter{ 0.4775f, 0.4851f };   // the outline's centroid
        // Each wedge reaches under the next one, so no seam of the leaves shows between two fills.
        constexpr float k_wedgeOverlap{ 0.02f };
        constexpr float k_wedgeReach{ 2.0f };   // past the blot, whose outline clips the wedges

        using SweepColors = std::array<Color, k_sweepSteps>;

        [[nodiscard]] Corners cornersOf(const Leaf&);
        [[nodiscard]] Corners bandCorners(const Corners& leaf, const Band&);
        [[nodiscard]] FloatPoint sweepPoint(float angle);
        [[nodiscard]] Matrix3x2 fitTo(const FloatRect& bounds);

        [[nodiscard]] SweepColors mixSweep();
        [[nodiscard]] const SweepColors& sweepColors();

        void addOutline(PixelPath& path);

        void fillBand(Canvas&, const Matrix3x2& transform, const Leaf&, const Band&);
        void strokeLeaf(Canvas&, const Matrix3x2& transform, const Leaf&);
        void drawLeaves(Canvas&, const Matrix3x2& transform);
        void drawBlot(Canvas&, const Matrix3x2& transform);
        void drawSweep(Canvas&, const Matrix3x2& transform);
    }
}

//-----------------------------------------------------------------------------

namespace Themes_App::AppIcon
{
    void draw(Canvas& canvas, const FloatRect& bounds, const Opacity opacity)
    {
        // One layer for the whole mark: its parts overlap, and faded one by one they would show.
        const ScopedCanvasOpacity layer{ canvas, opacity };
        const Matrix3x2 transform = fitTo(bounds);

        drawLeaves(canvas, transform);
        drawBlot(canvas, transform);
    }

    void drawIcon(DrawIconEvent& event)
    {
        draw(event.canvas(), event.iconRect(), 1.0f - event.disabledAmount());
    }

    namespace
    {
        Corners cornersOf(const Leaf& leaf)
        {
            const Corners base = {
                FloatPoint{ leaf.left, leaf.top },
                FloatPoint{ leaf.right, leaf.top },
                FloatPoint{ leaf.right, leaf.bottom },
                FloatPoint{ leaf.left, leaf.bottom }
            };

            Corners result = {};
            for (std::size_t index = 0; index < base.size(); ++index)
            {
                result[index] = {
                    base[index].x + leaf.offsets[index].x,
                    base[index].y + leaf.offsets[index].y
                };
            }

            return result;
        }

        Corners bandCorners(const Corners& leaf, const Band& band)
        {
            return {
                FloatPoint::between(leaf[0], leaf[3], band.from),
                FloatPoint::between(leaf[1], leaf[2], band.from),
                leaf[2],
                leaf[3]
            };
        }

        FloatPoint sweepPoint(const float angle)
        {
            return {
                k_sweepCenter.x + std::cos(angle) * k_wedgeReach,
                k_sweepCenter.y + std::sin(angle) * k_wedgeReach
            };
        }

        Matrix3x2 fitTo(const FloatRect& bounds)
        {
            const float scaleX = bounds.width() / k_markBox.width;
            const float scaleY = bounds.height() / k_markBox.height;
            const FloatPoint origin = bounds.topLeft();

            return {
                scaleX, 0.0f,
                0.0f, scaleY,
                origin.x - k_markBox.left * scaleX,
                origin.y - k_markBox.top * scaleY
            };
        }

        SweepColors mixSweep()
        {
            SweepColors colors = {};
            for (std::size_t step = 0; step < colors.size(); ++step)
            {
                const std::size_t anchor = step / k_stepsPerAnchor;
                const std::size_t within = step % k_stepsPerAnchor;
                const float amount = static_cast<float>(within) / static_cast<float>(k_stepsPerAnchor);
                colors[step] = Color::mixOklab(k_rainbow[anchor],
                    k_rainbow[(anchor + 1) % k_rainbow.size()], amount);
            }

            return colors;
        }

        const SweepColors& sweepColors()
        {
            // Mixed once: the anchors are constants, so the colors are the same for every paint.
            static const SweepColors s_colors = mixSweep();
            return s_colors;
        }

        // Each quad runs from the midpoint before its control to the midpoint after it.
        void addOutline(PixelPath& path)
        {
            const std::size_t count = k_outline.size();
            path.moveTo(FloatPoint::between(k_outline[count - 1], k_outline[0], 0.5f));
            for (std::size_t index = 0; index < count; ++index)
                path.quadTo(k_outline[index],
                    FloatPoint::between(k_outline[index], k_outline[(index + 1) % count], 0.5f));

            path.close();
        }

        void fillBand(Canvas& canvas, const Matrix3x2& transform, const Leaf& leaf, const Band& band)
        {
            const float top = band.from > 0.0f ? 0.0f : leaf.radius;
            const CornerRadii radii = { top, top, leaf.radius, leaf.radius };

            PixelPath path;
            path.addRoundedPolygon(bandCorners(cornersOf(leaf), band), radii);
            canvas.drawPath(path, { PathDrawLayer::Fill(band.color) }, &transform);
        }

        void strokeLeaf(Canvas& canvas, const Matrix3x2& transform, const Leaf& leaf)
        {
            PixelPath path;
            path.addRoundedPolygon(cornersOf(leaf), leaf.radius);
            canvas.drawPath(path, { PathDrawLayer::Stroke(k_outlineColor, k_outlineWidth) }, &transform);
        }

        // A leaf takes its outline before the next covers it, so the front one draws the seam.
        void drawLeaves(Canvas& canvas, const Matrix3x2& transform)
        {
            for (const Band& band : k_backBands)
                fillBand(canvas, transform, k_backLeaf, band);

            strokeLeaf(canvas, transform, k_backLeaf);

            for (const Band& band : k_frontBands)
                fillBand(canvas, transform, k_frontLeaf, band);

            strokeLeaf(canvas, transform, k_frontLeaf);
        }

        // Both edges go down before the sweep, which covers their inner halves.
        void drawBlot(Canvas& canvas, const Matrix3x2& transform)
        {
            PixelPath outline;
            addOutline(outline);
            for (const Drop& drop : k_drops)
                Icons::RowIcons::addCircle(outline, drop.center, drop.radius);

            const float edgeStroke = (k_keylineWidth + k_edgeWidth) * 2.0f;
            const float keylineStroke = k_keylineWidth * 2.0f;
            canvas.drawPath(outline, { PathDrawLayer::Stroke(k_edgeColor, edgeStroke) }, &transform);
            canvas.drawPath(outline, { PathDrawLayer::Stroke(k_keylineColor, keylineStroke) }, &transform);

            canvas.pushClip(outline, &transform);
            drawSweep(canvas, transform);
            canvas.popClip();
        }

        void drawSweep(Canvas& canvas, const Matrix3x2& transform)
        {
            const SweepColors& colors = sweepColors();
            for (std::size_t step = 0; step < colors.size(); ++step)
            {
                const float from = k_sweepStart + k_wedgeAngle * static_cast<float>(step);

                PixelPath wedge;
                wedge.moveTo(k_sweepCenter);
                wedge.lineTo(sweepPoint(from));
                wedge.lineTo(sweepPoint(from + k_wedgeAngle + k_wedgeOverlap));
                wedge.close();
                canvas.drawPath(wedge, { PathDrawLayer::Fill(colors[step]) }, &transform);
            }
        }
    }
}
