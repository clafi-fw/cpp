module ClaFi.PathArt.HighWire.Buildings;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.HighWire.RoofSigns;
import ClaFi.PathArt.HighWire.Skyline;
import ClaFi.PathArt.HighWire.Storefronts;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi::PathArt::HighWire
{
    using namespace ::ClaFi::Graphics;

    constexpr float k_shopSignCenterInStories{ 3.5f };
    constexpr int k_windowBays{ 5 };
    constexpr float k_windowBayStart{ .21f };
    constexpr float k_windowBayEnd{ .72f };
    constexpr float k_windowSillInStories{ .80f };
    constexpr float k_windowHeightInStories{ .51f };

    // The share of a building's rooms that are lit, on average.
    constexpr float k_litWindowShare{ .55f };

    // The street wall draws a room's light apart from the end wall's.
    constexpr int k_streetWindowSalt{ 131 };
    constexpr std::array<Color, 5> k_roomLights = {
        0xFFFF8E52, 0xFFFFBC70, 0xFFFFDA9B, 0xFFFFF1D2, 0xFFC6DEFF
    };

    constexpr Color k_wallShadow{ 0xFF3F3A50 };
    constexpr float k_cellTowerSetback{ .36f };

    const FloatRect k_cellTowerLeftPanel{ -8.2f, -66, -4.7f, -50 };

    const FloatRect k_cellTowerRightPanel{ 4.4f, -68, 8.6f, -51.5f };

    constexpr float k_dormerRidgeHeight{ 12.2f };

    void drawIronBalcony(const SceneFrame& frame, const FloatPoint farEnd, const FloatPoint nearEnd,
        const float depth, const Color sillStone, const Color iron)
    {
        const float scale = .30f * depth;
        const FloatPoint span = nearEnd - farEnd;
        const float width = std::abs(span.x) / scale;
        const SceneFrame balcony = frame.within(Matrix3x2{
            .a = span.x / width, .b = span.y / width, .d = scale, .e = farEnd.x, .f = farEnd.y
        });
        fillBox(balcony, { -2, 0, width + 2, 7 }, SolidColor{ sillStone });
        PixelPath railing;
        railing.moveTo(0, -17);
        railing.lineTo(width, -17);
        for (const float fraction : { .03f, .30f, .70f, .97f })
        {
            railing.moveTo(width * fraction, -17);
            railing.lineTo(width * fraction, 0);
        }
        railing.addCubicEllipse({ width * .5f, -8.5f }, std::min(width * .14f, 4.5f), 8.5f);
        strokeShape(balcony, railing, SolidColor{ iron }, 1.6f);
    }

    void drawTvAntenna(const SceneFrame& frame, const Building& building, const Avenue& avenue, const Color metal)
    {
        const float depth = std::lerp(building.back, building.front, .60f);
        const float ridge = building.roof - k_atticHeight;
        const FloatPoint base = building.wallPoint(avenue, depth, ridge, 5);
        const float scale = avenue.camera.projectDepth(depth);
        const SceneFrame antenna = frame.within(Matrix3x2::Translation(base) * Matrix3x2::Scale(scale));
        const int antennaSeed = building.hasCellTower ? k_lowRoofBuilding : building.index;
        const float mastHeight = tvAntennaHeight(building.index) - 6 - 5 * pseudoRandom(antennaSeed, 13);
        const float heading = k_2Pi * pseudoRandom(antennaSeed, 25);
        const float across = std::cos(heading);
        const float away = std::sin(heading);
        constexpr float k_depthForeshortening = .42f;
        const FloatPoint boomDirection = { across, -k_depthForeshortening * away };
        const FloatPoint rodDirection = { -away, -k_depthForeshortening * across };
        const auto boomAt = [&](const float distance) {
            return FloatPoint{ 0, -mastHeight } + boomDirection * distance;
        };

        const float cableRoute = pseudoRandom(antennaSeed, 26);
        const float entryDepth = std::lerp(building.back, building.front,
            std::lerp(.10f, .94f, pseudoRandom(antennaSeed, 19)));
        const FloatPoint roofEntry = cableRoute > .67f
            ? building.wallPoint(avenue, building.front, building.roof - k_chimneyHeight + 1, 19.5f)
            : building.wallPoint(avenue, entryDepth, ridge, 5);
        const FloatPoint entry = (roofEntry - base) * (1 / scale);
        FloatPoint cableStart = boomAt(-5);
        PixelPath lead;
        lead.moveTo(cableStart);
        if (cableRoute < .33f)
        {
            const FloatPoint mastClip = { 0, -.48f * mastHeight };
            lead.quadTo({ cableStart.x, mastClip.y + 2 }, mastClip);
            cableStart = mastClip;
        }
        const float slack = std::lerp(3.0f, 15.0f, pseudoRandom(antennaSeed, 21));
        lead.quadTo(FloatPoint::between(cableStart, entry, .5f) + FloatPoint{ 0, slack }, entry);

        const SolidColor steel = { metal };
        strokeShape(antenna, lead, steel, .43f);
        drawSegment(antenna, { 0, 0 }, boomAt(0), steel, 1.15f);
        drawSegment(antenna, boomAt(-11), boomAt(12), steel, .85f);
        PixelPath elements;
        for (int rod = 0; rod < 5; ++rod)
        {
            const FloatPoint center = boomAt(-10.5f + rod * 5.5f);
            const FloatPoint tip = rodDirection * (8.0f - rod * 1.04f);
            elements.moveTo(center - tip);
            elements.lineTo(center + tip);
        }
        strokeShape(antenna, elements, steel, .70f);
    }

    void drawCellTower(const SceneFrame& tower, const Color steel, const Color panel)
    {
        constexpr float k_baseHalfWidth = 17.5f;
        constexpr float k_topHalfWidth = 2.5f;
        constexpr std::array<float, 5> k_braceHeights = { 0, 20, 36, 48, 56 };
        const SolidColor frameColor{ steel };
        const SolidColor shadedMetal{ Color::between(steel, panel, .36f) };
        drawSegment(tower, { 3, 0 }, { 0, -k_cellTowerHeight }, shadedMetal, .95f);
        PixelPath braces;
        float lowerWidth = k_baseHalfWidth;
        for (std::size_t i = 1; i < k_braceHeights.size(); ++i)
        {
            const float bottom = -k_braceHeights[i - 1];
            const float top = -k_braceHeights[i];
            const float upperWidth = std::lerp(k_baseHalfWidth, k_topHalfWidth, k_braceHeights[i] / k_braceHeights.back());
            braces.moveTo(-lowerWidth, bottom);
            braces.lineTo(upperWidth, top);
            braces.lineTo(-upperWidth, top);
            braces.lineTo(lowerWidth, bottom);
            lowerWidth = upperWidth;
        }
        strokeShape(tower, braces, shadedMetal, .78f);
        for (const float side : { -1.0f, 1.0f })
        {
            const float foot = side * k_baseHalfWidth;
            drawSegment(tower, { foot, 0 }, { side * k_topHalfWidth, -k_braceHeights.back() }, frameColor, 1.35f);
            fillBox(tower, { foot - 2.1f, -1.2f, foot + 2.1f, 1 }, frameColor);
        }
        for (const float y : { -54.0f, -63.0f })
        {
            drawSegment(tower, { -6, y + 1 }, { 5.7f, y }, frameColor, 1.1f);
        }
        fillRoundedBox(tower, k_cellTowerLeftPanel, .8f, shadedMetal);
        fillRoundedBox(tower, { -7.7f, k_cellTowerLeftPanel.top, -5.6f, -50.4f }, .6f, SolidColor{ panel });
        fillRoundedBox(tower, k_cellTowerRightPanel, .8f, shadedMetal);
        fillRoundedBox(tower, { 5.1f, k_cellTowerRightPanel.top, k_cellTowerRightPanel.right, -52 },
            .6f, SolidColor{ panel });
    }

    void drawCatHead(const SceneFrame& head, const Color coat, const AvenueHaze& haze)
    {
        PixelPath face;
        face.moveTo(-1.3f, -6.95f);
        face.quadTo({ -2.75f, -7.55f }, { -2.3f, -9.3f });
        face.quadTo({ -2.65f, -10.65f }, { -2.45f, -11.85f });
        face.quadTo({ -1.4f, -11.5f }, { -.65f, -10.35f });
        face.quadTo({ -.1f, -10.55f }, { .45f, -10.5f });
        face.lineTo(1.65f, -11.65f);
        face.quadTo({ 1.85f, -10.9f }, { 1.65f, -10.15f });
        face.quadTo({ 2.25f, -9.8f }, { 2.3f, -9.15f });
        face.quadTo({ 2.35f, -8.9f }, { 2.8f, -8.65f });
        face.cubicTo({ 2.9f, -7.95f }, { 2.55f, -7.45f }, { 1.95f, -7.35f });
        face.quadTo({ .4f, -6.55f }, { -1.3f, -6.95f });
        face.close();
        fillShape(head, face, SolidColor{ haze(coat) });
        fillOval(head, { 1.24f, -9.18f }, .52f, .35f, SolidColor{ haze(0xFFB59872) });

        PixelPath whiskers;
        whiskers.moveTo(1.98f, -8.04f);
        whiskers.quadTo({ .45f, -8.23f }, { -.8f, -7.85f });
        whiskers.moveTo(1.92f, -7.9f);
        whiskers.quadTo({ .68f, -7.69f }, { -.34f, -7.07f });
        strokeShape(head, whiskers, SolidColor{ haze(Color::between(coat, 0xFF737178, .25f)) }, .14f);
    }

    void drawRooftopCat(const SceneFrame& cat, const Color coat, const bool crouching, const AvenueHaze& haze)
    {
        const SolidColor fur{ haze(coat) };
        PixelPath tail;
        tail.moveTo(-2, -1.2f);
        tail.cubicTo({ -5, -.4f }, { -7.1f, -.7f }, { -7.8f, -2.5f });
        tail.cubicTo({ -8.4f, -4.2f }, { -7.5f, -5.2f }, { -8.3f, -5.9f });
        tail.cubicTo({ -9.8f, -6.1f }, { -9.6f, -3.4f }, { -9, -2 });
        tail.quadTo({ -7.5f, .8f }, { -2, 0 });
        tail.close();
        fillShape(cat, tail, fur);

        PixelPath body;
        body.moveTo(-3.8f, .2f);
        if (crouching)
        {
            body.cubicTo({ -6.3f, -1.3f }, { -5.6f, -4.4f }, { -2.2f, -4.7f });
            body.quadTo({ .7f, -4.5f }, { 2.3f, -5.7f });
            body.lineTo(4.35f, -5.95f);
            body.cubicTo({ 4.23f, -4.6f }, { 3.48f, -2.2f }, { 2.1f, -1.2f });
            body.quadTo({ 6.2f, -1.5f }, { 6, .2f });
        }
        else
        {
            body.cubicTo({ -6.1f, -.8f }, { -5, -3.8f }, { -3.3f, -4.9f });
            body.quadTo({ -1.8f, -6 }, { -.9f, -7.9f });
            body.lineTo(1.85f, -7.8f);
            body.quadTo({ 2.1f, -5.7f }, { 1.9f, -3.9f });
            body.lineTo(2.1f, -.9f);
            body.quadTo({ 3.7f, -.6f }, { 3.2f, .2f });
        }
        body.close();
        fillShape(cat, body, fur);

        const SceneFrame head = cat.within(crouching ? Matrix3x2::Translation(2.4f, 2) : Matrix3x2{});
        drawCatHead(head, coat, haze);
    }

    void drawCatAtEave(const SceneFrame& cat, const Color coat, const Color tailTip, const AvenueHaze& haze)
    {
        PixelPath body;
        body.moveTo(-4.7f, -.2f);
        body.cubicTo({ -6.3f, -1.1f }, { -5.65f, -4.2f }, { -4.5f, -6.3f });
        body.cubicTo({ -3.5f, -8.15f }, { -1.25f, -8.25f }, { -.45f, -10.3f });
        body.lineTo(2.75f, -9.3f);
        body.cubicTo({ 2.55f, -6.6f }, { 2.95f, -2.4f }, { 3.5f, -1 });
        body.quadTo({ 4.65f, -.8f }, { 4.25f, -.25f });
        body.quadTo({ 3.5f, .1f }, { 2.8f, -.4f });
        body.lineTo(1.95f, -3.25f);
        body.quadTo({ 1.95f, -1.9f }, { 2.35f, -.8f });
        body.quadTo({ 3.5f, -.5f }, { 3.0f, .1f });
        body.quadTo({ 2.1f, .45f }, { 1.5f, -.12f });
        body.lineTo(.8f, -1.5f);
        body.quadTo({ -.6f, .3f }, { -4.7f, -.2f });
        body.close();
        fillShape(cat, body, SolidColor{ haze(coat) });

        PixelPath tail;
        tail.moveTo(-4.75f, -1.9f);
        tail.cubicTo({ -5.7f, -.45f }, { -4.8f, .6f }, { -3.25f, .95f });
        tail.cubicTo({ -.6f, 1.5f }, { 1.5f, 2.1f }, { 1.45f, 4.15f });
        tail.quadTo({ 1.35f, 4.85f }, { .75f, 4.7f });
        tail.cubicTo({ .25f, 4.55f }, { .65f, 3.5f }, { -.45f, 3.05f });
        tail.cubicTo({ -1.95f, 2.35f }, { -4.7f, 2.15f }, { -5.65f, .8f });
        tail.quadTo({ -6.6f, -.8f }, { -5.35f, -2.3f });
        tail.close();
        fillShape(cat, tail, LinearGradient::Simple({ 0, 3.4f }, { 0, 3.55f }, haze(coat), haze(tailTip)));
        const SceneFrame head = cat.within(Matrix3x2::Translation(.9f, -9.55f)
            * Matrix3x2::RotationDeg(-12) * Matrix3x2::Translation(0, 8));
        drawCatHead(head, coat, haze);
    }

    void drawPerchedBird(const SceneFrame& bird, const Color plumage, const AvenueHaze& haze)
    {
        const SolidColor feathers{ haze(plumage) };
        PixelPath legs;
        legs.moveTo(-.5f, -1.4f);
        legs.lineTo(-.7f, .1f);
        legs.lineTo(-.1f, .1f);
        legs.moveTo(.6f, -1.5f);
        legs.lineTo(.8f, 0);
        legs.lineTo(1.5f, 0);
        strokeShape(bird, legs, feathers, .32f);
        PixelPath body;
        body.moveTo(-4.4f, -1.6f);
        body.lineTo(-3.9f, -2.3f);
        body.quadTo({ -1.9f, -2.5f }, { -.5f, -3.7f });
        body.quadTo({ .3f, -4.3f }, { .5f, -4.9f });
        body.cubicTo({ .9f, -6.1f }, { 2.5f, -6 }, { 2.8f, -5 });
        body.lineTo(4, -5.1f);
        body.lineTo(2.8f, -4.4f);
        body.cubicTo({ 2.6f, -2.1f }, { 1.4f, -1.1f }, { -.5f, -1.2f });
        body.quadTo({ -1.5f, -1.3f }, { -2.1f, -1.9f });
        body.close();
        fillShape(bird, body, feathers);
        PixelPath wing;
        wing.moveTo(-2.3f, -2.2f);
        wing.quadTo({ -.6f, -4 }, { 1, -3.9f });
        wing.quadTo({ .7f, -2.6f }, { -2.3f, -2.2f });
        wing.close();
        fillShape(bird, wing, SolidColor{ haze(Color::between(plumage, 0xFFA59180, .44f)) });
    }

    float dormerDepth(const Building& building, const int bay)
    {
        return std::lerp(building.back, building.front, (bay + .5f) / 3);
    }

    void drawRooftopAnimals(const Avenue& avenue, const SceneFrame& frame, const Building& building,
        const auto& material, const Color plumage)
    {
        const AvenueHaze haze = avenue.streetHaze(building.front);
        const auto perch = [&](const float depth, const float height, const float setback, const float size) {
            const FloatPoint feet = building.wallPoint(avenue, depth, building.roof - height, setback);
            const float scale = avenue.camera.projectDepth(depth);
            return frame.within(Matrix3x2::Translation(feet)
                * Matrix3x2::Scale(-building.side * scale * size, scale * size));
        };
        const auto drawDormerBird = [&](const int bay) {
            const float depth = dormerDepth(building, bay);
            drawPerchedBird(perch(depth, k_dormerRidgeHeight - .5f, 1, .93f), plumage, avenue.streetHaze(depth));
        };
        if (building.hasCellTower)
        {
            const float seatedCatSetback = std::lerp(5.0f, building.faceWidth - 5, .83f);
            drawCatAtEave(perch(building.front, k_atticHeight, seatedCatSetback, .90f),
                material(0xFF3E3946), material(0xFFA09A99), haze);
            drawRooftopCat(perch(building.front, k_atticHeight, 34, 1), material(0xFF754B44), false, haze);
            drawPerchedBird(perch(building.front, k_chimneyHeight, 19.5f, .85f), plumage, haze);
        }
        else if (building.index == k_antennaBirdBuilding)
        {
            drawDormerBird(2);
        }
        else if (building.index == k_grayCatBuilding)
        {
            const SceneFrame forepaws = perch(building.back, k_atticHeight, 5, 1);
            drawRooftopCat(forepaws.within(Matrix3x2::Translation(-6, 0)), material(0xFF443C45), true,
                avenue.streetHaze(building.back));
            drawDormerBird(1);
        }
    }

    void drawDormers(const SceneFrame& frame, const Building& building, const Avenue& avenue, const Color wall,
                     const Color sideWall, const Color slate, const Color sunlitSlate, const Color atticInterior)
    {
        constexpr float k_faceHalfWidth{ .82f };
        constexpr float k_capThickness{ .45f };
        constexpr float k_baseHeight{ k_atticHeight / 5 };
        constexpr float k_wallTop{ std::lerp(k_dormerRidgeHeight, k_atticHeight, k_faceHalfWidth) };
        for (int bay = 0; bay < 3; ++bay)
        {
            const float depth = dormerDepth(building, bay);
            const float halfDepth = std::min(k_dormerHalfWidth * depth / (building.curb + 1),
                .12f * (building.front - building.back));
            const auto at = [&](float along, float height, float setback = 1.0f) {
                return building.wallPoint(avenue, depth + along * halfDepth, building.roof - height, setback);
            };
            const FloatPoint ridge = at(0, k_dormerRidgeHeight);
            const FloatPoint backRidge = at(0, k_dormerRidgeHeight, 5);
            const FloatPoint farEave = at(-1, k_atticHeight);
            const FloatPoint nearEave = at(1, k_atticHeight);
            const FloatPoint backFarEave = at(-1, k_atticHeight, 5);
            const FloatPoint backNearEave = at(1, k_atticHeight, 5);
            PixelPath soffit;
            addQuad(soffit, farEave, nearEave, backNearEave, backFarEave);
            fillShape(frame, soffit, SolidColor{ sideWall });
            PixelPath farPitch;
            addQuad(farPitch, farEave, ridge, backRidge, backFarEave);
            fillShape(frame, farPitch, SolidColor{ sunlitSlate });
            PixelPath nearPitch;
            addQuad(nearPitch, ridge, nearEave, backNearEave, backRidge);
            fillShape(frame, nearPitch, SolidColor{ slate });

            PixelPath cheek;
            addQuad(cheek, at(k_faceHalfWidth, k_baseHeight), at(k_faceHalfWidth, k_wallTop),
                at(k_faceHalfWidth, k_wallTop, 5), at(k_faceHalfWidth, k_atticHeight, 5));
            fillShape(frame, cheek, SolidColor{ sideWall });
            PixelPath gable;
            gable.moveTo(at(-k_faceHalfWidth, k_baseHeight));
            gable.lineTo(at(-k_faceHalfWidth, k_wallTop));
            gable.lineTo(ridge);
            gable.lineTo(at(k_faceHalfWidth, k_wallTop));
            gable.lineTo(at(k_faceHalfWidth, k_baseHeight));
            gable.close();
            fillShape(frame, gable, SolidColor{ wall });
            PixelPath fascia;
            fascia.moveTo(farEave);
            fascia.lineTo(ridge);
            fascia.lineTo(nearEave);
            fascia.lineTo(at(1, k_atticHeight - k_capThickness));
            fascia.lineTo(at(0, k_dormerRidgeHeight - k_capThickness));
            fascia.lineTo(at(-1, k_atticHeight - k_capThickness));
            fascia.close();
            fillShape(frame, fascia, SolidColor{ slate });
            constexpr float k_openingBase{ k_baseHeight + .9f };
            PixelPath opening;
            addQuad(opening, at(-.47f, 8.1f), at(.47f, 8.1f), at(.47f, k_openingBase), at(-.47f, k_openingBase));
            fillShape(frame, opening, SolidColor{ atticInterior });
            PixelPath jamb;
            addQuad(jamb, at(-.47f, 8.1f), at(-.35f, 7.9f), at(-.35f, k_openingBase), at(-.47f, k_openingBase));
            fillShape(frame, jamb, SolidColor{ Color::between(atticInterior, sideWall, .45f) });
        }
    }

    float dormerEyeOpening(const float seconds)
    {
        for (const float start : { 15.1f, 15.55f, 33.7f })
        {
            const float elapsed = seconds - start;
            if (elapsed >= 0 && elapsed < .28f)
            {
                return 1 - smoothStep(0, .08f, elapsed) + smoothStep(.14f, .28f, elapsed);
            }
        }
        return 1;
    }

    void drawDormerEyes(const Avenue& avenue, const Building& building, const int bay,
        const FloatPoint layerShift, const float opening)
    {
        if (opening <= 0)
        {
            return;
        }
        const float depth = dormerDepth(building, bay);
        const AvenueHaze haze = avenue.streetHaze(depth);
        const FloatPoint center = building.wallPoint(avenue, depth, building.roof - 5.8f, 1);
        const SceneFrame eyes = avenue.frame.within(Matrix3x2::Translation(center + layerShift * (1 / avenue.scale))
            * Matrix3x2::Scale(avenue.camera.projectDepth(depth)));
        for (const float side : { -1.0f, 1.0f })
        {
            const FloatPoint eye = { side * .78f + building.side * .16f, 0 };
            drawGlow(eyes, eye, .81f, haze.glowing(0xFFFFC451).withOpacity(.64f * opening));
            fillOval(eyes, eye, .46f, .27f * opening, SolidColor{ haze.glowing(0xFFFFEBA2) }, -side * .16f * opening);
        }
    }

    struct Room
    {
        bool isLit;
        std::size_t lightIndex;
        float curtainOpening;
        float gather;
    };

    // Both cameras use the same room. The floor sets the odds of finding its light on.
    Room roomAt(const int facade, const int floor, const int bay)
    {
        constexpr float k_darkFloor{ .6f };
        constexpr float k_floorRange{ .8f };
        const float floorLight = pseudoRandom(facade, 60 + static_cast<float>(floor) * 1.7f);
        const float room = static_cast<float>(floor * k_windowBays + bay);
        const float lightChoice = pseudoRandom(facade, 300 + room) * k_roomLights.size();
        return {
            .isLit = pseudoRandom(facade, 200 + room) < k_litWindowShare * (k_darkFloor + k_floorRange * floorLight),
            .lightIndex = std::min(static_cast<std::size_t>(lightChoice), k_roomLights.size() - 1),
            .curtainOpening = pseudoRandom(facade, 400 + room),
            .gather = pseudoRandom(facade, 500 + room)
        };
    }

    Color buildingLight(const HighWireTheme theme, const int index)
    {
        return theme == HighWireTheme::Night ? Color::between(0xFFF0AE73, 0xFFFFE3AD, pseudoRandom(index, 81))
            : Color{ 0xFFE6B07F };
    }

    Color roomLight(const AvenueHaze& haze, const Color light, const std::size_t lightIndex)
    {
        return haze.glowing(Color::between(light, k_roomLights[lightIndex], .90f));
    }

    Color windowGlow(const HighWireTheme theme, const AvenueHaze& haze, const Color light)
    {
        return haze.glowing(theme == HighWireTheme::Night ? Color::between(light, 0xFFFFE6B9, .45f) : Color{ 0xFFFFE5A9 });
    }

    int shopFloorCount(const int index)
    {
        return index % 3 == 1 ? k_shopFacadeFloors : 1;
    }

    bool hasArchedWindows(const int storyNumber)
    {
        return storyNumber % 3 == 2;
    }

    void forEachFacadeBand(const Building& building, const float roof, const float ground, const auto& visit)
    {
        const int shopFloors = shopFloorCount(building.index);
        const int upperFloors = building.floors - shopFloors;
        const float story = (ground - roof) / building.floors;
        for (int floor = 0; floor < upperFloors; ++floor)
        {
            // Each band sits between the sill and the row of arches below it.
            if (!hasArchedWindows(building.floors - floor - 1))
            {
                continue;
            }
            const float sill = roof + (floor + k_windowSillInStories) * story;
            const float nextLintel = floor + 1 < upperFloors ? sill - k_windowHeightInStories * story + story
                : ground - (shopFloors - k_shopWindowHeadInset) * story;
            const float center = std::midpoint(sill, nextLintel);
            visit(center - .05f * story, center + .05f * story);
        }
    }

    void drawReflectedStreet(const Avenue& avenue, const SceneFrame& glass, const WindowProjection& projection,
        const float depth)
    {
        const Color tint = ambientColor(avenue.theme, 0xFF242338);
        const SceneFrame wall = glass.within(Matrix3x2::Scale(glass.width / depth, glass.height / depth));
        const float ground = avenue.height - avenue.horizon + avenue.cameraDrop;
        const float bend = projection.curvature;
        forEachBuilding(avenue, k_tunnelDepth, std::numeric_limits<float>::infinity(), [&](const Building& building) {
            if (building.side != projection.buildingSide
                || avenue.camera.projectDepth(building.back) == avenue.camera.projectDepth(building.front))
            {
                return;
            }
            const float roof = (building.roof + avenue.cameraDrop) / ground;
            const float floors = static_cast<float>(building.floors);
            const auto point = [&](const float along, const float floor) {
                const float projectedDepth = avenue.camera.projectDepth(std::lerp(building.back, building.front, along));
                const float elevation = std::lerp(roof, 1.0f, floor / floors);
                return projection.wallAt(elevation) * projectedDepth;
            };
            const auto panel = [&](PixelPath& path, const float left, const float right, const float top, const float bottom) {
                const FloatPoint start = point(left, top);
                FloatPoint from = start;
                path.moveTo(projection.curved(start));
                // The quadratic distortion maps each straight edge to one quadratic Bezier.
                for (const FloatPoint to : { point(right, top), point(right, bottom), point(left, bottom), start })
                {
                    path.quadTo({
                        std::midpoint(from.x, to.x) + bend * from.y * to.y,
                        std::midpoint(from.y, to.y) - bend * from.x * to.x
                    }, projection.curved(to));
                    from = to;
                }
                path.close();
            };
            PixelPath facade;
            facade.setFillRule(FillRule::EvenOdd);
            panel(facade, 0, 1, 0, floors);
            PixelPath ledges;
            panel(ledges, 0, 1, 0, .09f);
            forEachFacadeBand(building, 0, floors, [&](const float top, const float bottom) {
                panel(ledges, 0, 1, top, bottom);
            });
            std::array<PixelPath, k_roomLights.size()> lights;
            const int shopFloors = shopFloorCount(building.index);
            const Shop& shop = k_shops[building.index % k_shops.size()];
            PixelPath displays;
            for (int bay = 0; bay < k_windowBays; ++bay)
            {
                const float left = (bay + k_windowBayStart) / k_windowBays;
                const float right = (bay + k_windowBayEnd) / k_windowBays;
                for (int floor = 0; floor < building.floors - k_shopFacadeFloors; ++floor)
                {
                    const Room room = roomAt(building.index + k_streetWindowSalt, floor, bay);
                    // An unlit room leaves an opening onto the sky reflected in the pane.
                    PixelPath& panes = room.isLit ? lights[room.lightIndex] : facade;
                    const float sill = floor + k_windowSillInStories;
                    panel(panes, left, right, sill - k_windowHeightInStories, sill);
                }
                if (shopFloors < k_shopFacadeFloors)
                {
                    const float sill = floors - k_shopFacadeFloors + k_windowSillInStories;
                    panel(displays, left, right, sill - k_windowHeightInStories, sill);
                }
            }
            forEachDisplayBay([&](const float left, const float right) {
                panel(displays, left, right, floors - shopFloors + k_shopWindowHeadInset, floors - k_shopWindowSill);
            });
            PixelPath surround;
            panel(surround, 0, 1, floors - k_shopFacadeFloors, floors);
            const AvenueHaze haze = avenue.streetHaze(building.front);
            const auto material = [&](const Color color) {
                return SolidColor{ Color::between(tint, haze(ambientColor(avenue.theme, color)), projection.reflectance) };
            };
            fillShape(wall, facade, material(k_wallShadow));
            fillShape(wall, surround, material(shop.lacquer));
            fillShape(wall, ledges, material(0xFF956F64));
            const Color light = buildingLight(avenue.theme, building.index);
            const Color lampGlow = windowGlow(avenue.theme, haze, light);
            const auto reflectedLight = [&](const Color color) {
                return SolidColor{ Color::between(tint, color, .55f) };
            };
            for (std::size_t i = 0; i < lights.size(); ++i)
            {
                if (!lights[i].isEmpty())
                {
                    // The glow covers the pane as well as the wall. Use its center color at this scale.
                    const Color pane = Color::between(roomLight(haze, light, i), lampGlow, k_windowGlowOpacity);
                    fillShape(wall, lights[i], reflectedLight(pane));
                }
            }
            fillShape(wall, displays, reflectedLight(haze.glowing(shop.windowLight)));
        });
    }

    struct Curtains
    {
        PixelPath openings;
        PixelPath fabric;
        PixelPath folds;
    };

    void addCurtains(Curtains& curtains, const Room& room, const auto& point)
    {
        const float gap = .34f * room.curtainOpening;
        const float center = .5f + .16f * (room.gather - .5f);
        const float tie = .51f + .21f * room.gather;
        const float pull = room.gather < .45f ? .06f : .70f * room.gather;
        for (const bool isRightPanel : { false, true })
        {
            const float width = (isRightPanel ? 1 - center : center) - gap;
            const auto fold = [&](const float across, const float down) {
                const float offset = width * across;
                return point(isRightPanel ? 1 - offset : offset, down);
            };
            const auto addPanel = [&](PixelPath& path, const float outer, const float inner) {
                path.moveTo(fold(outer, 0));
                path.lineTo(fold(inner, 0));
                path.quadTo(fold(inner, tie * .65f), fold(inner * (1 - pull), tie));
                path.quadTo(fold(inner * (1 - pull * .72f), .83f), fold(inner * .94f, 1));
                path.lineTo(fold(outer * .94f, 1));
                path.quadTo(fold(outer * (1 - pull * .72f), .83f), fold(outer * (1 - pull), tie));
                path.quadTo(fold(outer, tie * .65f), fold(outer, 0));
                path.close();
            };
            addPanel(curtains.fabric, 0, 1);
            addPanel(curtains.folds, .19f, .37f);
            addPanel(curtains.folds, .64f, .76f);
        }
    }

    void drawLitEndWindows(const SceneFrame& frame, const PixelPath& openings, const float reach,
        const Color light, const Color glow, const float glowOpacity)
    {
        frame.canvas.drawPath(openings, { PathDrawLayer::Fill(light),
            PathDrawLayer::Shadow(glow.withOpacity(glowOpacity), reach) }, &frame.toCanvas);
    }

    void drawBuilding(const Avenue& avenue, const SceneFrame& frame, const Building& building)
    {
        const auto& [side, index, back, front, curb, roof, floors, faceWidth, hasCellTower, hasTvAntenna] = building;
        const float ground = avenue.height - avenue.horizon;
        const auto wall = [&](const float depth, const float elevation, const float setback = 0.0f) {
            return building.wallPoint(avenue, depth, elevation, setback);
        };
        const AvenueHaze haze = avenue.streetHaze(front);
        const Color stone = Color::between(0xFF8E6568, 0xFFD8A17D, pseudoRandom(index, 2.5f));
        const float ambientShade = std::lerp(.16f, .38f, std::min(front * .92f, 1.0f));
        const float facadeShade = avenueShadeAtDepth(front, .30f);
        const float materialShade = std::lerp(ambientShade, 1.0f, facadeShade);
        const auto shadedMaterial = [&](const Color color) {
            return ambientColor(avenue.theme, Color::between(color, k_cityShadow, materialShade));
        };
        // The sun straddles the vanishing point. Each street wall catches the part of the disc across from it.
        const float sunAcrossStreet = std::clamp(sunPosition(avenue).x / k_sunRadius, -1.0f, 1.0f);
        const float streetShade = .29f + .25f * side * sunAcrossStreet;
        constexpr float k_endShade{ .77f };
        const Color shadow = shadedMaterial(k_wallShadow);
        const Color masonry = shadedMaterial(stone);
        const Color sideColor = Color::between(masonry, shadow, streetShade);
        const Color endColor = Color::between(masonry, shadow, k_endShade);
        const Color ledgeColor = shadedMaterial(0xFFCE956F);
        const Color streetLedgeColor = Color::between(ledgeColor, shadow, streetShade);
        const Color endLedgeColor = Color::between(ledgeColor, shadow, k_endShade);
        const Color charcoal = shadedMaterial(0xFF443B4C);
        const Color windowTint = ambientColor(avenue.theme, Color::between(0xFF2F2735, k_cityShadow, ambientShade));
        const Color endGlass = Color::between(windowTint, k_cityShadow, facadeShade);
        const Color light = buildingLight(avenue.theme, index);
        const Color lampGlow = windowGlow(avenue.theme, haze, light);
        const Color trimHighlight = shadedMaterial(light);
        const Color sillStone = Color::between(streetLedgeColor, trimHighlight, .42f);
        const float eaves = roof + 3.5f;
        PixelPath sideWall;
        addQuad(sideWall, wall(back, roof), wall(front, roof), wall(front, ground), wall(back, ground));
        fillShape(frame, sideWall, SolidColor{ haze(sideColor) });
        PixelPath frontWall;
        addQuad(frontWall, wall(front, roof), wall(front, roof, faceWidth),
            wall(front, ground, faceWidth), wall(front, ground));
        fillShape(frame, frontWall, SolidColor{ haze(endColor) });
        PixelPath streetLedges;
        PixelPath endLedges;
        PixelPath streetBands;
        PixelPath endBands;
        PixelPath streetWindows;
        PixelPath unlitStreetWindows;
        std::array<PixelPath, k_roomLights.size()> windowsByLight;
        std::array<PixelPath, k_windowBays> streetGlows;
        std::array<float, k_windowBays> litStreetGlowReaches{};
        std::array<PixelPath, k_windowBays> shopUpperStreetWindows;
        std::array<float, k_windowBays> shopUpperStreetGlowReaches{};
        PixelPath shopUpperEndWindows;
        float shopUpperEndGlowReach = 0;
        PixelPath endWindows;
        PixelPath litEndWindows;
        PixelPath dimEndWindows;
        Curtains curtains;
        PixelPath windowSills;
        PixelPath rails;
        PixelPath railHighlights;
        const float story = (ground - roof) / floors;
        const bool groupWindowGlows = frame.canvas.backend()->type() == BackendType::Direct2D;
        float windowGlowReach = 0;
        const int shopFloors = shopFloorCount(index);
        const int upperFloors = floors - shopFloors;
        const int balconyFloor = side < 0 ? 1 : (index % 3 == 0 ? 0 : 2);
        const bool hasIronBalcony = balconyFloor < upperFloors && front > .65f && back < 1.35f && index % 2 == 0;
        const int balconyBay = side < 0 ? 2 : 1 + index % 3;
        const Shop& shop = k_shops[index % k_shops.size()];
        const Color shopPaint = Color::between(ambientColor(avenue.theme, shop.lacquer), shadow, .52f * materialShade);
        const Color displayLight = haze.glowing(shop.windowLight);
        std::optional<RooftopNeonFace> neonInFront;
        if (hasRooftopNeon(index + 1))
        {
            forEachBuilding(avenue, front, std::numeric_limits<float>::infinity(), [&](const Building& nearer) {
                if (nearer.index == index + 1)
                {
                    neonInFront = rooftopNeonFace(avenue, nearer);
                }
            });
        }
        drawStorefront(avenue, frame, building, ground, story, shopFloors, shop, Color::between(shopPaint, shadow, streetShade),
            Color::between(shopPaint, shadow, k_endShade), endGlass);
        const auto bayDepth = [&](const int bay, const float offset) {
            return std::lerp(back, front, (bay + offset) / k_windowBays);
        };
        const auto endWall = [&](const float across, const float elevation) {
            return wall(front, elevation, across);
        };
        for (int floor = 0; floor < upperFloors; ++floor)
        {
            // The walls are drawn from the roof down. Count the arches from the street up.
            const int storyNumber = floors - floor;
            const bool usesShopLight = storyNumber <= k_shopFacadeFloors;
            const bool arched = hasArchedWindows(storyNumber);
            const float sill = roof + (floor + k_windowSillInStories) * story;
            const float lintel = sill - k_windowHeightInStories * story;
            const float spring = std::lerp(lintel, sill, .43f);
            const auto addWindow = [&](PixelPath& windows, const auto& point, const float start, const float end) {
                if (arched)
                {
                    addArchedWindow(windows, point, start, end, sill, spring, lintel);
                }
                else
                {
                    addQuad(windows, point(start, lintel), point(end, lintel), point(end, sill), point(start, sill));
                }
            };
            for (int bay = 0; bay < k_windowBays; ++bay)
            {
                const float farEdge = bayDepth(bay, k_windowBayStart);
                const float nearEdge = bayDepth(bay, k_windowBayEnd);
                const float left = faceWidth * (bay + 0.23f) / k_windowBays;
                const float right = faceWidth * (bay + 0.69f) / k_windowBays;
                const auto addStreetWindow = [&](PixelPath& windows) {
                    addWindow(windows, wall, farEdge, nearEdge);
                };
                const auto addEndWindow = [&](PixelPath& windows) {
                    addWindow(windows, endWall, left, right);
                };
                if (usesShopLight)
                {
                    addStreetWindow(shopUpperStreetWindows[bay]);
                    addEndWindow(shopUpperEndWindows);
                    shopUpperStreetGlowReaches[bay] = k_windowGlowShare * (sill - lintel)
                        * avenue.camera.projectDepth(std::midpoint(farEdge, nearEdge));
                    shopUpperEndGlowReach = k_windowGlowShare * (sill - lintel)
                        * avenue.camera.projectDepth(front);
                }
                else
                {
                    const Room streetRoom = roomAt(index + k_streetWindowSalt, floor, bay);
                    const Room endRoom = roomAt(index, floor, bay);
                    const auto hangCurtains = [&](const Room& room, const auto& point, const float start, const float end) {
                        if (room.curtainOpening > .82f)
                        {
                            return;
                        }
                        addWindow(curtains.openings, point, start, end);
                        addCurtains(curtains, room, [&](const float across, const float down) {
                            return point(std::lerp(start, end, across), std::lerp(lintel, sill, down));
                        });
                    };
                    hangCurtains(streetRoom, wall, farEdge, nearEdge);
                    hangCurtains(endRoom, endWall, left, right);
                    addStreetWindow(streetWindows);
                    if (streetRoom.isLit)
                    {
                        addStreetWindow(windowsByLight[streetRoom.lightIndex]);
                        addStreetWindow(streetGlows[bay]);
                        litStreetGlowReaches[bay] = k_windowGlowShare * (sill - lintel)
                            * avenue.camera.projectDepth(std::midpoint(farEdge, nearEdge));
                    }
                    else
                    {
                        addStreetWindow(unlitStreetWindows);
                    }
                    if (endRoom.isLit)
                    {
                        const FloatPoint innerHead = wall(front, lintel, left);
                        const FloatPoint outerSill = wall(front, sill, right);
                        const FloatRect pane = { std::min(innerHead.x, outerSill.x), innerHead.y,
                            std::max(innerHead.x, outerSill.x), outerSill.y };
                        if (neonInFront && neonInFront->overlaps(pane))
                        {
                            addEndWindow(dimEndWindows);
                        }
                        else
                        {
                            addEndWindow(litEndWindows);
                            windowGlowReach = k_windowGlowShare * pane.shortSide();
                            if (groupWindowGlows)
                            {
                                addEndWindow(windowsByLight[endRoom.lightIndex]);
                            }
                            else
                            {
                                drawLitEndWindows(frame, litEndWindows, windowGlowReach,
                                    roomLight(haze, light, endRoom.lightIndex), lampGlow, k_windowGlowOpacity);
                                litEndWindows.clear();
                            }
                        }
                    }
                    else
                    {
                        addEndWindow(endWindows);
                    }
                }
                const float mullion = std::lerp(farEdge, nearEdge, 0.5f);
                addQuad(streetLedges, wall(mullion, lintel), wall(mullion + (nearEdge - farEdge) * 0.075f, lintel),
                    wall(mullion + (nearEdge - farEdge) * 0.075f, sill), wall(mullion, sill));
                if (floor % 3 == 1 && !(hasIronBalcony && floor == balconyFloor && bay == balconyBay))
                {
                    addQuad(rails, wall(farEdge, sill - 3, -1.5f), wall(nearEdge, sill - 3, -1.5f),
                        wall(nearEdge, sill - 2, -1.5f), wall(farEdge, sill - 2, -1.5f));
                    addQuad(railHighlights, wall(farEdge, sill - 3, -1.5f), wall(nearEdge, sill - 3, -1.5f),
                        wall(nearEdge, sill - 2.6f, -1.5f), wall(farEdge, sill - 2.6f, -1.5f));
                    addQuad(windowSills, wall(farEdge, sill, -2), wall(nearEdge, sill, -2),
                        wall(nearEdge, sill + 2.4f, -2), wall(farEdge, sill + 2.4f, -2));
                }
            }
        }
        forEachFacadeBand(building, roof, ground, [&](const float top, const float bottom) {
            addQuad(streetBands, wall(back, top), wall(front, top), wall(front, bottom), wall(back, bottom));
            addQuad(endBands, wall(front, top), wall(front, top, faceWidth),
                wall(front, bottom, faceWidth), wall(front, bottom));
        });
        drawStreetWindowReflection(frame, avenue, building, streetWindows, ground - shopFloors * story, haze(windowTint));
        for (std::size_t i = 0; i < windowsByLight.size(); ++i)
        {
            if (!windowsByLight[i].isEmpty())
            {
                fillShape(frame, windowsByLight[i], SolidColor{ roomLight(haze, light, i) });
            }
        }
        // The panes on one end wall share a Direct2D blur even when their lamps differ.
        const auto spillLight = [&](const PixelPath& panes, const float reach, const Color color) {
            if (!panes.isEmpty())
            {
                frame.canvas.drawPath(panes, { PathDrawLayer::Shadow(color, reach) }, &frame.toCanvas);
            }
        };
        spillLight(litEndWindows, windowGlowReach, lampGlow.withOpacity(k_windowGlowOpacity));
        for (int bay = 0; bay < k_windowBays; ++bay)
        {
            if (!shopUpperStreetWindows[bay].isEmpty())
            {
                fillShape(frame, shopUpperStreetWindows[bay], SolidColor{ displayLight });
            }
        }
        if (!unlitStreetWindows.isEmpty())
        {
            fillShape(frame, unlitStreetWindows, SolidColor{ haze(k_cityShadow).withOpacity(facadeShade) });
        }
        if (!endWindows.isEmpty())
        {
            const FloatPoint endRoof = wall(front, roof);
            const FloatPoint endSill = wall(front, ground - shopFloors * story);
            fillShape(frame, endWindows, riverGradient(avenue.theme, haze, endRoof.y, endSill.y));
            fillShape(frame, endWindows,
                SolidColor{ haze(windowTint).withOpacity(1 - k_riverReflection) });
            fillShape(frame, endWindows, SolidColor{ haze(k_cityShadow).withOpacity(facadeShade) });
        }
        if (!dimEndWindows.isEmpty())
        {
            fillShape(frame, dimEndWindows, SolidColor{ haze(Color::between(endGlass, light, .25f)) });
        }
        if (!shopUpperEndWindows.isEmpty())
        {
            drawLitEndWindows(frame, shopUpperEndWindows, shopUpperEndGlowReach, displayLight, displayLight,
                k_shopWindowGlowOpacity);
        }
        if (!curtains.openings.isEmpty())
        {
            const ScopedCanvasClip clip{ frame.canvas, curtains.openings, &frame.toCanvas };
            fillShape(frame, curtains.fabric, SolidColor{ haze(k_cityShadow).withOpacity(.13f) });
            fillShape(frame, curtains.folds, SolidColor{ haze(k_cityShadow).withOpacity(.10f) });
        }
        addQuad(streetLedges, wall(back, roof, -2), wall(front, roof, -2),
            wall(front, eaves, -2), wall(back, eaves, -2));
        addQuad(endLedges, wall(front, roof, -2), wall(front, roof, faceWidth),
            wall(front, eaves, faceWidth), wall(front, eaves, -2));
        fillShape(frame, streetLedges, SolidColor{ haze(streetLedgeColor) });
        fillShape(frame, endLedges, SolidColor{ haze(endLedgeColor) });
        const auto bandPaint = [&](const Color wallColor) {
            const Color white = ambientColor(avenue.theme, 0xFFFFFFFF);
            return SolidColor{ haze(Color::between(wallColor, white, .05f)) };
        };
        fillShape(frame, streetBands, bandPaint(sideColor));
        fillShape(frame, endBands, bandPaint(endColor));
        fillShape(frame, windowSills, SolidColor{ haze(sillStone) });
        fillShape(frame, rails, SolidColor{ haze(charcoal) });
        fillShape(frame, railHighlights, SolidColor{ haze(Color::between(streetLedgeColor, trimHighlight, .6f)) });
        if (hasIronBalcony)
        {
            const float sill = roof + (balconyFloor + k_windowSillInStories) * story;
            const float farEnd = bayDepth(balconyBay, .12f);
            const float nearEnd = bayDepth(balconyBay, .82f);
            drawIronBalcony(frame, wall(farEnd, sill, -2), wall(nearEnd, sill, -2),
                avenue.camera.projectDepth(std::midpoint(farEnd, nearEnd)), haze(sillStone),
                haze(Color::between(sideColor, charcoal, .65f)));
        }
        // The glow spills across the mullions and railings in front of each lit pane.
        for (int bay = 0; bay < k_windowBays; ++bay)
        {
            spillLight(streetGlows[bay], litStreetGlowReaches[bay], lampGlow.withOpacity(k_windowGlowOpacity));
            spillLight(shopUpperStreetWindows[bay], shopUpperStreetGlowReaches[bay],
                displayLight.withOpacity(k_shopWindowGlowOpacity));
        }
        if (hasCellTower)
        {
            const FloatPoint base = wall(front, roof - k_atticHeight, faceWidth * k_cellTowerSetback);
            const SceneFrame tower = frame.within(Matrix3x2::Translation(base) * Matrix3x2::Scale(avenue.camera.projectDepth(front)));
            drawCellTower(tower, haze(shadedMaterial(0xFF554B53)), haze(shadedMaterial(0xFFABA09A)));
            for (const FloatPoint panelTop : { k_cellTowerLeftPanel.topCenter(), k_cellTowerRightPanel.topCenter() })
            {
                const SceneFrame perch = tower.within(Matrix3x2::Translation(panelTop) * Matrix3x2::Scale(.85f));
                drawPerchedBird(perch, charcoal, haze);
            }
        }
        if (hasTvAntenna)
        {
            drawTvAntenna(frame, building, avenue, haze(charcoal));
        }
        if (hasRooftopNeon(index))
        {
            drawRooftopNeon(frame, rooftopNeonFace(avenue, building), haze(charcoal), index, haze);
        }
        PixelPath attic;
        addQuad(attic, wall(back, roof), wall(front, roof), wall(front, roof - k_atticHeight, 5),
            wall(back, roof - k_atticHeight, 5));
        addQuad(attic, wall(front, roof), wall(front, roof, faceWidth), wall(front, roof - k_atticHeight, faceWidth - 5),
            wall(front, roof - k_atticHeight, 5));
        addQuad(attic, wall(front, roof - 8, 17), wall(front, roof - 8, 22),
            wall(front, roof - k_chimneyHeight, 22), wall(front, roof - k_chimneyHeight, 17));
        const Color slate = shadedMaterial(0xFF544655);
        fillShape(frame, attic, SolidColor{ haze(slate) });
        drawRooftopAnimals(avenue, frame, building, shadedMaterial, charcoal);
        drawDormers(frame, building, avenue, haze(sideColor), haze(endColor), haze(Color::between(slate, ledgeColor, .14f)),
            haze(Color::between(slate, ledgeColor, .36f)), haze(endGlass));
        const float bracketDepth = std::midpoint(bayDepth(k_windowBays - 2, k_windowBayEnd),
            bayDepth(k_windowBays - 1, k_windowBayStart));
        drawNeonShopSign(avenue, frame, shop, side, bracketDepth,
            wall(bracketDepth, ground - k_shopSignCenterInStories * story, -k_shopSignProjection));
    }

    void drawCellTowerWires(const Avenue& avenue, const FloatPoint sway, const Building& mast, const Building& nearer)
    {
        const float mastDepth = avenue.camera.projectDepth(k_buildingDepths[k_cellTowerLayer]);
        const float nearRoofDepth = avenue.camera.projectDepth(k_buildingDepths[k_cellTowerLayer + 1]);
        const FloatPoint shift = sway * (1 / avenue.scale);
        const SceneFrame frame = avenue.frame.within(Matrix3x2::Translation(shift * (k_horizonParallax + mastDepth)));
        const FloatPoint base = mast.wallPoint(avenue, mast.front, mast.roof - k_atticHeight,
            mast.faceWidth * k_cellTowerSetback);
        const FloatPoint chimney = nearer.wallPoint(avenue, nearer.front, nearer.roof - 8, 19.5f)
            + shift * (nearRoofDepth - mastDepth);
        const FloatPoint dormer = mast.wallPoint(avenue, std::midpoint(mast.back, mast.front),
            mast.roof - k_atticHeight, 3.5f);
        PixelPath wires;
        const auto addWire = [&](const FloatPoint joint, const FloatPoint anchor, const float firstDrop, const float secondDrop) {
            const FloatPoint start = base + joint * avenue.camera.projectDepth(mast.front);
            wires.moveTo(start);
            wires.cubicTo({ std::lerp(start.x, anchor.x, 1.0f / 3), std::lerp(start.y, anchor.y, firstDrop) },
                { std::lerp(start.x, anchor.x, 2.0f / 3), std::lerp(start.y, anchor.y, secondDrop) }, anchor);
        };
        addWire({ -3.2f, -53.5f }, chimney, .67f, .74f);
        addWire({ 4.3f, -49.5f }, dormer, .52f, .76f);
        const AvenueHaze haze = avenue.streetHaze(mast.front);
        const Color wire = ambientColor(avenue.theme, Color::between(0xFF362F3B, k_cityShadow, avenueShadeAtDepth(mast.front)));
        strokeShape(frame, wires, SolidColor{ haze(wire).withOpacity(.85f) }, .32f * avenue.camera.projectDepth(mast.front));
    }
}
