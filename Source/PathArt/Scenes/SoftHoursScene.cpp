module ClaFi.PathArt.SoftHoursScene;

import ClaFi.PathArt.Scene;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.PathArt.SceneLayer;
import ClaFi.Core.Graphics.Cpu_Rasterizer;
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
        constexpr float k_pictureWidth{ 750.0f };
        constexpr float k_pictureHeight{ 570.0f };

        struct Composition
        {
            SceneFrame frame;
            FloatRect visible;
            float extraWidth;
        };

        Composition compositionIn(const SceneFrame& frame)
        {
            const float scale = std::min(frame.width / k_pictureWidth, frame.height / k_pictureHeight);
            const float width = frame.width / scale;
            const float height = frame.height / scale;
            const float top = (k_pictureHeight - height) * 0.34f;
            return {
                frame.within(Matrix3x2::Scale(scale) * Matrix3x2::Translation(0, -top)),
                { 0, top, width, top + height },
                width - k_pictureWidth
            };
        }

        PixelPath polygon(std::initializer_list<FloatPoint> corners)
        {
            PixelPath path;
            path.moveTo(*corners.begin());
            for (const FloatPoint point : std::span{ corners.begin() + 1, corners.end() })
            {
                path.lineTo(point);
            }
            path.close();
            return path;
        }

        struct Cubic
        {
            FloatPoint first;
            FloatPoint second;
            FloatPoint end;
        };

        PixelPath curve(const FloatPoint start, std::initializer_list<Cubic> segments)
        {
            PixelPath path;
            path.moveTo(start);
            for (const Cubic& segment : segments)
            {
                path.cubicTo(segment.first, segment.second, segment.end);
            }
            return path;
        }

        PixelPath brushGrain(const int count, const float length, const float seed)
        {
            PixelPath grain;
            for (int i = 0; i < count; ++i)
            {
                const float x = k_pictureWidth * pseudoRandom(i, seed);
                const float y = k_pictureHeight * pseudoRandom(i, seed + 2.17f);
                grain.moveTo(x, y);
                grain.lineTo(x + 0.4f + length * pseudoRandom(i, seed + 3.3f),
                    y - 0.7f * pseudoRandom(i, seed + 0.6f));
            }
            return grain;
        }

        void drawFlecks(const PixelView& view, const PixelPath& grain, const Matrix3x2& toPixels,
            const float width, const Color color)
        {
            const float radius = width * toPixels.getScaleFactor() * 0.5f;
            if (radius <= 0.0f)
            {
                return;
            }
            const auto& commands = grain.commands();
            // brushGrain stores each fleck as a move to its start and a line to its end.
            for (std::size_t i = 0; i < commands.size(); i += 2)
            {
                view.drawShortStroke(toPixels.transform(commands[i].p1),
                    toPixels.transform(commands[i + 1].p1), radius, color);
            }
        }

        void drawGrain(const SceneFrame& frame, const FloatRect& visible)
        {
            static const PixelPath fine = brushGrain(12500, 0.75f, 19.1f);
            static const PixelPath coarse = brushGrain(4600, 2.2f, 9.7f);
            const SceneFrame surface = frame.within(Matrix3x2::Translation(visible.topLeft())
                * Matrix3x2::Scale(visible.width() / k_pictureWidth, visible.height() / k_pictureHeight));
            constexpr Color k_fineColor{ 0x0CE8DAB7 };
            constexpr Color k_coarseColor{ 0x11816857 };
            constexpr float k_fineWidth{ 0.78f };
            constexpr float k_coarseWidth{ 0.72f };
            // A CPU staging view carries the rectangular clip. The path painter also applies its mask.
            if (frame.canvas.backend()->type() == BackendType::Cpu && Cpu::g_rasterBuffers.hasActiveClip)
            {
                strokeShape(surface, fine, SolidColor{ k_fineColor }, k_fineWidth);
                strokeShape(surface, coarse, SolidColor{ k_coarseColor }, k_coarseWidth);
                return;
            }
            const FloatRect bounds = frame.toCanvas.mapRect(visible);
            frame.canvas.stagingDraw(bounds, [&](PixelView view, const Matrix3x2& canvasTransform) {
                if (view.clippedBounds().empty())
                {
                    return;
                }
                const Matrix3x2 toPixels = canvasTransform * surface.toCanvas;
                drawFlecks(view, fine, toPixels, k_fineWidth, k_fineColor);
                drawFlecks(view, coarse, toPixels, k_coarseWidth, k_coarseColor);
            });
        }

        void drawShore(const SceneFrame& frame, const FloatRect& view, const FloatPoint boardCorner)
        {
            const auto across = [boardCorner](const float part) { return std::lerp(boardCorner.x, 475.0f, part); };
            PixelPath land = curve(boardCorner, {
                { boardCorner + FloatPoint{ 13, 0 }, boardCorner + FloatPoint{ 27, 1.3f },
                    boardCorner + FloatPoint{ 40, 2.9f } },
                { { across(0.22f), 168.4f }, { across(0.28f), 170 }, { across(0.40f), 170.6f } },
                { { across(0.51f), 171.3f }, { across(0.58f), 176.2f }, { across(0.65f), 175.1f } },
                { { across(0.71f), 175 }, { across(0.74f), 172.3f }, { across(0.80f), 173.3f } },
                { { across(0.92f), 176.3f }, { 496, 172.2f }, { 530, 173.7f } },
                { { 550, 173.2f }, { 574, 174.6f }, { 600, 173 } }
            });
            land.lineTo({ 568, 171 });
            land.cubicTo({ 558, 171 }, { 548, 167 }, { 538, 168 });
            land.lineTo({ 525, 166 });
            land.lineTo({ 516, 161 });
            land.cubicTo({ 505, 162 }, { 499, 153 }, { 494, 151 });
            static constexpr FloatPoint k_skyline[]{
                { 475, 143 }, { 492, 135 }, { 505, 122 }, { 514, 123 }, { 526, 115 },
                { 535, 115 }, { 539, 109 }, { 550, 109 }, { 566, 103 }, { 579, 102 },
                { 595, 98 }, { 606, 94 }, { 615, 93 }, { 619, 89 }, { 623, 91 },
                { 634, 90 }, { 641, 87 }, { 648, 88 }, { 652, 91 }, { 667, 89 },
                { 683, 94 }, { 695, 94 }, { 700, 89 }, { 714, 86 }, { 725, 83 },
                { 751, 86 }
            };
            for (const FloatPoint point : k_skyline)
            {
                land.lineTo(point);
            }
            land.lineTo({ view.right, 79 });
            land.lineTo({ view.right, 236 });
            land.lineTo({ view.left, 236 });
            land.lineTo({ view.left, boardCorner.y });
            land.close();
            // The sunlit cliff, its reflection and the shore share one painted silhouette.
            fillShape(frame, land, LinearGradient{ { 0, 85 }, { 0, 235 }, {
                { 0, 0xFF8C6D42 }, { 0.10f, 0xFFF0CD7D }, { 0.36f, 0xFFDAA853 },
                { 0.46f, 0xFFE8B654 }, { 0.58f, 0xFFE8B554 }, { 0.61f, 0xFFE9AE4F },
                { 0.66f, 0xFFD28B43 }, { 0.73f, 0xFFAA6B43 }, { 0.82f, 0xEE9B6744 },
                { 0.92f, 0x98906242 }, { 1, 0x00855841 }
            } });
            fillShape(frame, land, RadialGradient{ { 664, 169 }, {}, 108, 23, {
                { 0, 0x5DF7C968 }, { 0.54f, 0x2CEDBD5B }, { 1, 0x00EDBD5B }
            } });
            const PixelPath crest = curve({ view.left, 173 }, {
                { { across(0.05f), 172.8f }, { across(0.23f), 171.4f }, { across(0.40f), 171.5f } },
                { { across(0.50f), 171.9f }, { across(0.58f), 176.9f }, { across(0.65f), 175.6f } },
                { { across(0.72f), 175.1f }, { across(0.75f), 172.5f }, { across(0.80f), 173.7f } },
                { { across(0.89f), 175.1f }, { across(0.94f), 179.6f }, { 483, 181.5f } },
                { { 510, 185.2f }, { 558, 183.7f }, { 609, 192 } }
            });
            PixelPath ridge = crest;
            ridge.lineTo({ 609, 207 });
            ridge.lineTo({ view.left, 207 });
            ridge.close();
            fillShape(frame, ridge, RadialGradient{ { across(0.34f), 172 }, {}, 507 - across(0.34f), 32, {
                { 0, 0xFF594536 }, { 0.48f, 0xF7664934 }, { 0.72f, 0xBF865C3A },
                { 0.90f, 0x5996613C }, { 1, 0x0096613C }
            } });
            fillShape(frame, ridge, RadialGradient{ { across(0.78f), 175 }, {}, 475 - across(0.72f), 12, {
                { 0, 0xCA775337 }, { 0.46f, 0x967D5638 }, { 1, 0x00896040 }
            } });
            strokeShape(frame, crest, LinearGradient::Simple({ across(0.36f), 172 }, { 475, 178 },
                0xA6E2AD62, 0x00E2AD62), 0.65f);
            fillShape(frame, polygon({ { 479, 144 }, { 516, 131 }, { 530, 130 }, { 550, 117 },
                { 566, 119 }, { 574, 117 }, { 591, 109 }, { 608, 100 }, { 629, 102 },
                { 615, 110 }, { 607, 111 }, { 602, 126 }, { 585, 124 },
                { 575, 129 }, { 561, 135 }, { 553, 143 }, { 529, 142 }, { 517, 143 }, { 506, 149 } }),
                LinearGradient::Simple({ 544, 115 }, { 551, 147 }, 0xFFA57E47, 0xFF554C43));
            fillShape(frame, polygon({ { 494, 145 }, { 534, 136 }, { 544, 129 },
                { 556, 132 }, { 578, 120 }, { 574, 130 }, { 553, 141 }, { 530, 145 } }),
                SolidColor{ 0xFFF1D89D });
            fillShape(frame, polygon({ { 494, 151 }, { 553, 145 }, { 575, 135 }, { 592, 132 },
                { 582, 145 }, { 608, 155 }, { 543, 156 }, { 527, 152 } }),
                LinearGradient::Simple({ 547, 137 }, { 544, 158 }, 0xFF7A7365, 0xFF413F40));
            fillShape(frame, polygon({ { 512, 161 }, { 560, 157 }, { 588, 161 }, { 615, 174 },
                { 563, 169 }, { 544, 170 } }), SolidColor{ 0xFF7D7057 });
            fillShape(frame, polygon({ { 483, 149 }, { 542, 150 }, { 572, 145 }, { 559, 152 },
                { 517, 154 } }), SolidColor{ 0xFFEDD6A4 });

            const PixelPath overhang = curve({ 495, 137 }, {
                { { 518, 134 }, { 559, 114 }, { 590, 109 } },
                { { 612, 103 }, { 628, 103 }, { 649, 97 } },
                { { 638, 105 }, { 630, 102 }, { 624, 110 } },
                { { 618, 113 }, { 614, 109 }, { 609, 116 } },
                { { 601, 118 }, { 597, 122 }, { 586, 121 } },
                { { 574, 121 }, { 560, 136 }, { 550, 131 } },
                { { 539, 131 }, { 520, 143 }, { 513, 138 } },
                { { 508, 136 }, { 499, 142 }, { 495, 137 } }
            });
            fillShape(frame, overhang, LinearGradient::Simple({ 568, 111 }, { 571, 130 },
                0xBE957342, 0xFF4C4138));
            fillShape(frame, polygon({ { 594, 115 }, { 607, 110 }, { 620, 107 }, { 616, 114 },
                { 608, 118 }, { 605, 126 }, { 599, 128 }, { 587, 148 }, { 588, 138 } }),
                LinearGradient::Simple({ 599, 111 }, { 607, 139 }, 0xFF564433, 0xFFB29360));
            fillShape(frame, polygon({ { 626, 104 }, { 636, 102 }, { 631, 110 }, { 631, 116 },
                { 625, 119 }, { 621, 128 }, { 612, 138 }, { 619, 121 } }),
                LinearGradient::Simple({ 622, 110 }, { 632, 114 }, 0xFFFCE5B1, 0xFFD99C4D));
            fillShape(frame, polygon({ { 642, 101 }, { 647, 98 }, { 644, 104 }, { 644, 111 },
                { 639, 117 }, { 641, 108 } }), SolidColor{ 0xC68E693B });
            fillShape(frame, polygon({ { 652, 98 }, { 657, 97 }, { 655, 105 }, { 650, 111 } }),
                LinearGradient::Simple({ 653, 98 }, { 655, 110 }, 0xFF805D39, 0xFFF9D698));
            const PixelPath cleft = curve({ 703, 89 }, {
                { { 698, 94 }, { 706, 101 }, { 694, 107 } },
                { { 689, 110 }, { 698, 110 }, { 694, 113 } },
                { { 683, 119 }, { 688, 136 }, { 669, 156 } },
                { { 677, 143 }, { 677, 124 }, { 685, 115 } },
                { { 689, 109 }, { 682, 112 }, { 688, 105 } },
                { { 696, 100 }, { 686, 92 }, { 703, 89 } }
            });
            fillShape(frame, cleft, LinearGradient::Simple({ 689, 102 }, { 681, 154 },
                0xFF644832, 0xB99B673A));
            fillShape(frame, polygon({ { 501, 143 }, { 514, 136 }, { 521, 138 }, { 517, 142 },
                { 531, 139 }, { 527, 144 }, { 518, 145 } }), SolidColor{ 0xFFC8BA96 });
            fillShape(frame, polygon({ { 539, 147 }, { 551, 142 }, { 560, 142 }, { 566, 140 },
                { 562, 145 }, { 553, 147 } }), SolidColor{ 0xFFE5C88D });
            fillShape(frame, polygon({ { 568, 141 }, { 582, 136 }, { 591, 128 }, { 597, 126 },
                { 590, 138 }, { 581, 144 } }), SolidColor{ 0xFFB3A17D });
            fillShape(frame, polygon({ { 583, 155 }, { 596, 146 }, { 603, 135 }, { 609, 132 },
                { 604, 144 }, { 598, 152 }, { 606, 157 } }), SolidColor{ 0xFF8C7A59 });
            const PixelPath inlet = polygon({ { 476, 146 }, { 497, 149 }, { 532, 149 },
                { 550, 152 }, { 578, 151 }, { 587, 156 }, { 611, 156 }, { 625, 152 },
                { 636, 151 }, { 636, 172 }, { 586, 172 }, { 553, 170 },
                { 522, 168 }, { 502, 158 } });
            fillShape(frame, inlet, LinearGradient{ { 502, 149 }, { 613, 157 }, {
                { 0, 0xFF81949C }, { 0.44f, 0xFFC1B8A0 }, { 0.75f, 0xD4AA976E },
                { 1, 0x00D1A353 }
            } });
            fillShape(frame, curve({ 481, 146.2f }, {
                { { 493, 148 }, { 501, 151 }, { 511, 150.4f } },
                { { 526, 152.2f }, { 542, 149.9f }, { 550, 151 } },
                { { 559, 151.3f }, { 563, 155.2f }, { 569, 153.9f } },
                { { 575, 154.4f }, { 579, 153.1f }, { 585, 153.8f } },
                { { 581, 155 }, { 577, 156.5f }, { 582, 157.2f } },
                { { 585, 159 }, { 594, 157.2f }, { 599, 160 } },
                { { 592, 160.9f }, { 586, 160.1f }, { 580, 161 } },
                { { 567, 159.3f }, { 560, 156.6f }, { 550, 156.8f } },
                { { 533, 155.4f }, { 521, 153.3f }, { 511, 155.6f } },
                { { 506, 156.3f }, { 506, 153.4f }, { 501, 152.3f } },
                { { 495, 149.8f }, { 487, 149.1f }, { 481, 146.2f } }
            }),
                LinearGradient::Simple({ 542, 149 }, { 540, 167 }, 0xFF343A40, 0xB595886D));
            fillShape(frame, curve({ 669, 156 }, {
                { { 672, 156 }, { 677, 152 }, { 680, 149 } },
                { { 678, 153 }, { 675, 155 }, { 674, 157 } },
                { { 677, 161 }, { 681, 164 }, { 684, 169 } },
                { { 678, 166 }, { 672, 161 }, { 669, 156 } }
            }), LinearGradient::Simple({ 673, 155 }, { 682, 169 }, 0xAE986A39, 0x00986A39));
            fillShape(frame, curve({ 587, 153 }, {
                { { 584, 157 }, { 592, 159 }, { 594, 162 } },
                { { 593, 163 }, { 598, 164 }, { 596, 165 } },
                { { 599, 168.3f }, { 599, 169.9f }, { 601.4f, 168.1f } },
                { { 603.8f, 167.7f }, { 604.2f, 171.2f }, { 606, 172.6f } },
                { { 599, 173 }, { 589, 171 }, { 579, 170 } },
                { { 566, 168 }, { 551, 167 }, { 541, 163 } },
                { { 557, 163 }, { 576, 164 }, { 587, 153 } }
            }), LinearGradient::Simple({ 556, 159 }, { 600, 171 }, 0x227A7768, 0xDD55483B));
            fillShape(frame, curve({ 496, 149.6f }, {
                { { 499, 150.3f }, { 505.5f, 149.8f }, { 508, 151.6f } },
                { { 505.1f, 151.7f }, { 504, 151.6f }, { 504.6f, 153.4f } },
                { { 507, 156.7f }, { 512, 159.6f }, { 514.2f, 161.7f } },
                { { 506, 158.7f }, { 503.8f, 157 }, { 501.4f, 154.3f } },
                { { 500, 152 }, { 498, 151.3f }, { 496, 149.6f } }
            }), LinearGradient::Simple({ 500, 150 }, { 512, 161 }, 0xDD3F4243, 0x48635C4C));
            fillShape(frame, curve({ 612, 139 }, {
                { { 607, 148 }, { 603.2f, 151.3f }, { 602, 154.4f } },
                { { 604, 157.1f }, { 608, 161.2f }, { 609.5f, 165.4f } },
                { { 606.5f, 161.7f }, { 603, 160.1f }, { 599.8f, 155.2f } },
                { { 599.2f, 153 }, { 607, 145.6f }, { 612, 139 } }
            }), LinearGradient::Simple({ 606, 147 }, { 605, 166 }, 0x827F6037, 0x00A8783C));
            const PixelPath spur = curve({ 714, 152 }, {
                { { 721, 149 }, { 723, 144 }, { 726, 141 } },
                { { 732, 137 }, { 730, 134 }, { 736, 128 } },
                { { 740, 125 }, { 742, 121 }, { 746, 118 } },
                { { 745, 128 }, { 749, 143 }, { 747, 154 } },
                { { 735, 156 }, { 721, 154 }, { 714, 152 } }
            });
            fillShape(frame, spur, LinearGradient{ { 715, 147 }, { 744, 148 }, {
                { 0, 0xA3A48551 }, { 0.35f, 0x80BCA26C }, { 0.61f, 0x59F2CE82 },
                { 1, 0x00EBC785 }
            } });
            fillShape(frame, curve({ 699, 154.4f }, {
                { { 711, 153.3f }, { 727, 153 }, { 737, 154.3f } },
                { { 734, 155.5f }, { 729, 156.2f }, { 731, 158.5f } },
                { { 724, 158.4f }, { 721, 156.2f }, { 716, 156.9f } },
                { { 709, 157.4f }, { 702, 155.7f }, { 699, 154.4f } }
            }), LinearGradient::Simple({ 0, 154.4f }, { 0, 158.4f }, 0x9D7B8070, 0x007B8070));
            const PixelPath shelf = curve({ 698.8f, 154.1f }, {
                { { 700.6f, 153.4f }, { 702.3f, 151.5f }, { 704.5f, 151.3f } },
                { { 707, 151.1f }, { 706.7f, 149.1f }, { 709.3f, 148.6f } },
                { { 712.5f, 148.2f }, { 716.8f, 149.6f }, { 719.2f, 148.7f } },
                { { 724, 145.2f }, { 730.6f, 147.3f }, { 737.5f, 144.7f } },
                { { 736.3f, 149 }, { 738.2f, 152.3f }, { 740, 154.2f } },
                { { 728, 155.6f }, { 720.3f, 154.6f }, { 714, 155.2f } },
                { { 708, 155.5f }, { 702.1f, 154.7f }, { 698.8f, 154.1f } }
            });
            fillShape(frame, shelf, LinearGradient{ { 699, 154 }, { 740, 151 }, {
                { 0, 0xFF796849 }, { 0.21f, 0xFF888A7D }, { 0.48f, 0xFFA5AEA5 },
                { 0.75f, 0xBFB9AD89 }, { 1, 0x00CCA461 }
            } });
            fillShape(frame, polygon({ { 702.2f, 152.6f }, { 706.3f, 151.1f }, { 709.3f, 148.6f },
                { 714.2f, 148.7f }, { 719.2f, 148.9f }, { 724.2f, 146.8f }, { 730, 146.5f },
                { 726.8f, 149 }, { 721.4f, 150.1f }, { 718.7f, 151.6f }, { 709.6f, 151.4f } }),
                LinearGradient::Simple({ 705, 152 }, { 730, 147 }, 0xCAC7C6B6, 0xD9EDCD91));
            fillShape(frame, polygon({ { 703.2f, 152.5f }, { 709.6f, 151.4f }, { 713.5f, 151.5f },
                { 711, 152.6f }, { 709.9f, 154.9f }, { 704.6f, 154.6f } }),
                LinearGradient::Simple({ 705, 153 }, { 713, 153 }, 0x7C585B50, 0x00585B50));
            strokeShape(frame, curve({ 481, 146 }, {
                { { 502, 148 }, { 524, 147 }, { 545, 148 } }
            }), SolidColor{ 0xC8F6E8BA }, 0.8f);
            drawSegment(frame, { 530, 160 }, { 557, 160.4f }, SolidColor{ 0xB2D8D8C4 }, 0.65f);
            fillShape(frame, curve({ 610, 177.4f }, {
                { { 614, 176.8f }, { 621, 177 }, { 626, 176.9f } },
                { { 625, 178.7f }, { 620, 178.8f }, { 617, 178.4f } },
                { { 613, 178.3f }, { 611, 178 }, { 610, 177.4f } }
            }), LinearGradient::Simple({ 610, 177 }, { 625, 178 }, 0xAA775335, 0xFF513C31));
            fillOval(frame, { 626, 176.9f }, 2.4f, 1.3f,
                LinearGradient::Simple({ 624, 177.7f }, { 627, 176.2f }, 0xFFB18D56, 0xFFFFEDBE));
            fillOval(frame, { 626.7f, 176.5f }, 1.3f, 0.85f, SolidColor{ 0xFFFFEEC6 });
        }

        void drawTree(const SceneFrame& frame, const float left)
        {
            fillShape(frame, polygon({ { left, 287 }, { 63, 282 }, { 91, 289 },
                { 50, 298 }, { left, 311 } }), SolidColor{ 0xC02D252D });
            PixelPath wood = curve({ 29, 301 }, {
                { { 41, 293 }, { 53, 287 }, { 55, 274 } },
                { { 69, 238 }, { 79, 198 }, { 80, 163 } },
                { { 84, 126 }, { 81, 69 }, { 84, 47 } },
                { { 85, 40 }, { 95, 37 }, { 105, 40 } },
                { { 109, 46 }, { 102, 60 }, { 104, 77 } },
                { { 104, 116 }, { 108, 142 }, { 114, 145 } },
                { { 133, 145 }, { 177, 127 }, { 190, 117 } },
                { { 192, 106 }, { 196, 98 }, { 204, 93 } },
                { { 215, 86 }, { 220, 81 }, { 225, 78 } },
                { { 217, 91 }, { 197, 98 }, { 198, 113 } },
                { { 202, 114 }, { 205, 117 }, { 203, 121 } },
                { { 180, 125 }, { 144, 150 }, { 111, 161 } },
                { { 98, 165 }, { 108, 188 }, { 97, 210 } },
                { { 90, 242 }, { 82, 274 }, { 89, 289 } },
                { { 84, 296 }, { 53, 288 }, { 29, 301 } }
            });
            wood.close();
            fillShape(frame, wood, LinearGradient{ { 66, 141 }, { 109, 144 }, {
                { 0, 0xFF302929 }, { 0.27f, 0xFF544D41 }, { 0.48f, 0xFF939079 },
                { 0.62f, 0xFFD2BC8B }, { 0.78f, 0xFF817860 }, { 1, 0xFF4F4637 }
            } });
            {
                const ScopedCanvasClip clipScope{ frame.canvas, wood, &frame.toCanvas };
                const SceneFrame trunk = frame.within(Matrix3x2::Translation(81, 229)
                    * Matrix3x2::Rotation(0.20f));
                fillOval(trunk, { -6, 0 }, 13, 81, RadialGradient{ {}, {}, 13, 81, {
                    { 0, 0xC3352D30 }, { 0.52f, 0xA13B3234 }, { 1, 0x003B3234 }
                } });
                fillOval(trunk, { 7, 5 }, 6.5f, 72, RadialGradient{ {}, {}, 6.5f, 72, {
                    { 0, 0x9AE4DABA }, { 0.57f, 0x61D7CBA9 }, { 1, 0x00D7CBA9 }
                } });
            }
            strokeShape(frame, curve({ 38, 297 }, {
                { { 48, 287 }, { 64, 293 }, { 68, 278 } },
                { { 70, 250 }, { 87, 219 }, { 88, 189 } },
                { { 89, 148 }, { 92, 103 }, { 92, 53 } }
            }), LinearGradient{ { 0, 55 }, { 0, 296 }, {
                { 0, 0xA0D8C797 }, { 0.46f, 0x8BCDBE96 }, { 0.69f, 0x33C1B59A },
                { 0.86f, 0x56CFC5A8 }, { 1, 0xB8D8C797 }
            } }, 1.7f);
            strokeShape(frame, curve({ 86, 288 }, {
                { { 74, 283 }, { 88, 240 }, { 93, 215 } },
                { { 101, 191 }, { 92, 165 }, { 105, 158 } },
                { { 138, 147 }, { 163, 138 }, { 184, 125 } }
            }), LinearGradient::Simple({ 91, 266 }, { 118, 144 }, 0x66B5A789, 0xD2AC9B73), 2);
            strokeShape(frame, curve({ 110, 149 }, {
                { { 150, 144 }, { 175, 123 }, { 198, 117 } }
            }), SolidColor{ 0xFFBCAA82 }, 2);
            fillShape(frame, polygon({ { 84, 46 }, { 89, 41 }, { 102, 39 }, { 104, 46 },
                { 100, 55 }, { 96, 50 }, { 92, 58 }, { 90, 50 } }), SolidColor{ 0xFF40353A });
            for (int i = 0; i < 18; ++i)
            {
                const float along = pseudoRandom(i, 2.5f);
                const float y = 60 + 203 * along;
                const float x = 87 + 12 * pseudoRandom(i, 6.1f) - 23 * along * along * along;
                const float length = 3 + 15 * pseudoRandom(i, 4.7f);
                strokeShape(frame, curve({ x, y }, {
                    { { x + 1, y + 4 }, { x - along * 2, y + length }, { x - along * 3, y + length + 2 } }
                }), SolidColor{ 0x7181745F }, 0.85f);
            }
        }

        SceneFrame copperCaseFrame(const SceneFrame& frame)
        {
            return frame.within(Matrix3x2::Translation(62, 448) * Matrix3x2::Rotation(-0.64f));
        }

        void drawCrown(const SceneFrame& frame, const FloatPoint at, const float angle,
            const float size, const Color metal, const float heightScale = 1)
        {
            const SceneFrame crown = frame.within(Matrix3x2::Translation(at)
                * Matrix3x2::Rotation(angle) * Matrix3x2::Scale(size, size * heightScale));
            fillBox(crown, { -3, -3, 3, 6 }, SolidColor{ metal });
            const LinearGradient knurl{ { -8, -3 }, { 8, 1 }, {
                { 0, 0xFF493C31 }, { 0.28f, metal }, { 0.50f, 0xFFFFECB0 },
                { 0.78f, metal }, { 1, 0xFF48362C }
            } };
            PixelPath knob;
            knob.addCubicEllipse({ 0, -5 }, 9, 6);
            fillShape(crown, knob, knurl);
            for (int i = -3; i <= 3; ++i)
            {
                const float x = static_cast<float>(i) * 2;
                strokeShape(crown, curve({ x, -9 }, {
                    { { x - 2, -7 }, { x - 2, -3 }, { x, -1 } }
                }), SolidColor{ 0xAC493A30 }, 0.85f);
            }
        }

        void drawCopperCase(const SceneFrame& ledge)
        {
            const SceneFrame frame = copperCaseFrame(ledge);
            fillOval(frame, { -6, 2 }, 64, 43, SolidColor{ 0x92503229 });
            drawCrown(frame, { 61, -3 }, 1.5f, 1.2f, 0xFFE58948);
            PixelPath lid;
            lid.addCubicEllipse({}, 62, 42);
            fillShape(frame, lid, LinearGradient{ { -28, -42 }, { 22, 43 }, {
                { 0, 0xFF5F2D23 }, { 0.19f, 0xFFE08449 }, { 0.37f, 0xFFFFBF64 },
                { 0.62f, 0xFFB84C32 }, { 0.9f, 0xFF813D2A }, { 1, 0xFFF3A057 }
            } });
            PixelPath enamel;
            enamel.addCubicEllipse({ 0, -2 }, 57, 37);
            fillShape(frame, enamel, RadialGradient{ { -16, -17 }, {}, 79, 63, {
                { 0, 0xFFF39D51 }, { 0.50f, 0xFFE8793E }, { 0.86f, 0xFFBE492E },
                { 1, 0xFF863529 }
            } });
            strokeShape(frame, enamel, SolidColor{ 0xB2FFD27D }, 1.4f);
            strokeShape(frame, curve({ -48, -18 }, {
                { { -28, -38 }, { 19, -42 }, { 42, -21 } }
            }), SolidColor{ 0xABFFE0A3 }, 1.8f);
            strokeShape(frame, curve({ 37, 28 }, {
                { { 48, 23 }, { 55, 13 }, { 55, 7 } }
            }), SolidColor{ 0xFFFAAE5D }, 1.65f);
            fillOval(frame, { 47, 20 }, 2.2f, 1.1f, SolidColor{ 0xFFFFE7B9 });
        }

        constexpr float ledgeEdgeX(const float y)
        {
            return 242 - (y - 267) * 0.48f;
        }

        PixelPath ledgeOutline(const float left, const float bottom)
        {
            return polygon({ { left, 263 }, { 242, 267 }, { 246, 460 },
                { 246 - (bottom - 460) * 0.53f, bottom }, { left, bottom } });
        }

        void drawLedge(const SceneFrame& frame, const float left, const float bottom)
        {
            const float front = ledgeEdgeX(bottom);
            fillShape(frame, ledgeOutline(left, bottom),
                LinearGradient::Simple({ 133, 467 }, { 251, 478 }, 0xFFBD7B3D, 0xFF6D432E));
            PixelPath endGrain;
            for (int i = 0; i < 230; ++i)
            {
                const float y = 280 + 280 * pseudoRandom(i, 1.7f);
                const float edge = ledgeEdgeX(y);
                const float width = std::min((y - 267) * 0.48f, 86.0f);
                const float x = edge + width * pseudoRandom(i, 3.6f);
                const float length = 2 + 10 * pseudoRandom(i, 4.9f);
                endGrain.moveTo(x, y);
                endGrain.lineTo(x - 0.46f * length, y + length);
            }
            strokeShape(frame, endGrain, SolidColor{ 0x28714B31 }, 0.7f);
            const PixelPath top = polygon({ { left, 263 }, { 242, 267 }, { front, bottom },
                { left, bottom } });
            fillShape(frame, top, LinearGradient{ { -10, 256 }, { 215, 522 }, {
                { 0, 0xFFC68C52 }, { 0.27f, 0xFFAF6B3F }, { 0.7f, 0xFF925835 },
                { 1, 0xFFAE703F }
            } });
            drawSegment(frame, { left, 263 }, { 241, 267 },
                LinearGradient::Simple({ 47, 263 }, { 167, 266 }, 0x628D5B41, 0xFFE4AD69), 1.35f);
            drawSegment(frame, { 241, 268 }, { front, bottom }, SolidColor{ 0xC7E3A564 }, 1.4f);
            PixelPath grain;
            for (int i = 0; i < 285; ++i)
            {
                const float y = 270 + 299 * pseudoRandom(i, 3.2f);
                const float edge = ledgeEdgeX(y);
                const float x = left + (edge - left - 10) * pseudoRandom(i, 7.1f);
                grain.moveTo(x, y);
                grain.lineTo(x + 1 + 9 * pseudoRandom(i, 1.4f), y - 0.9f);
            }
            strokeShape(frame, grain, SolidColor{ 0x32E4BA7C }, 0.8f);
            PixelPath shade = curve({ left, 442 }, {
                { { -2, 440 }, { 24, 417 }, { 52, 405 } },
                { { 79, 390 }, { 104, 397 }, { 127, 387 } },
                { { 150, 376 }, { 181, 376 }, { 189, 377 } }
            });
            shade.lineTo(front, bottom);
            shade.lineTo(left, bottom);
            shade.close();
            fillShape(frame, shade, LinearGradient{ { 108, 383 }, { 129, 494 }, {
                { 0, 0xA65D382D }, { 0.23f, 0xE74B3030 }, { 1, 0xF1372A2B }
            } });
            drawTree(frame, left);
            drawCopperCase(frame);
        }

        void drawEyelid(const SceneFrame& frame)
        {
            const FloatPoint top{ 362, 365 };
            PixelPath lid;
            lid.moveTo(top);
            PixelPath lashes;
            for (int i = 0; i <= 34; ++i)
            {
                const float along = static_cast<float>(i) / 34.0f;
                const FloatPoint root{
                    top.x - 5 * smoothStep(0, 0.32f, along) + 20 * smoothStep(0.34f, 0.71f, along)
                        - 2.5f * smoothStep(0.74f, 1, along),
                    top.y + 92 * along
                };
                if (i > 0)
                {
                    lid.lineTo(root);
                }
                const float fan = smoothStep(0, 0.83f, along);
                const float arch = std::sin(0.5f * k_2Pi * along);
                const float length = 0.86f + 0.14f * pseudoRandom(i, 2.1f);
                const float reach = (14 + 39 * fan + 9 * arch - 18 * smoothStep(0.83f, 1, along)) * length;
                const float rise = (16 * (1 - along) + 16 * arch - 4 * fan) * length;
                const FloatPoint tip{ root.x + reach, root.y - rise };
                const FloatPoint bend{ root.x + reach * (0.12f + 0.16f * fan), root.y - 9 };
                const FloatPoint curl{ tip.x - reach * 0.28f, tip.y + 3 - 13 * fan };
                const float thickness = 0.45f + 1.35f * fan;
                lashes.moveTo(root);
                lashes.cubicTo(bend, curl, tip);
                lashes.cubicTo(curl + FloatPoint{ 0, thickness * 0.25f },
                    bend + FloatPoint{ 0, thickness }, root + FloatPoint{ 0, thickness });
                lashes.close();
            }
            strokeShape(frame, lid, LinearGradient{ top, { 375, 457 }, {
                { 0, 0x00745A49 }, { 0.30f, 0x996D5140 }, { 0.76f, 0xC06B503E }, { 1, 0x707E604B }
            } }, 1.9f);
            lid.cubicTo({ 389, 455 }, { 401, 450 }, { 408, 437 });
            lid.cubicTo({ 424, 426 }, { 445, 425 }, { 451, 405 });
            lid.cubicTo({ 449, 387 }, { 422, 361 }, { 395, 355 });
            lid.cubicTo({ 378, 350 }, { 365, 351 }, top);
            lid.close();
            fillShape(frame, lid, RadialGradient{ { 367, 422 }, {}, 64, 77, {
                { 0, 0xC0B09174 }, { 0.50f, 0x99DCC1A0 }, { 1, 0x00EEDDCA }
            } });
            fillShape(frame, lashes, LinearGradient{ { 364, 409 }, { 419, 389 }, {
                { 0, 0xF064493C }, { 0.42f, 0xDA88664F }, { 1, 0x409E7C5F }
            } });
        }

        PixelPath sleeperOutline()
        {
            PixelPath skin = curve({ 646, 319 }, {
                { { 607, 324 }, { 563, 323 }, { 526, 306 } },
                { { 500, 295 }, { 491, 281 }, { 471, 293 } },
                { { 457, 304 }, { 447, 315 }, { 427, 319 } },
                { { 409, 325 }, { 392, 322 }, { 377, 328 } },
                { { 364, 331 }, { 358, 343 }, { 347, 350 } },
                { { 334, 360 }, { 319, 366 }, { 313, 384 } },
                { { 298, 412 }, { 295, 444 }, { 318, 462 } },
                { { 339, 477 }, { 365, 475 }, { 390, 496 } },
                { { 407, 509 }, { 407, 488 }, { 400, 476 } },
                { { 398, 466 }, { 397, 458 }, { 406, 457 } },
                { { 423, 454 }, { 433, 460 }, { 442, 469 } },
                { { 449, 457 }, { 412, 447 }, { 408, 437 } },
                { { 420, 427 }, { 447, 426 }, { 454, 413 } },
                { { 463, 399 }, { 481, 420 }, { 491, 408 } },
                { { 502, 397 }, { 489, 369 }, { 506, 358 } },
                { { 532, 340 }, { 568, 368 }, { 623, 337 } },
                { { 631, 334 }, { 639, 330 }, { 653, 325 } },
                { { 632, 328 }, { 643, 323 }, { 646, 319 } }
            });
            skin.close();
            return skin;
        }

        void drawSleeper(const SceneFrame& frame, const PixelPath& skin)
        {
            fillShape(frame, skin, LinearGradient{ { 301, 401 }, { 651, 371 }, {
                { 0, 0xFF806B63 }, { 0.12f, 0xFFF0DECE }, { 0.29f, 0xFFF4E8D4 },
                { 0.43f, 0xFFE1CDBD }, { 0.52f, 0xFFA18577 }, { 0.59f, 0xFFE6D7CB },
                { 0.74f, 0xFFD3BFA8 }, { 0.90f, 0xFF8A7261 }, { 1, 0x35524541 }
            } });
            fillShape(frame, skin, RadialGradient{ { 547, 357 }, {}, 99, 32, {
                { 0, 0xF34F3F39 }, { 0.39f, 0xC0866C59 }, { 0.77f, 0x40B29C87 },
                { 1, 0x00D4C3B4 }
            } });
            fillShape(frame, skin, RadialGradient{ { 362, 363 }, {}, 57, 92, {
                { 0, 0xD4F5EBEB }, { 0.56f, 0x8CF6ECDF }, { 1, 0x00E8D4C0 }
            } });
            fillShape(frame, skin, RadialGradient{ { 442, 368 }, {}, 32, 28, {
                { 0, 0xD6675149 }, { 0.48f, 0x82886B5C }, { 1, 0x00A78D7B }
            } });
            fillShape(frame, skin, RadialGradient{ { 387, 492 }, {}, 39, 25, {
                { 0, 0xCF8B7463 }, { 0.60f, 0x77B99D84 }, { 1, 0x00D8C0A7 }
            } });
            fillShape(frame, skin, RadialGradient{ { 298, 431 }, {}, 52, 79, {
                { 0, 0xC666544F }, { 0.31f, 0xA77F6960 }, { 0.62f, 0x559B8374 },
                { 0.85f, 0x19B49B87 }, { 1, 0x00C7B09B }
            } });
            fillShape(frame, skin, RadialGradient{ { 346, 482 }, {}, 64, 28, {
                { 0, 0xA4756057 }, { 0.47f, 0x85897565 }, { 0.78f, 0x32A78F7B },
                { 1, 0x00BCA38B }
            } });
            strokeShape(frame, curve({ 401, 484 }, {
                { { 398, 476 }, { 394, 462 }, { 403, 457 } }
            }), LinearGradient::Simple({ 398, 457 }, { 401, 487 }, 0xCFFFF0C9, 0x19CCB59A), 1.9f);
            strokeShape(frame, curve({ 450, 414 }, {
                { { 466, 397 }, { 486, 420 }, { 492, 403 } }
            }), LinearGradient::Simple({ 450, 415 }, { 492, 404 }, 0x73D8BD9C, 0xEAFFF0CE), 1.7f);
            drawEyelid(frame);
            const PixelPath tongue = curve({ 397, 465 }, {
                { { 404, 454 }, { 419, 455 }, { 430, 467 } },
                { { 437, 471 }, { 444, 465 }, { 446, 469 } },
                { { 445, 482 }, { 426, 485 }, { 411, 478 } }
            });
            fillShape(frame, tongue, LinearGradient{ { 422, 456 }, { 419, 482 }, {
                { 0, 0xFF524240 }, { 0.22f, 0xFFA68D67 }, { 0.45f, 0xFF837252 },
                { 0.62f, 0xFF704B36 }, { 0.81f, 0xFFD0A466 }, { 1, 0xFFA47C51 }
            } });
            fillShape(frame, tongue, RadialGradient{ { 419, 470 }, {}, 18, 7, {
                { 0, 0xCC795044 }, { 1, 0x0093664E }
            } });
            strokeShape(frame, curve({ 404, 463 }, {
                { { 408, 460 }, { 414, 462 }, { 419, 466 } }
            }), LinearGradient::Simple({ 405, 461 }, { 420, 466 }, 0xA1F0D7A1, 0x16C2AA80), 1.2f);
            const PixelPath cheekFold = curve({ 330, 404 }, {
                { { 328, 417 }, { 325, 424 }, { 332, 431 } },
                { { 341, 438 }, { 334, 443 }, { 347, 452 } },
                { { 343, 444 }, { 345, 439 }, { 338, 433 } },
                { { 331, 427 }, { 328, 424 }, { 330, 404 } }
            });
            fillShape(frame, cheekFold, LinearGradient{ { 328, 407 }, { 347, 451 }, {
                { 0, 0x007E6856 }, { 0.45f, 0xBE9A795F }, { 0.73f, 0xDBB48855 }, { 1, 0x407D6352 }
            } });
            strokeShape(frame, curve({ 324, 419 }, {
                { { 322, 437 }, { 331, 433 }, { 333, 446 } },
                { { 334, 452 }, { 340, 454 }, { 344, 456 } }
            }), LinearGradient::Simple({ 325, 422 }, { 341, 455 }, 0x46BCA287, 0xC1D7AA71), 1.1f);
            strokeShape(frame, curve({ 330, 427 }, {
                { { 334, 435 }, { 340, 433 }, { 341, 444 } }
            }), SolidColor{ 0xB9F9E7BA }, 0.95f);
        }

        struct AntEllipse
        {
            FloatPoint center;
            float radiusX;
            float radiusY;
        };

        void fillAntEllipses(const SceneFrame& frame, const std::span<const AntEllipse> ellipses,
            Color color)
        {
            if (frame.canvas.backend()->type() == BackendType::Direct2D)
            {
                const ScopedCanvasTransform transform{ frame.canvas, frame.toCanvas };
                // Apply the shadow's opacity once where the body segments overlap.
                const ScopedCanvasOpacity opacity{ frame.canvas, color.opacity() };
                color = color.fullyOpaque();
                for (const AntEllipse& ellipse : ellipses)
                {
                    frame.canvas.fillEllipse(ellipse.center, ellipse.radiusX, ellipse.radiusY, color);
                }
                return;
            }
            PixelPath path;
            for (const AntEllipse& ellipse : ellipses)
            {
                path.addCubicEllipse(ellipse.center, ellipse.radiusX, ellipse.radiusY);
            }
            fillShape(frame, path, SolidColor{ color });
        }

        void drawAnts(const SceneFrame& ledge, const float phase)
        {
            const SceneFrame caseFrame = copperCaseFrame(ledge);
            constexpr int k_antCount{ 46 };
            std::array<AntEllipse, 3 * k_antCount> bodies;
            std::array<AntEllipse, k_antCount> glints;
            PixelPath legs;
            for (int i = 0; i < k_antCount; ++i)
            {
                const float route = phase + k_2Pi * pseudoRandom(i, 1.2f);
                const float cross = 2 * phase + k_2Pi * pseudoRandom(i, 4.1f);
                const float radius = 5 + 44 * pseudoRandom(i, 2.8f);
                const FloatPoint at = { 2 + radius * std::cos(route),
                    radius * (0.46f * std::sin(route) + 0.13f * std::sin(cross)) };
                const float heading = std::atan2(0.46f * std::cos(route) + 0.26f * std::cos(cross),
                    -std::sin(route));
                const float size = 0.65f + 0.45f * pseudoRandom(i, 3.8f);
                const auto onCase = [&](const float x, const float y) {
                    return at + rotated({ x * size, y * size }, heading);
                };
                bodies[3 * i] = { onCase(-1.7f, 0), 1.43f * size, 1.23f * size };
                bodies[3 * i + 1] = { at, 0.78f * size, 0.78f * size };
                bodies[3 * i + 2] = { onCase(1.35f, 0), 0.98f * size, 0.93f * size };
                glints[i] = { onCase(-1.6f, -0.45f), 0.52f * size, 0.31f * size };
                const float stride = 0.67f * std::sin(phase * 31 + static_cast<float>(i));
                for (const float side : { -1.0f, 1.0f })
                {
                    for (int leg = -1; leg <= 1; ++leg)
                    {
                        const float x = static_cast<float>(leg);
                        legs.moveTo(onCase(x * 0.5f, 0));
                        legs.lineTo(onCase(x * 1.4f + stride * side, 1.65f * side));
                        legs.lineTo(onCase(x * 2.2f - 0.4f, 2.5f * side));
                    }
                }
            }
            const SceneFrame shadow = caseFrame.within(Matrix3x2::Translation(-1.6f, 1.0f));
            fillAntEllipses(shadow, bodies, 0x805B342A);
            strokeShape(caseFrame, legs, SolidColor{ 0xDE3D2C28 }, 0.54f);
            fillAntEllipses(caseFrame, bodies, 0xFF29262A);
            fillAntEllipses(caseFrame, glints, 0xDBD4B08B);
        }

        using HourPositions = std::array<FloatPoint, 12>;

        struct FoldAcrossDial
        {
            float lowerHour;
            float upperHour;
        };

        struct Watch
        {
            FloatPoint pivot;
            HourPositions hours;
            float foldHeight;
            float hemHeight;
            float bezelWidth;
            float numeralHeight;
            bool brass;
            int firstNumeral{ 1 };
            int lastNumeral{ 12 };
            bool wrapsOverBranch{};
            std::optional<FoldAcrossDial> crease{};
        };

        constexpr Watch k_ledgeWatch{
            { 194, 347 },
            {{ { 151, 309 }, { 184, 308 }, { 210, 314 }, { 223, 333 },
                { 227, 373 }, { 225, 425 }, { 203, 486 }, { 184, 443 },
                { 177, 381 }, { 115, 365 }, { 97, 342 }, { 113, 320 } }},
            350, 486, 5.3f, 9.5f, true
        };
        constexpr Watch k_branchWatch{
            { 276, 145 },
            {{ { 250, 118 }, { 263, 116 }, { 280, 114 }, { 298, 113 },
                { 305, 137 }, { 301, 175 }, { 286, 229 }, { 266, 208 },
                { 256, 186 }, { 257, 157 }, { 255, 132 }, { 253, 120 } }},
            125, 229, 3.0f, 6.9f, false, 2, 7, true
        };
        constexpr Watch k_sleepersWatch{
            { 409, 339 },
            {{ { 396, 326 }, { 409, 328 }, { 432, 315 }, { 445, 318 },
                { 454, 335 }, { 457, 353 }, { 451, 368 }, { 429, 368 },
                { 405, 350 }, { 383, 341 }, { 358, 344 }, { 366, 327 } }},
            332, 368, 3.0f, 5.6f, false, 1, 12, false, FoldAcrossDial{ 8.65f, 2.55f }
        };

        float overhangWeight(const Watch& watch, const FloatPoint point)
        {
            if (watch.brass)
            {
                const FloatPoint hem = watch.hours[6];
                return smoothStep(0, hem.x - ledgeEdgeX(hem.y), point.x - ledgeEdgeX(point.y));
            }
            return smoothStep(watch.foldHeight, watch.hemHeight, point.y);
        }

        FloatPoint drooped(const Watch& watch, const FloatPoint point, const float sway)
        {
            const float weight = overhangWeight(watch, point);
            return point + FloatPoint{ 0.75f * sway * weight, sway * weight };
        }

        FloatPoint onDial(const Watch& watch, const FloatPoint edge, const float radius,
            const float sway)
        {
            const float overhang = overhangWeight(watch, edge);
            const float fold = (watch.hemHeight - watch.foldHeight) * overhang * radius * (1 - radius);
            const FloatPoint point = watch.pivot + (edge - watch.pivot) * radius;
            return drooped(watch, { point.x + 0.20f * fold, point.y - 0.55f * fold }, sway);
        }

        // The twelve knots carry the dial, its minute track and both hands through the same fold.
        FloatPoint hourOnRim(const HourPositions& rim, const float hours)
        {
            const float position = fractionalPart(hours / 12.0f) * 12.0f;
            const int index = static_cast<int>(position);
            const float part = position - static_cast<float>(index);
            const FloatPoint previous = rim[(index + 11) % 12];
            const FloatPoint start = rim[index % 12];
            const FloatPoint end = rim[(index + 1) % 12];
            const FloatPoint next = rim[(index + 2) % 12];
            const FloatPoint startTangent = (end - previous) * 0.5f;
            const FloatPoint endTangent = (next - start) * 0.5f;
            const float square = part * part;
            const float cube = square * part;
            return start * (2 * cube - 3 * square + 1) + startTangent * (cube - 2 * square + part)
                + end * (3 * square - 2 * cube) + endTangent * (cube - square);
        }

        constexpr FloatPoint k_nearCrest{ 236, 107 };
        constexpr FloatPoint k_farCrest{ 289, 103.5f };

        PixelPath watchBezel(const Watch& watch, const HourPositions& rim, const bool includeReturn)
        {
            const std::size_t first = watch.wrapsOverBranch ? 4 : 0;
            const std::size_t last = watch.wrapsOverBranch ? 10 : rim.size();
            PixelPath path;
            if (watch.wrapsOverBranch)
            {
                if (includeReturn)
                {
                    path.moveTo({ 274, 124 });
                    path.cubicTo({ 277, 114 }, { 280, 103.5f }, k_farCrest);
                }
                else
                {
                    path.moveTo(k_farCrest);
                }
                path.cubicTo({ 299, 103.5f }, rim[first] - (rim[5] - rim[3]) * (1.0f / 6.0f), rim[first]);
            }
            else
            {
                path.moveTo(rim.front());
            }
            for (std::size_t i = first; i < last; ++i)
            {
                const FloatPoint start = rim[i];
                const FloatPoint end = rim[(i + 1) % 12];
                path.cubicTo(start + (end - rim[(i + 11) % 12]) * (1.0f / 6.0f),
                    end - (rim[(i + 2) % 12] - start) * (1.0f / 6.0f), end);
            }
            if (watch.wrapsOverBranch)
            {
                path.cubicTo(rim[last] + (rim[11] - rim[9]) * (1.0f / 6.0f), { 252, 121 }, { 248, 115.5f });
                path.cubicTo({ 245, 111 }, { 241, 107 }, k_nearCrest);
                if (includeReturn)
                {
                    path.cubicTo({ 233.5f, 107 }, { 231, 108 }, { 229, 110 });
                    path.cubicTo({ 226, 113 }, { 223, 117 }, { 222, 123 });
                }
            }
            else
            {
                path.close();
            }
            return path;
        }

        // The enamel reaches the crest between the two edges of the bent bezel.
        PixelPath faceOverBranch(PixelPath rim)
        {
            rim.cubicTo({ 252, 107 }, { 278, 103.5f }, k_farCrest);
            rim.close();
            return rim;
        }

        void addDigit(PixelPath& ink, const int digit, const FloatPoint center, const FloatPoint em)
        {
            static constexpr FloatPoint k_zero[]{ { 0,-4 }, { 2,-3 }, { 2.4f,0 }, { 2,3 },
                { 0,4 }, { -2,3 }, { -2.4f,0 }, { -2,-3 }, { 0,-4 } };
            static constexpr FloatPoint k_one[]{ { -2,-2 }, { 0,-4 }, { 0,4 } };
            static constexpr FloatPoint k_two[]{ { -2,-2 }, { -1,-4 }, { 1,-4 }, { 2.5f,-2 },
                { 2,0 }, { -2.5f,4 }, { 2.5f,4 } };
            static constexpr FloatPoint k_three[]{ { -2,-3 }, { 0,-4 }, { 2,-3 }, { 2,-1.5f },
                { 0,0 }, { 2,1 }, { 2,3 }, { 0,4 }, { -2,3 } };
            static constexpr FloatPoint k_four[]{ { 2,1 }, { -2.5f,1 }, { 1,-4 }, { 1,4 } };
            static constexpr FloatPoint k_five[]{ { 2,-4 }, { -2,-4 }, { -2,0 }, { 0,-1 },
                { 2,0 }, { 2,3 }, { 0,4 }, { -2,3 } };
            static constexpr FloatPoint k_six[]{ { 1.5f,-4 }, { -1,-3 }, { -2.3f,0 },
                { -2,3 }, { 0,4 }, { 2,3 }, { 2,1 }, { 1,0 }, { -2,1 } };
            static constexpr FloatPoint k_seven[]{ { -2.5f,-4 }, { 2.5f,-4 }, { 0,0 }, { -1.5f,4 } };
            static constexpr FloatPoint k_eight[]{ { 0,0 }, { -2,-2 }, { -1,-4 }, { 1,-4 },
                { 2,-2 }, { 0,0 }, { -2,2 }, { -1,4 }, { 1,4 }, { 2,2 }, { 0,0 } };
            static constexpr FloatPoint k_nine[]{ { 2,-1 }, { 0,0 }, { -2,-1 }, { -2,-3 },
                { 0,-4 }, { 2,-3 }, { 2,0 }, { 1,3 }, { -1,4 } };
            static constexpr std::array<std::span<const FloatPoint>, 10> k_strokes{
                k_zero, k_one, k_two, k_three, k_four, k_five, k_six, k_seven, k_eight, k_nine
            };
            const std::span<const FloatPoint> stroke = k_strokes[digit];
            for (std::size_t i = 0; i < stroke.size(); ++i)
            {
                const FloatPoint glyphPoint = stroke[i];
                const float x = glyphPoint.x;
                const float y = glyphPoint.y;
                const FloatPoint point = { center.x + (x - y * 0.14f) * em.x, center.y + y * em.y };
                if (i == 0)
                {
                    ink.moveTo(point);
                }
                else
                {
                    ink.lineTo(point);
                }
            }
        }

        void drawHand(const SceneFrame& frame, const Watch& watch, const float hour,
            const float reach, const float sway, const float width)
        {
            const FloatPoint edge = hourOnRim(watch.hours, hour);
            PixelPath hand;
            for (int i = 0; i <= 12; ++i)
            {
                const float distance = reach * static_cast<float>(i) / 12.0f;
                const FloatPoint point = onDial(watch, edge, distance, sway);
                if (i == 0)
                {
                    hand.moveTo(point);
                }
                else
                {
                    hand.lineTo(point);
                }
            }
            strokeShape(frame, hand, SolidColor{ 0xFF303542 }, width);
            strokeShape(frame, hand, SolidColor{ 0xFF88857C }, width * 0.27f);
            const FloatPoint tip = onDial(watch, edge, reach, sway);
            const FloatPoint shoulder = onDial(watch, edge, reach * 0.76f, sway);
            const FloatPoint axis = tip - shoulder;
            const float length = std::max(0.01f, axis.length());
            const FloatPoint normal = FloatPoint{ -axis.y, axis.x } * (width / length);
            fillShape(frame, polygon({ tip, shoulder + normal, shoulder - axis * 0.56f,
                shoulder - normal }), SolidColor{ 0xFF383D46 });
        }

        struct FlyPose
        {
            FloatPoint offset;
            float heading;
            float stride;
            float grooming;
            float lift;
            float wingSpread;
        };

        FlyPose flyPoseAt(const float cycleTime)
        {
            static constexpr std::array k_arrivalSeconds{ 0.0f, 2.5f, 4.7f, 9.6f, 11.4f, 13.4f,
                19.6f, 20.8f, 23.1f, 25.9f, 31.2f, 33.1f, 35.7f, 40.0f };
            constexpr int k_stopCount{ static_cast<int>(k_arrivalSeconds.size()) - 1 };
            static const std::array<FloatPoint, k_stopCount> stops = [] {
                std::array<FloatPoint, k_stopCount> offsets{};
                for (int i = 1; i < k_stopCount - 1; ++i)
                {
                    const int sample = 2 * i + 23;
                    offsets[i] = { 24 * (pseudoRandom(sample) - 0.5f),
                        20 * (pseudoRandom(sample + 1) - 0.5f) };
                }
                offsets.back() = rotated({ 7, 0 }, -0.58f);
                return offsets;
            }();
            const float time = fractionalPart(cycleTime) * k_arrivalSeconds.back();
            const auto nextStop = std::upper_bound(k_arrivalSeconds.begin(), k_arrivalSeconds.end(), time);
            const int index = static_cast<int>(nextStop - k_arrivalSeconds.begin()) - 1;
            const FloatPoint from = stops[index];
            const FloatPoint incoming = from - stops[(index + k_stopCount - 1) % k_stopCount];
            const FloatPoint travel = stops[(index + 1) % k_stopCount] - from;
            const float distance = travel.length();
            const bool hops = index == k_stopCount / 2;
            const float arrival = *nextStop;
            const float available = arrival - k_arrivalSeconds[index];
            const float duration = hops ? 0.72f : std::min(0.45f + 0.055f * distance, available - 0.40f);
            const float departure = arrival - duration;
            const float turnStart = departure - 0.27f;
            const float turn = smoothStep(turnStart, departure, time);
            const float progress = smoothStep(departure, arrival, time);
            const float incomingHeading = std::atan2(-incoming.y, -incoming.x);
            const float outgoingHeading = std::atan2(-travel.y, -travel.x);
            const float steps = std::round(distance / 2.7f);
            const float rest = (time - k_arrivalSeconds[index]) / (turnStart - k_arrivalSeconds[index]);
            const float grooming = index == 2 ? smoothStep(0.10f, 0.28f, rest)
                * (1 - smoothStep(0.70f, 0.90f, rest)) * (0.6f + 0.4f * std::sin(k_2Pi * 3 * rest)) : 0;
            const float wingbeat = hops ? smoothStep(departure - 0.10f, departure, time)
                * (1 - smoothStep(arrival - 0.10f, arrival, time)) : 0;
            return {
                .offset = from + travel * progress,
                .heading = incomingHeading + turn * std::remainder(outgoingHeading - incomingHeading, k_2Pi),
                .stride = hops ? 0 : std::sin(k_2Pi * fractionalPart(steps * progress)),
                .grooming = grooming,
                .lift = hops ? 4 * progress * (1 - progress) : 0,
                .wingSpread = wingbeat * (0.84f + 0.43f * std::sin(k_2Pi * 6.5f * time))
            };
        }

        void drawDialFly(const SceneFrame& frame, const float cycleTime)
        {
            const FlyPose pose = flyPoseAt(cycleTime);
            const float height = 11 * pose.lift;
            const FloatPoint start = onDial(k_ledgeWatch, k_ledgeWatch.hours[11], 0.56f, 0);
            const SceneFrame glass = frame.within(Matrix3x2::Translation(start + pose.offset));
            const SceneFrame cast = glass.within(Matrix3x2::Translation(-0.48f * height, 0.17f * height));
            const PixelPath shadow = curve({ -20, 7 }, {
                { { -17, 3 }, { -11, 4 }, { -7, 1 } },
                { { -2, -1 }, { 2, -2 }, { 3, -2 } },
                { { 1, 1 }, { -6, 5 }, { -10, 5 } },
                { { -14, 7 }, { -16, 8 }, { -20, 7 } }
            });
            fillShape(cast, shadow, LinearGradient::Simple({ -19, 7 }, { 1, 0 },
                Color{ 0xFF5576A5 }.withOpacity(0.38f - 0.24f * pose.lift),
                Color{ 0xFF405577 }.withOpacity(0.73f - 0.40f * pose.lift)));
            const SceneFrame fly = glass.within(Matrix3x2::Translation(0, -height)
                * Matrix3x2::Rotation(pose.heading));
            PixelPath legs;
            for (const float side : { -1.0f, 1.0f })
            {
                for (int i = -1; i <= 1; ++i)
                {
                    const float x = static_cast<float>(i);
                    legs.moveTo({ x, side });
                    const float stride = (i == 0 ? -side : side) * pose.stride;
                    legs.lineTo({ 2.5f * x + 0.65f * stride, (2.2f - 0.5f * pose.lift) * side });
                    const float reach = i == -1 ? 2.45f * pose.grooming : 0;
                    legs.lineTo({ 3.7f * x - 0.7f + 1.5f * stride + 1.3f * pose.lift,
                        (3.3f - pose.lift - reach) * side });
                }
            }
            strokeShape(fly, legs, SolidColor{ 0xE1403434 }, 0.48f);
            fillOval(fly, { 1.8f, 0 }, 2.9f, 1.5f, SolidColor{ 0xFF565744 });
            for (const float side : { -1.0f, 1.0f })
            {
                const SceneFrame wingFrame = fly.within(Matrix3x2::Translation(-0.9f, side * 0.5f)
                    * Matrix3x2::Rotation(side * pose.wingSpread) * Matrix3x2::Translation(0.9f, -side * 0.5f));
                const PixelPath wing = curve({ -0.9f, side * 0.5f }, {
                    { { 1.0f, side * 2.2f }, { 5.6f, side * 3.5f }, { 6.6f, side * 2.6f } },
                    { { 7.0f, side * 1.4f }, { 2.9f, side * 0.3f }, { -0.9f, side * 0.5f } }
                });
                fillShape(wingFrame, wing, LinearGradient::Simple({ 0, 0 }, { 6, side * 2 },
                    0xDB796F57, 0xA9F4E6B9));
                strokeShape(wingFrame, wing, SolidColor{ 0xB563655B }, 0.38f);
            }
            fillOval(fly, { -0.9f, 0 }, 1.8f, 1.65f, SolidColor{ 0xFF434637 });
            fillDisc(fly, { -3.1f, 0 }, 1.45f, SolidColor{ 0xFF352E34 });
            fillDisc(fly, { -3.45f, 0.55f }, 0.53f, SolidColor{ 0xFFE4C7A5 });
        }

        void drawWatch(const SceneFrame& frame, const Watch& watch, const float sway,
            const float minutes, const float hours, const PixelPath* support)
        {
            HourPositions rim{};
            for (std::size_t i = 0; i < rim.size(); ++i)
            {
                rim[i] = drooped(watch, watch.hours[i], sway);
            }
            const PixelPath bezel = watchBezel(watch, rim, false);
            const PixelPath outline = watch.wrapsOverBranch ? faceOverBranch(bezel) : bezel;
            const float width = watch.bezelWidth;
            const FloatPoint top = rim[0];
            const FloatPoint hem = rim[6];
            const Color glint = watch.brass ? Color{ 0xFFFFE790 } : Color{ 0xFFF0EBDA };
            const Color midtone = watch.brass ? Color{ 0xFFCE9B4D } : Color{ 0xFF94A1AD };
            const Color shade = watch.brass ? Color{ 0xFF6A4D34 } : Color{ 0xFF525763 };
            const LinearGradient metal{ top, hem, {
                { 0, glint }, { 0.13f, midtone }, { 0.29f, glint }, { 0.41f, shade },
                { 0.55f, midtone }, { 0.85f, glint }, { 1, shade }
            } };
            if (support)
            {
                const ScopedCanvasClip clipScope{ frame.canvas, *support, &frame.toCanvas };
                const SceneFrame shadow = frame.within(Matrix3x2::Translation(-width, width * 0.78f));
                strokeShape(shadow, bezel, SolidColor{ 0x5735282B }, width * 1.9f);
                fillShape(shadow, outline, SolidColor{ 0xBA35282B });
            }
            const SceneFrame lip = frame.within(Matrix3x2::Translation(-1.4f, 1.9f));
            if (watch.wrapsOverBranch)
            {
                strokeShape(lip, bezel, LinearGradient::Simple({ 0, 115 }, { 0, 138 },
                    shade.withOpacity(0), shade), width + 1.8f, StrokeCap::Butt);
            }
            else
            {
                strokeShape(lip, bezel, SolidColor{ shade }, width + 1.8f);
            }

            if (watch.brass)
            {
                fillShape(frame, outline, LinearGradient::Simple(top, hem, 0xFFE6DFCC, 0xFFE8E5D8));
                fillShape(frame, outline, RadialGradient{ { top.x - 2, top.y + 15 }, {}, 95, 63, {
                    { 0, 0xFF759BCD }, { 0.58f, 0xF383A9D6 }, { 0.83f, 0xB6ACBFD9 },
                    { 1, 0x00CCD3DD }
                } });
                const FloatPoint edge{ ledgeEdgeX(347), 347 };
                fillShape(frame, outline, LinearGradient{ edge - FloatPoint{ 19, 9.12f },
                    edge + FloatPoint{ 19, 9.12f }, {
                        { 0, 0x008997AA }, { 0.32f, 0x20536D8D }, { 0.51f, 0x7CFAF3DD },
                        { 0.70f, 0x644B596B }, { 1, 0x007E8797 }
                    } });
            }
            else
            {
                constexpr float k_enamelHighlight{ 0.33f };
                FloatPoint enamelStart{ top.x, top.y - 3 };
                FloatPoint enamelEnd{ top.x + 5, hem.y };
                if (watch.crease)
                {
                    const FloatPoint lowerEdge = hourOnRim(rim, watch.crease->lowerHour);
                    const FloatPoint crease = hourOnRim(rim, watch.crease->upperHour) - lowerEdge;
                    const FloatPoint acrossFold = FloatPoint{ -crease.y, crease.x } * 1.25f;
                    enamelStart = lowerEdge - acrossFold * k_enamelHighlight;
                    enamelEnd = enamelStart + acrossFold;
                }
                fillShape(frame, outline, LinearGradient{ enamelStart, enamelEnd, {
                    { 0, 0xFFE6E5D3 }, { 0.08f, 0xFFC3D0D7 }, { 0.22f, 0xFFB8CCD9 },
                    { k_enamelHighlight, 0xFFDFE3DD }, { 0.40f, 0xFF8099B2 }, { 0.51f, 0xFFB4C2D2 },
                    { 0.73f, 0xFFD3D7DB }, { 0.94f, 0xFFE1E1D9 }, { 1, 0xFFABABAD }
                } });
            }
            if (watch.wrapsOverBranch)
            {
                fillShape(frame, outline, LinearGradient{ { 252, 105 }, { 254, 128 }, {
                    { 0, 0xFFC4C9C5 }, { 0.18f, 0xFFE1E5DF }, { 0.41f, 0xDBB5C4CE },
                    { 0.72f, 0x667E95A8 }, { 1, 0x007E95A8 }
                } });
            }
            // The bough hides the near return and the folded enamel hides the far return.
            {
                std::optional<ScopedCanvasClip> clip;
                if (watch.wrapsOverBranch)
                {
                    PixelPath visible = polygon({ { 210, 95 }, { 320, 95 }, { 320, 245 }, { 210, 245 } });
                    visible.setFillRule(FillRule::EvenOdd);
                    visible.moveTo({ 218, 114.6f });
                    visible.cubicTo({ 224, 114.6f }, { 230, 114.3f }, { 236, 114 });
                    visible.lineTo({ 236, 129 });
                    visible.lineTo({ 218, 129 });
                    visible.close();
                    visible.moveTo({ 270, 105 });
                    visible.cubicTo({ 281, 104 }, { 285.8f, 103.5f }, { 288.7f, 104.4f });
                    visible.cubicTo({ 291.5f, 105.3f }, { 293.2f, 106.5f }, { 294.3f, 108.4f });
                    visible.cubicTo({ 295.4f, 110.3f }, { 296.4f, 112.6f }, { 297, 115 });
                    visible.lineTo({ 286, 131 });
                    visible.lineTo({ 270, 131 });
                    visible.close();
                    clip.emplace(frame.canvas, visible, &frame.toCanvas);
                }
                const PixelPath metalEdge = watch.wrapsOverBranch ? watchBezel(watch, rim, true) : bezel;
                strokeShape(frame, metalEdge, SolidColor{ shade }, width + 1.5f, StrokeCap::Butt);
                strokeShape(frame, metalEdge, metal, width, StrokeCap::Butt);
                strokeShape(frame, metalEdge, SolidColor{ 0x72FFF1CC }, width * 0.21f, StrokeCap::Butt);
            }

            PixelPath marks;
            PixelPath numerals;
            for (int i = 0; i < 60; ++i)
            {
                const float hour = static_cast<float>(i) * 0.2f;
                const FloatPoint edge = hourOnRim(watch.hours, hour);
                const bool numbered = i % 5 == 0;
                if (!watch.wrapsOverBranch || (i >= 15 && i <= 50))
                {
                    marks.moveTo(onDial(watch, edge, 0.917f, sway));
                    marks.lineTo(onDial(watch, edge, numbered ? 0.86f : 0.89f, sway));
                }
                if (numbered)
                {
                    const int numeral = i == 0 ? 12 : i / 5;
                    if (numeral < watch.firstNumeral || numeral > watch.lastNumeral)
                    {
                        continue;
                    }
                    const FloatPoint center = onDial(watch, edge, 0.76f, sway);
                    const float stretch = overhangWeight(watch, center);
                    const float flatHeight = watch.brass ? 0.105f : 0.13f;
                    const FloatPoint em = { watch.numeralHeight * 0.091f,
                        watch.numeralHeight * std::lerp(flatHeight, 0.195f, stretch) };
                    if (numeral >= 10)
                    {
                        addDigit(numerals, 1, { center.x - 3 * em.x, center.y }, em);
                        addDigit(numerals, numeral % 10, { center.x + 3 * em.x, center.y }, em);
                    }
                    else
                    {
                        addDigit(numerals, numeral, center, em);
                    }
                }
            }
            strokeShape(frame, marks, SolidColor{ 0xB7526371 }, width * 0.13f);
            strokeShape(frame, numerals, SolidColor{ 0xFF344253 }, width * 0.23f);
            drawHand(frame, watch, hours, 0.59f, sway, width * 0.54f);
            drawHand(frame, watch, minutes, 0.81f, sway, width * 0.35f);
            const FloatPoint pin = drooped(watch, watch.pivot, sway);
            fillDisc(frame, pin, width * 0.83f, SolidColor{ 0xFF48444A });
            fillDisc(frame, pin, width * 0.47f, SolidColor{ midtone });
            fillDisc(frame, { pin.x - 0.55f, pin.y - 0.75f }, width * 0.19f, SolidColor{ glint });
        }

        void drawHangingWatch(const SceneFrame& frame, const float phase, const float turns,
            const float hours)
        {
            const float sway = 8 * std::sin(phase * 3);
            const float curl = 0.36f * sway;
            const PixelPath rearBezel = curve(k_farCrest, {
                { { 280, 103.5f }, { 277, 114 }, { 274, 124 } },
                { { 270, 138 }, { 267, 148 }, { 264, 160 } },
                { { 261, 184 }, { 251 + curl, 211 }, { 239 + curl, 205 } },
                { { 222 + curl, 195 }, { 218, 148 }, { 222, 123 } },
                { { 223, 117 }, { 226, 113 }, { 229, 110 } },
                { { 231, 108 }, { 233.5f, 107 }, k_nearCrest }
            });
            const PixelPath back = faceOverBranch(rearBezel);
            drawCrown(frame, { 242 + curl, 205 }, 2.96f, 0.88f, 0xFF9BAAB1);
            fillShape(frame, back, LinearGradient{ { 222, 156 }, { 259, 152 }, {
                { 0, 0xFFB8B7AD }, { 0.14f, 0xFF79736A }, { 0.45f, 0xFF595450 },
                { 0.78f, 0xFF38363A }, { 1, 0xFF77787B }
            } });
            const float width = k_branchWatch.bezelWidth;
            strokeShape(frame, rearBezel, SolidColor{ 0xFF525763 }, width + 1.5f, StrokeCap::Butt);
            strokeShape(frame, rearBezel, LinearGradient{ k_nearCrest, { 239, 205 }, {
                { 0, 0xFFF0EBDA }, { 0.12f, 0xFF8C979D }, { 0.36f, 0xFF6F7478 },
                { 0.85f, 0xFFA5A8A3 }, { 1, 0xFF797D81 }
            } }, width, StrokeCap::Butt);
            strokeShape(frame, rearBezel, SolidColor{ 0x72FFF1CC }, width * 0.21f, StrokeCap::Butt);

            const PixelPath bough = curve({ 198, 113 }, {
                { { 216, 116 }, { 238, 114 }, { 261, 112 } },
                { { 302, 110 }, { 341, 105 }, { 364, 111 } },
                { { 345, 114 }, { 319, 112 }, { 299, 118 } },
                { { 265, 121 }, { 228, 125 }, { 203, 121 } },
                { { 197, 121 }, { 192, 120 }, { 192, 117 } },
                { { 194, 115 }, { 197, 115 }, { 198, 113 } }
            });
            fillShape(frame, bough, LinearGradient{ { 243, 110 }, { 244, 124 }, {
                { 0, 0xFF756B52 }, { 0.38f, 0xFFBBAC84 }, { 0.64f, 0xFF7F7052 }, { 1, 0xFF493E32 }
            } });
            fillShape(frame, bough, LinearGradient::Simple({ 199, 117 }, { 232, 117 },
                0xFF4F4637, 0x004F4637));
            fillShape(frame, bough, LinearGradient{ { 226, 117 }, { 310, 117 }, {
                { 0, 0x00322929 }, { 0.16f, 0xC6332928 }, { 0.82f, 0xC6332928 }, { 1, 0x00322929 }
            } });
            strokeShape(frame, curve({ 195, 117.5f }, {
                { { 211, 117 }, { 220, 118 }, { 231, 116 } },
                { { 237, 115 }, { 240, 116 }, { 245, 114 } }
            }), LinearGradient::Simple({ 217, 117 }, { 245, 115 }, 0xFFBCAA82, 0x3EAF946E), 1.35f);

            drawWatch(frame, k_branchWatch, sway, 6.2f - turns * 12, 0.3f - hours, nullptr);
        }
    }

    void SoftHoursScene::prepare(const SceneParams& params)
    {
        m_preparedParams = params;
        m_landscape.prepare(params);
    }

    void SoftHoursScene::draw(Canvas& canvas, const FloatRect& bounds, const SceneTime time)
    {
        if (bounds.empty())
        {
            return;
        }
        const SceneFrame frame = SceneFrame::FromBounds(canvas, bounds);
        drawBackdrop(frame, { bounds, canvas.transform(), canvas.backend()->type() });
        const Composition picture = compositionIn(frame);
        const float phase = time.cycleTime * k_2Pi;
        const float hours = static_cast<float>(time.cyclesPassed % 12) + time.cycleTime;
        const SceneFrame ledge = picture.frame.within(Matrix3x2::Translation(
            picture.extraWidth * 0.19f, 0));
        drawHangingWatch(ledge, phase, time.cycleTime, hours);
        drawAnts(ledge, phase);
        drawCrown(ledge, { 96, 329 }, -1.24f, 1.05f, 0xFFDDA751);
        const PixelPath block = ledgeOutline(-picture.extraWidth * 0.19f, picture.visible.bottom);
        drawWatch(ledge, k_ledgeWatch, 9 * std::sin(phase * 2), 9.2f + time.cycleTime * 12,
            5.8f + hours, &block);
        drawDialFly(ledge, time.cycleTime);

        const float breath = std::sin(phase * 5);
        const SceneFrame sleeper = picture.frame.within(
            Matrix3x2::Translation(picture.extraWidth * 0.55f, 489)
            * Matrix3x2::Scale(1, 1 + 0.025f * breath)
            * Matrix3x2::Translation(0, -489));
        const PixelPath skin = sleeperOutline();
        drawSleeper(sleeper, skin);
        const float sway = 2.4f * std::sin(phase * 4);
        drawCrown(sleeper, drooped(k_sleepersWatch, { 448, 373 }, sway), 2.90f, 0.84f, 0xFFACB8C0, 1.85f);
        const float hesitation = 0.85f * std::sin(phase * 2);
        constexpr float k_hourHandTurnsPerCycle{ 1.0f };
        const float hourHand = 3.4f - 12.0f * k_hourHandTurnsPerCycle * time.cycleTime;
        drawWatch(sleeper, k_sleepersWatch, sway, 10.2f + time.cycleTime * 12 + hesitation,
            hourHand, &skin);
    }

    SceneBenchmark SoftHoursScene::benchmark() const
    {
        // The fly grooms on the watch glass, then spreads its wings and casts a moving shadow.
        static constexpr std::array moments{ 6.0, 20.08 };
        return { moments };
    }

    void SoftHoursScene::drawIcon(Canvas& canvas, const FloatRect& bounds) const
    {
        if (bounds.empty())
        {
            return;
        }
        const SceneFrame frame = SceneFrame::Spanning(canvas, bounds, 202);
        const SceneFrame watch = frame.within(Matrix3x2::Translation(frame.width * 0.5f,
            frame.height * 0.5f) * Matrix3x2::Scale(frame.unit) * Matrix3x2::Translation(-157, -395));
        drawCrown(watch, { 96, 329 }, -1.24f, 1.05f, 0xFFDDA751);
        drawWatch(watch, k_ledgeWatch, 0, 9.2f, 5.8f, nullptr);
        drawDialFly(watch, 0);
    }

    SceneReadoutColors SoftHoursScene::readoutColors() const
    {
        return {
            .field = 0xFF171923,
            .series = 0xFF102F45,
            .ink = 0xFF10141A
        };
    }

    void SoftHoursScene::drawBackdrop(const SceneFrame& frame, const SceneParams& params)
    {
        if (params.backend != BackendType::Direct2D || params != m_preparedParams)
        {
            m_landscape.draw(frame);
            return;
        }
        constexpr int k_landscapeImage{ 8 };
        Canvas& canvas = frame.canvas;
        if (m_imageRevision == 0 || params != m_imageParams
            || canvas.imageRevision(k_landscapeImage) != m_imageRevision)
        {
            canvas.clearImage(k_landscapeImage);
            if (!canvas.hasImage(k_landscapeImage))
            {
                drawLandscape(frame);
                return;
            }
            {
                const ScopedCanvasImage target{ canvas, k_landscapeImage };
                drawLandscape(frame);
            }
            m_imageRevision = canvas.imageRevision(k_landscapeImage);
            m_imageParams = params;
        }
        canvas.drawImage(k_landscapeImage, 1.0f);
    }

    void SoftHoursScene::drawLandscape(const SceneFrame& frame)
    {
        if (frame.width <= 0 || frame.height <= 0)
        {
            return;
        }
        const Composition picture = compositionIn(frame);
        const SceneFrame& coast = picture.frame;
        const FloatRect view = picture.visible;
        fillBox(coast, { view.left, view.top, view.right, 179 },
            LinearGradient{ { 0, std::min(-14.0f, view.top) }, { 7, 175 }, {
                { 0, 0xFF315C93 }, { 0.20f, 0xFF80A3CA }, { 0.37f, 0xFFCDD8D7 },
                { 0.55f, 0xFFF3E6B8 }, { 0.73f, 0xFFFFEDB4 }, { 1, 0xFFFFF8DD }
            } });
        drawGlow(coast, { view.right * 0.54f, 129 }, 75, 0xD2FFF2C3, 0.23f);
        fillBox(coast, { view.left, 149, view.right, 182 },
            LinearGradient{ { 72, 144 }, { 630, 177 }, {
                { 0, 0xFF8BA3BA }, { 0.35f, 0xFFC9D6D7 }, { 0.70f, 0xFFFFFAE5 },
                { 1, 0xFFEEE4BC }
            } });
        fillBox(coast, { view.left, 142, view.right, 174 },
            LinearGradient{ { 0, 142 }, { 0, 174 }, {
                { 0, 0x00FFF5D3 }, { 0.20f, 0xCFFFF3D1 }, { 0.48f, 0xB8FFF7DB },
                { 1, 0x00FFFFEA }
            } });
        drawGlow(coast, { view.right * 0.54f, 162 }, 43, 0xCCFFFFF0, 0.22f);
        fillBox(coast, { view.left, 192, view.right, view.bottom },
            LinearGradient{ { 0, 178 }, { -8, 534 }, {
                { 0, 0xFFC49158 }, { 0.064f, 0xFFA07349 }, { 0.14f, 0xFF73513F },
                { 0.31f, 0xFF493535 }, { 0.57f, 0xFF332A2F }, { 1, 0xFF282328 }
            } });
        fillBox(coast, { view.left, 192, view.right, view.bottom },
            RadialGradient{ { view.right * 0.80f, 175 }, {}, view.right * 0.68f, 168, {
                { 0, 0xC8DB9A55 }, { 0.27f, 0x76AC7445 }, { 0.69f, 0x10442F31 },
                { 1, 0x552B222C }
            } });
        const float cliffOffset = picture.extraWidth * 0.77f;
        const float ledgeOffset = picture.extraWidth * 0.19f;
        constexpr FloatPoint k_backCorner{ 201, 155 };
        constexpr FloatPoint k_frontCorner{ 153, 193 };
        constexpr FloatPoint k_boardDepth{ 0, 6.5f };
        drawShore(coast.within(Matrix3x2::Translation(cliffOffset, 0)),
            { view.left - cliffOffset, view.top, view.right - cliffOffset, view.bottom },
            k_backCorner + k_boardDepth + FloatPoint{ ledgeOffset - cliffOffset, 0 });
        const SceneFrame ledge = coast.within(Matrix3x2::Translation(ledgeOffset, 0));
        const FloatPoint frontLeft{ -ledgeOffset, k_frontCorner.y };
        const FloatPoint backLeft{ -ledgeOffset, 150 };
        const SceneFrame sunlight = ledge.within(Matrix3x2::Translation(109, 226)
            * Matrix3x2::Rotation(-0.30f));
        fillOval(sunlight, {}, 133, 43, RadialGradient{ {}, {}, 133, 43, {
            { 0, 0xDDD39943 }, { 0.31f, 0xBFC28A3C }, { 0.65f, 0x799F622F }, { 1, 0x009F622F }
        } });
        fillShape(ledge, polygon({ frontLeft, { 124, 193 }, { 105, 270 }, { frontLeft.x, 270 } }),
            LinearGradient{ { 62, 218 }, { 101, 231 }, {
                { 0, 0xCA3D292B }, { 0.39f, 0xC3422B2B }, { 0.68f, 0x95492F2A },
                { 0.88f, 0x414E342B }, { 1, 0x004E342B }
            } });
        fillOval(ledge, { 88, k_frontCorner.y + k_boardDepth.y }, 82, 7.5f,
            RadialGradient{ {}, {}, 82, 7.5f, {
                { 0, 0x9C372724 }, { 0.64f, 0x6B412D28 }, { 1, 0x00412D28 }
            } });
        fillShape(ledge, polygon({ backLeft, k_backCorner, k_backCorner + k_boardDepth,
            k_frontCorner + k_boardDepth, frontLeft + k_boardDepth }),
            LinearGradient::Simple(frontLeft, frontLeft + k_boardDepth, 0xFF5B4440, 0xFF493632));
        fillShape(ledge, polygon({ k_backCorner, k_backCorner + k_boardDepth,
            k_frontCorner + k_boardDepth, k_frontCorner }),
            LinearGradient::Simple({ 177, 174 }, { 180.2f, 178 }, 0xFFE4B571, 0xFFB78046));
        const PixelPath mirror = polygon({ backLeft, k_backCorner, k_frontCorner, frontLeft });
        fillShape(ledge, mirror, LinearGradient{ { 148, 195 }, { 153, 151 }, {
            { 0, 0xFF7794B2 }, { 0.46f, 0xFF6888A9 }, { 1, 0xFF96B3CF }
        } });
        fillShape(ledge, mirror, RadialGradient{ { 195, 150 }, {}, 52, 17, {
            { 0, 0xA1ECE8D4 }, { 0.48f, 0x68D7DEDA }, { 1, 0x00C5D6DC }
        } });
        fillOval(ledge, { 48.5f, 218.2f }, 16, 2.3f, RadialGradient{ {}, {}, 16, 2.3f, {
            { 0, 0xC02B2327 }, { 0.50f, 0x9B2F2426 }, { 0.80f, 0x60332626 }, { 1, 0x00332626 }
        } });
        fillOval(ledge, { 55, 218 }, 8, 1.35f, RadialGradient{ {}, {}, 8, 1.35f, {
            { 0, 0xE0282224 }, { 1, 0x00282224 }
        } });
        fillShape(ledge, curve({ 54, 218 }, {
            { { 54.7f, 215.2f }, { 57.1f, 212.1f }, { 59.3f, 212.1f } },
            { { 61, 211.8f }, { 64, 214.2f }, { 64.1f, 216.5f } },
            { { 64.6f, 218.2f }, { 62.1f, 218.6f }, { 60.8f, 218.5f } },
            { { 58.1f, 218.7f }, { 55.3f, 218.7f }, { 54, 218 } }
        }), RadialGradient{ { 62, 212.9f }, {}, 6.4f, 6, {
            { 0, 0xFFC4C9CA }, { 0.29f, 0xFFA5B3C0 }, { 0.55f, 0xFF697583 },
            { 0.79f, 0xFF414049 }, { 1, 0xFF3C3031 }
        } });
        drawLedge(ledge, -ledgeOffset, view.bottom);
        drawGlow(coast, { picture.extraWidth * 0.55f + 384, 460 }, 58, 0x90272029, 0.37f);
        drawGrain(coast, view);
    }
}
