module ClaFi.PathArt.HighWire.Traffic;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.HighWire.Buildings;
import ClaFi.PathArt.HighWire.Pavement;
import ClaFi.PathArt.HighWire.Railway;
import ClaFi.PathArt.HighWire.Storefronts;
import ClaFi.PathArt.HighWire.StreetLayout;
import ClaFi.PathArt.SceneLayer;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.PathArt.Scene;
import ClaFi.PathArt.Types;
import ClaFi.Core.Graphics.Cpu.Canvas;
import ClaFi.Core.Graphics.Cpu_Rasterizer;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi::PathArt::HighWire
{
    using namespace ::ClaFi::Graphics;

    float carLength(const bool bus, const float depth)
    {
        return (bus ? 12.0f : 5.5f) + (bus ? 23.0f : 13.0f) * std::min(depth, 1.15f);
    }

    constexpr float k_lensY{ -1.875f };
    constexpr Color k_headlightColor{ 0xFFFFF8E5 };

    struct HeadlightBeams
    {
        float reach;
        float strength;
    };

    HeadlightBeams beamsFrom(const Vehicle& source, const HighWireTheme theme)
    {
        const float front = source.farBumper;
        const float reach = (source.depth - front) * (source.isBus ? .625f : 1.3f);
        const float strength = (isMoonlit(theme) ? .40f : .23f) * smoothStep(k_tunnelDepth, .35f, front);
        return { reach, strength };
    }

    float lensHalfWidth(const float distance)
    {
        // Widen distant lenses where each one covers a fraction of a pixel.
        return 1.15f + .35f * distance;
    }

    void CarLamps::draw() const
    {
        const Color light = emission.withOpacity(presence);
        const FloatPoint extent = {
            lensHalfWidth(distance) * car.toCanvas.a,
            (.575f + .28f * distance) * car.toCanvas.d
        };
        SceneFrame haloFrame = car;
        haloFrame.toCanvas = Matrix3x2::Identity();
        const Color haloColor = emission.withOpacity((isApproaching ? .48f : .43f) * presence);
        for (const PixelPath& clip : clips)
        {
            car.canvas.pushClip(clip);
        }
        for (const float x : { -offset, offset })
        {
            const FloatPoint center = car.toCanvas.transform({ x, k_lensY });
            haloFrame.drawGlow(center, haloRadius, haloColor);
            car.canvas.fillRoundedRectangle(FloatRect::FromCenter(center, extent), extent.y, extent.y, light);
        }
        for (std::size_t i = 0; i < clips.size(); ++i)
        {
            car.canvas.popClip();
        }
    }

    struct VehicleView
    {
        FloatPoint farOffset;
        float taper;
        bool isApproaching;
        float pixelsPerUnit;
        int lane;
        float depth;
    };

    void addWheels(PixelPath& path, const Vehicle& vehicle, const VehicleView& view, const auto& point)
    {
        // A wheel lies in the side plane. Its fore-and-aft radius follows the lane into the distance.
        const float radius = vehicle.isBus ? 1.65f : 1.19f;
        const float along = std::min(.09f, .62f * radius / -view.farOffset.y);
        for (const float axle : { .15f, .84f })
        {
            const FloatPoint hub = point(vehicle.halfWidth() - .10f, axle, radius);
            const FloatPoint rim = point(vehicle.halfWidth() - .10f, axle + along, radius) - hub;
            const FloatPoint up = { 0, radius * (1 - axle * view.taper) };
            path.moveTo(hub - up);
            path.quadTo(hub - up + rim, hub + rim);
            path.quadTo(hub + up + rim, hub + up);
            path.quadTo(hub + up - rim, hub - rim);
            path.quadTo(hub - up - rim, hub - up);
            path.close();
        }
    }

    void clipLampsBehind(const std::span<CarLamps> lampsBehind, const Matrix3x2& toCanvas,
        const PixelPath& body, const float bodyTop, const float cabinTop, const auto& addCabin)
    {
        for (CarLamps& lamps : lampsBehind | std::views::reverse)
        {
            if (lamps.bounds.bottom < std::min(bodyTop, cabinTop))
            {
                break;
            }
            const auto exclude = [&](PixelPath& outline) {
                outline.transform(toCanvas);
                outline.addRect(lamps.bounds.inflated(1));
                outline.setFillRule(FillRule::EvenOdd);
            };
            // Separate holes keep the overlap between the cabin and the body opaque.
            if (lamps.bounds.bottom >= bodyTop)
            {
                exclude(lamps.clips.emplace_back(body));
            }
            if (lamps.bounds.bottom >= cabinTop)
            {
                PixelPath& cabin = lamps.clips.emplace_back();
                addCabin(cabin);
                exclude(cabin);
            }
        }
    }

    constexpr float k_carSideSillOffset{ 5.32f };
    constexpr float k_carSideHeadOffset{ 4.65f };
    constexpr float k_busWindowTop{ 12.1f };
    constexpr float k_busSideSill{ 6.0f };
    constexpr FloatSize k_reflectionSize{ 384, 512 };
    constexpr FloatSize k_carGlassSize{
        k_reflectionSize.x,
        2 * k_reflectionSize.y
    };
    constexpr int k_paintReduction{ 8 };
    static_assert(std::has_single_bit(static_cast<unsigned>(k_paintReduction)));
    static_assert(static_cast<int>(k_reflectionSize.x) % (3 * k_paintReduction) == 0);
    // Each direction keeps a filtered copy below the glass for the painted panels of cars and buses.
    constexpr FloatSize k_carLayerSize{
        k_carGlassSize.x,
        k_carGlassSize.y + k_carGlassSize.y / k_paintReduction
    };
    constexpr float k_reflectionDepth{ 2.5f };

    Avenue reflectionAvenue(const SceneFrame& frame, const HighWireTheme theme)
    {
        const FloatRect viewport{ 0, 0, 1200 * k_wideCameraCoverage, 670 };
        const SceneFrame city = SceneFrame::FromBounds(frame.canvas, cameraBounds(viewport));
        return avenueIn(city, theme, k_wideCameraCoverage);
    }

    FloatRect reflectionBounds(const Avenue& avenue, const int roadSide)
    {
        const float edge = avenue.roadHalfWidth * k_reflectionDepth;
        return {
            roadSide < 0 ? -edge : 0, avenue.horizon,
            roadSide < 0 ? 0 : edge, avenue.horizon + (avenue.height - avenue.horizon) * k_reflectionDepth
        };
    }

    // Each third of the layer follows one lane. Leave room at the sides for the bilinear filter.
    constexpr float k_laneWidth{ k_reflectionSize.x / 3 };
    constexpr float k_paneRadius{ .46f * k_laneWidth };

    Color streetSample(const Bitmap& street, const float x, const float y)
    {
        const float u = std::clamp(x - .5f, 0.0f, street.width() - 1.0f);
        const float v = std::clamp(y - .5f, 0.0f, street.height() - 1.0f);
        const int left = std::min(static_cast<int>(u), street.width() - 2);
        const int top = std::min(static_cast<int>(v), street.height() - 2);
        const Color* upper = street.pixel(left, top);
        const Color* lower = upper + street.stride();
        return Color::between(Color::between(upper[0], upper[1], u - left),
            Color::between(lower[0], lower[1], u - left), v - top);
    }

    constexpr float k_carGlassCenter{ .90f };

    struct ReflectedSky
    {
        Color horizon, lower, upper, top;
        Color halo, glow, diskTop, diskBottom;
        Color highlight;
    };

    constexpr ReflectedSky reflectedSky(const HighWireTheme theme)
    {
        if (theme == HighWireTheme::Night)
        {
            return { 0xFF485579, 0xFF283D68, 0xFF192748, 0xFF0A122C,
                0x784D83CF, 0xAFB1D7FF, 0xFFF2F6FC, 0xFFAAC9F2, 0xFF728CC0 };
        }
        if (theme == HighWireTheme::Sunset)
        {
            return { 0xFF945E62, 0xFFBC816C, 0xFF875A69, 0xFF473652,
                0x8AFF9F52, 0xCFFFDA81, 0xFFFFEDB1, 0xFFFFB971, 0xFFFFDBA8 };
        }
        const SceneTheme& sky = cityPalette(theme);
        const Color middle = Color::between(sky.skyTop, sky.skyBottom, .5f);
        return {
            Color::between(sky.skyBottom, k_cityShadow, .42f),
            Color::between(sky.skyBottom, k_cityShadow, .24f),
            Color::between(middle, k_cityShadow, .38f),
            Color::between(sky.skyTop, k_cityShadow, .55f),
            sky.sunGlow, sky.sunDisk.withAlpha(175), sky.sunDisk,
            Color::between(sky.sunDisk, sky.skyBottom, .58f), sky.skyBottom
        };
    }

    void drawGlassCloud(const SceneFrame& cloud, const bool night)
    {
        PixelPath bank;
        bank.moveTo(-1, .26f);
        bank.quadTo({ -.88f, .22f }, { -.73f, -.10f });
        bank.quadTo({ -.59f, -.40f }, { -.47f, -.26f });
        bank.cubicTo({ -.30f, -1.18f }, { .03f, -1.14f }, { .17f, -.52f });
        bank.quadTo({ .36f, -.77f }, { .53f, -.18f });
        bank.quadTo({ .67f, -.21f }, { .76f, .04f });
        bank.quadTo({ .82f, .19f }, { 1, .18f });
        bank.cubicTo({ .53f, .61f }, { .04f, .31f }, { -.43f, .48f });
        bank.quadTo({ -.77f, .53f }, { -1, .26f });
        bank.close();
        cloud.fillPath(bank, LinearGradient{ { 0, -.96f }, { 0, .50f }, {
            { 0, night ? 0x5FB9D7FDu : 0x65FFE5ADu },
            { .38f, night ? 0x597D98C9u : 0x5CECAD85u },
            { 1, night ? 0x3F3C5088u : 0x4983526Cu }
        } });
        PixelPath wisp;
        wisp.moveTo(-.60f, .79f);
        wisp.quadTo({ -.19f, .40f }, { .67f, .68f });
        wisp.quadTo({ .18f, .68f }, { -.06f, .84f });
        wisp.quadTo({ -.40f, 1 }, { -.60f, .79f });
        wisp.close();
        cloud.fillPath(wisp, SolidColor{ night ? 0x2E7D9ED7u : 0x39FFC18Eu });
    }

    void drawGlassSky(const SceneFrame& glass, const Avenue& avenue)
    {
        // The middle of the pane samples y = 100 at the crosswalk. The same sky feeds all
        // three lanes before the glass bends the reflected street.
        const float crossing = k_crosswalkMiddle * glass.height / k_reflectionDepth;
        const SceneFrame sky = glass.within(Matrix3x2::Scale(k_carGlassCenter * crossing / 100));
        const FloatRect bounds = sky.toCanvas.inverse().mapRect(glass.canvas.clipBox());
        const bool night = isMoonlit(avenue.theme);
        const ReflectedSky colors = reflectedSky(avenue.theme);
        sky.fillRectangle(bounds, LinearGradient{ { 0, 0 }, { 0, bounds.bottom }, {
            { 0, colors.horizon }, { .15f, colors.lower }, { .50f, colors.upper }, { 1, colors.top }
        } });

        constexpr FloatPoint k_center{ 24, 100 };
        sky.drawGlow(k_center, 42, colors.halo);
        sky.drawGlow(k_center, 16, colors.glow);
        sky.fillCircle(k_center, 7.6f, LinearGradient::Simple({ 24, 92 }, { 24, 108 }, colors.diskTop, colors.diskBottom));
        if (night)
        {
            PixelPath maria;
            maria.moveTo(20, 96);
            maria.cubicTo({ 22, 94 }, { 25, 96 }, { 23, 98 });
            maria.quadTo({ 20, 100 }, { 22, 104 });
            maria.cubicTo({ 18, 104 }, { 17, 99 }, { 20, 96 });
            maria.close();
            sky.fillPath(maria, SolidColor{ 0x355276A1 });
            sky.fillCircle({ 26, 103 }, 1.4f, SolidColor{ 0x30466798 });
        }

        // Each bank spans a fraction of its depth. A negative width reverses the trailing edge.
        struct Cloud
        {
            float x;
            float y;
            float width;
            float height;
            float rise;
        };
        constexpr Cloud k_clouds[] = {
            { .33f, 55, -.22f, .06f, .04f }, { .04f, 74, .23f, .09f, -.05f },
            { -.03f, 99, -.17f, .07f, .04f }, { .04f, 136, -.23f, .083f, -.03f },
            { -.04f, 191, .19f, .06f, -.04f }, { .38f, 216, -.26f, .055f, -.04f },
            { .27f, 318, -.18f, .067f, -.08f }, { .02f, 363, -.21f, .051f, .04f },
            { .11f, 498, .18f, .059f, -.05f }, { .32f, 611, -.27f, .087f, .07f }
        };
        for (const Cloud& cloud : k_clouds)
        {
            drawGlassCloud(sky.within(Matrix3x2{
                .a = cloud.width * cloud.y, .b = cloud.rise * cloud.y, .d = cloud.height * cloud.y,
                .e = cloud.x * cloud.y, .f = cloud.y
            }), night);
        }
    }

    // The four samples straddle a pair of pixels with weights 1, 3, 3, 1.
    Color filterReflection(const Color left, const Color first, const Color second, const Color right)
    {
        const Color center = Color::between(first, second, .5f);
        const Color outer = Color::between(left, right, .5f);
        return Color::between(center, outer, .25f);
    }

    void filterLane(const Color* samples, const int count, Color* row)
    {
        for (int x = 0; x < count; x += 2)
        {
            row[x / 2] = filterReflection(samples[std::max(0, x - 1)], samples[x], samples[x + 1],
                samples[std::min(count - 1, x + 2)]);
        }
    }

    Bitmap filterRows(const Bitmap& rows)
    {
        Bitmap result{ IntSize{ rows.width(), rows.height() / 2 } };
        spreadOverCores(result.height(), [&](const int y) {
            const Color* above = rows.pixel(0, std::max(0, 2 * y - 1));
            const Color* first = rows.pixel(0, 2 * y);
            const Color* second = rows.pixel(0, 2 * y + 1);
            const Color* below = rows.pixel(0, std::min(rows.height() - 1, 2 * y + 2));
            for (int x = 0; x < rows.width(); ++x)
            {
                result.setPixel(x, y, filterReflection(above[x], first[x], second[x], below[x]));
            }
        });
        return result;
    }

    // Filter each lane separately so light cannot bleed between views.
    Bitmap softenReflection(const Bitmap& source, const int laneCount)
    {
        Bitmap result;
        for (int reduction = 1; reduction < k_paintReduction; reduction *= 2)
        {
            const Bitmap& image = reduction == 1 ? source : result;
            const int width = image.width() / laneCount;
            Bitmap rows{ IntSize{ image.width() / 2, image.height() } };
            spreadOverCores(rows.height(), [&](const int y) {
                for (int lane = 0; lane < laneCount; ++lane)
                {
                    const int x = lane * width;
                    filterLane(image.pixel(x, y), width, rows.pixel(x / 2, y));
                }
            });
            result = filterRows(rows);
        }
        return result;
    }

    Bitmap reflectedPavement(const HighWireTheme theme)
    {
        const IntSize size = k_reflectionSize.toInt();
        const IntRect whole = IntRect::FromSize(size);
        Canvas canvas{ std::make_unique<Cpu::CpuBackend>(size) };
        Bitmap* road = nullptr;
        {
            const Cpu::HeldRasterClip heldClip{};
            canvas.beginPaint(nullptr, whole);
            const SceneFrame frame = SceneFrame::FromBounds(canvas, whole.toFloat());
            const Avenue avenue = reflectionAvenue(frame, theme);
            FloatRect bounds = reflectionBounds(avenue, 1);
            bounds.left = -bounds.right;
            const Matrix3x2 toRoad = Matrix3x2::FromExtent({}, k_reflectionSize, bounds);
            drawReflectedRoad(avenue, frame.within(toRoad.inverse()), bounds);
            canvas.endPaint(nullptr, whole, road);
        }
        return softenReflection(*road, 1);
    }

    template<HighWireTheme theme>
    const Bitmap& cachedPavement()
    {
        static const Bitmap s_pavement = reflectedPavement(theme);
        return s_pavement;
    }

    const Bitmap& pavementLight(const HighWireTheme theme)
    {
        static constexpr auto k_pavements = cityThemeTable([]<HighWireTheme lighting>() {
            return cachedPavement<lighting>;
        });
        return k_pavements[static_cast<std::size_t>(theme)]();
    }

    void drawReflectedLamps(const Avenue& avenue, const WindowProjection& projection, const SceneFrame& glass,
        const SceneFrame& lights)
    {
        const int side = projection.buildingSide;
        constexpr float k_lampOffset = k_streetLampPostOffset - k_streetLampReach / k_roadHalfWidth;
        constexpr float k_glassCenterHeight{ 5.3f };
        for (int lane = 0; lane < 3; ++lane)
        {
            const FloatRect strip{ lane * k_laneWidth, 0, (lane + 1) * k_laneWidth, k_carGlassSize.y };
            const ScopedCanvasClip glassClip{ glass.canvas, strip };
            const ScopedCanvasClip lightClip{ lights.canvas, strip };
            const float laneOffset = side * (lane - 1) / 3.0f + .5f;
            // A nearby lamp subtends a different angle in each lane. The glass bows toward
            // the pillars, moving the reflection up as it approaches the side of the pane.
            const auto lamp = [&](const float depth, const float offset, const float height, const float halfWidth,
                                  const Color emission, const bool hasPost) {
                const float across = (offset - laneOffset) * k_roadHalfWidth;
                const float distance = std::hypot(across, height - k_glassCenterHeight);
                const float bearing = across / distance;
                const float row = depth * k_carGlassSize.y / k_reflectionDepth;
                const FloatPoint center{
                    strip.center().x + side * .80f * k_paneRadius * bearing,
                    row * (k_carGlassCenter - projection.curvature * bearing * bearing * .6f)
                };
                const float scale = 3.2f * k_paneRadius / distance;
                const Matrix3x2 toPane = Matrix3x2::Translation(center)
                    * Matrix3x2::Scale(side * scale, -scale * row / (6 * k_paneRadius))
                    * Matrix3x2::Rotation(.22f * bearing);
                const SceneFrame fixture = glass.within(toPane);
                const SceneFrame bulb = lights.within(toPane);
                const AvenueHaze haze = avenue.streetHaze(depth);
                const SolidColor metal{ haze(ambientColor(avenue.theme, 0xFF51474A)) };
                if (hasPost)
                {
                    PixelPath arm;
                    arm.moveTo(0, -.5f);
                    // The arm points across the road and foreshortens toward the edge of the glass.
                    const float reach = .53f * k_streetLampReach * (1 - .5f * bearing * bearing);
                    arm.lineTo(reach - 2.5f, .35f);
                    arm.quadTo({ reach, 1 }, { reach, 4 });
                    arm.lineTo(reach, height);
                    fixture.drawPath(arm, metal, 1.15f);
                    fixture.drawPath(arm, SolidColor{ haze(0xFF9D8F80) }, .32f);
                }
                fixture.fillRoundedRectangle({ -halfWidth, -1.9f, halfWidth, .35f }, 1.1f, metal);
                const Color glow = haze.glowing(emission);
                bulb.drawGlow({ 0, .35f }, 2.4f * halfWidth, glow.withOpacity(.70f), .83f);
                bulb.fillEllipse({ 0, .35f }, halfWidth - .4f, .8f, SolidColor{ glow });
            };
            for (const float depth : k_streetLampDepths)
            {
                lamp(depth, k_lampOffset, k_streetLampHeight, k_streetLampHalfWidth, k_streetLampLight, true);
            }
            lamp(k_signalDepth, k_crosswalkLampOffset, k_crosswalkLampHeight, k_crosswalkLampHalfWidth,
                k_crosswalkLight, false);
        }
    }

    void drawStreetReflectionLayer(const SceneFrame& frame, const HighWireTheme theme,
        const int roadSide, const WindowProjection& projection)
    {
        // A live fallback fills only the clipped panel when the layer cannot be replayed.
        if (frame.toCanvas != Matrix3x2::Identity())
        {
            frame.fillRectangle(FloatRect::FromSize(k_carLayerSize), SolidColor{ ambientColor(theme, 0xFF242338) });
            return;
        }
        const IntSize size = k_carGlassSize.toInt();
        const int margin = size.x;
        // The curb lanes reach farther across the source image, down to the shop windows.
        const IntSize sourceSize = {
            8 * size.x,
            4 * size.y
        };
        const IntRect whole = IntRect::FromSize(sourceSize);
        Canvas canvas{ std::make_unique<Cpu::CpuBackend>(sourceSize) };
        // Keep the emitted light separate until the glass samples both layers along the same ray.
        constexpr int k_lightReduction{ 2 };
        constexpr float k_lightScale{ 1.0f / k_lightReduction };
        const IntSize lightSize{ sourceSize.x / k_lightReduction, sourceSize.y / k_lightReduction };
        const IntRect lightBounds = IntRect::FromSize(lightSize);
        Canvas lamps{ std::make_unique<Cpu::CpuBackend>(lightSize) };
        Bitmap* street = nullptr;
        Bitmap* emission = nullptr;
        const SceneFrame glass = SceneFrame::FromBounds(canvas, FloatRect::FromSize(k_reflectionSize));
        Avenue avenue = reflectionAvenue(glass, theme);
        {
            const Cpu::HeldRasterClip heldClip{};
            canvas.beginPaint(nullptr, whole);
            lamps.beginPaint(nullptr, lightBounds);
            // The sloped glass can see buildings outside the camera's field of view.
            avenue.sceneryBounds.left = -avenue.halfWidth;
            avenue.sceneryBounds.right = avenue.halfWidth;
            const Matrix3x2 toStreet = Matrix3x2::Translation(static_cast<float>(margin), 0)
                * Matrix3x2::Scale(4, sourceSize.y / k_reflectionSize.y);
            const SceneFrame reflectedStreet = glass.within(toStreet);
            drawGlassSky(reflectedStreet, avenue);
            const SceneFrame wall = reflectedStreet.within(Matrix3x2::Scale(glass.width / k_reflectionDepth,
                glass.height / k_reflectionDepth));
            const SceneFrame pixels = SceneFrame::FromBounds(lamps, lightBounds.toFloat());
            pixels.fillRectangle(lightBounds.toFloat(), SolidColor{ 0xFF000000 });
            const SceneFrame lights = pixels.within(Matrix3x2::Scale(k_lightScale) * wall.toCanvas);
            drawReflectedStreet(avenue, wall, projection);
            drawReflectedNeon(avenue, lights, projection);
            lamps.endPaint(nullptr, lightBounds, emission);
            canvas.endPaint(nullptr, whole, street);
        }

        constexpr int k_samplesPerLane = 2 * static_cast<int>(k_laneWidth);
        std::array<FloatPoint, 3 * k_samplesPerLane> rays;
        for (int x = 0; x < 2 * size.x; ++x)
        {
            const float across = roadSide < 0 ? size.x - (x + .5f) * .5f : (x + .5f) * .5f;
            const int lane = static_cast<int>(across / k_laneWidth);
            const float axis = (lane + .5f) * k_laneWidth;
            const float u = (across - axis) / k_paneRadius;
            if (lane == 2)
            {
                // Aim down the wall toward the curb. The display windows lie about two thirds
                // of the way from the center of the glass to the pillar.
                const float elevation = .69f + u * (.45f - .14f * u);
                const float offset = u - 2.0f / 3;
                rays[x] = projection.wallAt(elevation) * ((1 - .15f * offset * offset) / k_carGlassCenter);
            }
            else
            {
                // The view widens faster toward the pillars. The same bow bends both clouds and window rows.
                rays[x] = {
                    (lane + .5f) / 3 + u * (.225f + .105f * u * u),
                    1 - .115f * u * u
                };
            }
        }

        Bitmap rows{ IntSize{ size.x, 2 * size.y } };
        spreadOverCores(rows.height(), [&](const int y) {
            const float depth = (y + .5f) / rows.height();
            // The lead tapers to zero at both ends so the view keeps moving all the way to the edge.
            constexpr float k_storefrontLead = .36f;
            const float ahead = depth - roadSide * k_storefrontLead * depth * (1 - depth);
            for (int lane = 0; lane < 3; ++lane)
            {
                const bool isCurbLane = lane == (roadSide < 0 ? 0 : 2);
                std::array<Color, k_samplesPerLane> samples;
                for (int x = 0; x < k_samplesPerLane; ++x)
                {
                    const FloatPoint ray = rays[lane * k_samplesPerLane + x];
                    const FloatPoint point = isCurbLane
                        ? projection.curved(ray * (ahead * k_reflectionDepth)) * (1 / k_reflectionDepth)
                        : ray * depth;
                    const float u = margin + point.x * (4 * size.x);
                    const float v = point.y * sourceSize.y;
                    const Color background = streetSample(*street, u, v);
                    const Color light = streetSample(*emission, k_lightScale * u, k_lightScale * v);
                    samples[x] = light.asUint() == 0xFF000000 ? background : addReflectedLight(background, light);
                }
                filterLane(samples.data(), k_samplesPerLane, rows.pixel(lane * k_samplesPerLane / 2, y));
            }
        });
        Bitmap lenses = filterRows(rows);
        // Reuse the two source canvases for the lamps once all three lanes have sampled the street.
        const IntRect panes = IntRect::FromSize(size);
        {
            const Cpu::HeldRasterClip heldClip{};
            canvas.beginPaint(nullptr, panes);
            lamps.beginPaint(nullptr, panes);
            const SceneFrame windows = SceneFrame::FromBounds(canvas, panes.toFloat());
            const SceneFrame lights = SceneFrame::FromBounds(lamps, panes.toFloat());
            canvas.drawBitmap(lenses, {});
            lights.fillRectangle(panes.toFloat(), SolidColor{ 0xFF000000 });
            drawReflectedLamps(avenue, projection, windows, lights);
            lamps.endPaint(nullptr, panes, emission);
            canvas.endPaint(nullptr, panes, street);
        }
        for (int y = 0; y < size.y; ++y)
        {
            const Color* background = street->pixel(0, y);
            const Color* light = emission->pixel(0, y);
            Color* result = lenses.pixel(0, y);
            for (int x = 0; x < size.x; ++x)
            {
                result[x] = light[x].asUint() == 0xFF000000 ? background[x] : addReflectedLight(background[x], light[x]);
            }
        }
        frame.canvas.drawBitmap(lenses, {});
        frame.canvas.drawBitmap(softenReflection(lenses, 3), { 0, k_carGlassSize.y });
    }

    float busWindowBase(const bool isApproaching)
    {
        return isApproaching ? 4.7f : 7.1f;
    }

    enum class RoadGlass
    {
        CarSide,
        BusSide,
        BusEnd
    };

    constexpr float k_busLane{ 2.5f / 3 };
    constexpr float k_layerAspect{ k_reflectionSize.x / k_reflectionSize.y };

    float busEndHeightRatio(const bool approaching, const float cameraHeight)
    {
        return std::midpoint(busWindowBase(approaching), k_busWindowTop) / cameraHeight;
    }

    Matrix3x2 busProjection(const int side, const RoadGlass glass, const float cameraHeight)
    {
        // The side panes follow the inner edge of the bus. The two end panes face along the lane.
        const bool end = glass == RoadGlass::BusEnd;
        const float lane = end ? k_busLane : k_busLane - k_busHalfWidth / k_roadHalfWidth;
        const float slope = side * lane * k_layerAspect;
        // Linearize the road reflection at the mid-height of the windshield or rear window.
        const float scale = end ? 1 - 2 * busEndHeightRatio(side < 0, cameraHeight) : 1;
        const float center = side < 0 ? k_reflectionSize.x : 0;
        return {
            .a = -scale,
            .c = 2 * slope * scale,
            .d = scale * scale,
            .e = center * (1 + scale)
        };
    }

    void drawBusGlassLayer(const SceneFrame& frame, const Avenue& avenue, const Matrix3x2& toRoad,
        Matrix3x2 projection)
    {
        // The curb lane shears the reflection. Apply the shear by row so the light pools,
        // lane markings and asphalt gradient all follow the same projection.
        const IntSize size = k_reflectionSize.toInt();
        const float shear = projection.c / projection.d;
        const int extra = static_cast<int>(std::ceil(std::abs(shear) * size.y));
        const int origin = shear > 0 ? extra : 0;
        projection.c = 0;
        projection.e += origin;
        const Matrix3x2 toPixels = projection * toRoad.inverse();
        const IntSize sourceSize{ size.x + extra + 1, size.y };
        const IntRect whole = IntRect::FromSize(sourceSize);
        Canvas canvas{ std::make_unique<Cpu::CpuBackend>(sourceSize) };
        Bitmap* road = nullptr;
        {
            const Cpu::HeldRasterClip heldClip{};
            canvas.beginPaint(nullptr, whole);
            const SceneFrame pixels = SceneFrame::FromBounds(canvas, whole.toFloat());
            drawReflectedRoad(avenue, pixels.within(toPixels), toPixels.inverse().mapRect(whole.toFloat()));
            canvas.endPaint(nullptr, whole, road);
        }
        Bitmap pane{ size };
        for (int y = 0; y < size.y; ++y)
        {
            const float start = origin - shear * (y + .5f);
            const int left = static_cast<int>(start);
            const Color* row = road->pixel(left, y);
            for (int x = 0; x < size.x; ++x)
            {
                pane.setPixel(x, y, Color::between(row[x], row[x + 1], start - left));
            }
        }
        frame.canvas.drawBitmap(pane, {});
    }

    void drawRoadLayer(const SceneFrame& frame, const HighWireTheme theme,
        const int roadSide, const RoadGlass glass, const float reflectance)
    {
        const Avenue avenue = reflectionAvenue(frame, theme);
        const FloatRect road = reflectionBounds(avenue, roadSide);
        const Matrix3x2 toRoad = Matrix3x2::FromExtent({}, k_reflectionSize, road);
        const Color tint = ambientColor(theme, 0xFF242338);
        if (glass == RoadGlass::CarSide)
        {
            constexpr Matrix3x2 k_acrossRoad{ .a = -1, .e = k_reflectionSize.x };
            drawReflectedRoad(avenue, frame.within(k_acrossRoad * toRoad.inverse()), road);
        }
        else if (frame.toCanvas == Matrix3x2::Identity())
        {
            const float cameraHeight = (avenue.height - avenue.horizon) * k_roadHalfWidth / avenue.roadHalfWidth;
            drawBusGlassLayer(frame, avenue, toRoad, busProjection(roadSide, glass, cameraHeight));
        }
        else
        {
            frame.fillRectangle(FloatRect::FromSize(k_reflectionSize), SolidColor{ tint });
            return;
        }
        frame.fillRectangle(FloatRect::FromSize(k_reflectionSize), SolidColor{ tint.withOpacity(1 - reflectance) });
    }

    template<HighWireTheme theme, int side>
    WindowReflections::Direction directionReflections()
    {
        constexpr auto k_filter = SceneLayer::Sampling::Bilinear;
        return {
            .cars = {
                .end = SceneLayer{ [](const SceneFrame& frame) {
                    constexpr WindowProjection k_windshield{ side, { .57f, 1.08f }, { .62f, -.24f }, .105f, .44f };
                    constexpr WindowProjection k_rearWindow{ side, { .58f, 1.16f }, { .71f, -.32f }, .12f, .47f };
                    drawStreetReflectionLayer(frame, theme, side, side < 0 ? k_windshield : k_rearWindow);
                }, k_filter },
                .side = SceneLayer{ [](const SceneFrame& frame) {
                    drawRoadLayer(frame, theme, side, RoadGlass::CarSide, .46f);
                }, k_filter }
            },
            .buses = {
                .end = SceneLayer{ [](const SceneFrame& frame) {
                    drawRoadLayer(frame, theme, side, RoadGlass::BusEnd, .60f);
                }, k_filter },
                .side = SceneLayer{ [](const SceneFrame& frame) {
                    drawRoadLayer(frame, theme, side, RoadGlass::BusSide, .52f);
                }, k_filter }
            }
        };
    }

    template<HighWireTheme theme>
    WindowReflections reflectionsFor()
    {
        return { directionReflections<theme, -1>(), directionReflections<theme, 1>() };
    }

    WindowReflections makeWindowReflections(const HighWireTheme theme)
    {
        static constexpr auto k_reflections = cityThemeTable([]<HighWireTheme lighting>() {
            return reflectionsFor<lighting>;
        });
        return k_reflections[static_cast<std::size_t>(theme)]();
    }

    SceneFrame carSideReflection(const SceneFrame& layer, const float glassSlope, const bool isApproaching)
    {
        // At each screen height mirror the road about the line where the glass meets the ground.
        return layer.within(Matrix3x2{
            .c = 2 * glassSlope,
            .e = isApproaching ? layer.width : -layer.width
        });
    }

    struct ReflectionPatch
    {
        FloatPoint center;
        float halfWidth;
        float height;
    };

    SceneFrame streetReflection(const SceneFrame& car, const FloatPoint top, const FloatPoint bottom,
        const float halfWidth, const ReflectionPatch patch)
    {
        const Matrix3x2 surface = {
            .a = halfWidth / patch.halfWidth,
            .c = (bottom.x - top.x) / patch.height,
            .d = (bottom.y - top.y) / patch.height
        };
        const FloatPoint center = (top + bottom) * .5f;
        return { car.canvas, k_carLayerSize.x, k_carLayerSize.y, 1,
            car.canvas.transform() * car.toCanvas * Matrix3x2::Translation(center) * surface
                * Matrix3x2::Translation(-patch.center) };
    }

    FloatPoint busEndOffset(const VehicleView& view, const float laneOffset, const float cameraHeight)
    {
        // Anchor the baked view at the pane center. Travel along the lane rolls the road
        // through the glass and the driver's offset moves it sideways.
        const float ratio = busEndHeightRatio(view.isApproaching, cameraHeight);
        const float depth = view.depth * k_reflectionSize.y / k_reflectionDepth;
        const float slope = (view.isApproaching ? -k_busLane : k_busLane) * k_layerAspect;
        return { 2 * depth * (ratio * slope + laneOffset), 2 * depth * ratio * (1 - ratio) };
    }

    float busSideOffset(const VehicleView& view, const float laneOffset, const float cameraHeight)
    {
        const float ratio = std::midpoint(k_busSideSill, k_busWindowTop) / cameraHeight;
        const float depth = view.depth * k_reflectionSize.y / k_reflectionDepth;
        return 2 * laneOffset * depth * (1 - ratio) * (1 - .5f * view.taper);
    }

    struct GlassFade
    {
        float top;
        float sill;
        Color sillTint;
    };

    void drawReflection(Canvas& canvas, SceneLayer& layer, const SceneFrame& reflection, const auto&... outline)
    {
        const FloatSize size = { reflection.width, reflection.height };
        layer.prepare({ .bounds = FloatRect::FromSize(size), .backend = canvas.backend()->type() });
        const ScopedCanvasClip clip{ canvas, outline... };
        const ScopedCanvasTransform devicePixels{ canvas };
        layer.draw(reflection, {}, SceneLayer::ZoomDetail::Prepared);
    }

    void drawBusWindow(const SceneFrame& car, const FloatRect& pane, SceneLayer& layer,
        const SceneFrame& reflection, const Color tint)
    {
        const FloatRect bounds = car.toCanvas.mapRect(pane);
        if (!tint.isFullyOpaque())
        {
            if (car.canvas.backend()->type() == BackendType::Direct2D)
            {
                drawReflection(car.canvas, layer, reflection, bounds);
            }
            else
            {
                // CPU layer sampling rounds a rectangular clip out to whole pixels. A mask keeps fractional edges.
                PixelPath window;
                window.addRect(bounds);
                drawReflection(car.canvas, layer, reflection, window);
            }
        }
        car.canvas.fillRectangle(bounds, tint);
    }

    void drawWindows(const SceneFrame& car, PixelPath& windows, SceneLayer& layer, const SceneFrame& reflection,
        const Color tint, const GlassFade fade = {})
    {
        // Distant windows stay in the solid fill with the wheels.
        if (tint.isFullyOpaque())
        {
            return;
        }
        drawReflection(car.canvas, layer, reflection, windows, &car.toCanvas);
        if (fade.top < fade.sill)
        {
            // The tint stays with the pane as the reflected street moves through it.
            const float start = std::lerp(fade.top, fade.sill, .30f);
            car.fillPath(windows, LinearGradient::Simple({ 0, start }, { 0, fade.sill }, tint, fade.sillTint));
        }
        else
        {
            car.fillPath(windows, SolidColor{ tint });
        }
        windows.clear();
    }

    FloatRect endPanel(const Vehicle& vehicle)
    {
        const float width = vehicle.halfWidth() - .18f;
        return { -width, vehicle.isBus ? -14.8f : -3.5f, width, vehicle.isBus ? -1.05f : -.67f };
    }

    void lightRearPanel(const SceneFrame& car, const Vehicle& vehicle, const Vehicle& follower,
        const HighWireTheme theme, const AvenueHaze& haze, const float roadScale)
    {
        const HeadlightBeams beams = beamsFrom(follower, theme);
        const float fraction = (follower.farBumper - vehicle.depth) / beams.reach;
        const float intensity = beams.strength * (1 - smoothStep(0, 1, fraction));
        if (vehicle.depth < k_tunnelDepth || intensity <= 0)
        {
            return;
        }
        // Project both lamps into the leading vehicle's coordinates, including each driver's lane offset.
        const float center = (follower.lateral - vehicle.lateral) / roadScale;
        const float offset = follower.lampOffset();
        const Color light = haze(k_headlightColor);
        for (const float x : { center - offset, center + offset })
        {
            car.fillRectangle(endPanel(vehicle), RadialGradient{
                .center = { x, k_lensY }, .radiusX = std::lerp(5.5f, 12.0f, fraction), .radiusY = 3.8f,
                .stops = { { 0, light.withOpacity(intensity) }, { .5f, light.withOpacity(.65f * intensity) },
                    { 1, light.withOpacity(0) } }
            });
        }
    }

    void drawVehicle(const SceneFrame& car, const Vehicle& vehicle, const VehicleView& view,
        WindowReflections::Direction& reflections, const SceneFrame& endGlass, const SceneFrame& sideGlass,
        const Color paint, const Avenue& avenue, const AvenueHaze& haze, PixelPath& path,
        const std::span<CarLamps> lampsBehind)
    {
        const bool isBus = vehicle.isBus;
        const HighWireTheme theme = avenue.theme;
        WindowReflections::Glass& layers = isBus ? reflections.buses : reflections.cars;
        const float depth = vehicle.depth;
        const float halfWidth = vehicle.halfWidth();
        const float pixelWidth = 2 * halfWidth * view.pixelsPerUnit;
        const float detail = smoothStep(10, 46, pixelWidth);
        const float shade = avenueShadeAtDepth(depth);
        // Darken paint toward the ambient shadow so its hue survives the blue night lighting.
        const float paintLight = (isMoonlit(theme) ? .68f : 1.0f) * (1 - .63f * shade);
        const Color body = Color::between(ambientColor(theme, k_cityShadow), paint, paintLight);
        const Color glassShade = ambientColor(theme, Color::between(0xFF23263A, k_cityShadow, shade));
        const Color glass = Color::between(body, glassShade, .88f);
        const Color sky = reflectedSky(theme).highlight;
        const Color roof = Color::between(body, sky, .16f);
        const auto fill = [&](const Color color) {
            car.fillPath(path, SolidColor{ haze(color) });
            path.clear();
        };
        const auto fillPanel = [&](const FloatRect& bounds, const Color color) {
            car.canvas.fillRectangle(car.toCanvas.mapRect(bounds), color);
        };
        // The near bumper is the origin. Positive across faces the center of the road.
        const auto point = [&](const float across, const float along, const float height) {
            const float scale = 1 - along * view.taper;
            return view.farOffset * along + FloatPoint{ view.isApproaching ? across : -across, -height } * scale;
        };
        struct DeckEdge
        {
            float halfWidth;
            float along;
            float height;
        };
        const auto addDeck = [&](const DeckEdge nearEdge, const DeckEdge farEdge) {
            addQuad(path, point(-nearEdge.halfWidth, nearEdge.along, nearEdge.height),
                point(nearEdge.halfWidth, nearEdge.along, nearEdge.height),
                point(farEdge.halfWidth, farEdge.along, farEdge.height),
                point(-farEdge.halfWidth, farEdge.along, farEdge.height));
        };
        const auto sidePanel = [&](const float start, const float end, const float bottom, const float top) {
            addQuad(path, point(halfWidth, start, bottom), point(halfWidth, end, bottom),
                point(halfWidth, end, top), point(halfWidth, start, top));
        };

        const FloatRect panel = endPanel(vehicle);
        const float shoulder = -panel.top;
        const float base = -panel.bottom;
        const float bottom = std::lerp(base, .13f, detail);
        const float sill = view.isApproaching ? .25f : .13f;
        const float farSill = view.isApproaching ? .87f : .75f;
        const float roofStart = view.isApproaching ? .42f : .27f;
        const float roofEnd = view.isApproaching ? .73f : .58f;
        constexpr float k_roofHeight{ 7.2f };
        path.moveTo(point(-halfWidth + .8f, 0, bottom));
        path.lineTo(point(halfWidth - .8f, 0, bottom));
        path.quadTo(point(halfWidth, 0, bottom), point(halfWidth, .03f, bottom));
        path.lineTo(point(halfWidth, .96f, bottom));
        path.lineTo(point(halfWidth, 1, shoulder - .7f));
        path.quadTo(point(halfWidth, 1, shoulder), point(halfWidth - .8f, 1, shoulder));
        path.lineTo(point(.8f - halfWidth, 1, shoulder));
        path.quadTo(point(-halfWidth, 1, shoulder), point(-halfWidth, .95f, shoulder));
        path.lineTo(point(-halfWidth, .06f, shoulder));
        path.quadTo(point(-halfWidth, 0, shoulder), point(-halfWidth, 0, shoulder - .8f));
        path.lineTo(point(-halfWidth, 0, base + .7f));
        path.quadTo(point(-halfWidth, 0, bottom), point(-halfWidth + .8f, 0, bottom));
        path.close();
        const auto addCabin = [&](PixelPath& outline) {
            outline.moveTo(point(-5.4f, sill, shoulder - .2f));
            outline.lineTo(point(5.4f, sill, shoulder - .2f));
            outline.lineTo(point(5.4f, farSill, shoulder - .2f));
            outline.lineTo(point(4.6f, roofEnd, k_roofHeight));
            outline.lineTo(point(-4.6f, roofEnd, k_roofHeight));
            outline.lineTo(point(-4.6f, roofStart, k_roofHeight));
            outline.close();
        };
        if (!lampsBehind.empty())
        {
            const float bodyTop = car.toCanvas.transform(point(0, 1, shoulder)).y;
            const float cabinTop = isBus ? std::numeric_limits<float>::infinity()
                : car.toCanvas.transform(point(0, roofEnd, k_roofHeight)).y;
            clipLampsBehind(lampsBehind, car.toCanvas, path, bodyTop, cabinTop, addCabin);
        }
        const float reflectionPresence = smoothStep(10, 28, pixelWidth);
        const float gloss = reflectionPresence * (isBus ? .24f : .36f) * (1 - haze.amount);
        const float axis = (view.lane % 3 + .5f) * k_laneWidth;
        const float row = depth * k_carGlassSize.y / k_reflectionDepth;
        const auto drawDeck = [&](const DeckEdge nearEdge, const DeckEdge farEdge, const float tilt) {
            addDeck(nearEdge, farEdge);
            if (gloss > 0)
            {
                const float along = std::midpoint(nearEdge.along, farEdge.along);
                const float depthRow = row * (1 - along * view.taper) / k_paintReduction;
                const ReflectionPatch patch = {
                    .center = {
                        axis / k_paintReduction,
                        k_carGlassSize.y + tilt * depthRow
                    },
                    .halfWidth = .42f * k_laneWidth / k_paintReduction,
                    .height = depthRow * (isBus ? .36f : .24f)
                };
                const SceneFrame reflection = streetReflection(car, point(0, farEdge.along, farEdge.height),
                    point(0, nearEdge.along, nearEdge.height), nearEdge.halfWidth, patch);
                drawReflection(car.canvas, reflections.cars.end, reflection, path, &car.toCanvas);
            }
            fill(roof.withOpacity(1 - gloss));
        };

        const Color sidePaint = Color::between(body, glass, .41f * detail);
        Brush sideFinish = SolidColor{ haze(sidePaint) };
        Color endPaint = body;
        if (gloss > 0)
        {
            const Bitmap& road = pavementLight(theme);
            const float lane = vehicle.lateral / avenue.roadHalfWidth;
            const auto roadLight = [&](const float across, const float panelDepth) {
                const float distance = panelDepth / k_reflectionDepth;
                const float x = lane + (view.isApproaching ? across : -across) / k_roadHalfWidth;
                return streetSample(road, (.5f + .5f * x * distance) * road.width(), distance * road.height());
            };
            const auto sideAt = [&](const float panelDepth) {
                return haze(Color::between(sidePaint, roadLight(halfWidth, panelDepth), .65f * gloss));
            };
            const Color nearSide = sideAt(depth);
            const Color farSide = sideAt(vehicle.farBumper);
            // A nearly uniform reflection needs only one color for the whole side.
            const int contrast = std::max({ std::abs(nearSide.red - farSide.red),
                std::abs(nearSide.green - farSide.green), std::abs(nearSide.blue - farSide.blue) });
            if (contrast <= 2)
            {
                sideFinish = SolidColor{ Color::between(nearSide, farSide, .5f) };
            }
            else
            {
                sideFinish = LinearGradient::Simple(point(halfWidth, 0, 0), point(halfWidth, 1, 0), nearSide, farSide);
            }
            endPaint = Color::between(body, roadLight(0, depth), .4f * gloss);
        }
        if (!isBus)
        {
            // The cabin hides the near edge of the far hood or trunk.
            car.fillPath(path, sideFinish);
            path.clear();
            drawDeck({ 5.4f, farSill, shoulder }, { 5.4f, .98f, shoulder }, .69f);
            addCabin(path);
        }
        car.fillPath(path, sideFinish);
        path.clear();
        if (detail > 0)
        {
            fillPanel(panel, haze(endPaint).withOpacity(detail));
        }
        const float busSill = busWindowBase(view.isApproaching);
        const Color distantGlass = haze(glass);
        // The reflection layer includes haze on the street. The air between the vehicle and the
        // camera covers both the tint and the reflection, even when the pane shows full detail.
        const auto windowTint = [&](const float presence) {
            Color tint = glass.withOpacity(1 - presence);
            tint.paintOverGeneral(haze.air.withOpacity(haze.amount));
            return tint;
        };
        const Color tint = windowTint(reflectionPresence);
        if (isBus)
        {
            drawDeck({ halfWidth - .18f, .01f, shoulder }, { halfWidth - .18f, .99f, shoulder }, .90f);
            sidePanel(.01f, .99f, 4, 4.7f);
            fill(roof);
            drawBusWindow(car, { -6.5f, -k_busWindowTop, 6.5f, -busSill }, layers.end, endGlass, tint);
            for (int bay = 0; bay < 6; ++bay)
            {
                const float start = .025f + .16f * bay;
                sidePanel(start, start + .14f, k_busSideSill, k_busWindowTop);
            }
        }
        else
        {
            drawDeck({ 4.5f, roofStart, k_roofHeight }, { 4.5f, roofEnd - .025f, k_roofHeight }, .82f);
            drawDeck({ 5.45f, .02f, 3.15f }, { 5.4f, sill, shoulder }, 1.02f);
            const FloatPoint bottomLeft = point(-4.95f, sill, 3.75f);
            const FloatPoint bottomRight = point(4.95f, sill, 3.75f);
            const FloatPoint topRight = point(4.2f, roofStart, 6.9f);
            const FloatPoint topLeft = point(-4.2f, roofStart, 6.9f);
            addQuad(path, bottomLeft, bottomRight, topRight, topLeft);
            const ReflectionPatch patch = {
                .center = {
                    axis,
                    k_carGlassCenter * row
                },
                .halfWidth = k_paneRadius,
                .height = row * (view.isApproaching ? .22f : .19f)
            };
            const SceneFrame windshield = streetReflection(car, (topLeft + topRight) * .5f,
                (bottomLeft + bottomRight) * .5f, std::abs(bottomRight.x - bottomLeft.x) * .5f, patch);
            drawWindows(car, path, layers.end, windshield, tint,
                { topLeft.y, bottomLeft.y, windowTint(.80f * reflectionPresence) });
            const float pillar = std::midpoint(roofStart, roofEnd);
            addQuad(path, point(k_carSideSillOffset, sill + .06f, 3.8f), point(k_carSideSillOffset, pillar - .02f, 3.8f),
                point(k_carSideHeadOffset, pillar - .02f, 6.8f), point(k_carSideHeadOffset, roofStart + .03f, 6.8f));
            addQuad(path, point(k_carSideSillOffset, pillar + .02f, 3.8f), point(k_carSideSillOffset, farSill - .05f, 3.8f),
                point(k_carSideHeadOffset, roofEnd - .02f, 6.8f), point(k_carSideHeadOffset, pillar + .02f, 6.8f));
        }
        drawWindows(car, path, layers.side, sideGlass, tint);
        if (isBus)
        {
            fillPanel({ -5.2f, -14.1f, 5.2f, -12.5f }, distantGlass);
        }
        addWheels(path, vehicle, view, point);
        fill(glass);
        fillPanel({ -2.65f, -2.48f, 2.65f, -1.27f }, distantGlass);
        if (detail == 0)
        {
            return;
        }
        const FloatRect plate = { -1.13f, -2.23f, 1.13f, -1.52f };
        if (isBus)
        {
            const Color cabin = isMoonlit(theme) ? Color{ 0xFFE2AC74 } : sky;
            const Color cabinLight = haze.glowing(Color::between(glass, cabin, .34f)).withOpacity(detail);
            fillPanel(plate, cabinLight);
            fillPanel({ -.16f, -k_busWindowTop, .16f, -busSill }, cabinLight);
            for (int bay = 0; bay < 6; ++bay)
            {
                const float start = .025f + .16f * bay;
                sidePanel(start, start + .14f, 10.1f, k_busWindowTop);
            }
            car.fillPath(path, SolidColor{ cabinLight });
            path.clear();
            fillPanel({ -3.2f, -13.6f, 3.2f, -13 }, haze.glowing(0xFFFFC67E).withOpacity(detail));
            // Both hatch colors start at the roof color so the rim cannot darken the center as it fades.
            addDeck({ 3.2f, .37f, shoulder }, { 3.2f, .58f, shoulder });
            fill(Color::between(roof, glass, detail));
            addDeck({ 2.9f, .39f, shoulder }, { 2.9f, .57f, shoulder });
            const Color hatch = Color::between(glass, cabin, .34f);
            fill(Color::between(roof, hatch, detail));
        }
        else
        {
            fillPanel(plate, haze(Color::between(glass, sky, .23f)).withOpacity(detail));
        }
    }

    // The integral of a linear speed ramp rounds off both braking and pulling away.
    float rampedTravelTime(const float time, const float rampTime)
    {
        const float ramp = std::clamp(time, 0.0f, rampTime);
        return .5f * ramp * ramp / rampTime + std::max(0.0f, time - rampTime);
    }

    struct LaneCar
    {
        int index;
        bool bus;
        float arrivalSeconds;
        float releaseSeconds;
        float rollDelayFromLead;
        float cruiseSpeed;
        float rampTime;
        float bumperGap;
        float paceFrequency;
        float pacePhase;
        float initialPace;
        float paceSwing;
        float lateralOffset;
    };

    constexpr int k_busInterval{ 6 };
    constexpr int k_laneCapacity{ 32 };

    std::vector<LaneCar> makeTrafficLane(const int lane)
    {
        struct Lane
        {
            int carCount;
            float speed;
        };
        constexpr std::array<Lane, 6> k_lanes{ {
            { 20, .031f }, { 23, .032f }, { 32, .049f },
            { 31, .054f }, { 23, .030f }, { 21, .029f }
        } };
        static_assert(std::ranges::max(k_lanes, {}, &Lane::carCount).carCount <= k_laneCapacity);
        const auto [carCount, speed] = k_lanes[lane];
        const bool busLane = lane == 0 || lane == 5;
        const bool fastLane = lane == 2 || lane == 3;
        const float firstArrival = -2.60f + 2.35f * pseudoRandom(lane, 17);
        // Spread arrivals up to amber. The next lane leader brakes for the upcoming red.
        const float headway = (k_amberStart * k_signalCycleSeconds - firstArrival) / carCount;
        float releaseSeconds = k_earliestVehicleGreen * k_signalCycleSeconds;
        float rollDelayFromLead = 0;
        std::vector<LaneCar> cars;
        cars.reserve(carCount);
        for (int place = 0; place < carCount; ++place)
        {
            const int index = lane * k_laneCapacity + place;
            const bool bus = busLane && place % k_busInterval == (lane == 0 ? 1 : 3);
            const float clearance = pseudoRandom(index, 7);
            const float gap = 4.5f + 2.5f * clearance * clearance;
            const float reaction = pseudoRandom(index, 29);
            if (place == 0)
            {
                releaseSeconds += std::lerp(-.30f, 2.2f, reaction);
            }
            else
            {
                releaseSeconds += fastLane ? std::lerp(.25f, .85f, reaction) : std::lerp(.35f, 1.25f, reaction);
                rollDelayFromLead += std::lerp(.25f, .45f, reaction);
            }
            const float arrivalOffset = place == 0 ? 0.0f : .32f * (pseudoRandom(index, 3) - .5f);
            const float arrival = firstArrival + headway * (place + arrivalOffset);
            const float cruise = speed * (4.0f / 3) * (1.055f + .20f * clearance);
            const float ramp = (bus ? 1.5f : .75f) + 1.15f * pseudoRandom(index, 13);
            const float frequency = k_2Pi / (7.0f + 2.0f * pseudoRandom(index, 21));
            const float phase = k_2Pi * pseudoRandom(index, 24);
            const float swing = .17f + .14f * pseudoRandom(index, 26);
            const float lateralOffset = 9 * (pseudoRandom(index, 6) - .5f);
            cars.push_back({
                .index = index,
                .bus = bus,
                .arrivalSeconds = arrival,
                .releaseSeconds = releaseSeconds,
                .rollDelayFromLead = rollDelayFromLead,
                .cruiseSpeed = cruise,
                .rampTime = ramp,
                .bumperGap = gap,
                .paceFrequency = frequency,
                .pacePhase = phase,
                .initialPace = std::sin(phase),
                .paceSwing = swing,
                .lateralOffset = lateralOffset
            });
        }
        return cars;
    }

    // Invert the road projection starting at the adjacent bumper.
    float roadDistanceAtDepth(const float depth, float distance)
    {
        const float inverseDepth = 1 / depth;
        for (int step = 0; step < 3; ++step)
        {
            distance += (inverseDepth - 1 / roadDepthAtDistance(distance)) / (7.8f + 84 * distance * distance);
        }
        return distance;
    }

    float bumperSpacing(const float leaderDistance, const float direction, const bool bus, const float gap,
        const float bodyScale)
    {
        const float distance = std::clamp(leaderDistance, 0.0f, 1.0f);
        const float depth = roadDepthAtDistance(distance);
        const float body = (carLength(bus, depth) + gap) * bodyScale;
        float behind = depth * (1 - body);
        if (direction > 0)
        {
            // Here the follower's far bumper faces the leader. Its body is drawn at its near bumper's scale.
            behind = depth / (1 - body);
            behind = depth / (1 - (carLength(bus, behind) + gap) * bodyScale);
        }
        return std::abs(roadDistanceAtDepth(behind, distance) - distance);
    }

    const std::vector<LaneCar>& trafficLane(const int lane)
    {
        static const std::array k_lanes{ makeTrafficLane(0), makeTrafficLane(1), makeTrafficLane(2),
            makeTrafficLane(3), makeTrafficLane(4), makeTrafficLane(5) };
        return k_lanes[lane];
    }

    float curbLaneBrakingTime(const int bank, const float progress)
    {
        const LaneCar& lead = trafficLane(bank == 0 ? 0 : 5).front();
        return std::lerp(lead.arrivalSeconds - lead.rampTime, lead.arrivalSeconds, progress);
    }

    void forEachLaneCar(const int lane, const float phase, const float greenStart, const float leadStart, const float bodyScale,
        const auto& visit)
    {
        const std::vector<LaneCar>& cars = trafficLane(lane);
        const float direction = lane < 3 ? -1.0f : 1.0f;
        // Leave room above the walkers' heads in the lower camera's view.
        const float nearEdge = roadDistanceAtDepth(k_signalCrossingDepth * (1 + k_crosswalkDepthSpan),
            k_signalCrossingDistance);
        const float stopLine = direction < 0
            ? -roadDistanceAtDepth(k_signalCrossingDepth * (1 - k_vehicleStopGap * bodyScale), k_signalCrossingDistance)
            : nearEdge - bumperSpacing(nearEdge, direction, cars.front().bus, k_vehicleStopGap, bodyScale);
        // All three signal cycles use the same standing queue.
        struct QueueStop
        {
            float position{};
            float arrival{};
            float ramp{};
        };
        std::array<QueueStop, k_laneCapacity> queue;
        float stop = stopLine;
        for (std::size_t place = 0; place < cars.size(); ++place)
        {
            const LaneCar& car = cars[place];
            if (place > 0)
            {
                const bool isNearerBus = direction < 0 ? cars[place - 1].bus : car.bus;
                stop -= bumperSpacing(direction * stop, direction, isNearerBus, car.bumperGap, bodyScale);
            }
            const float arrival = car.arrivalSeconds - (stopLine - stop) / car.cruiseSpeed;
            queue[place] = {
                stop,
                arrival,
                std::min(car.releaseSeconds - arrival, car.rampTime)
            };
        }
        // Shift the drivers' reactions with the actual green, then ease back onto the timetable by amber.
        const float shift = 1 - smoothStep(greenStart, k_amberStart, phase);
        const float signalDelay = (greenStart - k_earliestVehicleGreen) * k_signalCycleSeconds;
        // Only the lead driver can enter the crossing before green.
        const float scheduled = cars.front().releaseSeconds;
        const float leadRelease = leadStart > 0 ? leadStart * k_signalCycleSeconds
            : std::max(greenStart * k_signalCycleSeconds, scheduled + signalDelay);
        const float leadDelay = leadRelease - scheduled;
        float leader = std::numeric_limits<float>::infinity();
        bool busAhead = cars.back().bus;
        // The previous green's last car can still be ahead of the next queue.
        for (const int cycleOffset : { 1, 0, -1 })
        {
            const float seconds = (phase + cycleOffset) * k_signalCycleSeconds;
            for (std::size_t place = 0; place < cars.size(); ++place)
            {
                const LaneCar& car = cars[place];
                const bool nearerBus = direction < 0 ? busAhead : car.bus;
                const QueueStop& target = queue[place];
                float travel = seconds - target.arrival;
                if (target.ramp > 0)
                {
                    const float delay = place == 0 ? leadDelay : signalDelay;
                    const float departureSeconds = seconds - (cycleOffset == 0 ? delay * shift : 0);
                    travel = rampedTravelTime(departureSeconds - car.releaseSeconds, target.ramp)
                        - rampedTravelTime(target.arrival - seconds, target.ramp);
                }
                // Integrate the change in cruising speed from the driver's own stopping position.
                const float paceChange = (std::sin(car.pacePhase + car.paceFrequency * travel) - car.initialPace)
                    / car.paceFrequency;
                float freePosition = target.position + car.cruiseSpeed * (travel + car.paceSwing * paceChange);
                const float rollStart = leadRelease + car.rollDelayFromLead;
                if (cycleOffset == 0 && leadStart > 0 && place > 0 && target.arrival <= rollStart)
                {
                    // Each driver takes the space ahead and rejoins the normal schedule over four spaces.
                    const float space = queue[place - 1].position - target.position;
                    const float roll = smoothStep(0, 1.6f + .4f * car.rampTime, seconds - rollStart);
                    const float underway = smoothStep(0, 4 * space, freePosition - target.position);
                    freePosition += space * roll * (1 - underway);
                }
                const float spacing = bumperSpacing(direction * leader, direction, nearerBus, car.bumperGap, bodyScale);
                const float limit = leader - spacing;
                // Shrink the easing distance to zero at a stop so the leader cannot pull a waiting driver forward.
                const float catchupDistance = std::min(.28f * spacing, std::abs(freePosition - target.position));
                const float blend = std::max(0.0f, catchupDistance - std::abs(limit - freePosition));
                leader = std::min(freePosition, limit);
                if (blend > 0)
                {
                    leader -= .25f * blend * blend / catchupDistance;
                }
                busAhead = car.bus;
                const float distance = direction * leader;
                if (distance >= 0 && distance < 1)
                {
                    visit(car, roadDepthAtDistance(distance));
                }
            }
        }
    }

    float laneCenter(const Avenue& avenue, const int lane)
    {
        return (lane - 2.5f) * avenue.roadHalfWidth / 3;
    }

    Traffic trafficAt(const Avenue& avenue, const float cycleTime, const float greenStart,
        const std::array<float, 6>& leadStarts)
    {
        const float bodyScale = avenue.depthFractionPerRoadUnit();
        Traffic traffic;
        for (int lane = 0; lane < std::ssize(traffic.lanes); ++lane)
        {
            std::vector<Vehicle>& vehicles = traffic.lanes[lane];
            vehicles.reserve(trafficLane(lane).size());
            const float laneX = laneCenter(avenue, lane);
            forEachLaneCar(lane, cycleTime, greenStart, leadStarts[lane], bodyScale, [&](const LaneCar& car, const float depth) {
                const float farBumper = depth * (1 - carLength(car.bus, depth) * bodyScale);
                const float lateral = laneX + car.lateralOffset;
                vehicles.push_back({ car.index, car.bus, depth, farBumper, lateral });
            });
            // Draw both queues from far to near so a roof can hide the next bumper.
            if (lane < 3)
            {
                std::ranges::reverse(vehicles);
            }
        }
        return traffic;
    }

    void drawHeadlightBeams(const Avenue& avenue, const SceneFrame& ground, const Traffic& traffic)
    {
        const float height = avenue.height - avenue.horizon;
        const float roadScale = avenue.roadHalfWidth / k_roadHalfWidth;
        const FloatRect clip = ground.canvas.clipBox();
        for (int lane = 3; lane < std::ssize(traffic.lanes); ++lane)
        {
            for (const Vehicle& vehicle : traffic.lanes[lane])
            {
                const float nearDepth = vehicle.farBumper;
                const HeadlightBeams beams = beamsFrom(vehicle, avenue.theme);
                // The vehicles drawn over the pavement mask the beams and leave the spill beside them visible.
                const float farDepth = std::max(k_tunnelDepth, nearDepth - beams.reach);
                const float halfLength = (nearDepth - farDepth) * .5f;
                // Light can enter the frame before the vehicle does.
                const auto onRoad = [&](const float depth) {
                    return ground.toCanvas.transform({ vehicle.lateral * depth, avenue.horizon + height * depth });
                };
                const FloatPoint tip = onRoad(farDepth);
                const FloatPoint bumper = onRoad(nearDepth);
                if (tip.y >= clip.bottom || bumper.y <= clip.top || bumper.y - tip.y < 1)
                {
                    continue;
                }
                const float middle = std::midpoint(nearDepth, farDepth);
                const float halfWidth = 10 * roadScale * middle;
                const float intensity = .65f * beams.strength;
                const Color light = avenue.streetHaze(nearDepth).glowing(k_headlightColor);
                const RadialGradient beam{
                    .offset = { 0, .84f }, .radiusX = 1, .radiusY = 1,
                    .stops = { { 0, light.withOpacity(intensity) }, { .20f, light.withOpacity(.60f * intensity) },
                        { .62f, light.withOpacity(.18f * intensity) }, { 1, light.withOpacity(0) } }
                };
                const float offset = vehicle.lampOffset() * roadScale;
                for (const float x : { vehicle.lateral - offset, vehicle.lateral + offset })
                {
                    // The axis from each headlamp points toward the vanishing point.
                    const SceneFrame pool = ground.within({ .a = halfWidth,
                        .c = x * halfLength, .d = height * halfLength,
                        .e = x * middle, .f = avenue.horizon + height * middle });
                    pool.fillRectangle({ -1, -1, 1, 1 }, beam);
                }
            }
        }
    }

    Color vehiclePaint(const Shop& shop, const float lightness)
    {
        const float hue = Hsl{ shop.windowLight }.hue;
        return Hsl{ hue, .82f, lightness }.toColor();
    }

    void drawTraffic(const Avenue& avenue, const SceneFrame& ground, WindowReflections& windowReflections,
        const Traffic& traffic, const float farDepth, const float nearDepth,
        std::vector<CarLamps>* deferredLamps)
    {
        static const std::array<Color, 10> s_carPaint{
            vehiclePaint(k_shops[0], .26f), vehiclePaint(k_shops[1], .64f), 0xFF000000,
            vehiclePaint(k_shops[2], .69f), vehiclePaint(k_shops[3], .52f), vehiclePaint(k_shops[1], .30f),
            vehiclePaint(k_shops[0], .58f), vehiclePaint(k_shops[3], .24f), vehiclePaint(k_shops[2], .31f), 0xFFFFFFFF
        };
        static const std::array<Color, 4> s_busPaint{
            vehiclePaint(k_shops[1], .54f), vehiclePaint(k_shops[2], .62f),
            vehiclePaint(k_shops[3], .48f), vehiclePaint(k_shops[0], .57f)
        };
        const float groundHeight = avenue.height - avenue.horizon;
        const float roadShiftX = groundHeight * ground.toCanvas.c / ground.toCanvas.a;
        const float roadScale = avenue.roadHalfWidth / k_roadHalfWidth;
        const float slopeScale = k_layerAspect / avenue.roadHalfWidth;
        const float cameraHeight = groundHeight / roadScale;
        const FloatRect clip = ground.canvas.clipBox();
        const float groundScale = ground.toCanvas.getScaleFactor();
        const float shadowEdge = avenue.horizon + groundHeight * nearestBridgeShadowDepth();
        PixelPath path;
        for (int lane = 0; lane < std::ssize(traffic.lanes); ++lane)
        {
            const bool approaching = lane < 3;
            WindowReflections::Direction& layers = approaching ? windowReflections.approaching : windowReflections.receding;
            const FloatRect road = reflectionBounds(avenue, approaching ? -1 : 1);
            const SceneFrame reflection = {
                ground.canvas, k_reflectionSize.x, k_reflectionSize.y, 1,
                ground.canvas.transform() * ground.toCanvas * Matrix3x2::FromExtent({}, k_reflectionSize, road)
            };
            const float laneX = laneCenter(avenue, lane);
            const std::size_t laneStart = deferredLamps ? deferredLamps->size() : 0;
            const std::vector<Vehicle>& vehicles = traffic.lanes[lane];
            for (std::size_t i = 0; i < vehicles.size(); ++i)
            {
                const Vehicle& vehicle = vehicles[i];
                const auto& [index, bus, depth, farBumper, lateral] = vehicle;
                if (depth < farDepth || depth >= nearDepth)
                {
                    continue;
                }
                // The two projected bumpers set both the direction and the change of scale along the body.
                const float taper = 1 - farBumper / depth;
                if (taper <= 0)
                {
                    continue;
                }
                const float scale = depth * roadScale;
                const FloatPoint bumper = {
                    lateral * depth,
                    avenue.horizon + groundHeight * depth
                };
                // Road parallax shifts the far bumper sideways with depth. Upright panels stay vertical.
                const FloatPoint farOffset = FloatPoint{ lateral + roadShiftX, groundHeight } * (-taper / roadScale);
                SceneFrame car = ground.within(Matrix3x2::Translation(bumper) * Matrix3x2::Scale(scale));
                car.toCanvas.c = 0;
                const float pixelsPerUnit = scale * groundScale;
                // Allow for the roof and the lamp halos outside the segment joining the bumpers.
                const FloatRect footprint = FloatRect::FromPoints(car.toCanvas.transform({}),
                    car.toCanvas.transform(farOffset));
                if (!clip.intersects(footprint.inflated((bus ? 18 : 13) * pixelsPerUnit)))
                {
                    continue;
                }
                // Lamps drawn after the tunnel's shade fade in across its solid share.
                const float lampPresence = deferredLamps
                    ? smoothStep(farDepth,
                        farDepth + (k_tunnelDepth - farDepth) * k_tunnelShadeSolidShare, depth)
                    : 1.0f;
                const VehicleView view = { farOffset, taper, approaching, pixelsPerUnit, lane, depth };
                const std::span<CarLamps> lampsBehind = deferredLamps
                    ? std::span{ *deferredLamps }.subspan(laneStart) : std::span<CarLamps>{};
                const AvenueHaze haze = avenue.streetHaze(depth);
                const float offset = vehicle.lampOffset();
                const float proximity = smoothStep(.06f, .45f, depth);
                const Color emission = haze.glowing(approaching ? 0xFFFFFBF1 : 0xFFFF382D);
                // Mirror each lamp across the road before the body covers the top of its reflection.
                const float reflectance = isMoonlit(avenue.theme) ? .13f : .085f;
                const Color reflectedLight = emission.withOpacity(reflectance * proximity * lampPresence);
                for (const float x : { -offset, offset })
                {
                    car.drawGlow({ x, -k_lensY }, 5.0f, reflectedLight, 2.4f);
                }
                const float laneOffset = (lateral - laneX) * slopeScale;
                constexpr float k_paneOffset{ std::midpoint(k_carSideSillOffset, k_carSideHeadOffset) };
                const float paneX = lateral + (approaching ? k_paneOffset : -k_paneOffset) * roadScale;
                const SceneFrame sideGlass = bus
                    ? reflection.within(Matrix3x2::Translation(busSideOffset(view, laneOffset, cameraHeight), 0))
                    : carSideReflection(reflection, paneX * slopeScale, approaching);
                const SceneFrame endGlass = bus
                    ? reflection.within(Matrix3x2::Translation(busEndOffset(view, laneOffset, cameraHeight)))
                    : reflection;
                // Stagger the paint sequence across lanes so matching cars seldom queue side by side.
                const Color paint = bus ? s_busPaint[(index / k_busInterval) % s_busPaint.size()]
                    : s_carPaint[(index + 2 * lane) % s_carPaint.size()];
                drawVehicle(car, vehicle, view, layers, endGlass, sideGlass, paint, avenue, haze, path, lampsBehind);
                if (!approaching && i + 1 < vehicles.size())
                {
                    lightRearPanel(car, vehicle, vehicles[i + 1], avenue.theme, haze, roadScale);
                }
                const float distance = 1 - proximity;
                const float radius = (approaching ? 4.2f : 3.6f) * lensHalfWidth(distance);
                const float haloRadius = radius * car.toCanvas.a;
                const FloatRect bounds = FloatRect::FromPoints(car.toCanvas.transform({ -offset, k_lensY }),
                    car.toCanvas.transform({ offset, k_lensY })).inflated(haloRadius);
                if (!clip.intersects(bounds))
                {
                    continue;
                }
                const CarLamps lamps = { car, offset, distance, approaching, emission, haloRadius, bounds, lampPresence, {} };
                // Only lights under the bridge shadow need a second pass.
                if (deferredLamps && bumper.y + (k_lensY - radius) * scale <= shadowEdge)
                {
                    deferredLamps->push_back(lamps);
                }
                else
                {
                    lamps.draw();
                }
            }
        }
    }
}
