module ClaFi.PathArt.SoftHoursScene;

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
        constexpr float k_turn{ 2.0f * std::numbers::pi_v<float> };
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

        void drawGrain(const SceneFrame& frame, const FloatRect& visible)
        {
            static const PixelPath fine = brushGrain(12500, 0.75f, 19.1f);
            static const PixelPath coarse = brushGrain(4600, 2.2f, 9.7f);
            const SceneFrame surface = frame.within(Matrix3x2::Translation(visible.topLeft())
                * Matrix3x2::Scale(visible.width() / k_pictureWidth, visible.height() / k_pictureHeight));
            strokeShape(surface, fine, SolidColor{ 0x0CE8DAB7 }, 0.78f);
            strokeShape(surface, coarse, SolidColor{ 0x11816857 }, 0.72f);
        }

        void drawCliffs(const SceneFrame& frame, const float right)
        {
            const PixelPath headland = polygon({
                { 475, 143 }, { 492, 135 }, { 502, 126 }, { 511, 128 }, { 518, 119 },
                { 532, 121 }, { 540, 111 }, { 552, 112 }, { 565, 104 }, { 579, 102 },
                { 595, 98 }, { 607, 90 }, { 625, 94 }, { 639, 86 }, { 648, 88 },
                { 659, 97 }, { 683, 96 }, { 696, 89 }, { 714, 89 }, { 725, 83 },
                { 751, 86 }, { right, 79 }, { right, 183 }, { 623, 180 }, { 615, 175 },
                { 538, 173 }, { 515, 166 }, { 511, 161 }, { 541, 157 }, { 515, 151 },
                { 490, 149 }
            });
            fillShape(frame, headland, LinearGradient{ { 610, 87 }, { 628, 180 }, {
                { 0.0f, 0xFF8C6D42 }, { 0.14f, 0xFFF0CD7D }, { 0.58f, 0xFFD7A358 },
                { 0.89f, 0xFFE8B96D }, { 1.0f, 0xFFB38558 }
            } });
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

            for (int i = 0; i < 46; ++i)
            {
                const float x = 593.0f + (right - 594.0f) * pseudoRandom(i, 3.2f);
                const float crest = 103.0f - 0.065f * std::min(200.0f, x - 593.0f)
                    + 3.0f * std::sin(x * 0.09f);
                const float drop = 4.0f + 64.0f * std::pow(pseudoRandom(i, 1.9f), 3.0f);
                const float rake = drop * (0.16f + 0.48f * pseudoRandom(i, 6.1f));
                const float breadth = 1.0f + 0.11f * drop;
                const FloatPoint lip = { x + breadth, crest - 2 };
                const FloatPoint foot = { x - rake, crest + drop };
                const FloatPoint joint = { x - 0.20f * rake, crest + 0.47f * drop };
                fillShape(frame, polygon({ { x - breadth * 0.6f, crest + 2 }, lip,
                    { x + 1, crest + 0.26f * drop }, joint, { joint.x - breadth, joint.y + 2 },
                    { foot.x + 3, foot.y - 5 }, foot, { foot.x + 1, foot.y - 8 },
                    { joint.x - breadth - 2, joint.y }, { x - breadth, crest + 0.18f * drop } }),
                    LinearGradient::Simple(lip, foot, 0xFF71563A, 0x909A784F));
                fillShape(frame, polygon({ lip, { lip.x + 2, lip.y + 2 }, joint, foot,
                    { joint.x - breadth + 1, joint.y + 1 } }),
                    LinearGradient::Simple(lip, foot, 0xD7FFE6A2, 0x30FFF1B2));
            }
            fillShape(frame, polygon({ { 501, 143 }, { 514, 136 }, { 521, 138 }, { 517, 142 },
                { 531, 139 }, { 527, 144 }, { 518, 145 } }), SolidColor{ 0xFFC8BA96 });
            fillShape(frame, polygon({ { 539, 147 }, { 551, 142 }, { 560, 142 }, { 566, 140 },
                { 562, 145 }, { 553, 147 } }), SolidColor{ 0xFFE5C88D });
            fillShape(frame, polygon({ { 568, 141 }, { 582, 136 }, { 591, 128 }, { 597, 126 },
                { 590, 138 }, { 581, 144 } }), SolidColor{ 0xFFB3A17D });
            fillShape(frame, polygon({ { 583, 155 }, { 596, 146 }, { 603, 135 }, { 609, 132 },
                { 604, 144 }, { 598, 152 }, { 606, 157 } }), SolidColor{ 0xFF8C7A59 });
            fillShape(frame, polygon({ { 686, 164 }, { 698, 147 }, { 702, 146 }, { 711, 132 },
                { 707, 148 }, { 713, 149 }, { 708, 156 }, { 719, 165 } }),
                LinearGradient::Simple({ 701, 136 }, { 708, 165 }, 0xFF706557, 0xFFD6B580));
            drawSegment(frame, { 510, 175 }, { 596, 175.6f }, SolidColor{ 0xFFF2DEAD }, 1.3f);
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
                { { 216, 116 }, { 238, 115 }, { 261, 114 } },
                { { 302, 111 }, { 341, 105 }, { 364, 111 } },
                { { 345, 114 }, { 319, 111 }, { 299, 118 } },
                { { 265, 121 }, { 228, 123 }, { 203, 121 } },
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
            strokeShape(frame, curve({ 38, 297 }, {
                { { 48, 287 }, { 64, 293 }, { 68, 278 } },
                { { 70, 250 }, { 87, 219 }, { 88, 189 } },
                { { 89, 148 }, { 92, 103 }, { 92, 53 } }
            }), SolidColor{ 0xB8D8C797 }, 2.2f);
            strokeShape(frame, curve({ 86, 288 }, {
                { { 74, 283 }, { 88, 240 }, { 93, 215 } },
                { { 101, 191 }, { 92, 165 }, { 105, 158 } },
                { { 138, 147 }, { 163, 138 }, { 184, 125 } }
            }), SolidColor{ 0xD2AC9B73 }, 2);
            strokeShape(frame, curve({ 110, 149 }, {
                { { 150, 144 }, { 175, 123 }, { 205, 117 } },
                { { 247, 117 }, { 313, 112 }, { 359, 111 } }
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
            const float size, const Color metal)
        {
            const SceneFrame crown = frame.within(Matrix3x2::Translation(at)
                * Matrix3x2::Rotation(angle) * Matrix3x2::Scale(size));
            fillBox(crown, { -3, -3, 3, 6 }, SolidColor{ metal });
            const LinearGradient knurl{ { -8, -3 }, { 8, 1 }, {
                { 0, 0xFF493C31 }, { 0.28f, metal }, { 0.50f, 0xFFFFECB0 },
                { 0.78f, metal }, { 1, 0xFF48362C }
            } };
            PixelPath knob;
            addEllipse(knob, { 0, -5 }, 9, 6);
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
            addEllipse(lid, {}, 62, 42);
            fillShape(frame, lid, LinearGradient{ { -28, -42 }, { 22, 43 }, {
                { 0, 0xFF5F2D23 }, { 0.19f, 0xFFE08449 }, { 0.37f, 0xFFFFBF64 },
                { 0.62f, 0xFFB84C32 }, { 0.9f, 0xFF813D2A }, { 1, 0xFFF3A057 }
            } });
            PixelPath enamel;
            addEllipse(enamel, { 0, -2 }, 57, 37);
            fillShape(frame, enamel, RadialGradient{ { -16, -17 }, {}, 79, 63, {
                { 0, 0xFFEE9853 }, { 0.58f, 0xFFD56539 }, { 0.89f, 0xFFBB5130 },
                { 1, 0xFF903B2C }
            } });
            strokeShape(frame, enamel, SolidColor{ 0xB2FFD27D }, 1.4f);
            strokeShape(frame, curve({ -48, -18 }, {
                { { -28, -38 }, { 19, -42 }, { 42, -21 } }
            }), SolidColor{ 0xABFFE0A3 }, 1.8f);
        }

        void drawLedge(const SceneFrame& frame, const float left, const float bottom)
        {
            const float front = 242.0f - (bottom - 267.0f) * 0.48f;
            fillShape(frame, polygon({ { left, 263 }, { 242, 267 }, { 246, 460 },
                { 246 - (bottom - 460) * 0.53f, bottom }, { left, bottom } }),
                LinearGradient::Simple({ 180, 352 }, { 249, 378 }, 0xFFAF6C3F, 0xFF613F31));
            const PixelPath top = polygon({ { left, 263 }, { 242, 267 }, { front, bottom },
                { left, bottom } });
            fillShape(frame, top, LinearGradient{ { -10, 256 }, { 215, 522 }, {
                { 0, 0xFFC68C52 }, { 0.27f, 0xFFAF6B3F }, { 0.7f, 0xFF925835 },
                { 1, 0xFFAE703F }
            } });
            drawSegment(frame, { left, 263 }, { 241, 267 }, SolidColor{ 0xFFE4AD69 }, 1.35f);
            drawSegment(frame, { 241, 268 }, { front, bottom }, SolidColor{ 0xC7E3A564 }, 1.4f);
            PixelPath grain;
            for (int i = 0; i < 285; ++i)
            {
                const float y = 270 + 299 * pseudoRandom(i, 3.2f);
                const float edge = 242 - (y - 267) * 0.48f;
                const float x = left + (edge - left - 10) * pseudoRandom(i, 7.1f);
                grain.moveTo(x, y);
                grain.lineTo(x + 1 + 9 * pseudoRandom(i, 1.4f), y - 0.9f);
            }
            strokeShape(frame, grain, SolidColor{ 0x32E4BA7C }, 0.8f);
            drawTree(frame, left);
            drawCopperCase(frame);
        }

        void drawSleeper(const SceneFrame& frame)
        {
            PixelPath skin = curve({ 646, 319 }, {
                { { 607, 324 }, { 563, 323 }, { 526, 306 } },
                { { 500, 295 }, { 491, 281 }, { 471, 293 } },
                { { 457, 304 }, { 447, 315 }, { 427, 319 } },
                { { 411, 333 }, { 386, 337 }, { 364, 345 } },
                { { 348, 358 }, { 320, 363 }, { 313, 384 } },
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
            fillShape(frame, skin, LinearGradient{ { 346, 362 }, { 528, 443 }, {
                { 0, 0xFF9B8076 }, { 0.10f, 0xFFE9DCD0 }, { 0.26f, 0xFFF6E9D8 },
                { 0.46f, 0xFFB4A094 }, { 0.60f, 0xFF89746E }, { 0.76f, 0xFFE4D6C7 },
                { 0.90f, 0xFF9D887A }, { 1, 0xFF514544 }
            } });
            fillShape(frame, curve({ 474, 294 }, {
                { { 496, 279 }, { 516, 310 }, { 553, 315 } },
                { { 585, 325 }, { 626, 319 }, { 649, 318 } },
                { { 613, 340 }, { 554, 348 }, { 523, 339 } },
                { { 501, 333 }, { 491, 313 }, { 474, 294 } }
            }), LinearGradient::Simple({ 492, 300 }, { 562, 342 }, 0xAFEEE4DD, 0x00796C67));
            fillShape(frame, curve({ 323, 373 }, {
                { { 300, 409 }, { 300, 444 }, { 332, 461 } },
                { { 354, 474 }, { 380, 480 }, { 399, 494 } },
                { { 380, 471 }, { 358, 468 }, { 338, 456 } },
                { { 316, 438 }, { 313, 410 }, { 323, 373 } }
            }), SolidColor{ 0xB08B7C72 });
            fillShape(frame, curve({ 352, 423 }, {
                { { 350, 388 }, { 371, 363 }, { 397, 361 } },
                { { 420, 361 }, { 437, 377 }, { 449, 397 } },
                { { 436, 415 }, { 405, 422 }, { 379, 456 } },
                { { 378, 436 }, { 361, 428 }, { 352, 423 } }
            }), RadialGradient{ { 385, 380 }, {}, 57, 66, {
                { 0, 0xFFFFF2E0 }, { 0.64f, 0xFFE2CFB5 }, { 1, 0xFFA58B74 }
            } });
            PixelPath lashes;
            for (int i = 0; i < 31; ++i)
            {
                const float along = static_cast<float>(i) / 30.0f;
                const float arch = std::sin(3.14159f * along);
                const float length = 0.72f + 0.23f * pseudoRandom(i, 2.1f);
                const FloatPoint root = { 379 + 68 * along, 456 - 55 * along - 10 * arch };
                lashes.moveTo(root);
                lashes.cubicTo({ root.x - 4 - 25 * arch, root.y + 3 },
                    { root.x - 16 - 37 * arch, root.y - 20 },
                    { root.x - (14 + 40 * arch) * length, root.y - (27 + 13 * arch) * length });
            }
            strokeShape(frame, lashes, LinearGradient::Simple({ 375, 384 }, { 409, 433 },
                0x697B614F, 0xF8524239), 1.05f);
            strokeShape(frame, curve({ 378, 457 }, {
                { { 381, 429 }, { 428, 424 }, { 448, 400 } }
            }), SolidColor{ 0xFF504441 }, 2.4f);
            fillShape(frame, curve({ 397, 465 }, {
                { { 404, 454 }, { 419, 455 }, { 430, 467 } },
                { { 437, 471 }, { 444, 465 }, { 446, 469 } },
                { { 445, 482 }, { 426, 485 }, { 411, 478 } }
            }), LinearGradient::Simple({ 419, 457 }, { 421, 481 }, 0xFF6B574B, 0xFFC7A675));
            strokeShape(frame, curve({ 409, 469 }, {
                { { 416, 476 }, { 433, 477 }, { 441, 472 } }
            }), SolidColor{ 0xFF715D4F }, 1.6f);
            for (int i = 0; i < 5; ++i)
            {
                const float x = 330.0f + 2.5f * static_cast<float>(i);
                const float y = 410.0f + 3.1f * static_cast<float>(i);
                strokeShape(frame, curve({ x, y }, {
                    { { x - 2, y + 15 }, { x + 4, y + 20 }, { x + 9, y + 23 } }
                }), SolidColor{ 0x917F6857 }, 0.95f);
            }
        }

        void drawAnts(const SceneFrame& ledge, const float phase)
        {
            const SceneFrame caseFrame = copperCaseFrame(ledge);
            PixelPath bodies;
            PixelPath legs;
            for (int i = 0; i < 21; ++i)
            {
                const float route = phase + k_turn * pseudoRandom(i, 1.2f);
                const float cross = 2 * phase + k_turn * pseudoRandom(i, 4.1f);
                const float radius = 9 + 34 * pseudoRandom(i, 2.8f);
                const FloatPoint at = { radius * std::cos(route), 0.49f * radius * std::sin(cross) };
                const float heading = std::atan2(0.98f * std::cos(cross), -std::sin(route));
                const float size = 0.65f + 0.45f * pseudoRandom(i, 3.8f);
                const auto onCase = [&](const float x, const float y) {
                    return at + rotated({ x * size, y * size }, heading);
                };
                addEllipse(bodies, onCase(-1.7f, 0), 1.43f * size, 1.23f * size);
                addEllipse(bodies, at, 0.78f * size, 0.78f * size);
                addEllipse(bodies, onCase(1.35f, 0), 0.98f * size, 0.93f * size);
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
            strokeShape(caseFrame, legs, SolidColor{ 0xDE3D2C28 }, 0.54f);
            fillShape(caseFrame, bodies, SolidColor{ 0xFF29262A });
        }

        using HourPositions = std::array<FloatPoint, 12>;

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
        };

        constexpr Watch k_ledgeWatch{
            { 194, 347 },
            {{ { 151, 309 }, { 184, 308 }, { 210, 314 }, { 223, 333 },
                { 227, 373 }, { 225, 425 }, { 203, 486 }, { 184, 443 },
                { 177, 381 }, { 115, 365 }, { 97, 342 }, { 113, 320 } }},
            350, 486, 5.3f, 9.5f, true
        };
        constexpr Watch k_branchWatch{
            { 276, 143 },
            {{ { 250, 114 }, { 263, 113 }, { 280, 112 }, { 298, 111 },
                { 305, 137 }, { 301, 175 }, { 286, 229 }, { 266, 208 },
                { 256, 186 }, { 257, 157 }, { 255, 132 }, { 253, 120 } }},
            119, 229, 3.0f, 6.9f, false, 2, 7
        };
        constexpr Watch k_sleepersWatch{
            { 409, 339 },
            {{ { 396, 326 }, { 409, 328 }, { 432, 315 }, { 445, 318 },
                { 454, 335 }, { 457, 353 }, { 451, 368 }, { 429, 368 },
                { 405, 350 }, { 383, 341 }, { 358, 344 }, { 366, 327 } }},
            332, 368, 3.0f, 5.6f, false
        };

        FloatPoint drooped(const Watch& watch, const FloatPoint point, const float sway)
        {
            const float weight = smoothStep(watch.foldHeight, watch.hemHeight, point.y);
            return point + FloatPoint{ 0.75f * sway * weight, sway * weight };
        }

        FloatPoint onDial(const Watch& watch, const FloatPoint edge, const float radius,
            const float sway)
        {
            const float overhang = smoothStep(watch.foldHeight, watch.hemHeight, edge.y);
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

        PixelPath watchOutline(const HourPositions& rim)
        {
            PixelPath path;
            path.moveTo(rim.front());
            for (std::size_t i = 0; i < rim.size(); ++i)
            {
                const FloatPoint start = rim[i];
                const FloatPoint end = rim[(i + 1) % 12];
                path.cubicTo(start + (end - rim[(i + 11) % 12]) * (1.0f / 6.0f),
                    end - (rim[(i + 2) % 12] - start) * (1.0f / 6.0f), end);
            }
            path.close();
            return path;
        }

        void addDigit(PixelPath& ink, const int digit, const FloatPoint center, const FloatPoint em)
        {
            static constexpr FloatPoint k_zero[]{ { 0,-4 }, { 2,-3 }, { 2.4f,0 }, { 2,3 },
                { 0,4 }, { -2,3 }, { -2.4f,0 }, { -2,-3 }, { 0,-4 } };
            static constexpr FloatPoint k_one[]{ { -2,-2 }, { 0,-4 }, { 0,4 }, { -2,4 }, { 2,4 } };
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
            const float length = std::max(0.01f, std::hypot(axis.x, axis.y));
            const FloatPoint normal = FloatPoint{ -axis.y, axis.x } * (width / length);
            fillShape(frame, polygon({ tip, shoulder + normal, shoulder - axis * 0.56f,
                shoulder - normal }), SolidColor{ 0xFF383D46 });
        }

        void drawWatch(const SceneFrame& frame, const Watch& watch, const float sway,
            const float minutes, const float hours)
        {
            HourPositions rim{};
            for (std::size_t i = 0; i < rim.size(); ++i)
            {
                rim[i] = drooped(watch, watch.hours[i], sway);
            }
            const PixelPath outline = watchOutline(rim);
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
            const SceneFrame shadow = frame.within(Matrix3x2::Translation(-width, width));
            fillShape(shadow, outline, SolidColor{ 0xAA35282B });
            strokeShape(shadow, outline, SolidColor{ 0x9535282B }, width + 1.0f);
            const SceneFrame lip = frame.within(Matrix3x2::Translation(-1.4f, 1.9f));
            strokeShape(lip, outline, SolidColor{ shade }, width + 1.8f);

            const Color sky = watch.brass ? Color{ 0xFF7D9DB9 } : Color{ 0xFFC3D0D7 };
            const LinearGradient enamel{ { top.x, top.y - 3 }, { top.x + 5, hem.y }, {
                { 0, 0xFFE6E5D3 }, { 0.08f, sky }, { 0.22f, 0xFFB8CCD9 },
                { 0.33f, 0xFFDFE3DD }, { 0.40f, 0xFF8099B2 }, { 0.51f, 0xFFB4C2D2 },
                { 0.73f, 0xFFD3D7DB }, { 0.94f, 0xFFE1E1D9 }, { 1, 0xFFABABAD }
            } };
            fillShape(frame, outline, enamel);
            strokeShape(frame, outline, SolidColor{ shade }, width + 1.5f);
            strokeShape(frame, outline, metal, width);
            strokeShape(frame, outline, SolidColor{ 0x72FFF1CC }, width * 0.21f);

            PixelPath marks;
            PixelPath numerals;
            for (int i = 0; i < 60; ++i)
            {
                const float hour = static_cast<float>(i) * 0.2f;
                const FloatPoint edge = hourOnRim(watch.hours, hour);
                const bool numbered = i % 5 == 0;
                marks.moveTo(onDial(watch, edge, 0.917f, sway));
                marks.lineTo(onDial(watch, edge, numbered ? 0.86f : 0.89f, sway));
                if (numbered)
                {
                    const int numeral = i == 0 ? 12 : i / 5;
                    if (numeral < watch.firstNumeral || numeral > watch.lastNumeral)
                    {
                        continue;
                    }
                    const FloatPoint center = onDial(watch, edge, 0.76f, sway);
                    const float stretch = smoothStep(watch.foldHeight, watch.hemHeight, center.y);
                    const FloatPoint em = { watch.numeralHeight * 0.091f,
                        watch.numeralHeight * (0.13f + 0.065f * stretch) };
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
            const PixelPath back = curve({ 251, 116 }, {
                { { 240, 106 }, { 223, 111 }, { 220, 125 } },
                { { 217, 155 }, { 220 + curl, 199 }, { 239 + curl, 205 } },
                { { 254 + curl, 211 }, { 261, 184 }, { 264, 160 } },
                { { 264, 136 }, { 263, 121 }, { 251, 116 } }
            });
            fillShape(frame, back, LinearGradient{ { 216, 156 }, { 262, 151 }, {
                { 0, 0xFFCCD2CA }, { 0.12f, 0xFF4C4B4D }, { 0.54f, 0xFF706A61 },
                { 0.78f, 0xFF39373B }, { 1, 0xFF91A1AB }
            } });
            strokeShape(frame, back, SolidColor{ 0xFFAFAFA9 }, 1.6f);
            drawCrown(frame, { 244 + curl, 205 }, 2.96f, 0.88f, 0xFF9BAAB1);
            drawWatch(frame, k_branchWatch, sway, 6.2f - turns * 12, 0.3f - hours);
        }
    }

    void SoftHoursScene::prepare(const SceneParams& params)
    {
        m_landscape.prepare(params);
    }

    void SoftHoursScene::draw(Canvas& canvas, const FloatRect& bounds, const SceneTime time)
    {
        if (bounds.empty())
        {
            return;
        }
        const SceneFrame frame = SceneFrame::FromBounds(canvas, bounds);
        m_landscape.draw(frame);
        const Composition picture = compositionIn(frame);
        const float phase = time.cycleTime * k_turn;
        const float hours = static_cast<float>(time.cyclesPassed % 12) + time.cycleTime;
        const SceneFrame ledge = picture.frame.within(Matrix3x2::Translation(
            picture.extraWidth * 0.19f, 0));
        drawHangingWatch(ledge, phase, time.cycleTime, hours);
        drawAnts(ledge, phase);
        drawCrown(ledge, { 96, 329 }, -1.24f, 1.05f, 0xFFDDA751);
        drawWatch(ledge, k_ledgeWatch, 9 * std::sin(phase * 2), 9.2f + time.cycleTime * 12,
            5.8f + hours);

        const float breath = std::sin(phase * 5);
        const SceneFrame sleeper = picture.frame.within(
            Matrix3x2::Translation(picture.extraWidth * 0.55f, 489)
            * Matrix3x2::Scale(1, 1 + 0.025f * breath)
            * Matrix3x2::Translation(0, -489));
        drawSleeper(sleeper);
        const float sway = 2.4f * std::sin(phase * 4);
        drawCrown(sleeper, drooped(k_sleepersWatch, { 448, 373 }, sway), 2.90f, 0.84f, 0xFFACB8C0);
        const float hesitation = 0.85f * std::sin(phase * 2);
        constexpr float k_hourHandTurnsPerCycle{ 4.0f };
        const float hourHand = 3.4f - 12.0f * k_hourHandTurnsPerCycle * time.cycleTime;
        drawWatch(sleeper, k_sleepersWatch, sway, 10.2f + time.cycleTime * 12 + hesitation,
            hourHand);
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
        drawWatch(watch, k_ledgeWatch, 0, 9.2f, 5.8f);
    }

    SceneReadoutColors SoftHoursScene::readoutColors() const
    {
        return {
            .field = 0xFF171923,
            .series = 0xFF102F45,
            .ink = 0xFF10141A
        };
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
        fillBox(coast, { view.left, 176, view.right, view.bottom },
            LinearGradient{ { 0, 178 }, { -8, 534 }, {
                { 0, 0xFFC49158 }, { 0.064f, 0xFFA07349 }, { 0.14f, 0xFF73513F },
                { 0.31f, 0xFF493535 }, { 0.57f, 0xFF332A2F }, { 1, 0xFF282328 }
            } });
        fillBox(coast, { view.left, 176, view.right, view.bottom },
            RadialGradient{ { view.right * 0.80f, 175 }, {}, view.right * 0.68f, 168, {
                { 0, 0xC8DB9A55 }, { 0.27f, 0x76AC7445 }, { 0.69f, 0x10442F31 },
                { 1, 0x552B222C }
            } });
        const float cliffOffset = picture.extraWidth * 0.77f;
        drawCliffs(coast.within(Matrix3x2::Translation(cliffOffset, 0)), view.right - cliffOffset);
        const float ledgeOffset = picture.extraWidth * 0.19f;
        const SceneFrame ledge = coast.within(Matrix3x2::Translation(ledgeOffset, 0));
        fillShape(ledge, polygon({ { -ledgeOffset, 150 }, { 201, 155 }, { 154, 202 },
            { -ledgeOffset, 203 } }), SolidColor{ 0xFF4C3B39 });
        fillShape(ledge, polygon({ { -ledgeOffset, 150 }, { 201, 155 }, { 153, 193 },
            { -ledgeOffset, 193 } }),
            LinearGradient::Simple({ 54, 151 }, { 66, 193 }, 0xFF90A8C1, 0xFF536E8D));
        drawSegment(ledge, { 154, 196 }, { 200, 158 }, SolidColor{ 0xFFDEAD67 }, 2.1f);
        drawLedge(ledge, -ledgeOffset, view.bottom);
        drawGlow(coast, { picture.extraWidth * 0.55f + 384, 460 }, 58, 0x90272029, 0.37f);
        drawGrain(coast, view);
    }
}
