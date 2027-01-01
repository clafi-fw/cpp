module ClaFi.PathArt.HighWire.Buildings;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.HighWire.Railway;
import ClaFi.PathArt.HighWire.RoofSigns;
import ClaFi.PathArt.HighWire.Skyline;
import ClaFi.PathArt.HighWire.Storefronts;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Cpu.Canvas;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi::PathArt::HighWire
{
    using namespace ::ClaFi::Graphics;

    constexpr float k_shopSignCenterInStories{ 3.5f };
    constexpr float k_shopBandLightShare{ .50f };
    constexpr float k_shopBandGlowReachInStories{ .125f };
    constexpr float k_carmelleProjection = k_shopSignProjection / 4;
    constexpr int k_westPetShopBuilding = k_westCellTowerBuilding - 1;
    constexpr int k_windowBays{ 5 };
    constexpr int k_iceCreamReflectionBay{ k_windowBays / 2 };
    constexpr int k_iceCreamReflectionFloor{ 6 };
    constexpr float k_streetWindowHalfWidth{ .255f };
    constexpr float k_endWindowHalfWidth{ .23f };
    constexpr float k_balconyHalfWidth{ .34f };
    constexpr float k_jambWidthShare{ .045f };

    constexpr float k_curtainShare{ .82f };

    // The street wall draws a room's light apart from the end wall's.
    constexpr int k_streetWindowSalt{ 131 };

    constexpr std::size_t k_roomTintCount = WindowPalette{}.tints.size();
    constexpr std::size_t k_roomLightCount = k_roomTintCount * k_roomIntensities.size();

    constexpr CitySwatch k_wallShadow{ 0xFF3F3A50 };
    constexpr float k_roofRimStrength{ .60f };
    constexpr float k_corniceShadowHeight{ 3.8f };
    constexpr float k_cellTowerSetback{ .36f };
    constexpr float k_cellTowerPanelRadius{ .8f };
    constexpr int k_dormerCount{ 3 };
    constexpr int k_opticianBirdBay{ 2 };

    // Panel positions are measured down from the tip of the mast.
    const FloatRect k_cellTowerLeftPanel{ -8.2f, 9, -4.7f, 25 };

    const FloatRect k_cellTowerRightPanel{ 4.4f, 7, 8.6f, 23.5f };

    constexpr float k_dormerRidgeHeight{ 12.2f };

    struct WindowRelief
    {
        PixelPath reveals;
        PixelPath sillTops;
        PixelPath sillShadows;
        PixelPath balconyShadows;
    };

    void addWindowRelief(WindowRelief& relief, const auto& wall, const float farEdge, const float nearEdge,
        const float top, const float sill, const bool hasBalcony)
    {
        const float width = nearEdge - farEdge;
        const float jamb = farEdge + .075f * width;
        addQuad(relief.reveals, wall(farEdge, top), wall(jamb, top), wall(jamb, sill), wall(farEdge, sill));
        if (hasBalcony)
        {
            return;
        }
        const float overhang = .08f * width;
        const float start = farEdge - overhang;
        const float end = nearEdge + overhang;
        const float underside = sill + .55f;
        addQuad(relief.sillTops, wall(start, sill), wall(end, sill), wall(end, underside), wall(start, underside));
        addQuad(relief.sillShadows, wall(start, underside), wall(end, underside),
            wall(end + overhang, sill + 1.85f), wall(start + overhang, sill + 1.85f));
    }

    struct Balconies
    {
        PixelPath slabs;
        PixelPath ends;
        PixelPath postsAndReturns;
        PixelPath frontRails;
        PixelPath highlights;
    };

    void addBalcony(Balconies& balconies, const auto& wall, const float farEdge, const float nearEdge,
        const float wallDepth, const float sill, const float story, const bool isWide, WindowRelief* const relief)
    {
        const float projection = isWide ? 3.2f : 2.1f;
        const float top = sill - story * (isWide ? .25f : .20f);
        const float foot = sill - .95f;
        const float base = sill + 1.6f;
        const auto point = [&](const float position, const float elevation) {
            return wall(std::lerp(farEdge, nearEdge, position), elevation, -projection);
        };
        const auto panel = [&](PixelPath& path, const float left, const float right,
            const float upper, const float lower) {
            addQuad(path, point(left, upper), point(right, upper), point(right, lower), point(left, lower));
        };
        const auto end = [&](PixelPath& path, const float edge, const float upper, const float lower) {
            // Wind both returns in the same direction as the front where they overlap.
            addQuad(path, wall(edge, upper, -projection), wall(edge, upper),
                wall(edge, lower), wall(edge, lower, -projection));
        };
        panel(balconies.slabs, 0, 1, sill, base);
        if (relief)
        {
            const float offset = (nearEdge - farEdge) * .13f;
            addQuad(relief->balconyShadows, wall(farEdge, sill), wall(nearEdge, sill),
                wall(nearEdge + offset, base + projection), wall(farEdge + offset, base + projection));
        }
        end(balconies.ends, nearEdge, sill, base);
        panel(balconies.highlights, 0, 1, sill, sill + .20f);

        const float span = std::abs(point(1, sill).x - point(0, sill).x) / wallDepth;
        const float post = std::min(.08f, .58f / span);
        for (const float edge : { farEdge, nearEdge })
        {
            end(balconies.postsAndReturns, edge, top, top + .54f);
            end(balconies.highlights, edge, top, top + .16f);
            end(balconies.postsAndReturns, edge, foot, foot + .30f);
        }
        panel(balconies.frontRails, 0, 1, top, top + .54f);
        panel(balconies.highlights, 0, 1, top, top + .16f);
        panel(balconies.frontRails, 0, 1, foot, foot + .30f);
        for (const float start : { 0.0f, 1 - post })
        {
            panel(balconies.postsAndReturns, start, start + post, top - .38f, sill);
            panel(balconies.highlights, start, start + post, top - .38f, top - .22f);
        }
        const int gaps = std::clamp(static_cast<int>(std::round(span / 2.6f)), 4, 7);
        const float radius = std::min(.025f, .16f / span);
        for (int i = 1; i < gaps; ++i)
        {
            const float center = static_cast<float>(i) / gaps;
            panel(balconies.postsAndReturns, center - radius, center + radius, top, foot + .30f);
        }
    }

    void drawTvAntenna(const SceneFrame& frame, const Building& building, const Avenue& avenue, const Color metal)
    {
        const bool byLoungingCat = building.index == k_loungingCatBuilding;
        const bool byGrayCat = building.index == k_grayCatBuilding;
        const float position = byLoungingCat ? .395f : byGrayCat ? .90f
            : building.index == k_nearOpticianBuilding ? .21f : .60f;
        const float depth = std::lerp(building.back, building.front, position);
        const float ridge = building.roof - k_atticHeight;
        const FloatPoint base = building.wallPoint(avenue, depth, ridge, 5);
        const SceneFrame antenna = frame.within(Matrix3x2::Translation(base) * Matrix3x2::Scale(depth));
        const int antennaSeed = building.index == k_westCellTowerBuilding ? building.index + 1 : building.index;
        const float mastHeight = tvAntennaHeight(building.index) - 6 - 5 * pseudoRandom(antennaSeed, 13);
        const Matrix3x2 lean = Matrix3x2::RotationDeg(byLoungingCat ? 6.0f : byGrayCat ? -6.0f : 0.0f);
        const FloatPoint mastTop = lean.transform({ 0, -mastHeight });
        const float heading = k_2Pi * (byLoungingCat ? .40f : pseudoRandom(antennaSeed, 25));
        const float across = std::cos(heading);
        const float away = std::sin(heading);
        constexpr float k_depthForeshortening = .42f;
        const FloatPoint boomDirection = lean.transformVector({ across, -k_depthForeshortening * away });
        const FloatPoint rodDirection = lean.transformVector({ -away, -k_depthForeshortening * across });
        const auto boomAt = [&](const float distance) {
            return mastTop + boomDirection * distance;
        };

        const float cableRoute = pseudoRandom(antennaSeed, 26);
        const float entryDepth = byLoungingCat ? std::midpoint(building.back, building.front)
            : std::lerp(building.back, building.front, std::lerp(.10f, .94f, pseudoRandom(antennaSeed, 19)));
        const FloatPoint roofEntry = cableRoute > .67f
            ? building.wallPoint(avenue, building.front, building.roof - k_chimneyHeight + 1, 19.5f)
            : building.wallPoint(avenue, entryDepth, ridge, 5);
        const FloatPoint entry = (roofEntry - base) * (1 / depth);
        FloatPoint cableStart = boomAt(-5);
        PixelPath lead;
        lead.moveTo(cableStart);
        if (cableRoute < .33f)
        {
            const FloatPoint mastClip = mastTop * .48f;
            lead.quadTo({ cableStart.x, mastClip.y + 2 }, mastClip);
            cableStart = mastClip;
        }
        const float slack = std::lerp(3.0f, 15.0f, pseudoRandom(antennaSeed, 21));
        lead.quadTo(FloatPoint::between(cableStart, entry, .5f) + FloatPoint{ 0, slack }, entry);

        const SolidColor steel = { metal };
        antenna.drawPath(lead, steel, .43f);
        antenna.drawLine({ 0, 0 }, mastTop, steel, 1.15f);
        antenna.drawLine(boomAt(-11), boomAt(12), steel, .85f);
        for (int rod = 0; rod < 5; ++rod)
        {
            const FloatPoint center = boomAt(-10.5f + rod * 5.5f);
            const FloatPoint tip = rodDirection * (8.0f - rod * 1.04f);
            antenna.drawLine(center - tip, center + tip, steel, .70f);
        }
    }

    void drawCellTowerWires(const SceneFrame& frame, const Avenue& avenue, const Building& mast,
        const Matrix3x2& mount, const AtmosphericHaze& haze)
    {
        const CityColors colors = haze.colors;
        const float ridge = mast.roof - k_atticHeight;
        const float scale = mount.d;
        const bool west = mast.index == k_westCellTowerBuilding;
        const FloatPoint eave = mast.wallPoint(avenue, mast.front, ridge, west ? mast.faceWidth - 5 : 19.5f);
        const float anchorDepth = std::lerp(mast.back, mast.front, west ? .50f : .365f);
        const FloatPoint dormer = mast.wallPoint(avenue, anchorDepth, ridge, west ? 3.5f : 7.0f);
        PixelPath wires;
        const auto addWire = [&](const FloatPoint joint, const FloatPoint anchor, const float firstDrop, const float secondDrop) {
            const FloatPoint start = mount.transform(joint);
            wires.moveTo(start);
            wires.cubicTo({ std::lerp(start.x, anchor.x, 1.0f / 3), std::lerp(start.y, anchor.y, firstDrop) },
                { std::lerp(start.x, anchor.x, 2.0f / 3), std::lerp(start.y, anchor.y, secondDrop) }, anchor);
        };
        addWire({ -3.2f, 21.5f }, eave, .67f, .74f);
        addWire({ 4.3f, 25.5f }, dormer, .52f, .76f);
        const Color wire = ambientColor(avenue.theme,
            Color::between(colors(0xFF362F3B), colors.materials().cityShadow, avenueShadeAtDepth(scale)));
        frame.drawPath(wires, SolidColor{ haze(wire).withOpacity(.85f) }, .32f * scale);
    }

    void drawCellTowerMast(const SceneFrame& head, const Color steel, const Color panel)
    {
        constexpr float k_baseHalfWidth = 17.5f;
        constexpr float k_topHalfWidth = 2.5f;
        constexpr std::array<float, 5> k_braceHeights = { 0, 20, 36, 48, 56 };
        constexpr float k_headHeight{ 19 };
        constexpr float k_scale = (k_cellTowerHeight - k_headHeight) / k_braceHeights.back();
        const SceneFrame tower = head.within(Matrix3x2::Translation(0, k_cellTowerHeight) * Matrix3x2::Scale(k_scale));
        const SolidColor frameColor{ steel };
        const SolidColor shadedMetal{ Color::between(steel, panel, .36f) };
        head.drawLine({ 3, k_cellTowerHeight }, { 0, 0 }, shadedMetal, .95f);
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
        tower.drawPath(braces, shadedMetal, .78f);
        for (const float side : { -1.0f, 1.0f })
        {
            const float foot = side * k_baseHalfWidth;
            tower.drawLine({ foot, 0 }, { side * k_topHalfWidth, -k_braceHeights.back() }, frameColor, 1.35f);
            tower.fillRectangle({ foot - 2.1f, -1.2f, foot + 2.1f, 1 }, frameColor);
        }
        for (const float y : { 21.0f, 12.0f })
        {
            head.drawLine({ -6, y + 1 }, { 5.7f, y }, frameColor, 1.1f);
        }
        head.fillRoundedRectangle(k_cellTowerLeftPanel, k_cellTowerPanelRadius, shadedMetal);
        head.fillRoundedRectangle({ -7.7f, k_cellTowerLeftPanel.top, -5.6f, 24.6f }, .6f, SolidColor{ panel });
        head.fillRoundedRectangle(k_cellTowerRightPanel, k_cellTowerPanelRadius, shadedMetal);
        head.fillRoundedRectangle({ 5.1f, k_cellTowerRightPanel.top, k_cellTowerRightPanel.right, 23 },
            .6f, SolidColor{ panel });
    }

    Color buildingShade(const HighWireTheme theme)
    {
        return ambientColor(theme, CityColors{ theme }(0xFF090E20));
    }

    void drawRimLight(const SceneFrame& frame, const PixelPath& outline, const AtmosphericHaze& haze,
        const float strength)
    {
        if (outline.isEmpty())
        {
            return;
        }
        // The perch mirrors the east row so the light comes from the right in local coordinates.
        const ScopedCanvasClip clip{ frame.canvas, outline, &frame.toCanvas };
        PixelPath outside = outline;
        outside.setFillRule(FillRule::EvenOdd);
        outside.addRect(outline.controlBounds()->inflated(3));
        const Matrix3x2 cutout = frame.toCanvas * Matrix3x2::Translation(-.68f, .52f);
        const ScopedCanvasClip litEdge{ frame.canvas, outside, &cutout };
        const Color light = cityPalette(haze.colors.theme).sunDisk;
        const Color rim = haze(light).withOpacity(.72f * strength);
        frame.drawPath(outline, {
            PathDrawLayer::OuterGlow(rim, .68f, StrokeCap::Round, GlowFalloff::Smooth, BlendMode::Additive)
        });
    }

    void drawCatHead(const SceneFrame& head, const Color coat, const AtmosphericHaze& haze)
    {
        const CityColors colors = haze.colors;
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
        head.fillPath(face, SolidColor{ haze(coat) });
        drawRimLight(head, face, haze, 1.0f);
        head.fillEllipse({ 1.24f, -9.18f }, .52f, .35f, SolidColor{ haze(colors(0xFFB59872)) });

        PixelPath whiskers;
        whiskers.moveTo(1.98f, -8.04f);
        whiskers.quadTo({ .45f, -8.23f }, { -.8f, -7.85f });
        whiskers.moveTo(1.92f, -7.9f);
        whiskers.quadTo({ .68f, -7.69f }, { -.34f, -7.07f });
        head.drawPath(whiskers, SolidColor{ haze(Color::between(coat, colors(0xFF737178), .25f)) }, .14f);
    }

    void drawRooftopCat(const SceneFrame& cat, const Color coat, const bool crouching, const AtmosphericHaze& haze)
    {
        const SolidColor fur{ haze(coat) };
        PixelPath tail;
        tail.moveTo(-2, -1.2f);
        tail.cubicTo({ -5, -.4f }, { -7.1f, -.7f }, { -7.8f, -2.5f });
        tail.cubicTo({ -8.4f, -4.2f }, { -7.5f, -5.2f }, { -8.3f, -5.9f });
        tail.cubicTo({ -9.8f, -6.1f }, { -9.6f, -3.4f }, { -9, -2 });
        tail.quadTo({ -7.5f, .8f }, { -2, 0 });
        tail.close();
        cat.fillPath(tail, fur);
        drawRimLight(cat, tail, haze, .65f);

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
        cat.fillPath(body, fur);
        drawRimLight(cat, body, haze, .85f);

        const SceneFrame head = cat.within(crouching ? Matrix3x2::Translation(2.4f, 2) : Matrix3x2{});
        drawCatHead(head, coat, haze);
    }

    void drawCatAtEave(const SceneFrame& cat, const Color coat, const Color tailTip, const AtmosphericHaze& haze)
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
        cat.fillPath(body, SolidColor{ haze(coat) });
        drawRimLight(cat, body, haze, .85f);

        PixelPath tail;
        tail.moveTo(-4.75f, -1.9f);
        tail.cubicTo({ -5.7f, -.45f }, { -4.8f, .6f }, { -3.25f, .95f });
        tail.cubicTo({ -.6f, 1.5f }, { 1.5f, 2.1f }, { 1.45f, 4.15f });
        tail.quadTo({ 1.35f, 4.85f }, { .75f, 4.7f });
        tail.cubicTo({ .25f, 4.55f }, { .65f, 3.5f }, { -.45f, 3.05f });
        tail.cubicTo({ -1.95f, 2.35f }, { -4.7f, 2.15f }, { -5.65f, .8f });
        tail.quadTo({ -6.6f, -.8f }, { -5.35f, -2.3f });
        tail.close();
        cat.fillPath(tail, LinearGradient::Simple({ 0, 3.4f }, { 0, 3.55f }, haze(coat), haze(tailTip)));
        drawRimLight(cat, tail, haze, .58f);
        const SceneFrame head = cat.within(Matrix3x2::Translation(.9f, -9.55f)
            * Matrix3x2::RotationDeg(-12) * Matrix3x2::Translation(0, 8));
        drawCatHead(head, coat, haze);
    }

    void drawPerchedBird(const SceneFrame& bird, const Color plumage, const AtmosphericHaze& haze,
        const RadialGradient* spill = nullptr)
    {
        const SolidColor feathers{ haze(plumage) };
        PixelPath legs;
        legs.moveTo(-.5f, -1.4f);
        legs.lineTo(-.7f, .1f);
        legs.lineTo(-.1f, .1f);
        legs.moveTo(.6f, -1.5f);
        legs.lineTo(.8f, 0);
        legs.lineTo(1.5f, 0);
        bird.drawPath(legs, feathers, .32f);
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
        bird.fillPath(body, feathers);
        PixelPath wing;
        wing.moveTo(-2.3f, -2.2f);
        wing.quadTo({ -.6f, -4 }, { 1, -3.9f });
        wing.quadTo({ .7f, -2.6f }, { -2.3f, -2.2f });
        wing.close();
        bird.fillPath(wing, SolidColor{ haze(Color::between(plumage, haze.colors(0xFFA59180), .44f)) });
        drawRimLight(bird, body, haze, .92f);
        drawRimLight(bird, wing, haze, .23f);
        if (spill)
        {
            // Shift the silhouette away from the beacon so only the feathers facing it catch the light.
            constexpr float k_expansion{ .045f };
            const Matrix3x2 shadow = Matrix3x2::Translation(spill->center * -k_expansion)
                * Matrix3x2::Scale(1 + k_expansion);
            const ScopedCanvasClip clip{ bird.canvas, body, &bird.toCanvas };
            bird.drawPath(body, { PathDrawLayer{
                .geometry = { .mode = PathRenderMode::OuterGlow, .strokeWidth = .85f },
                .brush = *spill,
                .blendMode = BlendMode::Additive
            } }, shadow);
        }
    }

    float dormerDepth(const Building& building, const int bay)
    {
        return std::lerp(building.back, building.front, (bay + .5f) / k_dormerCount);
    }

    bool hasDormerBird(const Building& building, const int bay)
    {
        return (building.index == k_loungingCatBuilding && bay == 0)
            || (building.index == k_grayCatBuilding && (bay == 1 || bay == 2))
            || (building.index == k_nearOpticianBuilding && bay == k_opticianBirdBay);
    }

    bool hasRidgeCat(const Building& building)
    {
        return building.index == k_grayCatBuilding || building.index == k_loungingCatBuilding;
    }

    void drawCellTower(const SceneFrame& frame, const Avenue& avenue, const Building& building,
        const auto& material, const Color plumage)
    {
        const bool west = building.index == k_westCellTowerBuilding;
        const float depth = west ? building.front : std::lerp(building.back, building.front, .24f);
        const float elevation = building.roof - k_atticHeight - k_cellTowerHeight;
        FloatPoint tip = building.wallPoint(avenue, depth, elevation, building.faceWidth * k_cellTowerSetback);
        if (!west)
        {
            // Keep the mast clear of the perched bird as the street narrows in portrait views.
            const float birdDepth = dormerDepth(building, k_opticianBirdBay);
            tip.x = building.wallPoint(avenue, birdDepth, building.roof, 1).x - 16 * depth;
        }
        const Matrix3x2 mount = Matrix3x2::Translation(tip) * Matrix3x2::Scale(-building.side * depth, depth);
        const AtmosphericHaze haze = avenue.streetHaze(depth);
        drawCellTowerWires(frame, avenue, building, mount, haze);
        const SceneFrame head = frame.within(mount);
        drawCellTowerMast(head, haze(material(haze.colors(0xFF554B53))), haze(material(haze.colors(0xFFABA09A))));
        const Color beacon = haze.glowing(haze.colors.materials().roofLightColor);
        for (const FloatRect& panel : { k_cellTowerLeftPanel, k_cellTowerRightPanel })
        {
            const FloatPoint panelTop = panel.topCenter();
            head.fillRoundedRectangle(panel, k_cellTowerPanelRadius, RadialGradient{
                .center = { .85f * panelTop.x, panelTop.y },
                .radiusX = 1.25f * panel.width(), .radiusY = 3,
                .stops = { { 0, beacon.withOpacity(.30f) }, { .30f, beacon.withOpacity(.15f) },
                    { 1, beacon.withAlpha(0) } }
            });
            if (west)
            {
                const float top = panel.top + .20f;
                head.drawLine({ panel.left + k_cellTowerPanelRadius, top }, { panel.right - k_cellTowerPanelRadius, top },
                    SolidColor{ haze(buildingShade(avenue.theme)).withOpacity(.80f) }, .40f);
                constexpr float k_perchScale{ .85f };
                const SceneFrame perch = head.within(Matrix3x2::Translation(panelTop) * Matrix3x2::Scale(k_perchScale));
                const RadialGradient spill = RadialGradient::Simple(-panelTop / k_perchScale, 12 / k_perchScale,
                    beacon.withOpacity(.90f), beacon.withAlpha(0));
                drawPerchedBird(perch, plumage, haze, &spill);
            }
        }
        head.drawGlow({ 0, 0 }, 17, beacon.withOpacity(.16f), 1, BlendMode::Additive);
        drawRoofLight(head, { 0, 0 }, beacon, 1.05f, 7.5f);
    }

    void drawRooftopAnimals(const Avenue& avenue, const SceneFrame& frame, const Building& building,
        const auto& material, const Color plumage)
    {
        const AtmosphericHaze haze = avenue.streetHaze(building.front);
        const auto perch = [&](const float depth, const float height, const float setback, const float size) {
            const FloatPoint feet = building.wallPoint(avenue, depth, building.roof - height, setback);
            return frame.within(Matrix3x2::Translation(feet)
                * Matrix3x2::Scale(-building.side * depth * size, depth * size));
        };
        if (building.hasCellTower)
        {
            drawPerchedBird(perch(building.front, k_chimneyHeight, 19.5f, .85f), plumage, haze);
        }
        if (building.index == k_westCellTowerBuilding)
        {
            const float seatedCatSetback = std::lerp(5.0f, building.faceWidth - 5, .66f);
            drawCatAtEave(perch(building.front, k_atticHeight, seatedCatSetback, .90f),
                material(haze.colors(0xFF3E3946)), material(haze.colors(0xFFA09A99)), haze);
            drawRooftopCat(perch(building.front, k_atticHeight, 34, 1), material(haze.colors(0xFF754B44)), false, haze);
        }
        else if (hasRidgeCat(building))
        {
            const bool leftRoof = building.index == k_loungingCatBuilding;
            const SceneFrame forepaws = perch(building.back, k_atticHeight, k_atticSetback, leftRoof ? .80f : 1);
            const float ridge = building.roof - k_atticHeight;
            const FloatPoint alongRidge = building.wallPoint(avenue, building.back, ridge, k_atticSetback)
                - building.wallPoint(avenue, building.front, ridge, k_atticSetback);
            // The perch mirrors the east row. Turn the cat about its forepaws in that local frame.
            const float angle = std::atan2(alongRidge.y, -building.side * alongRidge.x);
            const Matrix3x2 pose = Matrix3x2::Rotation(angle) * Matrix3x2::Translation(-6, 0);
            drawRooftopCat(forepaws.within(pose), material(haze.colors(0xFF443C45)), true,
                avenue.streetHaze(building.back));
        }
        for (int bay = 0; bay < k_dormerCount; ++bay)
        {
            if (hasDormerBird(building, bay))
            {
                const float depth = dormerDepth(building, bay);
                drawPerchedBird(perch(depth, k_dormerRidgeHeight - .5f, 1, .93f), plumage, avenue.streetHaze(depth));
            }
        }
    }

    void drawDormers(const SceneFrame& frame, const Building& building, const Avenue& avenue, const Color wall,
        const Color sideWall, const Color roofSlate, const Color roofHighlight, const Color atticInterior,
        const std::optional<RooftopSignLight>& signLight)
    {
        constexpr float k_faceHalfWidth{ .82f };
        constexpr float k_capThickness{ .45f };
        constexpr float k_baseHeight{ k_atticHeight / 5 };
        constexpr float k_wallTop{ std::lerp(k_dormerRidgeHeight, k_atticHeight, k_faceHalfWidth) };
        for (int bay = 0; bay < k_dormerCount; ++bay)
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
            Color slate = roofSlate;
            Color sunlitSlate = roofHighlight;
            if (signLight)
            {
                const int emblemBay = building.side < 0 ? k_dormerCount - 1 : 0;
                const Color emission = bay == emblemBay ? signLight->emblem : signLight->lettering;
                const LinearLight spill = LinearLight::From(emission, .26f * signLight->opacity);
                slate = addLight(slate, spill);
                sunlitSlate = addLight(sunlitSlate, spill);
            }
            PixelPath shadow;
            addQuad(shadow, at(.45f, k_atticHeight, k_atticSetback), at(2.5f, 7.7f, 4.2f),
                at(3.14f, k_baseHeight), at(.52f, k_baseHeight));
            frame.fillPath(shadow, SolidColor{ atticInterior.withOpacity(.68f) });
            PixelPath soffit;
            addQuad(soffit, farEave, nearEave, backNearEave, backFarEave);
            frame.fillPath(soffit, SolidColor{ sideWall });
            PixelPath farPitch;
            addQuad(farPitch, farEave, ridge, backRidge, backFarEave);
            frame.fillPath(farPitch, SolidColor{ sunlitSlate });
            PixelPath nearPitch;
            addQuad(nearPitch, ridge, nearEave, backNearEave, backRidge);
            frame.fillPath(nearPitch, SolidColor{ slate });

            PixelPath cheek;
            addQuad(cheek, at(k_faceHalfWidth, k_baseHeight), at(k_faceHalfWidth, k_wallTop),
                at(k_faceHalfWidth, k_wallTop, 5), at(k_faceHalfWidth, k_atticHeight, 5));
            frame.fillPath(cheek, SolidColor{ sideWall });
            PixelPath gable;
            gable.moveTo(at(-k_faceHalfWidth, k_baseHeight));
            gable.lineTo(at(-k_faceHalfWidth, k_wallTop));
            gable.lineTo(ridge);
            gable.lineTo(at(k_faceHalfWidth, k_wallTop));
            gable.lineTo(at(k_faceHalfWidth, k_baseHeight));
            gable.close();
            frame.fillPath(gable, SolidColor{ wall });
            PixelPath fascia;
            fascia.moveTo(farEave);
            fascia.lineTo(ridge);
            fascia.lineTo(nearEave);
            fascia.lineTo(at(1, k_atticHeight - k_capThickness));
            fascia.lineTo(at(0, k_dormerRidgeHeight - k_capThickness));
            fascia.lineTo(at(-1, k_atticHeight - k_capThickness));
            fascia.close();
            frame.fillPath(fascia, SolidColor{ slate });
            const SolidColor highlight = { sunlitSlate };
            const bool perched = hasDormerBird(building, bay);
            const Color ridgeColor = perched ? slate : sunlitSlate;
            // The front foot rests just below the peak on the sloping trim.
            const Brush trim = perched ? Brush{ LinearGradient::Simple(
                FloatPoint::between(farEave, ridge, .62f), FloatPoint::between(farEave, ridge, .88f),
                sunlitSlate, slate) } : Brush{ highlight };
            frame.drawLine(farEave, ridge, trim, .82f * depth);
            frame.drawLine(ridge, backRidge, SolidColor{ ridgeColor }, .52f * depth);
            frame.drawLine(at(-k_faceHalfWidth, k_baseHeight), at(-k_faceHalfWidth, k_wallTop),
                highlight, .60f * depth);
            constexpr float k_openingBase{ k_baseHeight + .9f };
            PixelPath opening;
            addQuad(opening, at(-.47f, 8.1f), at(.47f, 8.1f), at(.47f, k_openingBase), at(-.47f, k_openingBase));
            frame.fillPath(opening, SolidColor{ atticInterior });
            PixelPath jamb;
            addQuad(jamb, at(-.47f, 8.1f), at(-.35f, 7.9f), at(-.35f, k_openingBase), at(-.47f, k_openingBase));
            frame.fillPath(jamb, SolidColor{ Color::between(atticInterior, sideWall, .45f) });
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
        const AtmosphericHaze haze = avenue.streetHaze(depth);
        const FloatPoint center = building.wallPoint(avenue, depth, building.roof - 5.8f, 1);
        const SceneFrame eyes = avenue.frame.within(Matrix3x2::Translation(center + layerShift * (1 / avenue.scale))
            * Matrix3x2::Scale(depth));
        if (!isVisible(eyes, { -2, -1, 2, 1 }))
        {
            return;
        }
        const LinearLight scattered = haze.scatteredLight();
        const Color glow = addLight(haze.colors(0xFFFFC451), scattered).withOpacity(.64f * opening);
        const SolidColor glint{ addLight(haze.colors(0xFFFFEBA2), scattered) };
        for (const float side : { -1.0f, 1.0f })
        {
            const FloatPoint eye = { side * .78f + building.side * .16f, 0 };
            eyes.drawGlow(eye, .81f, glow, 1, BlendMode::Additive);
            eyes.fillEllipse(eye, .46f, .27f * opening, glint, -side * .16f * opening);
        }
    }

    struct Room
    {
        bool isLit;
        std::size_t lightIndex;
        float curtainOpening;
        float gather;
    };

    float litRoomShare(const int facade, const int floor)
    {
        constexpr float k_darkFloor{ .6f };
        constexpr float k_floorRange{ .8f };
        const float floorLight = pseudoRandom(facade, 60 + static_cast<float>(floor) * 1.7f);
        return k_litWindowShare * (k_darkFloor + k_floorRange * floorLight);
    }

    constexpr std::size_t roomLightIndex(const float choice)
    {
        // Each tint has an equal share. The fraction within it picks the brightness.
        const float scaled = choice * k_roomTintCount;
        const auto tint = std::min(static_cast<std::size_t>(scaled), k_roomTintCount - 1);
        return tint * k_roomIntensities.size() + roomIntensityIndex(scaled - static_cast<float>(tint));
    }

    Room roomAt(const int facade, const int floor, const int bay, const float litShare, const bool shouldDrawCurtains)
    {
        const float room = static_cast<float>(floor * k_windowBays + bay);
        const bool isLit = pseudoRandom(facade, 200 + room) < litShare;
        const float opening = shouldDrawCurtains ? pseudoRandom(facade, 400 + room) : 1;
        return {
            .isLit = isLit,
            .lightIndex = isLit ? roomLightIndex(pseudoRandom(facade, 300 + room)) : 0,
            .curtainOpening = opening,
            .gather = opening <= k_curtainShare ? pseudoRandom(facade, 500 + room) : 0
        };
    }

    Color buildingLight(const WindowPalette& palette, const int index)
    {
        return Color::between(palette.warm, palette.pale, pseudoRandom(index, 81));
    }

    Color roomLight(const WindowPalette& palette, const Color light, const std::size_t lightIndex)
    {
        // The pane, its halo and the reflected room share one light index.
        const std::size_t tintIndex = lightIndex / k_roomIntensities.size();
        const float intensity = k_roomIntensities[lightIndex % k_roomIntensities.size()];
        const Color room = Color::between(light, palette.tints[tintIndex], .75f);
        return LinearLight::From(room, intensity).displayColor();
    }

    bool hasArchedWindows(const int storyNumber)
    {
        return storyNumber % 3 == 2;
    }

    constexpr float bayPosition(const int bay, const float offset)
    {
        return (windowCenter(bay, k_windowBays) + offset) / k_windowBays;
    }

    void forEachFacadeBand(const Building& building, const auto& visit)
    {
        const int upperFloors = building.floors - k_shopFacadeFloors;
        for (int floor = 0; floor < upperFloors; ++floor)
        {
            // Each band sits between the sill and the row of arches below it.
            if (!hasArchedWindows(building.floors - floor - 1))
            {
                continue;
            }
            const float bottom = facadeBandBottomInStories(floor, upperFloors);
            visit(bottom - k_facadeBandHeight, bottom, floor + 1 == upperFloors);
        }
    }

    [[nodiscard]] Color shopBandColor(const Shop& shop, const Color paint, const HighWireTheme theme)
    {
        const float intensity = k_shopBandLightShare * .30f * cityLighting(theme).artificialLightScale;
        return addLight(shop.joineryColor(paint), LinearLight::From(shop.windowLight, intensity));
    }

    [[nodiscard]] Color shopBandGlow(const Shop& shop, const AtmosphericHaze& haze, const float lightShare = 1)
    {
        return shop.windowLight.withOpacity(1.44f * lightShare * neonSpillOpacity(haze));
    }

    [[nodiscard]] LinearGradient shopBandFade(const Color glow, const FloatPoint start, const FloatPoint end)
    {
        constexpr int k_steps = 8;
        LinearGradient fade{ start, end, {} };
        fade.stops.reserve(k_steps + 1);
        for (int step = 0; step <= k_steps; ++step)
        {
            const float t = static_cast<float>(step) / k_steps;
            fade.stops.push_back({ t, glow.faded(falloffAt(GlowFalloff::Smooth, t)) });
        }
        return fade;
    }

    void drawStreetBandFade(const SceneFrame& frame, const Color glow, const FloatPoint far, const FloatPoint near,
        const FloatPoint farLimit, const FloatPoint nearLimit)
    {
        // The band and the outer edge of the glow converge. Each triangle holds one edge at constant brightness.
        const auto triangle = [&](const FloatPoint a, const FloatPoint b, const FloatPoint tip, const bool atBand) {
            const FloatPoint edge = b - a;
            const FloatPoint base = a + edge * ((tip - a).dot(edge) / edge.lengthSquared());
            const LinearGradient fade = atBand ? shopBandFade(glow, base, tip) : shopBandFade(glow, tip, base);
            PixelPath path;
            path.moveTo(a);
            path.lineTo(b);
            path.lineTo(tip);
            path.close();
            frame.drawPath(path, { PathDrawLayer{ .brush = fade, .blendMode = BlendMode::Additive } });
        };
        triangle(far, near, nearLimit, true);
        triangle(nearLimit, farLimit, far, false);
    }

    void drawProjectedStreet(const Avenue& avenue, const SceneFrame& wall, const WindowProjection& projection,
        const Color tint, const float lightShare, const float back, const float front)
    {
        const float ground = avenue.height - avenue.horizon;
        const float bend = projection.curvature;
        forEachBuilding(avenue, k_tunnelDepth, std::numeric_limits<float>::infinity(), [&](const Building& building) {
            if (building.side != projection.buildingSide || building.front <= back || building.back >= front)
            {
                return;
            }
            const float roof = building.roof / ground;
            const float height = building.heightInStories;
            const auto point = [&](const float along, const float floor) {
                const float projectedDepth = std::lerp(building.back, building.front, along);
                const float elevation = std::lerp(roof, 1.0f, floor / height);
                return projection.wallAt(elevation) * projectedDepth;
            };
            const auto panel = [&](PixelPath& path, const float left, const float right, const float top, const float bottom) {
                const FloatPoint start = point(left, top);
                if (bend == 0)
                {
                    addQuad(path, start, point(right, top), point(right, bottom), point(left, bottom));
                    return;
                }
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
            panel(facade, 0, 1, 0, height);
            PixelPath ledges;
            PixelPath shopBand;
            panel(ledges, 0, 1, 0, .09f);
            forEachFacadeBand(building, [&](const float top, const float bottom, const bool isShopBand) {
                panel(isShopBand ? shopBand : ledges, 0, 1, top, bottom);
            });
            std::array<PixelPath, k_roomLightCount> lights;
            const Shop shop = shopAt(avenue.theme, building.index);
            PixelPath displays;
            const int upperFloors = building.floors - k_shopFacadeFloors;
            const int streetFacade = building.index + k_streetWindowSalt;
            for (int floor = 0; floor < upperFloors; ++floor)
            {
                const float litShare = litRoomShare(streetFacade, floor);
                const float sill = windowSillInStories(floor, upperFloors);
                for (int bay = 0; bay < k_windowBays; ++bay)
                {
                    const Room room = roomAt(streetFacade, floor, bay, litShare, false);
                    // An unlit room leaves an opening onto the sky reflected in the pane.
                    PixelPath& panes = room.isLit ? lights[room.lightIndex] : facade;
                    const float left = bayPosition(bay, -k_streetWindowHalfWidth);
                    const float right = bayPosition(bay, k_streetWindowHalfWidth);
                    panel(panes, left, right, sill - k_windowHeightInStories, sill);
                }
            }
            forEachDisplayBay([&](const float left, const float right) {
                panel(displays, left, right, height - k_shopFacadeFloors + k_shopWindowHeadInset, height - k_shopWindowSill);
            });
            PixelPath surround;
            panel(surround, 0, 1, height - k_shopFacadeFloors, height);
            const AtmosphericHaze haze = avenue.streetHaze(building.front);
            const auto material = [&](const Color color) {
                const Color surface = Color::between(tint, haze(color), projection.reflectance);
                return SolidColor{ LinearLight::From(surface).displayColor() };
            };
            const Color paint = ambientColor(avenue.theme, shop.lacquer);
            wall.fillPath(facade, material(ambientColor(avenue.theme, haze.colors(k_wallShadow))));
            wall.fillPath(surround, material(paint));
            const float projectedStory = (point(1, height) - point(1, 0)).length() / height;
            const float reach = k_shopBandGlowReachInStories * projectedStory;
            const Color glow = shopBandGlow(shop, haze, lightShare);
            // The shadow covers the band too. Paint the dimmer strip over it so the spill keeps its full strength.
            wall.drawPath(shopBand, {
                PathDrawLayer::Shadow(glow, reach, GlowFalloff::Smooth, BlendMode::Additive),
                PathDrawLayer{ .brush = material(shopBandColor(shop, paint, avenue.theme)) },
                PathDrawLayer::Fill(glow.faded(k_shopBandLightShare), BlendMode::Additive)
            });
            wall.fillPath(ledges, material(ambientColor(avenue.theme, haze.colors(0xFF956F64))));
            const WindowPalette& windows = cityTheme(avenue.theme).windows;
            const Color light = buildingLight(windows, building.index);
            const float exposure = lightShare * lampExposure(avenue.theme);
            const LinearLight background = LinearLight::From(tint) + haze.scatteredLight(exposure);
            const float intensity = exposure * cityLighting(avenue.theme).artificialLightScale;
            const auto reflectedLight = [&](const Color color) {
                return SolidColor{ (background + LinearLight::From(color, intensity)).displayColor() };
            };
            for (std::size_t i = 0; i < lights.size(); ++i)
            {
                if (!lights[i].isEmpty())
                {
                    wall.fillPath(lights[i], reflectedLight(roomLight(windows, light, i)));
                }
            }
            wall.fillPath(displays, reflectedLight(shop.windowLight));
        });
    }

    void drawReflectedStreet(const Avenue& avenue, const SceneFrame& wall, const WindowProjection& projection)
    {
        drawProjectedStreet(avenue, wall, projection, streetReflectionTint(avenue.theme), .28f, 0,
            std::numeric_limits<float>::infinity());
    }

    float shopSignDepth(const Building& building, const int firstBay)
    {
        const auto depth = [&](const int bay) {
            return std::lerp(building.back, building.front, bayPosition(bay, 0));
        };
        return std::midpoint(depth(firstBay), depth(firstBay + 1));
    }

    float shopSignElevation(const Avenue& avenue, const Building& building)
    {
        const float story = (avenue.height - avenue.horizon - building.roof) / building.heightInStories;
        return building.roof + (building.floors - k_shopSignCenterInStories) * story;
    }

    std::array<ShopSign, 2> lowerShopSigns(const Avenue& avenue, const Building& building)
    {
        const float center = shopSignElevation(avenue, building);
        const auto sign = [&](const ShopSignKind kind, const int bay) {
            const float depth = shopSignDepth(building, bay);
            return ShopSign{ kind, building.side, depth, building.wallPoint(avenue, depth, center, -k_shopSignProjection) };
        };
        // The side street occupies a lot but has no sign in the alternating row.
        const bool pastSideStreet = building.side < 0 && building.index >= k_loungingCatBuilding;
        const int position = building.index - (pastSideStreet ? 1 : 0);
        const bool showsHours = building.side < 0 ? position % 2 == 1 : position % 2 == 0;
        const ShopSignKind kind = showsHours ? ShopSignKind::Hours : ShopSignKind::DownArrow;
        return { sign(ShopSignKind::Emblem, k_windowBays - 2), sign(kind, 0) };
    }

    float endWallDepth(const Building& building, const float setback)
    {
        // Both walls span five bays. A setback from the end wall runs parallel to the avenue.
        return building.front - setback * (building.front - building.back) / building.faceWidth;
    }

    float carmelleElevation(const Building& building, const float story)
    {
        const int rows = building.floors - k_shopFacadeFloors;
        const float midRow = std::midpoint(windowCenter(rows - 2, rows), windowCenter(rows - 1, rows));
        return building.roof + midRow * story;
    }

    CarmelleSign carmelleSign(const Avenue& avenue, const SceneFrame& frame, const Building& building,
        const float story, const float setback)
    {
        // Center the mounts on the wall between the lowest two rows of four windows.
        constexpr float k_fourBayCenter = std::midpoint(bayPosition(0, 0), bayPosition(3, 0));
        const float elevation = carmelleElevation(building, story);
        const float depth = endWallDepth(building, setback);
        const FloatPoint center = building.wallPoint(avenue, depth, elevation, building.faceWidth * k_fourBayCenter);

        const float cornerX = avenue.roadPoint(sideStreetWallDepths().second, -building.curb).x;
        const float wallX = building.wallPoint(avenue, building.front, elevation).x;
        const float width = std::min(.54f * building.faceWidth * building.front, .83f * (wallX - cornerX));
        const float signDepth = endWallDepth(building, -k_carmelleProjection);
        return { frame, center, width * (depth / signDepth) };
    }

    float addCarmelleLight(LinearGradient& rim, const Building& source, const Avenue& avenue,
        const Color sky, const float strength)
    {
        const float ground = avenue.height - avenue.horizon;
        const auto position = [&](const float depth, const float elevation) {
            const float y = source.wallPoint(avenue, depth, elevation).y;
            return (y - rim.startPoint.y) / (rim.endPoint.y - rim.startPoint.y);
        };
        const float story = (ground - source.roof) / source.heightInStories;
        const float signDepth = endWallDepth(source, -k_carmelleProjection);
        const float sign = position(signDepth, carmelleElevation(source, story));
        const float crown = position(source.front, ground - (k_shopFacadeFloors - k_shopWindowHeadInset) * story);
        const float sill = position(source.front, ground - k_shopWindowSill * story);

        const Shop& shop = shopAt(avenue.theme, source.index);
        const bool moonlit = isMoonlit(avenue.theme);
        const float neonStart = (moonlit ? .91f : .85f) * sign;
        if (moonlit)
        {
            rim.stops.push_back({ .50f * sign, sky.withOpacity(.09f) });
            rim.stops.push_back({ .74f * sign, Color::between(sky, shop.neon, .42f).withOpacity(.09f) });
        }
        else
        {
            rim.stops.push_back({ .60f * sign, shop.neon.withAlpha(0) });
        }
        rim.stops.insert(rim.stops.end(), {
            { neonStart, shop.neon.withOpacity(.64f * strength) },
            { sign, shop.neon.withOpacity(.94f * strength) },
            { std::midpoint(crown, sill), shop.windowLight.withOpacity(.82f * strength) },
            { sill, shop.windowLight.withOpacity(.72f * strength) },
            { std::midpoint(sill, 1.0f), shop.windowLight.withOpacity(.62f * strength) },
            { 1, shop.windowLight.withAlpha(0) }
        });
        return neonStart;
    }

    void drawCornerLight(const Avenue& avenue, const SceneFrame& frame, const Building& building,
        const float eaves, const Color daylight)
    {
        const bool moonlit = isMoonlit(avenue.theme);
        const float depth = building.back;
        const FloatPoint top = building.wallPoint(avenue, depth, eaves + k_corniceShadowHeight);
        const FloatPoint foot = building.wallPoint(avenue, depth, avenue.height - avenue.horizon);
        const auto band = [&](const float width) {
            return FloatRect::FromPoints({ top.x + building.side * width * depth, top.y }, foot);
        };
        const AtmosphericHaze haze = avenue.streetHaze(depth);
        const Color sky = moonlit ? haze(haze.colors.materials().moonRim) : daylight;
        LinearGradient rim{ top, foot, {} };
        if (moonlit)
            rim.stops.push_back({ 0, sky.withOpacity(.144f) });
        float neonStart = 1;
        if (building.index == k_loungingCatBuilding)
        {
            forEachBuilding(avenue, k_tunnelDepth, depth, [&](const Building& source) {
                if (source.facesSideStreet())
                    neonStart = addCarmelleLight(rim, source, avenue, sky, neonSpillOpacity(haze));
            });
        }
        if (moonlit && rim.stops.size() == 1)
        {
            rim.stops.insert(rim.stops.end(), {
                { .25f, sky.withOpacity(.09f) }, { .60f, sky.withOpacity(.045f) }, { 1, sky.withAlpha(0) }
            });
        }
        constexpr float k_reach{ 3.8f };
        PixelPath corner;
        corner.moveTo(top);
        corner.lineTo(foot);
        const auto drawRim = [&](LinearGradient& light, const BlendMode blend, const float glowShare) {
            frame.fillRectangle(band(.45f), light, blend);
            for (GradientStop& stop : light.stops)
                stop.color = stop.color.faded(stop.position >= neonStart ? .76f : glowShare);
            const ScopedCanvasClip clip{ frame.canvas, frame.toCanvas.mapRect(band(k_reach)) };
            frame.drawPath(corner, { PathDrawLayer{
                .geometry = { .mode = PathRenderMode::OuterGlow, .strokeWidth = k_reach * depth,
                    .falloff = GlowFalloff::Smooth },
                .brush = light,
                .blendMode = blend
            } });
        };
        if (!moonlit)
        {
            // Fade the reflected sunlight out where the shop light takes over.
            LinearGradient sun{ top, foot, {
                { 0, sky }, { .60f * neonStart, sky.faded(.30f) }, { neonStart, sky.withAlpha(0) }
            } };
            drawRim(sun, BlendMode::SourceOver, .40f);
        }
        if (!rim.stops.empty())
            drawRim(rim, BlendMode::Additive, .54f);
    }

    void forEachShopSign(const Avenue& avenue, const Building& building, const auto& visit)
    {
        const auto [emblem, farSign] = lowerShopSigns(avenue, building);
        visit(emblem);
        visit(farSign);
        if (building.index == k_westPetShopBuilding)
        {
            const float story = (avenue.height - avenue.horizon - building.roof) / building.heightInStories;
            const float top = building.roof + story + 10;
            const float centerY = avenue.horizon + (top - k_saleSignTop) * emblem.depth;
            visit(ShopSign{ ShopSignKind::Sale, building.side, emblem.depth, { emblem.center.x, centerY } });
        }
    }

    void drawShopSignSpill(const Avenue& avenue, const SceneFrame& frame, const Building& building, const Shop& shop)
    {
        constexpr float k_reach{ 26 };
        const CityColors colors = { avenue.theme };
        const auto& tint = cityLighting(avenue.theme).signTint;
        const auto draw = [&](const FloatPoint mount, const FloatPoint across, const float depth,
            const float reach, const Color emission) {
            const SceneFrame wall = frame.within({
                .a = across.x,
                .b = across.y,
                .d = reach * depth,
                .e = mount.x,
                .f = mount.y
            });
            const float strength = neonSpillOpacity(avenue.streetHaze(depth));
            wall.fillRectangle({ -1, -1, 1, 1 }, RadialGradient{
                .radiusX = 1,
                .radiusY = 1,
                .stops = {
                    { 0, emission.withOpacity(strength) },
                    { .40f, emission.withOpacity(.55f * strength) },
                    { .75f, emission.withOpacity(.10f * strength) },
                    { 1, emission.withOpacity(0) }
                }
            }, BlendMode::Additive);
        };
        forEachShopSign(avenue, building, [&](const ShopSign& sign) {
            const float elevation = (sign.center.y - avenue.horizon) / sign.depth;
            const FloatPoint mount = building.wallPoint(avenue, sign.depth, elevation);
            const FloatPoint across = (building.wallPoint(avenue, building.front, elevation)
                - building.wallPoint(avenue, building.back, elevation)) * (1.0f / k_windowBays);
            switch (sign.kind)
            {
                case ShopSignKind::Emblem:
                    draw(mount, across, sign.depth, k_reach, shop.neon);
                    break;
                case ShopSignKind::Hours:
                    draw(mount, across, sign.depth, k_reach, tint.apply(colors.materials().hoursNeon));
                    break;
                case ShopSignKind::DownArrow:
                    draw(mount, across, sign.depth, k_reach, colors.sign(k_entranceArrowNeon));
                    break;
                case ShopSignKind::Sale:
                    draw(mount, across, sign.depth, 54, tint.apply(colors.materials().saleRimNeon));
                    break;
            }
        });
    }

    void drawIceCreamReflection(const Avenue& avenue, const SceneFrame& frame, const FloatPoint target, const Color tint)
    {
        forEachBuilding(avenue, k_tunnelDepth, std::numeric_limits<float>::infinity(), [&](Building source) {
            if (!source.facesSideStreet())
            {
                return;
            }
            // The bracket projects from the shop wall toward the center of the avenue.
            const float depth = shopSignDepth(source, k_windowBays - 2);
            source.curb = target.x / depth + k_shopSignProjection;
            // The emblem's center sets the placement of the reflected storefront and arrow.
            auto [emblem, arrow] = lowerShopSigns(avenue, source);
            const FloatPoint center = emblem.center;
            const float slope = (target.y - center.y) / target.x;
            const SceneFrame mirror = frame.within(Matrix3x2{ .a = -1, .b = -slope });

            // Fit the reflected awning between the arch and the balcony rail.
            const float ground = avenue.height - avenue.horizon;
            const float story = (ground - source.roof) / source.heightInStories;
            constexpr float k_displayScale{ .55f };
            const SceneFrame display = mirror.within(Matrix3x2{
                .d = k_displayScale,
                .f = (1 - k_displayScale) * center.y + .70f * story * depth
            });
            const Shop shop = shopAt(avenue.theme, source.index);
            const Color paint = ambientColor(avenue.theme, shop.lacquer);

            // The pavement glow follows the foot of the reflected storefront.
            const FloatPoint base = source.wallPoint(avenue, depth, ground);
            const FloatPoint along = source.wallPoint(avenue, source.front, ground)
                - source.wallPoint(avenue, source.back, ground);
            const SceneFrame spill = display.within({
                .a = along.x,
                .b = along.y,
                .d = k_shopFacadeFloors * story * depth,
                .e = base.x,
                .f = base.y
            });
            const auto& lighting = cityLighting(avenue.theme);
            const float strength = std::min(lighting.street.lampExposure, 1.0f) * lighting.artificialLightScale;
            spill.fillRectangle({ -1, 0, 1, 1 }, RadialGradient{
                .radiusX = 1,
                .radiusY = 1,
                .stops = { { 0, shop.neon.withOpacity(strength) }, { 1, shop.neon.withOpacity(0) } }
            }, BlendMode::Additive);
            drawStorefront(avenue, display, source, ground, story, shop, paint, paint, tint, true);
            drawAvenueCanopy(avenue, display, source, ground, story, shop, paint);
            arrow.depth *= 1.2f;
            drawNeonShopSign(avenue, mirror, shop, arrow);
        });
    }

    void drawSideStreetReflection(const Avenue& avenue, const SceneFrame& frame, const Building& building,
        const float story, const Color tint)
    {
        // The curb falls in the lowest row. The three rows above it share one storefront.
        const int rows = building.floors - k_shopFacadeFloors;
        const float last = windowCenter(rows - 1, rows);
        const float previous = windowCenter(rows - 2, rows);
        const float base = building.roof + std::midpoint(previous, last) * story;
        const float depth = building.front;
        const float width = .78f * building.faceWidth;
        const float inset = .5f * building.faceWidth + k_shopDoorCenter * width;
        const FloatPoint corner = building.wallPoint(avenue, depth, base, inset);

        // Equal depths leave only the opposite cafe's end wall.
        const Building opposite{
            .side = 1,
            .index = k_loungingCatBuilding,
            .back = depth,
            .front = depth,
            .faceWidth = width
        };
        const CityColors colors = { avenue.theme };
        Shop cafe = shopAt(avenue.theme, opposite.index);
        const auto& storefrontTint = cityLighting(avenue.theme).storefrontTint;
        cafe.windowLight = storefrontTint.apply(colors.materials().sideStreetCafeWindowLight);
        cafe.lacquer = storefrontTint.apply(colors(0xFF326065));
        const Color paint = ambientColor(avenue.theme, cafe.lacquer);

        const SceneFrame ground = frame.within({
            .a = width * depth,
            .d = (last - previous) * story * depth,
            .e = corner.x,
            .f = corner.y
        });
        const Color pavement = ambientColor(avenue.theme, colors(0xFF685A5B));
        const Color asphalt = ambientColor(avenue.theme, colors(0xFF332F40));
        const Color light = avenue.streetHaze(depth).glowing(cafe.windowLight);
        constexpr float k_curbTop{ .57f };
        constexpr float k_curbBottom{ .62f };
        ground.fillRectangle({ 0, 0, 1, k_curbTop }, LinearGradient{ { 0, 0 }, { 0, k_curbTop }, {
            { 0, Color::between(pavement, light, .65f) }, { 1, pavement }
        } });
        const Color curb = Color::between(pavement, light, .23f);
        ground.fillRectangle({ 0, k_curbTop, 1, k_curbBottom }, SolidColor{ curb });
        ground.fillRectangle({ 0, k_curbBottom, 1, 1 }, SolidColor{ asphalt });
        forEachDisplayBay([&](const float start, const float end) {
            ground.fillRectangle({ start, 0, end, k_curbTop }, RadialGradient{
                .center = { std::midpoint(start, end), 0 },
                .radiusX = .5f * (end - start),
                .radiusY = k_curbTop,
                .stops = { { 0, light.withOpacity(.40f) }, { 1, light.withOpacity(0) } }
            }, BlendMode::Additive);
        });
        for (const float joint : { 1.0f / 3, 2.0f / 3 })
        {
            ground.drawLine({ joint, 0 }, { joint - .025f, k_curbTop }, SolidColor{ asphalt.withOpacity(.46f) }, .004f);
        }
        const SceneFrame mirror = frame.within(Matrix3x2::Translation(corner.x, corner.y - avenue.horizon));
        // The cafe awning is reflected in the arched window above the ice cream shop.
        drawStorefront(avenue, mirror, opposite, 0, 1.16f * story, cafe, paint, paint, tint, true, .34f);
    }

    constexpr float k_windowGlowInTubeWidths{ 7.5f };

    struct IceCreamSignReflection
    {
        float horizon{};
        float upperWindowSlope{};
        float lowerWindowSlope{};
        float lowerLineShift{};
    };

    void forEachReflectedTube(const Avenue& avenue, const int sourceSide, const float curb,
        const float farEdge, const float nearEdge, const auto& project, const auto& draw,
        const std::optional<IceCreamSignReflection>& iceCream = {})
    {
        const float exposure = .66f * lampExposure(avenue.theme);
        const float intensity = exposure * cityLighting(avenue.theme).artificialLightScale;
        const auto drawSign = [&](NeonTubes sign, const Matrix3x2& transform, const float width, const float depth) {
            const AtmosphericHaze haze = avenue.streetHaze(depth);
            const LinearLight scattered = haze.scatteredLight(exposure);
            for (NeonTube& tube : sign)
            {
                tube.path.transform(transform);
                const LinearLight light = LinearLight::From(tube.emission, intensity) + scattered;
                draw(tube.path, light.displayColor(), width * tube.widthScale);
            }
        };
        forEachBuilding(avenue, k_tunnelDepth, std::numeric_limits<float>::infinity(), [&](Building source) {
            if (source.side != sourceSide)
            {
                return;
            }
            // The reflection frame supplies the angle and vanishing point of the glass.
            source.curb = curb;
            source.vanishingX = 0;
            source.centerSlope = 0;
            if (hasRooftopNeon(source.index))
            {
                RooftopNeonFace face = rooftopNeonFace(avenue, source);
                const float width = 2.2f * std::midpoint(face.leftScale, face.rightScale);
                const float reach = k_windowGlowInTubeWidths * width;
                const float left = std::abs(face.leftEave.x);
                const float right = std::abs(face.rightEave.x);
                if (std::min(left, right) < nearEdge + reach && std::max(left, right) > farEdge - reach)
                {
                    FloatPoint lowerLineOffset = {};
                    if (iceCream && source.index == k_iceCreamRooftopBuilding)
                    {
                        const FloatPoint ice = face.point(64, 42.5f);
                        const float drop = iceCream->horizon + ice.x * iceCream->upperWindowSlope - ice.y;
                        face.leftEave.y += drop;
                        face.rightEave.y += drop;
                        const FloatPoint cream = face.point(66.5f, 23.5f);
                        const float lowerX = cream.x + iceCream->lowerLineShift;
                        lowerLineOffset = {
                            iceCream->lowerLineShift,
                            iceCream->horizon + lowerX * iceCream->lowerWindowSlope - cream.y
                        };
                    }
                    drawSign(rooftopNeonTubes({ avenue.theme }, face, source.index, lowerLineOffset),
                        project(face.point(50, 33)), width, source.front);
                }
            }
            forEachShopSign(avenue, source, [&](const ShopSign& sign) {
                const float x = std::abs(sign.center.x);
                const float width = 1.6f * sign.depth;
                const float reach = k_shopSignHalfWidth * sign.depth + k_windowGlowInTubeWidths * width;
                if (x + reach > farEdge && x - reach < nearEdge)
                {
                    const Shop& shop = shopAt(avenue.theme, source.index);
                    const Matrix3x2 placement = Matrix3x2::Translation(sign.center) * Matrix3x2::Scale(sign.depth);
                    drawSign(shopNeonTubes({ avenue.theme }, shop, sign), project(sign.center) * placement,
                        width, sign.depth);
                }
            });
        });
    }

    void drawReflectedNeon(const Avenue& avenue, const SceneFrame& lights, const WindowProjection& projection)
    {
        const float curb = k_buildingOffset * avenue.roadHalfWidth;
        const FloatPoint along = projection.alongStreet * (projection.buildingSide / curb);
        const FloatPoint down = projection.downWall * (1 / (avenue.height - avenue.horizon));
        const Matrix3x2 wall{ along.x, along.y, down.x, down.y, 0, 0 };
        const auto project = [&](const FloatPoint center) {
            // The tangent at each sign bends its lettering with the same glass as the wall.
            const FloatPoint point = wall.transform(center - FloatPoint{ 0, avenue.horizon });
            const float bend = 2 * projection.curvature;
            const Matrix3x2 tangent{ .b = -bend * point.x, .c = bend * point.y };
            return Matrix3x2::Translation(projection.curved(point)) * tangent * wall * Matrix3x2::Translation(-center);
        };
        const auto draw = [&](const PixelPath& path, const Color glow, const float tubeWidth) {
            const float width = std::max(.0025f, 1.08f * tubeWidth / curb);
            lights.drawPath(path, {
                PathDrawLayer::OuterGlow(glow.withOpacity(.68f), 3.2f * width, StrokeCap::Round, GlowFalloff::Smooth),
                PathDrawLayer::Stroke(glow, width)
            });
        };
        forEachReflectedTube(avenue, projection.buildingSide, curb, 0,
            std::numeric_limits<float>::infinity(), project, draw);
    }

    struct PaneLight
    {
        Color base;
        Color halo;
    };

    using PaneLights = std::array<PaneLight, k_roomLightCount>;
    using LitPanes = std::array<PixelPath, k_roomLightCount>;

    struct Windows
    {
        PixelPath surrounds;
        PixelPath mullions;
        PixelPath panes;
        PixelPath dim;
        LitPanes lit;
        Balconies balconies;
    };

    void drawReflectedScene(const Avenue& avenue, const SceneFrame& frame, const Building& building,
        const PixelPath& panes, const float story, const Color shopGlass, const bool isEndWall)
    {
        const CityLighting& lighting = cityLighting(avenue.theme);
        const CitySky& sky = skyColors(avenue.theme);
        const Color lowSky = lighting.windowSky;
        const AtmosphericHaze haze = avenue.streetHaze(building.front);
        const float ground = avenue.height - avenue.horizon;
        const float span = ground * building.front;
        const bool isWestEnd = isEndWall && building.index == k_loungingCatBuilding;
        const bool subdued = isEndWall && !isWestEnd;
        const LinearGradient reflectedSky = { { 0, avenue.horizon - .5f * span }, { 0, avenue.horizon + span }, {
            { 0, haze(sky.upper) }, { 1.0f / 3, haze(lowSky) },
            { .56f, haze(lighting.windowHorizon) }, { 1, haze(sky.base) }
        } };

        // The cafe and ice cream reflections start in the third row of windows on the left.
        const bool isLeftStreetWall = !isEndWall && building.side < 0;
        const float distance = isLeftStreetWall ? 1.75f : std::lerp(2.7f, 3.3f, pseudoRandom(building.index, 34));
        const int sourceSide = isEndWall ? building.side : -building.side;
        const float endCurb = (isWestEnd ? 1.75f : 2.4f) * building.faceWidth;
        const float curb = isEndWall ? endCurb : distance * building.curb;
        const float slope = isLeftStreetWall ? 96.0f / curb : .11f * pseudoRandom(building.index, 9);
        const float horizonOffset = isLeftStreetWall ? -25.0f : 0.0f;
        // The west end faces the occupied block across the side street.
        const float endDepth = isWestEnd ? sideStreetWallDepths().first : building.front;
        const float scale = isWestEnd ? building.front / endDepth : 1.0f;
        const float front = isEndWall ? .72f * endDepth : building.front / distance;
        const float back = isEndWall ? front - building.faceWidth * endDepth / curb : building.back / distance;
        const float corner = building.wallPoint(avenue, building.front, 0).x;
        const WindowProjection projection{
            .buildingSide = sourceSide,
            .alongStreet = { -sourceSide * curb, 0 },
            .downWall = { 0, ground },
            .curvature = 0,
            .reflectance = subdued ? .34f : .42f
        };
        frame.fillPath(panes, reflectedSky);
        const ScopedCanvasClip clip{ frame.canvas, panes, &frame.toCanvas };
        const SceneFrame reflection = frame.within(Matrix3x2{
            .a = isEndWall ? scale : 1 + building.side * building.centerSlope / building.curb,
            .b = isWestEnd ? 0.0f : building.side * slope,
            .d = scale,
            .e = isEndWall ? corner + building.side * curb * front * scale : building.vanishingX,
            .f = isWestEnd ? 25.0f + (1 - scale) * avenue.horizon : horizonOffset
        });
        const SceneFrame mirror = reflection.within(Matrix3x2::Translation(0, avenue.horizon));
        const Color tint = haze(Color::between(sky.upper, lowSky, .46f));
        drawProjectedStreet(avenue, mirror, projection, tint, subdued ? .10f : .20f, back, front);
        std::optional<IceCreamSignReflection> iceCream;
        if (isLeftStreetWall && building.facesSideStreet())
        {
            // Map the centers of the two window rows back into the sign's coordinates.
            const auto windowSlope = [&](const int row) {
                const float center = windowCenter(row, building.floors - k_shopFacadeFloors);
                return (building.roof + center * story) / building.curb - slope;
            };
            const float baySpacing = (bayPosition(1, 0) - bayPosition(0, 0)) * (building.front - building.back);
            iceCream = IceCreamSignReflection{
                .horizon = avenue.horizon - horizonOffset,
                .upperWindowSlope = windowSlope(2),
                .lowerWindowSlope = windowSlope(3),
                .lowerLineShift = -.5f * baySpacing * building.curb
            };
        }
        const auto project = [](FloatPoint) {
            return Matrix3x2::Scale(-1, 1);
        };
        const auto draw = [&](const PixelPath& path, const Color glow, const float width) {
            reflection.drawPath(path, {
                PathDrawLayer::OuterGlow(glow.withOpacity(.23f), k_windowGlowInTubeWidths * width,
                    StrokeCap::Round, GlowFalloff::Smooth, BlendMode::Additive),
                PathDrawLayer::OuterGlow(glow.withOpacity(.22f), 2.8f * width,
                    StrokeCap::Round, GlowFalloff::Smooth, BlendMode::Additive),
                PathDrawLayer::Stroke(glow.withOpacity(.88f), width, BlendMode::Additive)
            });
        };
        forEachReflectedTube(avenue, sourceSide, curb, curb * back, curb * front, project, draw, iceCream);
        if (!isEndWall)
        {
            const Shop shop = shopAt(avenue.theme, building.index);
            forEachShopSign(avenue, building, [&](const ShopSign& sign) {
                // Each bracket meets the glass halfway between the sign and its reflection.
                const float wallX = sign.center.x + sign.side * k_shopSignProjection * sign.depth;
                const SceneFrame reflected = frame.within({ .a = -1, .e = 2 * wallX });
                drawNeonShopSign(avenue, reflected, shop, sign);
            });
        }
        if (isEndWall && building.facesSideStreet())
        {
            drawSideStreetReflection(avenue, frame, building, story, shopGlass);
            carmelleSign(avenue, frame, building, story, k_carmelleProjection).drawReflection(haze);
        }
        else if (!isEndWall && building.index == k_grayCatBuilding)
        {
            const float depth = std::lerp(building.back, building.front,
                bayPosition(k_iceCreamReflectionBay, .25f * k_streetWindowHalfWidth));
            const int upperFloors = building.floors - k_shopFacadeFloors;
            const float row = windowCenter(k_iceCreamReflectionFloor, upperFloors) - .18f * k_windowHeightInStories;
            const FloatPoint target = building.wallPoint(avenue, depth, building.roof + row * story);
            drawIceCreamReflection(avenue, frame, target, shopGlass);
        }
    }

    void drawWindows(const Avenue& avenue, const SceneFrame& frame, const Building& building,
        const Windows& windows, const PaneLights& lights, const float story, const Color tint,
        const Color shopGlass, const bool isEndWall)
    {
        if (windows.panes.isEmpty())
        {
            return;
        }
        frame.fillPath(windows.dim, SolidColor{ tint });
        for (std::size_t i = 0; i < lights.size(); ++i)
        {
            if (!windows.lit[i].isEmpty())
            {
                frame.fillPath(windows.lit[i], SolidColor{ lights[i].base });
            }
        }

        // The opposite buildings occlude the sky before their combined reflection reaches the glass.
        const Matrix3x2 toPixels = frame.canvas.transform() * frame.toCanvas;
        const FloatRect bounds = windows.panes.controlBounds(&toPixels).value_or(FloatRect{});
        const IntRect area = FloatRect::intersection(bounds, frame.canvas.backend()->clipBounds()).roundedOut();
        if (area.empty())
        {
            return;
        }
        const FloatPoint origin = area.topLeft().toFloat();
        const IntRect whole = IntRect::FromSize(area.dimensions());
        Canvas reflection{ std::make_unique<Cpu::CpuBackend>(area.dimensions()) };
        Bitmap* pixels = nullptr;
        const ScopedCanvasTransform devicePixels{ frame.canvas };
        {
            // Popping the clip restores the outer canvas's rasterizer mask after the nested paint.
            const ScopedCanvasClip clip{ frame.canvas, area.toFloat() };
            reflection.beginPaint(nullptr, whole);
            const SceneFrame mirror = {
                reflection, frame.width, frame.height, frame.unit, Matrix3x2::Translation(-origin) * toPixels
            };
            drawReflectedScene(avenue, mirror, building, windows.panes, story, shopGlass, isEndWall);
            reflection.endPaint(nullptr, whole, pixels);
        }
        frame.canvas.drawPixelView(pixels->pixelView(origin), k_buildingWindowReflectance, BlendMode::Additive);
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

    struct EndWallCover
    {
        FloatRect upperFloors{};
        FloatRect belowRidge{};
        FloatPoint ridgeCorner{};
        float ridgeSlope{};

        [[nodiscard]] bool coversWindow(const FloatRect& bounds) const
        {
            if (upperFloors.containsRect(bounds))
            {
                return true;
            }
            if (!belowRidge.containsRect(bounds))
            {
                return false;
            }
            // Test the top corner where the ridge is lowest across the window.
            const float edge = ridgeSlope < 0 ? bounds.left : bounds.right;
            return bounds.top >= ridgeCorner.y + ridgeSlope * (edge - ridgeCorner.x);
        }
    };

    EndWallCover endWallCover(const Avenue& avenue, const BridgeShadow& bridge, const Building& building,
        const Building& nearer)
    {
        const float ground = avenue.height - avenue.horizon;
        const FloatPoint back = nearer.wallPoint(avenue, nearer.back, ground);
        const FloatPoint front = nearer.wallPoint(avenue, nearer.front, nearer.roof, nearer.faceWidth);
        FloatRect cover = FloatRect::FromPoints(back, front);
        // The street wall and the end wall cover the full width only below both roof corners.
        cover.top = std::max(front.y, nearer.wallPoint(avenue, nearer.back, nearer.roof).y);
        const float travel = maxCameraTravel({ avenue.layoutWidth, avenue.height }) * k_cameraTravelScale;
        const float sway = travel * k_viewFraction * k_cityParallax;
        // The facades beside the bridge move with the road. Elsewhere only the difference in layer shifts matters.
        const auto layerDepth = [](const Building& block) {
            const float middle = std::midpoint(block.back, block.front);
            const auto edge = std::ranges::upper_bound(k_buildingLayerEdges, middle);
            const std::size_t layer = static_cast<std::size_t>(edge - k_buildingLayerEdges.begin() - 1);
            return k_buildingDepths[layer];
        };
        float shift = layerDepth(nearer) - layerDepth(building);
        if (bridge.reachesBuilding(building.back))
        {
            shift = bridge.reachesBuilding(nearer.back) ? 0 : layerDepth(nearer) + building.front;
        }
        // Bilinear filtering samples both edges when the walls are in separate cached images.
        const float scale = (avenue.frame.canvas.transform() * avenue.frame.toCanvas).getScaleFactor();
        const float margin = shift == 0 ? 1 / scale : sway * shift + 2 / scale;
        EndWallCover result = { .upperFloors = cover.inflated(-margin) };

        const float ridge = nearer.roof - k_atticHeight;
        const FloatPoint farRidge = nearer.wallPoint(avenue, nearer.back, ridge, k_atticSetback);
        const FloatPoint nearRidge = nearer.wallPoint(avenue, nearer.front, ridge, k_atticSetback);
        if (nearRidge.x != farRidge.x)
        {
            const FloatPoint outer = nearer.wallPoint(avenue, nearer.front, ridge, nearer.faceWidth - k_atticSetback);
            const float top = std::min(farRidge.y, nearRidge.y);
            result.belowRidge = FloatRect::FromPoints({ farRidge.x, back.y }, { outer.x, top }).inflated(-margin);
            result.ridgeSlope = (nearRidge.y - farRidge.y) / (nearRidge.x - farRidge.x);
            // Inside the wall bounds, leave one pixel along the sloping edge for antialiasing.
            const float ridgeMargin = sway * shift + 1 / scale;
            result.ridgeCorner = { nearRidge.x - std::copysign(ridgeMargin, result.ridgeSlope), nearRidge.y + ridgeMargin };
        }
        return result;
    }

    struct BuildingWindows
    {
        Windows street{};
        Windows end{};
        std::array<LitPanes, k_windowBays> streetGlows{};
        std::array<float, k_windowBays> streetGlowReaches{};
        LitPanes endGlows{};
        Curtains curtains{};
        float endGlowReach{};
    };

    void collectWindows(BuildingWindows& geometry, const Avenue& avenue, const Building& building,
        const float story, const bool isMask, const auto& shouldDraw, WindowRelief* const relief = nullptr)
    {
        auto& [streetWindows, endWindows, streetGlows, litStreetGlowReaches, litEndWindows,
            curtains, windowGlowReach] = geometry;
        const auto& [side, index, back, front, curb, vanishingX, centerSlope, roof, floors, heightInStories, faceWidth,
            hasCellTower, hasTvAntenna] = building;
        const float ground = avenue.height - avenue.horizon;
        const auto wall = [&](const float depth, const float elevation, const float setback = 0.0f) {
            return building.wallPoint(avenue, depth, elevation, setback);
        };
        const int upperFloors = floors - k_shopFacadeFloors;
        const int balconyFloor = side < 0 ? 1 : (index % 3 == 0 ? 0 : 2);
        const bool canHaveWideBalcony = front > .65f && back < 1.35f && index % 2 == 0;
        const int balconyBay = side < 0 ? 2 : 1 + index % 3;
        std::vector<EndWallCover> covers;
        const bool hasExposedEnd = building.facesSideStreet() || building.isLastInRow();
        std::optional<RooftopNeonFace> neonInFront;
        if (!isMask && !hasExposedEnd)
        {
            const BridgeShadow bridge{ avenue };
            const float outer = wall(front, roof, faceWidth).x;
            forEachBuilding(avenue, front, std::numeric_limits<float>::infinity(), [&](const Building& nearer) {
                // A taller roof can hide windows above the adjoining building.
                if (nearer.side != side || side * (nearer.wallPoint(avenue, nearer.back, ground).x - outer) >= 0)
                {
                    return;
                }
                covers.push_back(endWallCover(avenue, bridge, building, nearer));
                if (nearer.index == index + 1 && hasRooftopNeon(nearer.index))
                {
                    neonInFront = rooftopNeonFace(avenue, nearer);
                }
            });
        }
        const auto bayDepth = [&](const int bay, const float offset) {
            return std::lerp(back, front, bayPosition(bay, offset));
        };
        const auto endWall = [&](const float across, const float elevation, const float setback = 0.0f) {
            return wall(endWallDepth(building, setback), elevation, across);
        };
        const auto framedPane = [](const FloatRect& bounds) {
            return bounds.inflated(k_jambWidthShare * std::max(bounds.width(), bounds.height()));
        };
        const auto shouldDrawEndWindow = [&](const FloatRect& bounds) {
            return std::ranges::none_of(covers, [&](const EndWallCover& cover) {
                return cover.coversWindow(bounds);
            }) && shouldDraw(bounds);
        };
        const int streetFacade = index + k_streetWindowSalt;
        for (int floor = 0; floor < upperFloors; ++floor)
        {
            // The walls are drawn from the roof down. Count the arches from the street up.
            const int storyNumber = floors - floor;
            const bool arched = hasArchedWindows(storyNumber);
            const int rowIndexAboveShops = upperFloors - 1 - floor;
            const int balconyPatternIndex = rowIndexAboveShops - 2;
            const bool hasBalconies = balconyPatternIndex >= 0 && balconyPatternIndex % 4 < 3;
            const float sill = roof + windowSillInStories(floor, upperFloors) * story;
            const float lintel = sill - k_windowHeightInStories * story;
            const float spring = std::lerp(lintel, sill, .43f);
            const float streetLitShare = isMask ? 0 : litRoomShare(streetFacade, floor);
            const float endLitShare = isMask ? 0 : litRoomShare(index, floor);
            const auto addWindow = [&](PixelPath& openings, const auto& point, const float start, const float end,
                const float trim = 0.0f) {
                const float top = lintel - trim;
                const float bottom = sill + trim;
                if (arched)
                {
                    addArchedWindow(openings, point, start, end, bottom, spring, top);
                }
                else
                {
                    addQuad(openings, point(start, top), point(end, top), point(end, bottom), point(start, bottom));
                }
            };
            const auto addPane = [&](Windows& windows, const auto& point, const float start, const float end) {
                addWindow(windows.panes, point, start, end);
                if (!isMask)
                {
                    const float jamb = (end - start) * k_jambWidthShare;
                    addWindow(windows.surrounds, point, start - jamb, end + jamb, .035f * (sill - lintel));
                }
                const float middle = std::midpoint(start, end);
                const float halfBar = (end - start) * .03f;
                addQuad(windows.mullions, point(middle - halfBar, lintel), point(middle + halfBar, lintel),
                    point(middle + halfBar, sill), point(middle - halfBar, sill));
            };
            for (int bay = 0; bay < k_windowBays; ++bay)
            {
                const float farEdge = bayDepth(bay, -k_streetWindowHalfWidth);
                const float nearEdge = bayDepth(bay, k_streetWindowHalfWidth);
                const float bayCenterDepth = std::midpoint(farEdge, nearEdge);
                FloatRect streetPane = FloatRect::FromPoints(wall(farEdge, lintel), wall(nearEdge, sill));
                streetPane.unionWith(FloatRect::FromPoints(wall(farEdge, sill), wall(nearEdge, lintel)));
                const bool shouldDrawStreetPane = shouldDraw(framedPane(streetPane));
                if (shouldDrawStreetPane)
                {
                    addPane(streetWindows, wall, farEdge, nearEdge);
                    if (relief)
                    {
                        addWindowRelief(*relief, wall, farEdge, nearEdge, arched ? spring : lintel, sill, hasBalconies);
                    }
                    if (hasBalconies)
                    {
                        const bool isWide = canHaveWideBalcony && floor == balconyFloor && bay == balconyBay;
                        const float halfSpan = isWide ? .39f : k_balconyHalfWidth;
                        addBalcony(streetWindows.balconies, wall, bayDepth(bay, -halfSpan), bayDepth(bay, halfSpan),
                            bayCenterDepth, sill, story, isWide, relief);
                    }
                }

                if (isMask)
                {
                    continue;
                }
                const auto addRoom = [&](Windows& windows, const Room& room, const auto& point,
                    const float start, const float end) {
                    addWindow(room.isLit ? windows.lit[room.lightIndex] : windows.dim, point, start, end);
                    if (room.curtainOpening <= k_curtainShare)
                    {
                        addWindow(curtains.openings, point, start, end);
                        addCurtains(curtains, room, [&](const float across, const float down) {
                            return point(std::lerp(start, end, across), std::lerp(lintel, sill, down));
                        });
                    }
                };
                const Room streetRoom = roomAt(streetFacade, floor, bay, streetLitShare, shouldDrawStreetPane);
                if (shouldDrawStreetPane)
                {
                    addRoom(streetWindows, streetRoom, wall, farEdge, nearEdge);
                }
                if (streetRoom.isLit)
                {
                    addWindow(streetGlows[bay][streetRoom.lightIndex], wall, farEdge, nearEdge);
                    litStreetGlowReaches[bay] = k_windowGlowShare * (sill - lintel) * bayCenterDepth;
                }
                const float left = faceWidth * bayPosition(bay, -k_endWindowHalfWidth);
                const float right = faceWidth * bayPosition(bay, k_endWindowHalfWidth);
                const FloatRect pane = FloatRect::FromPoints(endWall(left, lintel), endWall(right, sill));
                const bool shouldDrawEndPane = shouldDrawEndWindow(framedPane(pane));
                const float glowReach = k_windowGlowShare * pane.shortSide();
                // The glow can reach past the nearer wall even when the frame is hidden.
                if (!shouldDrawEndPane && !shouldDrawEndWindow(pane.inflated(2 * glowReach)))
                {
                    continue;
                }
                const bool isBehindNeon = neonInFront && neonInFront->overlaps(pane);
                const Room endRoom = roomAt(index, floor, bay, isBehindNeon ? 0 : endLitShare, shouldDrawEndPane);
                if (shouldDrawEndPane)
                {
                    addPane(endWindows, endWall, left, right);
                    addRoom(endWindows, endRoom, endWall, left, right);
                    if (hasBalconies)
                    {
                        // The visible end of the slab faces the avenue on both sides of the street.
                        const float outer = faceWidth * bayPosition(bay, k_balconyHalfWidth);
                        const float inner = faceWidth * bayPosition(bay, -k_balconyHalfWidth);
                        addBalcony(endWindows.balconies, endWall, outer, inner, front, sill, story, false, nullptr);
                    }
                }
                if (endRoom.isLit)
                {
                    addWindow(litEndWindows[endRoom.lightIndex], endWall, left, right);
                    windowGlowReach = glowReach;
                }
            }
        }
    }

    void drawStreetWindowMask(const Avenue& avenue, const SceneFrame& frame, const Building& building)
    {
        const float story = (avenue.height - avenue.horizon - building.roof) / building.heightInStories;
        BuildingWindows windows;
        collectWindows(windows, avenue, building, story, true, [&](const FloatRect& bounds) {
            return isVisible(frame, bounds);
        });
        frame.fillPath(windows.street.panes, SolidColor{ 0xFFFFFFFF });
        const SolidColor opaque{ 0xFF000000 };
        frame.fillPath(windows.street.mullions, opaque);
        const Balconies& balconies = windows.street.balconies;
        frame.fillPath(balconies.slabs, opaque);
        frame.fillPath(balconies.ends, opaque);
        frame.fillPath(balconies.postsAndReturns, opaque);
        frame.fillPath(balconies.frontRails, opaque);
        frame.fillPath(balconies.highlights, opaque);
        const Shop shop = shopAt(avenue.theme, building.index);
        forEachShopSign(avenue, building, [&](const ShopSign& fixture) {
            const SceneFrame sign = frame.within(Matrix3x2::Translation(fixture.center) * Matrix3x2::Scale(fixture.depth));
            drawShopSignBacking(sign, shop, fixture, opaque, opaque);
        });
    }

    struct BuildingPalette
    {
        Color masonry;
        Color slate;
        Color edge;
        Color shade;
        Color endWall;
        Color nearRoof;
        Color endRoof;
        Color chimney;
        Color cap;
    };

    BuildingPalette buildingPalette(const HighWireTheme theme)
    {
        const CitySky& sky = skyColors(theme);
        const CityColors colors{ theme };
        // Rough stone scatters the light of the disk. Slate also reflects the upper sky.
        const Color disk = sky.stoneLight.fullyOpaque();
        const Color reflected = Color::between(sky.upper, disk, .45f);
        return {
            .masonry = Color::between(disk, sky.lower, .36f),
            .slate = Color::between(disk, sky.upper, .31f),
            .edge = Color::between(cityPalette(theme).sunDisk, disk, .32f),
            .shade = buildingShade(theme),
            .endWall = reflected, .nearRoof = reflected, .endRoof = reflected,
            .chimney = ambientColor(theme, colors(0xFF393043)),
            .cap = ambientColor(theme, colors(0xFF514557))
        };
    }

    struct BuildingLighting
    {
        BuildingLighting(const SceneFrame&, const Avenue&, const Building&, AtmosphericHaze,
            Color masonry, float sunAcrossStreet);

        const SceneFrame& frame;
        const Avenue& avenue;
        const Building& building;
        AtmosphericHaze haze;
        BuildingPalette palette;
        float exposure;
        float wearStrength;
        Color stone;
        Color edge;
        Color shade;
        WindowRelief windows{};

        [[nodiscard]] FloatPoint wall(float depth, float elevation, float setback = 0) const;
        [[nodiscard]] Color light(Color tint, float intensity) const;
        [[nodiscard]] LinearGradient highlight(float intensity) const;
        void drawStrip(float top, float bottom, float setback, const Brush&) const;
        [[nodiscard]] RadialGradient streetWallLight(float story) const;
        [[nodiscard]] LinearGradient endWallLight(float story) const;
        void drawWalls(const PixelPath& sideWall, Color streetPlaster, const FloatRect& endWall, Color endPlaster,
            float story, float eaves) const;
        void drawWallWear(float story, bool isEndWall, Color plaster) const;
        void drawWindowTrim() const;
        void drawLedges(float story, float eaves) const;
        void drawRoof(Color roofSlate, const std::optional<RooftopSignLight>& signLight) const;
        void drawRoofWear(bool isEndSlope, Color roofSlate) const;
        void drawChimney() const;
    };

    BuildingLighting::BuildingLighting(const SceneFrame& sceneFrame, const Avenue& street,
        const Building& facade, const AtmosphericHaze atmosphericHaze, const Color masonry,
        const float sunAcrossStreet)
        :
        frame{ sceneFrame },
        avenue{ street },
        building{ facade },
        haze{ atmosphericHaze },
        palette{ buildingPalette(street.theme) },
        exposure{ .85f - .26f * facade.side * sunAcrossStreet },
        wearStrength{ std::clamp((facade.front - .30f) * 1.6f, 0.0f, 1.0f) },
        stone{ Color::between(palette.masonry, masonry, .22f) },
        edge{ haze(palette.edge) },
        shade{ haze(palette.shade) }
    {
    }

    FloatPoint BuildingLighting::wall(const float depth, const float elevation, const float setback) const
    {
        return building.wallPoint(avenue, depth, elevation, setback);
    }

    Color BuildingLighting::light(const Color tint, const float intensity) const
    {
        return haze(tint).withOpacity(std::min(exposure * intensity, 1.0f));
    }

    LinearGradient BuildingLighting::highlight(const float intensity) const
    {
        const FloatPoint far = wall(building.back, building.roof);
        const FloatPoint near = wall(building.front, building.roof);
        const float opacity = std::min(exposure * intensity, 1.0f);
        return LinearGradient::Simple(far, { near.x, far.y },
            edge.withOpacity(opacity), edge.withOpacity(opacity * .17f));
    }

    void BuildingLighting::drawStrip(const float top, const float bottom, const float setback,
        const Brush& brush) const
    {
        PixelPath strip;
        addQuad(strip, wall(building.back, top, setback), wall(building.front, top, setback),
            wall(building.front, bottom, setback), wall(building.back, bottom, setback));
        frame.fillPath(strip, brush);
    }

    RadialGradient BuildingLighting::streetWallLight(const float story) const
    {
        const FloatPoint corner = wall(building.back, building.roof);
        const FloatPoint near = wall(building.front, building.roof);
        const float peak = cityTheme(avenue.theme).wallLightOpacity;
        return {
            .center = corner,
            .radiusX = std::abs(near.x - corner.x) * 1.30f,
            .radiusY = 7.6f * story * building.back,
            .stops = {
                { 0, light(stone, peak) }, { .27f, light(stone, .75f * peak) },
                { .64f, light(stone, .25f * peak) }, { 1, light(stone, 0) }
            }
        };
    }

    LinearGradient BuildingLighting::endWallLight(const float story) const
    {
        const FloatPoint near = wall(building.front, building.roof);
        return LinearGradient::Simple(near, wall(building.front, building.roof + 5.5f * story),
            light(palette.endWall, .06f), light(palette.endWall, 0));
    }

    void BuildingLighting::drawWalls(const PixelPath& sideWall, const Color streetPlaster,
        const FloatRect& endWall, const Color endPlaster, const float story, const float eaves) const
    {
        frame.fillPath(sideWall, SolidColor{ streetPlaster });
        frame.fillRectangle(endWall, SolidColor{ endPlaster });
        frame.fillPath(sideWall, streetWallLight(story));
        frame.fillRectangle(endWall, endWallLight(story));
        drawWallWear(story, false, streetPlaster);
        drawWallWear(story, true, endPlaster);
        drawStrip(eaves, eaves + 2.4f, 0, SolidColor{ shade.withOpacity(.48f) });
        drawStrip(eaves + 2.4f, eaves + k_corniceShadowHeight, 0, SolidColor{ shade.withOpacity(.17f) });
        frame.fillRectangle(FloatRect::FromPoints(wall(building.front, eaves),
            wall(building.front, eaves + 2.5f, building.faceWidth)), SolidColor{ shade.withOpacity(.53f) });
    }

    [[nodiscard]] Color wearTint(const Color unlitMaterial, const Color detail)
    {
        // Grazing light brings out the marks. Sign light falls over them and softens the contrast.
        return Color::between(unlitMaterial, detail, .30f);
    }

    void drawPlasterGrain(const SceneFrame& frame, const auto& point, const int facade,
        const float heightInStories, const Color lit, const Color shaded)
    {
        const Matrix3x2 toPixels = frame.canvas.transform() * frame.toCanvas;
        FloatRect bounds = FloatRect::FromPoints(point(0, 0), point(k_windowBays, heightInStories));
        bounds.unionWith(FloatRect::FromPoints(point(0, heightInStories), point(k_windowBays, 0)));
        const FloatRect wallPixels = toPixels.mapRect(bounds);
        const IntRect area = FloatRect::intersection(wallPixels, frame.canvas.backend()->clipBounds()).roundedOut();
        if (area.empty())
        {
            return;
        }

        const float scale = toPixels.getScaleFactor();
        const float storyHeightAtStart = scale * (point(0, 1).y - point(0, 0).y);
        const float storyHeightAtEnd = scale * (point(k_windowBays, 1).y - point(k_windowBays, 0).y);
        const float bayWidth = scale * bounds.width() / k_windowBays;
        const float bayArea = bayWidth * std::midpoint(storyHeightAtStart, storyHeightAtEnd);
        // Limit overlapping flecks in small previews. A cropped wall keeps the full wall's pattern.
        const int count = static_cast<int>(k_windowBays * heightInStories * std::min(620.0f, .3f * bayArea));
        std::minstd_rand random{ 1u + 2654435761u * static_cast<std::uint32_t>(facade) };
        const auto sample = [&]() {
            return static_cast<float>(random()) / static_cast<float>(std::minstd_rand::max());
        };
        const ScopedCanvasTransform pixels{ frame.canvas };
        frame.canvas.stagingDraw(area.toFloat(), [&](const PixelView view, const Matrix3x2&) {
            for (int i = 0; i < count; ++i)
            {
                const float x = .04f + (k_windowBays - .08f) * sample();
                const float y = .04f + (heightInStories - .08f) * sample();
                const float size = sample() < .25f ? .010f : .005f;
                const float width = size * (.35f + sample());
                const float rise = size * (sample() - .5f);
                const float storyHeight = std::lerp(storyHeightAtStart, storyHeightAtEnd, x / k_windowBays);
                view.drawShortStroke(toPixels.transform(point(x, y)), toPixels.transform(point(x + width, y - rise)),
                    .5f * size * storyHeight, sample() < .5f ? lit : shaded);
            }
        });
    }

    void BuildingLighting::drawWallWear(const float story, const bool isEndWall, const Color plaster) const
    {
        if (wearStrength == 0)
        {
            return;
        }
        // Measure the plaster in window bays and stories so the marks follow each wall's perspective.
        const auto point = [&](const float across, const float down) {
            const float position = across / k_windowBays;
            const float elevation = building.roof + down * story;
            return isEndWall ? wall(building.front, elevation, position * building.faceWidth)
                : wall(std::lerp(building.back, building.front, position), elevation);
        };
        const int facade = isEndWall ? building.index : building.index + k_streetWindowSalt;
        const Color pale = wearTint(plaster, haze(stone));
        const Color dark = wearTint(plaster, shade);
        const float lightStrength = exposure * wearStrength;
        const auto grainColor = [&](const Color tint, const float opacity) {
            // More coverage blocks more grazing light. Less tint keeps the same contrast in shade.
            constexpr float k_contrast{ 1.5f };
            const float coverage = std::min(1.0f, opacity * k_contrast);
            return Color::between(plaster, tint, 1 / k_contrast).withOpacity(coverage);
        };
        drawPlasterGrain(frame, point, facade, building.heightInStories - k_shopFacadeFloors,
            grainColor(pale, (isEndWall ? .33f : .51f) * lightStrength), grainColor(dark, .66f * wearStrength));
        const int firstSeed = facade * 256;
        const int rows = building.floors - k_shopFacadeFloors;
        PixelPath stains;
        PixelPath flakes;
        PixelPath cracks;
        for (int i = 0; i < rows * k_windowBays * 3; ++i)
        {
            const int seed = firstSeed + i;
            const float x = .27f + (k_windowBays - .54f) * pseudoRandom(seed, 1);
            const float y = .32f + (rows - .64f) * pseudoRandom(seed, 2);
            const float width = .03f + .14f * pseudoRandom(seed, 3);
            const float height = .02f + .09f * pseudoRandom(seed, 4);
            PixelPath& patch = pseudoRandom(seed, 5) < .55f ? stains : flakes;
            // A ragged patch breaks up into smaller chips at its edges.
            const float slope = pseudoRandom(seed, 6) - .5f;
            const auto chip = [&](const float u, const float v) {
                return point(x + width * u, y + height * (v + u * slope));
            };
            patch.moveTo(chip(.72f, -.16f));
            for (int vertex = 1; vertex < 16; ++vertex)
            {
                const float angle = vertex * (k_2Pi / 16);
                const float radius = .37f + .63f * pseudoRandom(seed, 6.0f + vertex);
                patch.lineTo(chip(radius * std::cos(angle), radius * std::sin(angle)));
            }
            patch.close();
            for (int speck = 0; speck < 4; ++speck)
            {
                const float u = 2.6f * pseudoRandom(seed, 22.0f + speck) - 1.3f;
                const float v = 2.6f * pseudoRandom(seed, 26.0f + speck) - 1.3f;
                const float size = .05f + .14f * pseudoRandom(seed, 30.0f + speck);
                addQuad(patch, chip(u - size, v), chip(u, v - size), chip(u + size, v), chip(u, v + .6f * size));
            }
        }
        for (int floor = 0; floor < rows; ++floor)
        {
            const float sill = windowSillInStories(floor, rows);
            for (int bay = 0; bay < k_windowBays; ++bay)
            {
                const int seed = firstSeed + floor * k_windowBays + bay;
                const float side = pseudoRandom(seed, 34) < .5f ? -1.0f : 1.0f;
                const float corner = windowCenter(bay, k_windowBays)
                    + side * (isEndWall ? k_endWindowHalfWidth : k_streetWindowHalfWidth);
                // Rain runs off the ends of the sill in tapering streaks.
                if (pseudoRandom(seed, 35) < .42f)
                {
                    for (int drip = 0; drip < 3; ++drip)
                    {
                        const float x = corner - side * .06f * drip;
                        const float width = .008f + .024f * pseudoRandom(seed, 36.0f + drip);
                        const float length = .04f + .32f * pseudoRandom(seed, 39.0f + drip);
                        addQuad(stains, point(x - width, sill), point(x + width, sill),
                            point(x + .005f, sill + length), point(x - .005f, sill + length));
                    }
                }
                if (pseudoRandom(seed, 42) < .055f)
                {
                    cracks.moveTo(point(corner, sill));
                    const float length = .20f + .36f * pseudoRandom(seed, 43);
                    for (int step = 1; step <= 7; ++step)
                    {
                        const float offset = .034f * step + .12f * (pseudoRandom(seed, 43.0f + step) - .5f);
                        cracks.lineTo(point(corner + side * offset, sill + length * step / 7));
                    }
                }
            }
        }
        frame.fillPath(stains, SolidColor{ dark.withOpacity(.38f * wearStrength) });
        frame.fillPath(flakes, SolidColor{ pale.withOpacity((isEndWall ? .14f : .22f) * lightStrength) });
        frame.drawPath(cracks, SolidColor{ shade.withOpacity(.54f * wearStrength) }, .28f * building.front);
    }

    void BuildingLighting::drawWindowTrim() const
    {
        frame.fillPath(windows.reveals, SolidColor{ shade.withOpacity(.34f) });
        frame.fillPath(windows.sillShadows, SolidColor{ shade.withOpacity(.45f) });
        frame.fillPath(windows.sillTops, highlight(.38f));
    }

    void BuildingLighting::drawLedges(const float story, const float eaves) const
    {
        const float roof = building.roof;
        const auto endPanel = [&](const float top, const float bottom, const float setback = 0.0f) {
            return FloatRect::FromPoints(wall(building.front, top, setback), wall(building.front, bottom, building.faceWidth));
        };
        drawStrip(roof, roof + 2.6f, -2, highlight(.42f * k_roofRimStrength));
        drawStrip(roof, roof + .68f, -2, highlight(.90f * k_roofRimStrength));
        drawStrip(eaves - .88f, eaves, -2, SolidColor{ shade.withOpacity(.62f) });
        frame.fillRectangle(endPanel(roof, roof + .6f, -2), SolidColor{ edge.withOpacity(.16f * k_roofRimStrength) });
        forEachFacadeBand(building, [&](const float start, const float end, const bool isShopBand) {
            const float top = roof + start * story;
            const float bottom = roof + end * story;
            const float intensity = isShopBand ? .06f : .31f * (1 - start / building.heightInStories);
            drawStrip(top, top + .54f, 0, highlight(intensity));
            drawStrip(bottom - .48f, bottom + 1.33f, 0, SolidColor{ shade.withOpacity(.52f) });
            frame.fillRectangle(endPanel(bottom, bottom + 1.15f), SolidColor{ shade.withOpacity(.48f) });
        });
        frame.fillPath(windows.balconyShadows, SolidColor{ shade.withOpacity(.42f) });
    }

    void BuildingLighting::drawRoof(const Color roofSlate, const std::optional<RooftopSignLight>& signLight) const
    {
        const float roof = building.roof;
        const float ridge = roof - k_atticHeight;
        const float front = building.front;
        const float back = building.back;
        const FloatPoint farRidge = wall(back, ridge, k_atticSetback);
        const FloatPoint nearRidge = wall(front, ridge, k_atticSetback);
        const FloatPoint outerRidge = wall(front, ridge, building.faceWidth - k_atticSetback);
        PixelPath pitch;
        addQuad(pitch, wall(back, roof), wall(front, roof), nearRidge, farRidge);
        frame.fillPath(pitch, LinearGradient::Simple(farRidge, { nearRidge.x, farRidge.y },
            light(palette.slate, .51f), light(palette.nearRoof, .055f)));
        drawRoofWear(false, roofSlate);
        PixelPath lip;
        addQuad(lip, wall(back, roof), wall(front, roof), wall(front, roof, -2), wall(back, roof, -2));
        frame.fillPath(lip, highlight(.62f * k_roofRimStrength));
        const auto drawFlashing = [&](const float start, const float end, const Brush& paint) {
            PixelPath flashing;
            addQuad(flashing, wall(start, ridge, k_atticSetback), wall(end, ridge, k_atticSetback),
                wall(end, ridge + .6f, k_atticSetback - .32f), wall(start, ridge + .6f, k_atticSetback - .32f));
            frame.fillPath(flashing, paint);
        };
        float litStart = back;
        if (hasRidgeCat(building))
        {
            // The first dormer hides the join between the cat's shadow and the lit ridge.
            litStart = dormerDepth(building, 0);
            drawFlashing(back, litStart, SolidColor{ shade.withOpacity(.80f) });
        }
        drawFlashing(litStart, front, highlight(.95f * k_roofRimStrength));
        if (signLight)
        {
            // The emblem sits on the left of the lettering on both sides of the avenue.
            const FloatPoint left = building.side < 0 ? nearRidge : farRidge;
            const FloatPoint right = building.side < 0 ? farRidge : nearRidge;
            const float middle = std::midpoint(back, front);
            const FloatPoint down = wall(middle, roof) - wall(middle, ridge, k_atticSetback);
            signLight->drawSpill(frame, std::move(pitch), left, right, down);
        }
        frame.drawLine(nearRidge, outerRidge, SolidColor{ edge.withOpacity(.24f * k_roofRimStrength) }, .36f * front);
        PixelPath endSlope;
        addQuad(endSlope, nearRidge, outerRidge, wall(front, roof, building.faceWidth), wall(front, roof));
        frame.fillPath(endSlope, LinearGradient::Simple(nearRidge, wall(front, roof),
            light(palette.endRoof, .15f), light(palette.endRoof, .02f)));
        drawRoofWear(true, roofSlate);
        drawChimney();
    }

    void BuildingLighting::drawRoofWear(const bool isEndSlope, const Color roofSlate) const
    {
        if (wearStrength == 0)
        {
            return;
        }
        constexpr int k_courses{ 4 };
        const int columns = isEndSlope ? static_cast<int>(building.faceWidth / 4.5f) : 28;
        const int firstSeed = (2 * building.index + static_cast<int>(isEndSlope)) * 256;
        // The end slope widens towards the gutter. The street slope recedes along the avenue.
        const auto point = [&](const float column, const float row) {
            const float across = column / columns;
            const float rise = 1 - row / k_courses;
            const float elevation = building.roof - rise * k_atticHeight;
            const float inset = rise * k_atticSetback;
            return isEndSlope ? wall(building.front, elevation, std::lerp(inset, building.faceWidth - inset, across))
                : wall(std::lerp(building.back, building.front, across), elevation, inset);
        };
        PixelPath dark;
        PixelPath faded;
        PixelPath chippedEdges;
        for (int row = 0; row < k_courses; ++row)
        {
            const bool staggered = row % 2 != 0;
            const int count = staggered ? columns - 1 : columns;
            for (int column = 0; column < count; ++column)
            {
                const int seed = firstSeed + row * columns + column;
                const float tone = pseudoRandom(seed, 1);
                if (tone > .38f)
                {
                    continue;
                }
                const float start = column + (staggered ? .52f : .02f);
                const float end = start + .96f;
                const float top = row + .06f;
                const float bottom = row + .84f + .14f * pseudoRandom(seed, 2);
                const float nick = start + .18f + .60f * pseudoRandom(seed, 3);
                const float depth = .32f * pseudoRandom(seed, 4);
                const float cut = nick + .04f + .13f * pseudoRandom(seed, 8);
                PixelPath& slate = tone < .23f ? dark : faded;
                slate.moveTo(point(start, top));
                slate.lineTo(point(end, top));
                slate.lineTo(point(end, bottom - .04f));
                slate.lineTo(point(cut, bottom));
                slate.lineTo(point(nick, bottom - depth));
                slate.lineTo(point(nick - .10f, bottom));
                slate.lineTo(point(start, bottom));
                slate.close();
                if (depth > .18f)
                {
                    const float glint = pseudoRandom(seed, 9);
                    addQuad(chippedEdges, point(nick, bottom - depth), point(cut, bottom - .09f),
                        point(std::lerp(cut, end, glint), bottom - .04f * glint), point(cut, bottom));
                }
            }
        }
        // Thin rain stains run down the pitch from the ridge flashing.
        for (int i = 0; i < 9; ++i)
        {
            const int seed = firstSeed + i;
            const float start = .25f + (columns - .5f) * pseudoRandom(seed, 5);
            const float width = .04f + .18f * pseudoRandom(seed, 6);
            const float length = .7f + 2.8f * pseudoRandom(seed, 7);
            addQuad(dark, point(start, .24f), point(start + width, .24f),
                point(start + .04f, length), point(start, length));
        }
        const float strength = wearStrength * (isEndSlope ? .58f : 1.0f);
        const Color darkSlate = wearTint(roofSlate, shade);
        const Color fadedSlate = wearTint(roofSlate, haze(palette.slate));
        frame.fillPath(dark, SolidColor{ darkSlate.withOpacity(.44f * strength) });
        frame.fillPath(faded, SolidColor{ fadedSlate.withOpacity(.26f * exposure * strength) });
        frame.fillPath(chippedEdges, SolidColor{ edge.withOpacity(.24f * exposure * strength) });
    }

    void BuildingLighting::drawChimney() const
    {
        const auto point = [&](const float across, const float height) {
            return wall(building.front, building.roof - height, across);
        };
        const auto panel = [&](const float inner, const float outer, const float top,
            const float bottom, const Brush& paint) {
            frame.fillRectangle(FloatRect::FromPoints(point(inner, top), point(outer, bottom)), paint);
        };
        PixelPath shadow;
        addQuad(shadow, point(17, k_atticHeight), point(22, k_atticHeight), point(32, 4.7f), point(26, 4.7f));
        frame.fillPath(shadow, LinearGradient::Simple(point(19, k_atticHeight), point(29, 4.7f),
            shade.withOpacity(.90f), shade.withOpacity(.34f)));
        panel(17, 22, k_chimneyHeight, 8.6f, SolidColor{ haze(palette.chimney) });
        panel(17, 18.5f, k_chimneyHeight, 8.6f, LinearGradient::Simple(
            point(17, k_chimneyHeight), point(17, 8.6f), light(stone, .97f), light(stone, .56f)));
        panel(17, 17.76f, k_chimneyHeight, 8.6f, LinearGradient::Simple(
            point(17, k_chimneyHeight), point(17.76f, k_chimneyHeight),
            edge.withOpacity(.84f * k_roofRimStrength), edge.withAlpha(0)));
        panel(17, 22, k_chimneyHeight - 1, k_chimneyHeight - 2, SolidColor{ shade.withOpacity(.55f) });
        panel(16.55f, 22.45f, k_chimneyHeight, k_chimneyHeight - 1.15f, SolidColor{ haze(palette.cap) });
        panel(16.55f, 18.5f, k_chimneyHeight, k_chimneyHeight - 1.15f, SolidColor{ light(stone, .96f) });
        if (building.hasCellTower)
        {
            panel(16.55f, 22.45f, k_chimneyHeight, k_chimneyHeight - .37f, SolidColor{ shade.withOpacity(.80f) });
        }
        else
        {
            panel(16.55f, 22.45f, k_chimneyHeight, k_chimneyHeight - .37f, LinearGradient::Simple(
                point(16.55f, k_chimneyHeight), point(22.45f, k_chimneyHeight),
                edge.withOpacity(.94f * k_roofRimStrength), edge.withOpacity(.36f * k_roofRimStrength)));
        }
    }

    constexpr float k_endShade{ .77f };

    struct FacadePaint
    {
        float ambientShade;
        float facadeShade;
        float sunAcrossStreet;
        float streetShade;
        Color shadow;
        Color streetPaint;
        Color endPaint;
        Color materialShadow;
        float materialShade;
    };

    FacadePaint facadePaint(const Avenue& avenue, const Building& building, const Shop& shop)
    {
        const CityColors colors{ avenue.theme };
        const float ambientShade = std::lerp(.16f, .38f, std::min(building.front * .92f, 1.0f));
        const float facadeShade = avenueShadeAtDepth(building.front, .30f);
        const float materialShade = std::lerp(ambientShade, 1.0f, facadeShade);
        const Color materialShadow = colors.materials().cityShadow;
        const Color shadow = ambientColor(avenue.theme, Color::between(colors(k_wallShadow), materialShadow, materialShade));
        // Each street wall catches the part of the sun's disc across from its vanishing point.
        const float sunAcrossStreet = std::clamp((sunPosition(avenue).x - building.vanishingX) / k_sunRadius, -1.0f, 1.0f);
        const float streetShade = .29f + .25f * building.side * sunAcrossStreet;
        const Color paint = Color::between(ambientColor(avenue.theme, shop.lacquer), shadow, .52f * materialShade);
        return { ambientShade, facadeShade, sunAcrossStreet, streetShade, shadow, Color::between(paint, shadow, streetShade),
            Color::between(paint, shadow, k_endShade), materialShadow, materialShade };
    }

    Color shopStreetPaint(const Avenue& avenue, const Building& building)
    {
        return facadePaint(avenue, building, shopAt(avenue.theme, building.index)).streetPaint;
    }

    void drawBalconies(const SceneFrame& frame, const Balconies& balconies, const Brush& slab,
        const Brush& end, const Brush& iron, const Brush& highlight)
    {
        frame.fillPath(balconies.slabs, slab);
        frame.fillPath(balconies.ends, end);
        frame.fillPath(balconies.postsAndReturns, iron);
        frame.fillPath(balconies.frontRails, iron);
        frame.fillPath(balconies.highlights, highlight);
    }

    void drawBuilding(const Avenue& avenue, const SceneFrame& frame, const Building& building)
    {
        const auto& [side, index, back, front, curb, vanishingX, centerSlope, roof, floors, heightInStories, faceWidth,
            hasCellTower, hasTvAntenna] = building;
        const float ground = avenue.height - avenue.horizon;
        const auto wall = [&](const float depth, const float elevation, const float setback = 0.0f) {
            return building.wallPoint(avenue, depth, elevation, setback);
        };
        const bool isDirect2D = frame.canvas.backend()->type() == BackendType::Direct2D;
        // Offscreen paths affect the bounds and sampling of the bitmap Direct2D caches.
        const auto shouldDraw = [&](const FloatRect& bounds) {
            return isDirect2D || isVisible(frame, bounds);
        };
        const float story = (ground - roof) / heightInStories;
        const auto facadeBounds = [&](const float top, const float bottom, const float margin) {
            FloatRect bounds = FloatRect::FromPoints(wall(back, top), wall(front, bottom, faceWidth));
            bounds.unionWith(FloatRect::FromPoints(wall(back, bottom), wall(front, top, faceWidth)));
            return bounds.inflated(margin * front);
        };
        // Include projecting signs, the canopy and the glow on the side street.
        const float overhang = std::max({ k_shopSignOverhang, story, building.facesSideStreet() ? faceWidth : 0 });
        if (!shouldDraw(facadeBounds(roof - k_atticHeight - k_cellTowerHeight, ground, overhang)))
        {
            return;
        }
        const AtmosphericHaze haze = avenue.streetHaze(front);
        const CityColors colors = { avenue.theme };
        const Color stone = Color::between(colors(0xFF8E6568), colors(0xFFD8A17D), pseudoRandom(index, 2.5f));
        const Shop shop = shopAt(avenue.theme, index);
        const auto [ambientShade, facadeShade, sunAcrossStreet, streetShade, shadow, streetPaint, endPaint,
            materialShadow, materialShade] = facadePaint(avenue, building, shop);
        const auto shadedMaterial = [&](const Color color) {
            return ambientColor(avenue.theme, Color::between(color, materialShadow, materialShade));
        };
        const Color masonry = shadedMaterial(stone);
        const Color sideColor = Color::between(masonry, shadow, streetShade);
        const Color endColor = Color::between(masonry, shadow, k_endShade);
        const Color ledgeColor = shadedMaterial(colors(0xFFCE956F));
        const Color streetLedgeColor = Color::between(ledgeColor, shadow, streetShade);
        const Color endLedgeColor = Color::between(ledgeColor, shadow, k_endShade);
        const Color charcoal = shadedMaterial(colors(0xFF443B4C));
        const Color windowTint = ambientColor(avenue.theme,
            Color::between(colors(0xFF2F2735), colors.materials().cityShadow, ambientShade));
        const Color endGlass = Color::between(windowTint, colors.materials().cityShadow, facadeShade);
        const WindowPalette& windows = cityTheme(avenue.theme).windows;
        const Color light = buildingLight(windows, index);
        const Color trimHighlight = shadedMaterial(light);
        const Color sillStone = Color::between(streetLedgeColor, trimHighlight, .42f);
        const float eaves = roof + 3.5f;
        if (hasCellTower)
        {
            drawCellTower(frame, avenue, building, shadedMaterial, charcoal);
        }
        PixelPath sideWall;
        // Overlap the end wall by one preview pixel even on the smallest buildings near the bridge.
        const float overlap = std::min(faceWidth, 4 / (avenue.scale * front));
        sideWall.moveTo(wall(back, roof));
        sideWall.lineTo(wall(front, roof));
        sideWall.lineTo(wall(front, roof + 2, overlap));
        sideWall.lineTo(wall(front, ground - 2, overlap));
        addShopBase(sideWall, [&](const float along) {
            return wall(std::lerp(back, front, along), ground);
        });
        sideWall.close();
        const auto endPanel = [&](const float top, const float bottom, const float inset = 0.0f) {
            return FloatRect::FromPoints(wall(front, top, inset), wall(front, bottom, faceWidth));
        };
        const FloatRect endWall = endPanel(roof, ground);
        BuildingLighting lighting{ frame, avenue, building, haze, stone, sunAcrossStreet };
        lighting.drawWalls(sideWall, haze(sideColor), endWall, haze(endColor), story, eaves);
        drawShopSignSpill(avenue, frame, building, shop);
        std::optional<CarmelleSign> carmelleMount;
        if (building.facesSideStreet())
            carmelleMount.emplace(carmelleSign(avenue, frame, building, story, 0));
        const float shopTop = ground - k_shopFacadeFloors * story;
        const bool shouldDrawWindows = shouldDraw(facadeBounds(roof, shopTop, story));
        const bool shouldDrawStorefront = shouldDraw(facadeBounds(shopTop, ground, overhang));
        const bool hasExposedEnd = building.facesSideStreet() || building.isLastInRow();
        if (shouldDrawStorefront)
        {
            drawStorefront(avenue, frame, building, ground, story, shop, streetPaint, endPaint, endGlass, hasExposedEnd);
        }
        BuildingWindows geometry;
        const auto& [streetWindows, endWindows, streetGlows, litStreetGlowReaches, litEndWindows,
            curtains, windowGlowReach] = geometry;
        const auto wallPaint = [&](const Color material, auto illumination) -> Brush {
            const Color base = haze(material);
            // Bake the wall light into the material so the glass cannot show through.
            for (GradientStop& stop : illumination.stops)
            {
                Color paint = base;
                paint.paintOverOpaque(stop.color);
                stop.color = paint;
            }
            return illumination;
        };
        PaneLights lights = {};
        if (shouldDrawWindows)
        {
            const float haloOpacity = .71f * k_windowGlowOpacity * std::min(lampExposure(avenue.theme), 1.0f);
            for (std::size_t i = 0; i < lights.size(); ++i)
            {
                const Color room = haze.glowing(roomLight(windows, light, i));
                const Color halo = room.withOpacity(haloOpacity);
                // The halo adds its share of the room color back over the pane.
                lights[i] = {
                    Color::between(room, 0xFF000000, halo.opacity()),
                    halo
                };
            }
            collectWindows(geometry, avenue, building, story, false, shouldDraw, &lighting.windows);
            const Color trim = ambientColor(avenue.theme, colors(0xFFE6DFD2));
            const float trimShare = cityLighting(avenue.theme).street.trimShare;
            const Color litTrim = Color::between(masonry, trim, trimShare);
            const Color shadedTrim = Color::between(shadow, trim, .5f * trimShare);
            const Brush streetFrame = wallPaint(Color::between(litTrim, shadedTrim, streetShade),
                lighting.streetWallLight(story));
            const Brush endFrame = wallPaint(Color::between(litTrim, shadedTrim, k_endShade),
                lighting.endWallLight(story));
            frame.fillPath(streetWindows.surrounds, streetFrame);
            frame.fillPath(endWindows.surrounds, endFrame);
            if (carmelleMount)
                carmelleMount->drawSpill(haze);
            drawWindows(avenue, frame, building, streetWindows, lights, story, haze(windowTint), endGlass, false);
            drawWindows(avenue, frame, building, endWindows, lights, story, haze(endGlass), endGlass, true);
            if (!curtains.openings.isEmpty())
            {
                const ScopedCanvasClip clip{ frame.canvas, curtains.openings, &frame.toCanvas };
                frame.fillPath(curtains.fabric, SolidColor{ haze(colors.materials().cityShadow).withOpacity(.13f) });
                frame.fillPath(curtains.folds, SolidColor{ haze(colors.materials().cityShadow).withOpacity(.10f) });
            }
            frame.fillPath(streetWindows.mullions, streetFrame);
            frame.fillPath(endWindows.mullions, endFrame);
            lighting.drawWindowTrim();
            if (carmelleMount && !endWindows.mullions.isEmpty())
            {
                // The mullions stand in front of the glass, which covered the wall light.
                const ScopedCanvasClip clip{ frame.canvas, endWindows.mullions, &frame.toCanvas };
                carmelleMount->drawSpill(haze);
            }
        }
        PixelPath streetLedges;
        addQuad(streetLedges, wall(back, roof, -2), wall(front, roof, -2),
            wall(front, eaves, -2), wall(back, eaves, -2));
        frame.fillPath(streetLedges, SolidColor{ haze(streetLedgeColor) });
        frame.fillRectangle(endPanel(roof, eaves, -2), SolidColor{ haze(endLedgeColor) });
        const Color white = ambientColor(avenue.theme, colors(0xFFFFFFFF));
        const auto bandColor = [&](const Color wallColor) {
            return Color::between(wallColor, white, .05f);
        };
        const Brush endBand = wallPaint(bandColor(endColor), lighting.endWallLight(story));
        PixelPath streetBands;
        PixelPath shopBand;
        float shopBandTop = 0;
        float shopBandBottom = 0;
        forEachFacadeBand(building, [&](const float start, const float end, const bool isShopBand) {
            const float top = roof + start * story;
            const float bottom = roof + end * story;
            PixelPath& band = isShopBand ? shopBand : streetBands;
            addQuad(band, wall(back, top), wall(front, top), wall(front, bottom), wall(back, bottom));
            if (isShopBand)
            {
                shopBandTop = top;
                shopBandBottom = bottom;
            }
            else
            {
                frame.fillRectangle(endPanel(top, bottom), endBand);
            }
        });
        frame.fillPath(streetBands, wallPaint(bandColor(sideColor), lighting.streetWallLight(story)));
        const FloatRect endShopBandBounds = endPanel(shopBandTop, shopBandBottom);
        const Color endShopBand = shopBandColor(shop, endPaint, avenue.theme);
        frame.fillRectangle(endShopBandBounds, wallPaint(endShopBand, lighting.endWallLight(story)));
        const Color streetShopBand = shopBandColor(shop, streetPaint, avenue.theme);
        frame.fillPath(shopBand, wallPaint(streetShopBand, lighting.streetWallLight(story)));
        lighting.drawLedges(story, eaves);
        drawCornerLight(avenue, frame, building, eaves,
            lighting.edge.withOpacity(.264f * k_roofRimStrength * lighting.exposure));
        if (shouldDrawStorefront)
        {
            if (hasExposedEnd)
            {
                shopBand.addRect(endShopBandBounds);
            }
            const Color glow = shopBandGlow(shop, haze);
            frame.drawPath(shopBand, { PathDrawLayer::Fill(glow.faded(k_shopBandLightShare), BlendMode::Additive) });
            const auto fade = [&](const float edge, const float limit) {
                const FloatPoint start = wall(front, edge);
                const FloatPoint end = wall(front, limit);
                drawStreetBandFade(frame, glow, wall(back, edge), start, wall(back, limit), end);
                if (hasExposedEnd)
                {
                    frame.fillRectangle(endPanel(edge, limit), shopBandFade(glow, start, end), BlendMode::Additive);
                }
            };
            const float reach = k_shopBandGlowReachInStories * story;
            fade(shopBandTop, shopBandTop - reach);
            fade(shopBandBottom, shopBandBottom + reach);
            drawAvenueCanopy(avenue, frame, building, ground, story, shop, streetPaint);
        }
        const Color iron = Color::between(charcoal, light, .28f);
        const Color balconyHighlight = Color::between(sillStone, light, .50f);
        if (!streetWindows.balconies.slabs.isEmpty())
        {
            drawBalconies(frame, streetWindows.balconies, SolidColor{ haze(sillStone) }, SolidColor{ haze(endLedgeColor) },
                SolidColor{ haze(iron) }, SolidColor{ haze(balconyHighlight) });
            frame.fillPath(streetWindows.balconies.highlights, lighting.highlight(.48f));
        }
        if (!endWindows.balconies.slabs.isEmpty())
        {
            const auto inShade = [&](const Color color) {
                return SolidColor{ haze(Color::between(color, 0xFF000000, .30f)) };
            };
            drawBalconies(frame, endWindows.balconies, wallPaint(endLedgeColor, lighting.endWallLight(story)),
                SolidColor{ haze(streetLedgeColor) }, inShade(iron), inShade(balconyHighlight));
        }
        // Light scattered in the air veils the glass, mullions and ironwork together.
        const auto spillLight = [&](const LitPanes& panes, const float reach) {
            for (std::size_t i = 0; i < panes.size(); ++i)
            {
                if (!panes[i].isEmpty())
                {
                    frame.drawPath(panes[i], {
                        PathDrawLayer::Shadow(lights[i].halo, reach, GlowFalloff::Smooth, BlendMode::Additive)
                    });
                }
            }
        };
        spillLight(litEndWindows, windowGlowReach);
        for (int bay = 0; bay < k_windowBays; ++bay)
        {
            spillLight(streetGlows[bay], litStreetGlowReaches[bay]);
        }
        if (hasTvAntenna)
        {
            drawTvAntenna(frame, building, avenue, haze(charcoal));
        }
        std::optional<RooftopSignLight> signLight;
        if (hasRooftopNeon(index))
        {
            signLight = drawRooftopNeon(frame, rooftopNeonFace(avenue, building), charcoal, index, haze);
        }
        PixelPath attic;
        const float ridge = roof - k_atticHeight;
        addQuad(attic, wall(back, roof), wall(front, roof), wall(front, ridge, k_atticSetback),
            wall(back, ridge, k_atticSetback));
        addQuad(attic, wall(front, roof), wall(front, roof, faceWidth), wall(front, ridge, faceWidth - k_atticSetback),
            wall(front, ridge, k_atticSetback));
        addQuad(attic, wall(front, roof - 8, 17), wall(front, roof - 8, 22),
            wall(front, roof - k_chimneyHeight, 22), wall(front, roof - k_chimneyHeight, 17));
        const Color slate = shadedMaterial(colors(0xFF544655));
        const Color roofSlate = haze(slate);
        frame.fillPath(attic, SolidColor{ roofSlate });
        lighting.drawRoof(roofSlate, signLight);
        drawRooftopAnimals(avenue, frame, building, shadedMaterial, charcoal);
        const Color gable = Color::between(sideColor, lighting.stone, .46f * lighting.exposure);
        const Color farPitch = Color::between(slate, lighting.stone, k_roofRimStrength * lighting.exposure);
        drawDormers(frame, building, avenue, haze(gable), haze(endColor), roofSlate, haze(farPitch),
            haze(endGlass), signLight);
        forEachShopSign(avenue, building, [&](const ShopSign& sign) {
            drawNeonShopSign(avenue, frame, shop, sign);
        });
        if (carmelleMount)
            carmelleSign(avenue, frame, building, story, -k_carmelleProjection).draw(shop, haze);
    }
}
