module;
#include "../../../Y-Core/Graphics/Graphics.Cpu_Simd.h"
module ClaFi.PathArt.HighWire.Traffic;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.HighWire.Buildings;
import ClaFi.PathArt.HighWire.Pavement;
import ClaFi.PathArt.HighWire.Railway;
import ClaFi.PathArt.HighWire.Skyline;
import ClaFi.PathArt.HighWire.Storefronts;
import ClaFi.PathArt.HighWire.StreetLights;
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

    enum class CarModel
    {
        Sedan,
        Hatchback,
        Coupe,
        Wagon,
        Pickup
    };

    // Measure both window sills and the ends of the roof from the front bumper.
    struct CarProfile
    {
        CarModel model{ CarModel::Sedan };
        float lengthShare{ 1 };
        float frontSill{ .25f };
        float roofFront{ .42f };
        float roofRear{ .73f };
        float rearSill{ .87f };
        float roofHeight{ 7.2f };
        float roofHalfWidth{ 4.55f };
        FloatPoint headlights{ 1, 1 };
        FloatPoint taillights{ 1, 1 };
    };

    CarProfile carProfile(const int index)
    {
        const float choice = pseudoRandom(index, 71);
        if (choice < .24f)
        {
            return {
                .model = CarModel::Hatchback, .lengthShare = .76f,
                .frontSill = .17f, .roofFront = .36f, .roofRear = .82f, .rearSill = .96f,
                .roofHeight = 7.7f, .roofHalfWidth = 4.38f,
                .headlights = { .73f, 1.46f }, .taillights = { .65f, 1.3f }
            };
        }
        if (choice < .42f)
        {
            return {
                .model = CarModel::Coupe, .lengthShare = .94f,
                .frontSill = .32f, .roofFront = .53f, .roofRear = .69f, .rearSill = .93f,
                .roofHeight = 6.1f, .roofHalfWidth = 4.03f,
                .headlights = { 1.12f, .62f }, .taillights = { 1.15f, .58f }
            };
        }
        if (choice < .62f)
        {
            return {
                .model = CarModel::Wagon,
                .frontSill = .20f, .roofFront = .34f, .roofRear = .91f, .rearSill = .97f,
                .roofHeight = 8.3f, .roofHalfWidth = 4.91f,
                .headlights = { 1.04f, .86f }, .taillights = { .51f, 1.8f }
            };
        }
        if (choice < .74f)
        {
            return {
                .model = CarModel::Pickup,
                .frontSill = .21f, .roofFront = .33f, .roofRear = .52f, .rearSill = .56f,
                .roofHeight = 8, .roofHalfWidth = 4.83f,
                .headlights = { .88f, 1.21f }, .taillights = { .66f, 1.54f }
            };
        }
        return {};
    }

    constexpr int k_busInterval{ 6 };
    constexpr float k_busWindowTop{ 12.1f };

    enum class BusModel
    {
        City,
        Shuttle,
        Coach,
        DoubleDecker
    };

    struct BusProfile
    {
        BusModel model{ BusModel::City };
        float lengthShare{ 1 };
        float height{ 14.8f };
        float windowTop{ k_busWindowTop };
        float sideSill{ 6 };
        int bays{ 6 };
        FloatPoint headlights{ 1, 1 };
        FloatPoint taillights{ 1, 1 };
    };

    BusProfile busProfile(const int index)
    {
        // Five arrivals per pattern let each model take all four paint colors.
        switch ((index / k_busInterval) % 5)
        {
            case 1:
                return {
                    .model = BusModel::Coach, .height = 15.6f, .windowTop = 13.95f,
                    .sideSill = 7.6f, .bays = 4,
                    .headlights = { 1.24f, .72f }, .taillights = { .62f, 1.72f }
                };
            case 2:
                return {
                    .model = BusModel::Shuttle, .lengthShare = .68f, .height = 11.8f,
                    .windowTop = 10.1f, .sideSill = 5.3f, .bays = 4,
                    .headlights = { .76f, 1.52f }, .taillights = { .78f, 1.56f }
                };
            case 4:
                return {
                    .model = BusModel::DoubleDecker, .height = 20.6f, .windowTop = 10.4f,
                    .sideSill = 5.4f, .bays = 5,
                    .headlights = { 1.13f, .86f }, .taillights = { .76f, 1.42f }
                };
            default:
                return {};
        }
    }

    enum class MotorcycleModel
    {
        Roadster,
        Sport,
        Scooter,
        Touring,
        Courier
    };

    struct MotorcycleProfile
    {
        MotorcycleModel model{ MotorcycleModel::Roadster };
        float tireHalfWidth{ .78f };
        float seatHeight{ 3.6f };
        float gripOffset{ 1.94f };
        float barHeight{ 4.9f };
        float maxTuck{ .76f };
        float headlightHeight{ 3.68f };
        float taillightHeight{ 3.32f };
        FloatPoint headlight{ .7f, 1.4f };
        FloatPoint taillight{ .69f, .8f };
    };

    MotorcycleProfile motorcycleProfile(const int index)
    {
        switch (index % 7)
        {
            case 1:
            case 4:
                return {
                    .model = MotorcycleModel::Sport, .tireHalfWidth = .98f, .seatHeight = 3.88f,
                    .gripOffset = 1.65f, .barHeight = 4.28f, .maxTuck = .92f,
                    .headlightHeight = 3.58f, .taillightHeight = 3.64f,
                    .headlight = { 1.02f, .69f }, .taillight = { .83f, .49f }
                };
            case 2:
                return {
                    .model = MotorcycleModel::Scooter, .tireHalfWidth = .62f, .seatHeight = 3.28f,
                    .gripOffset = 1.83f, .barHeight = 5.58f, .maxTuck = .56f,
                    .headlightHeight = 5.49f, .taillightHeight = 2.76f,
                    .headlight = { .62f, 1.19f }, .taillight = { .54f, 1.14f }
                };
            case 3:
                return {
                    .model = MotorcycleModel::Touring, .tireHalfWidth = .9f, .seatHeight = 3.91f,
                    .gripOffset = 2.17f, .barHeight = 5.38f, .maxTuck = .64f,
                    .headlightHeight = 4.06f, .taillightHeight = 3.48f,
                    .headlight = { 1.12f, 1.12f }, .taillight = { .9f, .8f }
                };
            case 6:
                return {
                    .model = MotorcycleModel::Courier, .tireHalfWidth = .68f, .seatHeight = 3.76f,
                    .gripOffset = 1.89f, .barHeight = 5.04f, .maxTuck = .81f,
                    .headlightHeight = 4.13f, .taillightHeight = 2.84f,
                    .headlight = { .8f, .94f }, .taillight = { .75f, .63f }
                };
            default:
                return {};
        }
    }

    constexpr float k_carRoadLength{ 4 * k_carHalfWidth };
    constexpr float k_bikeLengthShare{ .57f };
    constexpr float k_seatPosition{ .59f };
    constexpr float k_bikeLampInset{ .09f };
    constexpr float k_lensY{ -1.875f };
    constexpr CitySwatch k_headlightColor{ 0xFFFFFBF1 };
    constexpr CitySwatch k_turnSignalColor{ 0xFFFFB31C };
    constexpr float k_turnSignalOffset{ .48f };
    constexpr float k_turnSignalWidth{ 1.16f };
    constexpr float k_turnSignalHalo{ 4.2f };
    constexpr float k_bikeSignalOffset{ 2.35f };
    constexpr float k_bikeSignalScale{ .59f };

    struct HeadlightBeams
    {
        float reach;
        float strength;
    };

    HeadlightBeams beamsFrom(const Vehicle& source, const HighWireTheme theme)
    {
        const float front = source.farBumper;
        const float reach = (source.depth - front) * (source.isBus ? .625f : 1.3f + .8f * source.headlightFlash);
        const float lowBeam = cityLighting(theme).vehicle.lowBeam;
        const float strength = std::lerp(lowBeam, .86f, source.headlightFlash) * smoothStep(k_tunnelDepth, .35f, front);
        return { reach, strength };
    }

    float beamCenter(const Vehicle& vehicle, const float depth)
    {
        const float front = vehicle.lateral + vehicle.steeringOffset;
        if (vehicle.steeringOffset == 0)
        {
            return front;
        }
        const float ahead = (vehicle.farBumper - depth) / (vehicle.depth - vehicle.farBumper);
        return front + vehicle.steeringOffset * ahead;
    }

    float lensHalfWidth(const float distance)
    {
        // Widen distant lenses where each one covers a fraction of a pixel.
        return 1.15f + .35f * distance;
    }

    void forEachLamp(const float offset, const auto& draw)
    {
        draw(-offset);
        if (offset > 0)
        {
            draw(offset);
        }
    }

    Color lampEmission(const AtmosphericHaze& haze, const bool approaching, const bool braking)
    {
        const CityColors colors = haze.colors;
        const Color rear = braking ? colors.materials().brakeLightColor : colors.materials().tailLightColor;
        return haze.glowing(approaching ? colors(k_headlightColor) : rear);
    }

    void CarLamps::draw() const
    {
        const FloatPoint size = FloatPoint{ lensHalfWidth(distance), .575f + .28f * distance }
            * (1 + .18f * headlightFlash);
        const FloatPoint local = { size.x * lensScale.x, size.y * lensScale.y };
        const FloatPoint lens = { local.x * car.toCanvas.a, local.y * car.toCanvas.d };
        const float cornerRadius = std::min(lens.x, lens.y);
        const float scale = car.toCanvas.getScaleFactor();
        const float rim = std::max(local.x, local.y) * scale / haloRadius;
        SceneFrame haloFrame = car;
        haloFrame.toCanvas = Matrix3x2::Identity();
        const float intensity = isApproaching ? .48f + .36f * headlightFlash : .43f;
        const LampLight light = lampLight(emission, intensity, presence);
        for (const PixelPath& clip : clips)
        {
            car.canvas.pushClip(clip);
        }
        forEachLamp(offset, [&](const float x) {
            if (x * turnSignal > 0)
            {
                return;
            }
            if (car.toCanvas.b != 0)
            {
                car.fillRoundedRectangle(FloatRect::FromCenter({ x, k_lensY }, local), std::min(local.x, local.y),
                    SolidColor{ light.lens });
            }
            else
            {
                const FloatPoint center = car.toCanvas.transform({ x, k_lensY });
                car.canvas.fillRoundedRectangle(FloatRect::FromCenter(center, lens), cornerRadius, cornerRadius, light.lens);
            }
        });
        // A flash can reach the opposite lens. Paint both lenses before adding either halo.
        forEachLamp(offset, [&](const float x) {
            if (x * turnSignal <= 0)
            {
                const FloatPoint center = car.toCanvas.transform({ x, k_lensY });
                drawLampHalo(haloFrame, center, FloatPoint{ haloRadius }, rim, light.halo);
            }
        });
        if (turnSignal != 0)
        {
            // The bike keeps its single headlight or taillight on between the indicators.
            const float side = offset == 0 ? k_bikeSignalOffset : offset + k_turnSignalOffset;
            const float signalScale = offset == 0 ? k_bikeSignalScale : 1;
            const FloatPoint center = { side * turnSignal, k_lensY };
            const FloatPoint indicator = FloatPoint{ k_turnSignalWidth * size.x, 1.42f * size.y } * signalScale;
            car.fillRoundedRectangle(FloatRect::FromCenter(center, indicator), indicator.y, SolidColor{ signalLens });
            const float radius = scale * size.x * k_turnSignalHalo * signalScale;
            drawLampHalo(haloFrame, car.toCanvas.transform(center), FloatPoint{ radius },
                k_turnSignalWidth / k_turnSignalHalo, signalGlow);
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
        float visibleSide;
        float pixelsPerUnit;
        int lane;
        float depth;
        CarProfile profile;
        BusProfile bus;

        [[nodiscard]] float fromFront(const float position) const
        {
            return isApproaching ? position : 1 - position;
        }
    };

    void addWheels(PixelPath& path, const Vehicle& vehicle, const VehicleView& view, const auto& point,
        const float radiusShare = 1)
    {
        // A wheel lies in the side plane. Its fore-and-aft radius follows the lane into the distance.
        const float radius = vehicle.isBus ? 1.65f : 1.19f;
        const float along = std::min(.09f, .62f * radius / -view.farOffset.y) * radiusShare;
        const auto addWheel = [&](const float axle) {
            const FloatPoint hub = point(vehicle.halfWidth() - .10f, axle, radius);
            const FloatPoint rim = point(vehicle.halfWidth() - .10f, axle + along, radius) - hub;
            const FloatPoint up = { 0, radius * (1 - axle * view.taper) * radiusShare };
            path.moveTo(hub - up);
            path.quadTo(hub - up + rim, hub + rim);
            path.quadTo(hub + up + rim, hub + up);
            path.quadTo(hub + up - rim, hub - rim);
            path.quadTo(hub - up - rim, hub - up);
            path.close();
        };
        addWheel(.15f);
        addWheel(.84f);
        if (view.bus.model == BusModel::Coach)
        {
            addWheel(view.isApproaching ? .71f : .28f);
        }
    }

    void clipLampsBehind(const std::span<CarLamps> lampsBehind, const Matrix3x2& toCanvas, const PixelPath& body)
    {
        const auto bounds = body.controlBounds(&toCanvas);
        for (CarLamps& lamps : lampsBehind)
        {
            if (bounds && lamps.bounds.intersects(*bounds))
            {
                PixelPath& outline = lamps.clips.emplace_back(body);
                outline.transform(toCanvas);
                outline.addRect(lamps.bounds.inflated(1));
                outline.setFillRule(FillRule::EvenOdd);
            }
        }
    }

    constexpr float k_carSideSillOffset{ 5.32f };
    constexpr float k_reflectionStartWidth{ 10 };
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

    void drawGlassCloud(const SceneFrame& cloud, const HighWireTheme theme)
    {
        const VehicleLighting& lighting = cityLighting(theme).vehicle;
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
            { 0, lighting.cloudTop },
            { .38f, lighting.cloudMiddle },
            { 1, lighting.cloudBottom }
        } });
        PixelPath wisp;
        wisp.moveTo(-.60f, .79f);
        wisp.quadTo({ -.19f, .40f }, { .67f, .68f });
        wisp.quadTo({ .18f, .68f }, { -.06f, .84f });
        wisp.quadTo({ -.40f, 1 }, { -.60f, .79f });
        wisp.close();
        cloud.fillPath(wisp, SolidColor{ lighting.wisp });
    }

    void drawGlassSky(const SceneFrame& glass, const Avenue& avenue)
    {
        // The middle of the pane samples y = 100 at the crosswalk. The same sky feeds all
        // three lanes before the glass bends the reflected street.
        const float crossing = k_crosswalkMiddle * glass.height / k_reflectionDepth;
        const SceneFrame sky = glass.within(Matrix3x2::Scale(k_carGlassCenter * crossing / 100));
        const FloatRect bounds = sky.toCanvas.inverse().mapRect(glass.canvas.clipBox());
        const CitySky& colors = skyColors(avenue.theme);
        sky.fillRectangle(bounds, LinearGradient{ { 0, 0 }, { 0, bounds.bottom }, {
            { 0, colors.horizon }, { .15f, colors.lower }, { .50f, colors.upper }, { 1, cityPalette(avenue.theme).skyTop }
        } });

        drawReflectedDisk(sky, avenue.theme, { 24, 100 }, 7.6f);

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
            }), avenue.theme);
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

    constexpr float k_curbLaneCenter{ 2.5f / 3 };
    constexpr float k_wallFoot{ .65f };
    constexpr float k_pavementScale{ .80f * k_paneRadius };
    constexpr float k_pavementDepth{ k_reflectionDepth / k_carGlassCenter };
    constexpr float k_storefrontLead{ .36f };

    // The curb lane sees the foot of the wall. The other lanes see the upper floors.
    constexpr float pavementColumn(const float laneOffset, const float lateral)
    {
        const float fromWall = k_buildingOffset - lateral;
        return k_wallFoot * k_paneRadius + k_pavementScale * (k_curbLaneCenter - laneOffset + fromWall);
    }

    constexpr float storefrontDepth(const float row, const int side)
    {
        return row - side * k_storefrontLead * row * (1 - row);
    }

    float pavementRow(const float depth, const int side)
    {
        // Invert the depth lead used when sampling the storefronts and sidewalk.
        const float lead = side * k_storefrontLead;
        const float target = depth / k_pavementDepth;
        const float slope = 1 - lead;
        return k_carGlassSize.y * 2 * target / (slope + std::sqrt(slope * slope + 4 * lead * target));
    }

    void drawReflectedSidewalk(Avenue avenue, const WindowProjection& projection, Bitmap& panes)
    {
        const int side = projection.buildingSide;
        const float reach = k_pavementDepth * k_buildingOffset * avenue.roadHalfWidth;
        const float bend = std::abs(avenue.roadCenterX(0));
        avenue.sceneryBounds = {
            side < 0 ? -reach : -bend, avenue.horizon,
            side < 0 ? bend : reach, avenue.horizon + (avenue.height - avenue.horizon) * k_pavementDepth
        };
        const IntRect pixels = IntRect::FromSize(k_carGlassSize.toInt());
        avenue.frame.toCanvas = Matrix3x2::FromExtent({}, k_carGlassSize, avenue.sceneryBounds).inverse();
        const SceneFrame& ground = avenue.frame;
        Canvas& canvas = ground.canvas;
        Bitmap* road = nullptr;
        {
            const Cpu::HeldRasterClip heldClip{};
            canvas.beginPaint(nullptr, pixels);
            ground.fillRectangle(avenue.sceneryBounds, avenue.asphaltGradient());
            drawStreetDetails(avenue, ground);
            drawPaintLighting(avenue, ground);
            const Color tint = streetReflectionTint(avenue.theme).withOpacity(1 - projection.reflectance);
            ground.fillRectangle(avenue.sceneryBounds, SolidColor{ tint });
            canvas.endPaint(nullptr, pixels, road);
        }

        const float curbHeight = k_curbHeightFraction * avenue.roadHalfWidth;
        constexpr float k_wallInset = k_laneWidth * .5f - pavementColumn(k_curbLaneCenter, k_buildingOffset);
        for (int y = 0; y < panes.height(); ++y)
        {
            const float row = (y + .5f) / panes.height();
            const float depth = storefrontDepth(row, side) * k_pavementDepth;
            for (int x = 0; x + .5f < k_wallInset; ++x)
            {
                const float lateral = k_buildingOffset - (k_wallInset - x - .5f) / k_pavementScale;
                const FloatPoint point = avenue.roadPoint(depth, side * lateral * avenue.roadHalfWidth, curbHeight);
                const FloatPoint sample = ground.toCanvas.transform(point);
                panes.setPixel(side < 0 ? x : panes.width() - 1 - x, y, streetSample(*road, sample.x, sample.y));
            }
        }
    }

    void drawReflectedLamps(const Avenue& avenue, const WindowProjection& projection, const SceneFrame& glass,
        const SceneFrame& lights)
    {
        const CityColors colors = { avenue.theme };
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
                const AtmosphericHaze haze = avenue.streetHaze(depth);
                const SolidColor metal{ haze(ambientColor(avenue.theme, colors(0xFF51474A))) };
                if (hasPost)
                {
                    const FloatPoint base = {
                        strip.center().x + side * pavementColumn(laneOffset, k_streetLampPostOffset),
                        pavementRow(depth, side)
                    };
                    const float reach = .34f * k_streetLampReach * (1 - .5f * bearing * bearing);
                    const FloatPoint bend = toPane.transform({ reach, .35f });
                    const FloatPoint shaft = base - bend;
                    const float width = 2.1f * std::sqrt(depth);
                    PixelPath arm;
                    arm.moveTo(center);
                    arm.lineTo(FloatPoint::between(center, bend, .65f));
                    arm.quadTo(bend, bend + shaft * .18f);
                    arm.lineTo(base - shaft * .05f);
                    glass.drawPath(arm, metal, 1.15f * width);
                    glass.drawPath(arm, SolidColor{ haze(colors(0xFF9D8F80)) }, .45f * width);
                    const float baseWidth = 2 * k_streetLampBaseHalfWidth * std::min(width, 1.45f);
                    const SolidColor footing = { haze(colors(0xFF51474A)) };
                    glass.drawLine(base - shaft * .10f, base, footing, baseWidth, StrokeCap::Butt);
                }
                fixture.fillRoundedRectangle({ -halfWidth, -1.9f, halfWidth, .35f }, 1.1f, metal);
                drawLampBulb(bulb, halfWidth, .8f, haze.glowing(emission), .70f);
            };
            for (const float depth : k_streetLampDepths)
            {
                lamp(depth, k_lampOffset, k_streetLampHeight, k_streetLampHalfWidth, colors(k_streetLampLight), true);
            }
            lamp(k_signalDepth, k_crosswalkLampOffset, k_crosswalkLampHeight, k_crosswalkLampHalfWidth,
                colors(k_crosswalkLight), false);
        }
    }

    // SceneLayer passes only a frame to the drawing. The painting thread prepares both sets.
    class ReflectionScope
    {
    public:
        explicit ReflectionScope(WindowReflections*);
        ~ReflectionScope();
        ReflectionScope(const ReflectionScope&) = delete;
        ReflectionScope& operator=(const ReflectionScope&) = delete;
    public:
        [[nodiscard]] static WindowReflections::SourceImages* images(int side);
    private:
        static thread_local WindowReflections* s_active;
        WindowReflections* m_outer{};
    };

    thread_local WindowReflections* ReflectionScope::s_active{};

    ReflectionScope::ReflectionScope(WindowReflections* reflections)
        :
        m_outer{ std::exchange(s_active, reflections) }
    {
    }

    ReflectionScope::~ReflectionScope()
    {
        s_active = m_outer;
    }

    WindowReflections::SourceImages* ReflectionScope::images(const int side)
    {
        if (!s_active)
        {
            return nullptr;
        }
        return side < 0 ? &s_active->approaching : &s_active->receding;
    }

    void drawStreetReflectionLayer(const SceneFrame& frame, const HighWireTheme theme,
        const int roadSide, const WindowProjection& projection)
    {
        // A live fallback fills only the clipped panel when the layer cannot be replayed.
        if (frame.toCanvas != Matrix3x2::Identity())
        {
            frame.fillRectangle(FloatRect::FromSize(k_carLayerSize), SolidColor{ streetReflectionTint(theme) });
            return;
        }
        WindowReflections::SourceImages* images = ReflectionScope::images(roadSide);
        const FloatPoint paintOrigin = { 0, k_carGlassSize.y };
        const bool isCpu = frame.canvas.backend()->type() == BackendType::Cpu;
        if (images && !isCpu && !images->windshield.empty())
        {
            frame.canvas.drawBitmap(images->windshield, {});
            frame.canvas.drawBitmap(images->bodyPaint, paintOrigin);
            images->windshield = {};
            images->bodyPaint = {};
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
                // Elevation reaches the sidewalk at the foot of the wall.
                const float outward = std::max(u, 0.0f) / k_wallFoot;
                const float wall = u + (1 - k_wallFoot) * outward * outward;
                const float elevation = .69f + wall * (.45f - .14f * wall);
                const float offset = u - k_wallFoot;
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
            const float ahead = storefrontDepth(depth, roadSide);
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
                    samples[x] = light.asUint() == 0xFF000000 ? background : addLight(background, LinearLight::From(light));
                }
                filterLane(samples.data(), k_samplesPerLane, rows.pixel(lane * k_samplesPerLane / 2, y));
            }
        });
        Bitmap lenses = filterRows(rows);
        // All three lanes have sampled the walls. The sidewalk and lamps can reuse the same canvases.
        drawReflectedSidewalk(avenue, projection, lenses);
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
                result[x] = light[x].asUint() == 0xFF000000
                    ? background[x] : addLight(background[x], LinearLight::From(light[x]));
            }
        }
        frame.canvas.drawBitmap(lenses, {});
        Bitmap paint = softenReflection(lenses, 3);
        frame.canvas.drawBitmap(paint, paintOrigin);
        if (images && isCpu)
        {
            images->windshield = std::move(lenses);
            images->bodyPaint = std::move(paint);
        }
    }

    float busWindowBase(const bool isApproaching, const BusModel model)
    {
        if (isApproaching)
        {
            return 4.7f;
        }
        return model == BusModel::Coach ? 9.2f : model == BusModel::Shuttle ? 5.65f : 7.1f;
    }

    enum class RoadGlass
    {
        CarSide,
        BusSide
    };

    constexpr float k_busLane{ 2.5f / 3 };
    constexpr float k_layerAspect{ k_reflectionSize.x / k_reflectionSize.y };
    constexpr FloatSize k_busGlassSize{ 320, 1536 };
    // Extend the view past the pillars for the driver's lane offset and the upper deck.
    constexpr float k_busGlassHalfSpan{ 1.30f };
    constexpr float k_busGlassSlope{ .50f };
    constexpr float k_busReflectionDepth{ 2.6f };
    constexpr float k_upperWindowTop{ 19.1f };

    float busGlassHalfWidth(const bool isApproaching)
    {
        return isApproaching ? 6.52f : 5.95f;
    }

    void drawBusReflectionShops(const Avenue& avenue, const SceneFrame& ground, const int side, const float margin)
    {
        // Unfold the wall at the foot of the shops. In this view a row of pixels
        // crosses the street and both sidewalks, then climbs each facade.
        const float height = avenue.height - avenue.horizon;
        const float curb = k_buildingOffset * avenue.roadHalfWidth;
        const SceneFrame wall = ground.within(Matrix3x2::Translation(side * margin, avenue.horizon));
        const SceneFrame facade = wall.within(Matrix3x2::Scale(height));
        const WindowProjection projection = {
            .buildingSide = side,
            .alongStreet = { side * (1 + curb / height), 1 },
            .downWall = { -static_cast<float>(side), 0 },
            .curvature = 0,
            .reflectance = .70f
        };
        drawReflectedStreet(avenue, facade, projection);
        const SceneFrame displays = wall.within({
            .a = 1 + height / curb,
            .b = side * height / curb,
            .c = -static_cast<float>(side),
            .d = 0,
            .e = side * avenue.horizon
        });
        forEachBuilding(avenue, k_tunnelDepth, k_busReflectionDepth, [&](Building building) {
            if (building.side != side)
            {
                return;
            }
            // The pavement follows the bend. The shops are indexed by depth alone.
            building.centerSlope = 0;
            building.vanishingX = 0;
            const float story = (height - building.roof) / building.heightInStories;
            const Shop shop = shopAt(avenue.theme, building.index);
            const Color paint = shopStreetPaint(avenue, building);
            const Color glass = streetReflectionTint(avenue.theme);
            drawStorefront(avenue, displays, building, height, story, shop, paint, paint, glass, false);
            drawAvenueCanopy(avenue, displays, building, height, story, shop, paint);
        });
        drawReflectedNeon(avenue, facade, projection);
    }

    Bitmap busEndImage(const SceneFrame& frame, const HighWireTheme theme, const int side)
    {
        Avenue avenue = reflectionAvenue(frame, theme);
        const float height = avenue.height - avenue.horizon;
        const float width = avenue.roadHalfWidth;
        // Leave the bend its full width so that the shops never cover the distant lanes.
        const float margin = std::abs(avenue.roadCenterX(0));
        const float extent = margin + 2 * k_busReflectionDepth * width;
        avenue.sceneryBounds = { -extent, avenue.horizon, extent, avenue.horizon + k_busReflectionDepth * height };
        const IntSize size = k_busGlassSize.toInt();
        const IntSize sourceSize = { 2560, size.y };
        const IntRect whole = IntRect::FromSize(sourceSize);
        const Matrix3x2 toPixels = Matrix3x2::FromExtent({}, sourceSize.toFloat(), avenue.sceneryBounds).inverse();
        Canvas canvas{ std::make_unique<Cpu::CpuBackend>(sourceSize) };
        Bitmap* street = nullptr;
        {
            const Cpu::HeldRasterClip heldClip{};
            canvas.beginPaint(nullptr, whole);
            const SceneFrame ground = SceneFrame::FromBounds(canvas, whole.toFloat()).within(toPixels);
            ground.fillRectangle(avenue.sceneryBounds, avenue.asphaltGradient());
            drawStreetDetails(avenue, ground);
            drawPaintLighting(avenue, ground);
            drawBusReflectionShops(avenue, ground, -1, margin);
            drawBusReflectionShops(avenue, ground, 1, margin);
            canvas.endPaint(nullptr, whole, street);
        }

        // The curb lane puts the nearer sidewalk well inside the glass. The other edge
        // looks across all six lanes before it reaches the opposite row of shops.
        constexpr int k_samples = 2 * static_cast<int>(k_busGlassSize.x);
        std::array<FloatPoint, k_samples> columns;
        for (int x = 0; x < k_samples; ++x)
        {
            const float u = side * (2 * (x + .5f) / k_samples - 1) * k_busGlassHalfSpan;
            const float bend = u > 0 ? 1.85f : 4.65f;
            const float lateral = k_busLane + u * (k_busGlassSlope + bend * u * u);
            // Past the sidewalk, the view turns up the wall and compresses the upper floors.
            const float wall = std::max(0.0f, std::abs(lateral) - k_buildingOffset);
            const float rise = wall / (1 + wall);
            const float reach = std::min(k_buildingOffset, std::abs(lateral)) + .56f * rise;
            // The center looks farther along the road. Even the edges must stay on the camera side of the bus.
            const float lead = std::max(0.0f, .09f - .18f * u * u + .24f * rise);
            columns[x] = {
                side * std::copysign(reach, lateral) * width,
                1 + lead
            };
        }

        Bitmap pane{ size };
        spreadOverCores(size.y, [&](const int y) {
            const float depth = (1 - (y + .5f) / size.y) * k_busReflectionDepth;
            std::array<Color, k_samples> samples;
            for (int x = 0; x < k_samples; ++x)
            {
                const auto [across, along] = columns[x];
                const float sourceDepth = depth * along;
                const float shift = std::abs(across) > k_buildingOffset * width
                    ? std::copysign(margin, across) : avenue.roadCenterX(sourceDepth);
                const FloatPoint sample = toPixels.transform({
                    shift + across * sourceDepth,
                    avenue.horizon + sourceDepth * height
                });
                samples[x] = streetSample(*street, sample.x, sample.y);
            }
            filterLane(samples.data(), k_samples, pane.pixel(0, y));
        });
        return pane;
    }

    Bitmap busSideImage(const Avenue& avenue, const Matrix3x2& toRoad, const int side)
    {
        // The curb lane shears the reflection. Apply the shear by row so the light pools,
        // lane markings and asphalt gradient all follow the same projection.
        const IntSize size = k_reflectionSize.toInt();
        const float shear = 2 * side * (k_busLane - k_busHalfWidth / k_roadHalfWidth) * k_layerAspect;
        const int extra = static_cast<int>(std::ceil(std::abs(shear) * size.y));
        const int origin = shear > 0 ? extra : 0;
        const Matrix3x2 projection = {
            .a = -1,
            .e = origin + (side < 0 ? 2 * k_reflectionSize.x : 0)
        };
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
        return pane;
    }

    // Both backends sample the same street. Each applies its own tint to the untinted pane.
    template<typename MakeImage>
    void drawBusPane(const SceneFrame& frame, Bitmap* pending, const MakeImage& makeImage)
    {
        const bool isCpu = frame.canvas.backend()->type() == BackendType::Cpu;
        if (pending && !isCpu && !pending->empty())
        {
            frame.canvas.drawBitmap(*pending, {});
            *pending = {};
            return;
        }
        Bitmap image = makeImage();
        frame.canvas.drawBitmap(image, {});
        if (pending && isCpu)
        {
            *pending = std::move(image);
        }
    }

    void drawBusEndLayer(const SceneFrame& frame, const HighWireTheme theme, const int side)
    {
        const Color tint = streetReflectionTint(theme);
        const FloatRect bounds = FloatRect::FromSize(k_busGlassSize);
        if (frame.toCanvas != Matrix3x2::Identity())
        {
            frame.fillRectangle(bounds, SolidColor{ tint });
            return;
        }
        WindowReflections::SourceImages* images = ReflectionScope::images(side);
        drawBusPane(frame, images ? &images->busEnd : nullptr, [&] {
            return busEndImage(frame, theme, side);
        });
        frame.fillRectangle(bounds, SolidColor{ tint.withOpacity(.28f) });
    }

    void drawRoadLayer(const SceneFrame& frame, const HighWireTheme theme,
        const int roadSide, const RoadGlass glass, const float reflectance)
    {
        const Avenue avenue = reflectionAvenue(frame, theme);
        const FloatRect road = reflectionBounds(avenue, roadSide);
        const Matrix3x2 toRoad = Matrix3x2::FromExtent({}, k_reflectionSize, road);
        const Color tint = streetReflectionTint(theme);
        if (glass == RoadGlass::CarSide)
        {
            constexpr Matrix3x2 k_acrossRoad{ .a = -1, .e = k_reflectionSize.x };
            drawReflectedRoad(avenue, frame.within(k_acrossRoad * toRoad.inverse()), road);
        }
        else if (frame.toCanvas == Matrix3x2::Identity())
        {
            WindowReflections::SourceImages* images = ReflectionScope::images(roadSide);
            drawBusPane(frame, images ? &images->busSide : nullptr, [&] {
                return busSideImage(avenue, toRoad, roadSide);
            });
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
                    drawBusEndLayer(frame, theme, side);
                }, k_filter },
                .side = SceneLayer{ [](const SceneFrame& frame) {
                    drawRoadLayer(frame, theme, side, RoadGlass::BusSide, .52f);
                }, k_filter }
            },
            .paintSpill = SceneLayer{ [](const SceneFrame& frame) {
                const Avenue avenue = reflectionAvenue(frame, theme);
                const Matrix3x2 toRoad = Matrix3x2::FromExtent({}, k_reflectionSize, reflectionBounds(avenue, side));
                drawPaintLighting(avenue, frame.within(toRoad.inverse()));
            }, k_filter }
        };
    }

    template<HighWireTheme theme>
    WindowReflections reflectionsFor()
    {
        const auto layers = [] {
            return WindowReflections::Set{ directionReflections<theme, -1>(), directionReflections<theme, 1>() };
        };
        return { layers(), layers() };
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

    SceneFrame busEndReflection(const SceneFrame& car, const VehicleView& view, const float laneOffset,
        const float cameraHeight)
    {
        const float sill = busWindowBase(view.isApproaching, view.bus.model);
        const float top = view.bus.model == BusModel::DoubleDecker ? k_upperWindowTop : view.bus.windowTop;
        const float glassHeight = std::midpoint(sill, top);
        const float halfWidth = busGlassHalfWidth(view.isApproaching);
        const float span = halfWidth * k_busGlassHalfSpan;

        // Anchor the lowest road sample at the sill. Higher rays on both decks land closer to the camera.
        const float sillDepth = view.depth * (cameraHeight - sill) / (cameraHeight - 2 * sill);
        const float sillRow = (1 - sillDepth / k_busReflectionDepth) * k_busGlassSize.y;
        constexpr float k_depthPerUnit{ .040f };
        const float scale = k_busReflectionDepth / (k_busGlassSize.y * sillDepth * k_depthPerUnit);
        const float originY = -sill - scale * sillRow;
        const float glassScale = halfWidth / (k_roadHalfWidth * k_busGlassSlope);
        const float lane = (view.isApproaching ? -k_busLane : k_busLane) * k_roadHalfWidth;
        const float shear = glassScale * lane / (cameraHeight - glassHeight);
        const Matrix3x2 surface = {
            .a = 2 * span / k_busGlassSize.x,
            .c = shear * scale,
            .d = scale,
            .e = -span - laneOffset * glassScale + shear * (originY + glassHeight),
            .f = originY
        };
        return { car.canvas, k_busGlassSize.x, k_busGlassSize.y, 1,
            car.canvas.transform() * car.toCanvas * surface };
    }

    float busSideOffset(const VehicleView& view, const float laneOffset, const float cameraHeight)
    {
        const float ratio = std::midpoint(view.bus.sideSill, view.bus.windowTop) / cameraHeight;
        const float depth = view.depth * k_reflectionSize.y / k_reflectionDepth;
        return 2 * laneOffset * depth * (1 - ratio) * (1 - .5f * view.taper);
    }

    struct GlassFade
    {
        float top;
        float sill;
        Color sillTint;
    };

    void prepareReflections(WindowReflections::Direction& layers, const BackendType backend, const bool isBus)
    {
        // Both kinds of roof reflect the street from the car windshield layer.
        layers.cars.end.prepare({ .bounds = FloatRect::FromSize(k_carLayerSize), .backend = backend });
        const SceneParams road = { .bounds = FloatRect::FromSize(k_reflectionSize), .backend = backend };
        if (isBus)
        {
            layers.buses.end.prepare({ .bounds = FloatRect::FromSize(k_busGlassSize), .backend = backend });
            layers.buses.side.prepare(road);
        }
        else
        {
            layers.cars.side.prepare(road);
        }
    }

    void WindowReflections::prepare(const BackendType backend, const std::stop_token stop)
    {
        const ReflectionScope sources{ backend == BackendType::Direct2D ? this : nullptr };
        for (Direction* direction : { &cpu.approaching, &cpu.receding })
        {
            if (stop.stop_requested())
            {
                return;
            }
            direction->paintSpill.prepare({ .bounds = FloatRect::FromSize(k_reflectionSize) });
            prepareReflections(*direction, BackendType::Cpu, false);
            if (!stop.stop_requested())
            {
                prepareReflections(*direction, BackendType::Cpu, true);
            }
        }
    }

    void cacheBusReflection(Canvas& canvas, WindowReflections& reflections)
    {
        WindowReflections::Direction& layers = reflections.device.approaching;
        const WindowReflections::SourceImages& images = reflections.approaching;
        constexpr BackendType k_device = BackendType::Direct2D;
        layers.paintSpill.prepare({ .bounds = FloatRect::FromSize(k_reflectionSize), .backend = k_device });
        prepareReflections(layers, k_device, true);

        // Build at most one bitmap per pass. An empty source would make the device draw the street again.
        const auto cache = [&](const SceneLayer& layer, const FloatSize size) {
            return layer.cacheOnDevice({ canvas, size.x, size.y, 1, Matrix3x2::Identity() });
        };
        if (cache(layers.paintSpill, k_reflectionSize)
            || (!images.windshield.empty() && cache(layers.cars.end, k_carLayerSize))
            || (!images.busEnd.empty() && cache(layers.buses.end, k_busGlassSize)))
        {
            return;
        }
        if (!images.busSide.empty())
        {
            cache(layers.buses.side, k_reflectionSize);
        }
    }

    void drawReflection(const SceneFrame& car, const SceneLayer& layer, const SceneFrame& reflection,
        const PixelPath& outline)
    {
        const ScopedCanvasClip clip{ car.canvas, outline, &car.toCanvas };
        const ScopedCanvasTransform devicePixels{ car.canvas };
        layer.draw(reflection, {}, SceneLayer::ZoomDetail::Prepared);
    }

    void drawWindows(const SceneFrame& car, PixelPath& windows, const SceneLayer& layer, const SceneFrame& reflection,
        const Color tint, const GlassFade fade = {})
    {
        // Distant windows stay in the solid fill with the wheels.
        if (tint.isFullyOpaque())
        {
            return;
        }
        drawReflection(car, layer, reflection, windows);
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

    FloatRect endPanel(const Vehicle& vehicle, const VehicleView& view)
    {
        const float width = vehicle.halfWidth() - .18f;
        return { -width, vehicle.isBus ? -view.bus.height : -3.5f, width, vehicle.isBus ? -1.05f : -.67f };
    }

    constexpr float k_panelCornerShare{ .27f };

    void addCurvedPanel(PixelPath& path, const FloatPoint nearCenter, const FloatPoint farCenter,
        const float nearHalfWidth, const float farHalfWidth, const float cornerShare = k_panelCornerShare)
    {
        const FloatPoint nearSide = { nearHalfWidth, 0 };
        const FloatPoint farSide = { farHalfWidth, 0 };
        const auto addSide = [&](const FloatPoint start, const FloatPoint startCorner, const FloatPoint endCorner,
            const FloatPoint end) {
            path.cubicTo(FloatPoint::between(start, startCorner, .71f),
                FloatPoint::between(startCorner, endCorner, .055f),
                FloatPoint::between(startCorner, endCorner, cornerShare));
            path.lineTo(FloatPoint::between(startCorner, endCorner, 1 - cornerShare));
            path.cubicTo(FloatPoint::between(endCorner, startCorner, .055f),
                FloatPoint::between(end, endCorner, .71f), end);
        };
        path.moveTo(nearCenter);
        addSide(nearCenter, nearCenter + nearSide, farCenter + farSide, farCenter);
        addSide(farCenter, farCenter - farSide, nearCenter - nearSide, nearCenter);
        path.close();
    }

    void drawEndPanel(const SceneFrame& car, const Vehicle& vehicle, const VehicleView& view, PixelPath& path,
        const Brush& finish)
    {
        const FloatRect panel = endPanel(vehicle, view);
        addCurvedPanel(path, { 0, panel.bottom }, { 0, panel.top }, panel.right - .22f, panel.right,
            vehicle.isBus ? .14f : k_panelCornerShare);
        car.fillPath(path, finish);
        path.clear();
    }

    void drawCarMirror(const SceneFrame& car, PixelPath& path, const auto& point, const float side,
        const float along, const Color shadow, const Color paint)
    {
        const auto edge = [&](const float across, const float height) {
            return point(side * across, along, height);
        };
        path.moveTo(edge(5.15f, 4));
        path.cubicTo(edge(5.8f, 4), edge(6.85f, 3.45f), edge(6.85f, 4.23f));
        path.quadTo(edge(6.85f, 4.9f), edge(5.15f, 4.24f));
        path.close();
        car.fillPath(path, SolidColor{ shadow });
        path.clear();
        path.moveTo(edge(5.45f, 4.23f));
        path.cubicTo(edge(5.8f, 4.68f), edge(6.85f, 4.85f), edge(6.85f, 4.23f));
        path.quadTo(edge(6.7f, 3.95f), edge(5.45f, 4.23f));
        path.close();
        car.fillPath(path, SolidColor{ paint });
        path.clear();
    }

    struct VehicleMoonlight
    {
        const MoonReflection& moon;
        const Avenue& avenue;
        const Vehicle& vehicle;
        float visibility;

        [[nodiscard]] float opacity(const float along) const
        {
            if (moon.light.isTransparent())
            {
                return 0;
            }
            const float depth = std::lerp(vehicle.depth, vehicle.farBumper, along);
            const float lateral = vehicle.lateral + vehicle.steeringOffset * along;
            const float offset = lateral * avenue.laneScale(depth) / avenue.roadHalfWidth;
            return visibility * moon.opacity(depth, offset);
        }

        [[nodiscard]] Color illuminate(const Color paint, const float along) const
        {
            return Color::between(paint, moon.light.withAlpha(paint.alpha), opacity(along));
        }

        void drawSpill(const SceneFrame& car, const PixelPath& panel, const float start, const float end,
            const float nearY, const float farY) const
        {
            // Sample along each panel so a long bus enters the moonlight one end at a time.
            constexpr float k_crown{ .56f };
            const Color nearLight = moon.light.withOpacity(.66f * opacity(start));
            const Color crown = moon.light.withOpacity(1.32f * opacity(std::lerp(start, end, k_crown)));
            const Color farLight = moon.light.withOpacity(.74f * opacity(end));
            if (nearLight.isTransparent() && crown.isTransparent() && farLight.isTransparent())
            {
                return;
            }
            car.fillPath(panel, LinearGradient{
                { 0, nearY }, { 0, farY },
                { { 0, nearLight }, { k_crown, crown }, { 1, farLight } }
            });
        }
    };

    void drawPickupBed(const SceneFrame& car, PixelPath& path, const auto& point, const auto& scaleAt,
        const float start, const float end, const Color shadow, const Color paint, const float trim,
        const VehicleMoonlight& moonlight)
    {
        const auto bed = [&](const float across, const float along) {
            return point(across, std::lerp(start, end, along), 3.65f);
        };
        const auto inset = [&](const float front, const float back, const float width, const Color color) {
            const float nearScale = scaleAt(std::lerp(start, end, front));
            const float farScale = scaleAt(std::lerp(start, end, back));
            addCurvedPanel(path, bed(0, front), bed(0, back), width * nearScale, width * farScale, .12f);
            const float along = std::lerp(start, end, std::midpoint(front, back));
            car.fillPath(path, SolidColor{ moonlight.illuminate(color, along) });
            path.clear();
        };
        inset(.07f, .93f, 4.92f, shadow);
        if (trim > 0)
        {
            inset(.11f, .74f, 4.32f, Color::between(shadow, paint, .23f * trim));
            const SolidColor rib = { moonlight.illuminate(paint, std::midpoint(start, end)).withOpacity(.32f * trim) };
            for (int i = -3; i <= 3; ++i)
            {
                const float across = static_cast<float>(i);
                car.drawLine(bed(across, .16f), bed(across, .69f), rib, .2f);
            }
            for (const float side : { -1.0f, 1.0f })
            {
                car.drawLine(bed(side * 4.32f, .74f), bed(side * 4.84f, .90f), rib, .16f);
            }
        }
    }

    void drawRoofRails(const SceneFrame& car, const auto& point, const float start, const float end,
        const float height, const Color shadow, const Color highlight)
    {
        for (const float side : { -1.0f, 1.0f })
        {
            const float across = side * 3.65f;
            car.drawLine(point(across, start, height), point(across, end, height), SolidColor{ shadow }, .5f);
            car.drawLine(point(across, start + .025f, height + .21f), point(across, end - .025f, height + .21f),
                SolidColor{ highlight }, .25f);
        }
    }

    void addCarSideWindows(PixelPath& path, const auto& point, const VehicleView& view,
        const float sill, const float farSill, const float roofStart, const float roofEnd)
    {
        const CarProfile& profile = view.profile;
        const auto base = [&](const float along) {
            return point(k_carSideSillOffset, along, 3.85f);
        };
        const auto top = [&](const float along) {
            return point(profile.roofHalfWidth + .1f, along, profile.roofHeight - .5f);
        };
        const auto corner = [&](const float divider, const float end, const float head) {
            path.lineTo(base(end));
            path.cubicTo(point(5.2f, end, 4.7f), top(head), top(std::midpoint(divider, head)));
        };
        const float middle = std::midpoint(roofStart, roofEnd);
        if (profile.model == CarModel::Coupe || profile.model == CarModel::Pickup)
        {
            path.moveTo(base(sill + .05f));
            corner(middle, farSill - .05f, roofEnd);
            path.cubicTo(top(roofStart), point(5.2f, sill + .05f, 4.7f), base(sill + .05f));
            path.close();
            return;
        }
        float nearPillar = middle;
        float farPillar = middle;
        if (profile.model == CarModel::Wagon)
        {
            nearPillar = view.isApproaching ? .53f : .23f;
            farPillar = view.isApproaching ? .77f : .47f;
            path.moveTo(base(nearPillar + .014f));
            path.lineTo(base(farPillar - .014f));
            path.lineTo(top(farPillar - .014f));
            path.lineTo(top(nearPillar + .014f));
            path.close();
        }
        const auto pane = [&](const float divider, const float end, const float head) {
            path.moveTo(base(divider));
            corner(divider, end, head);
            path.lineTo(top(divider));
            path.close();
        };
        pane(nearPillar - .014f, sill + .065f, roofStart + .018f);
        pane(farPillar + .014f, farSill - .065f, roofEnd - .018f);
    }

    void drawBusMirrors(const SceneFrame& car, PixelPath& path, const auto& point, const VehicleView& view,
        const Color shadow, const Color highlight)
    {
        const float front = view.isApproaching ? 0.0f : 1.0f;
        const float scale = 1 - front * view.taper;
        for (const float side : { -1.0f, 1.0f })
        {
            if (!view.isApproaching && side < 0)
            {
                continue;
            }
            const auto edge = [&](const float across, const float height) {
                return point(side * across, front, height + view.bus.windowTop - k_busWindowTop);
            };
            path.moveTo(edge(6.7f, 12.3f));
            path.quadTo(edge(8.7f, 12.3f), edge(8.7f, 11));
            path.lineTo(edge(8.4f, 11));
            path.quadTo(edge(8.4f, 11.9f), edge(6.7f, 11.9f));
            path.close();
            car.fillPath(path, SolidColor{ shadow });
            path.clear();
            const FloatRect mirror = FloatRect::FromCenter(edge(8.55f, 10.05f), FloatPoint{ .56f, 1.18f } * scale);
            car.fillRoundedRectangle(mirror, .42f * scale, SolidColor{ shadow });
            car.drawLine(edge(8.75f, 10.77f), edge(8.75f, 9.46f), SolidColor{ highlight }, .25f * scale);
        }
    }

    void drawBusTrim(const SceneFrame& car, const Vehicle& vehicle, const VehicleView& view,
        PixelPath& path, const auto& point, const Color shadow, const Color highlight)
    {
        addWheels(path, vehicle, view, point, .52f);
        if (view.isApproaching)
        {
            path.moveTo(-6.3f, -4.3f);
            path.quadTo({ 0, -2.35f }, { 6.3f, -4.3f });
            path.quadTo({ 0, -3.4f }, { -6.3f, -4.3f });
            path.close();
        }
        else
        {
            const SolidColor vent = { shadow.faded(.72f) };
            for (const float height : { 3.5f, 4.2f, 4.9f })
            {
                car.fillRoundedRectangle({ -3.8f, -height - .14f, 3.8f, -height + .14f }, .14f, vent);
            }
        }
        car.fillPath(path, SolidColor{ highlight });
        path.clear();
        drawBusMirrors(car, path, point, view, shadow, highlight);
    }

    void addBusSideWindows(PixelPath& path, const auto& point, const BusProfile& bus, const bool lightsOnly)
    {
        const auto corner = [&](const float along, const float height) {
            return point(k_busHalfWidth, along, height);
        };
        const float pitch = .96f / bus.bays;
        const auto pane = [&](const float start, const float end, const float bottom, const float top) {
            const float sill = lightsOnly ? top - 2 : bottom;
            path.moveTo(corner(start, sill + .65f));
            path.quadTo(corner(start, sill), corner(start + .024f, sill));
            path.lineTo(corner(end - .024f, sill));
            path.quadTo(corner(end, sill), corner(end, sill + .65f));
            path.lineTo(corner(end, top - .8f));
            path.quadTo(corner(end, top), corner(end - .03f, top));
            path.lineTo(corner(start + .03f, top));
            path.quadTo(corner(start, top), corner(start, top - .8f));
            path.close();
        };
        for (int bay = 0; bay < bus.bays; ++bay)
        {
            const float start = .03f + pitch * bay;
            const float end = start + pitch - .02f;
            pane(start, end, bus.sideSill, bus.windowTop);
            if (bus.model == BusModel::DoubleDecker)
            {
                pane(start, end, 13.2f, k_upperWindowTop);
            }
        }
    }

    void drawBusRoofDetails(const SceneFrame& car, PixelPath& path, const auto& point, const VehicleView& view,
        const Color paint, const Color shadow, const Color light, const Color highlight, const float detail,
        const VehicleMoonlight& moonlight)
    {
        const auto roof = [&](const float across, const float along) {
            return point(across, view.fromFront(along), view.bus.height);
        };
        const auto panel = [&](const float start, const float end, const float width, const Color color) {
            const FloatPoint front = roof(0, start);
            const FloatPoint back = roof(0, end);
            addCurvedPanel(path, front, back, std::abs(roof(width, start).x - front.x),
                std::abs(roof(width, end).x - back.x), .17f);
            const float along = view.fromFront(std::midpoint(start, end));
            car.fillPath(path, SolidColor{ moonlight.illuminate(color, along) });
            path.clear();
        };
        const auto hatch = [&](const float center, const float radius, const float width) {
            panel(center - radius, center + radius, width, Color::between(paint, shadow, detail));
            panel(center - radius + .017f, center + radius - .017f, width - .32f,
                Color::between(paint, light, detail));
        };
        switch (view.bus.model)
        {
            case BusModel::City:
                hatch(.475f, .105f, 3.2f);
                break;
            case BusModel::Shuttle:
                for (const float x : { -3.2f, -1.6f, 0.0f, 1.6f, 3.2f })
                {
                    car.drawLine(roof(x, .18f), roof(x, .82f), SolidColor{ shadow.withOpacity(.21f * detail) }, .24f);
                }
                break;
            case BusModel::Coach:
                hatch(.34f, .19f, 4.65f);
                panel(.62f, .89f, 4.3f, Color::between(paint, shadow, .8f * detail));
                panel(.63f, .875f, 4, Color::between(paint, light, .65f * detail));
                for (int vent = 0; vent < 5; ++vent)
                {
                    const float along = .67f + .04f * vent;
                    const Color slat = moonlight.illuminate(highlight, view.fromFront(along));
                    car.drawLine(roof(-3, along), roof(3, along), SolidColor{ slat }, .45f);
                }
                break;
            case BusModel::DoubleDecker:
                hatch(.25f, .084f, 2.85f);
                hatch(.75f, .084f, 2.85f);
                break;
        }
    }

    void addBusBody(PixelPath& path, const auto& point, const float halfWidth, const float shoulder,
        const float bottom)
    {
        path.moveTo(point(0, 0, bottom));
        path.cubicTo(point(5.8f, 0, bottom), point(6.7f, 0, bottom), point(halfWidth, .07f, .8f));
        path.lineTo(point(halfWidth, .91f, .8f));
        path.quadTo(point(halfWidth, 1, .8f), point(halfWidth, 1, 3.6f));
        path.lineTo(point(halfWidth, 1, shoulder - 3.2f));
        path.cubicTo(point(halfWidth, 1, shoulder), point(5.5f, 1, shoulder), point(0, 1, shoulder));
        path.cubicTo(point(-5.6f, 1, shoulder), point(-halfWidth, 1, shoulder),
            point(-halfWidth, .90f, shoulder));
        path.lineTo(point(-halfWidth, .10f, shoulder));
        path.cubicTo(point(-halfWidth, .02f, shoulder), point(-halfWidth, 0, shoulder - 1.1f),
            point(-halfWidth, 0, shoulder - 3.2f));
        path.lineTo(point(-halfWidth, 0, 2.8f));
        path.cubicTo(point(-halfWidth, 0, bottom), point(-5.9f, 0, bottom), point(0, 0, bottom));
        path.close();
    }

    void addCarBody(PixelPath& path, const auto& point, const float halfWidth, const float shoulder,
        const float bottom)
    {
        path.moveTo(point(0, 0, bottom));
        path.cubicTo(point(4.6f, 0, bottom), point(5.8f, 0, .45f), point(halfWidth, .10f, .72f));
        path.lineTo(point(halfWidth, .86f, .72f));
        path.cubicTo(point(halfWidth, .98f, 1), point(halfWidth, 1, 2.2f), point(5.5f, 1, 2.7f));
        path.cubicTo(point(4.9f, 1, shoulder), point(3.2f, 1, shoulder), point(0, 1, shoulder));
        path.cubicTo(point(-4.9f, 1, shoulder), point(-halfWidth, .98f, shoulder),
            point(-halfWidth, .84f, shoulder));
        path.lineTo(point(-halfWidth, .16f, shoulder));
        path.cubicTo(point(-halfWidth, .04f, shoulder), point(-halfWidth, 0, 2.9f),
            point(-halfWidth, 0, 1.95f));
        path.cubicTo(point(-halfWidth, 0, .45f), point(-4.7f, 0, bottom), point(0, 0, bottom));
        path.close();
    }

    void lightRearPanel(const SceneFrame& car, const Vehicle& vehicle, const VehicleView& view, const Vehicle& follower,
        const HighWireTheme theme, const AtmosphericHaze& haze, const float roadScale, PixelPath& path)
    {
        const HeadlightBeams beams = beamsFrom(follower, theme);
        const float fraction = (follower.farBumper - vehicle.depth) / beams.reach;
        const float intensity = beams.strength * (1 - smoothStep(0, 1, fraction))
            * cityLighting(theme).artificialLightScale;
        if (vehicle.depth < k_tunnelDepth || intensity <= 0)
        {
            return;
        }
        // Project the lamps into the leading vehicle's coordinates, including each driver's lane offset.
        const float center = (beamCenter(follower, vehicle.depth) - vehicle.lateral) / roadScale;
        const float offset = follower.lampOffset();
        const Color light = haze(haze.colors.materials().headlightBeamColor);
        forEachLamp(offset, [&](const float x) {
            drawEndPanel(car, vehicle, view, path, RadialGradient{
                .center = { center + x, k_lensY }, .radiusX = std::lerp(5.5f, 12.0f, fraction), .radiusY = 3.8f,
                .stops = { { 0, light.withOpacity(intensity) }, { .5f, light.withOpacity(.65f * intensity) },
                    { 1, light.withOpacity(0) } }
            });
        });
    }

    struct RiderPose
    {
        float footDown;
        float bank;
        float tuck;
        float shoulderWidth;
        float shoulderPosition;
        float shoulderHeight;
        float headPosition;
        float headHeight;
    };

    [[nodiscard]] RiderPose riderPose(const Vehicle& vehicle, const MotorcycleProfile& profile, const bool isApproaching)
    {
        const float footDown = 1 - smoothStep(0, .025f, vehicle.riderSpeed);
        const float tuck = profile.maxTuck * smoothStep(.012f, .083f, vehicle.riderSpeed);
        const float build = pseudoRandom(vehicle.index, 83);
        const float torso = 3.24f + .54f * build;
        // Positions along the bike are fractions of its length before projection.
        const float shoulderPosition = k_seatPosition - torso * std::sin(tuck) / (k_carRoadLength * k_bikeLengthShare);
        const float shoulderHeight = profile.seatHeight + torso * std::cos(tuck);
        return {
            .footDown = footDown,
            .bank = std::lerp(vehicle.lean, isApproaching ? .06f : -.06f, footDown),
            .tuck = tuck,
            .shoulderWidth = std::lerp(1.59f, 2.03f, build),
            .shoulderPosition = shoulderPosition,
            .shoulderHeight = shoulderHeight,
            .headPosition = shoulderPosition - .045f * tuck,
            .headHeight = shoulderHeight + 1.5f - .32f * tuck
        };
    }

    [[nodiscard]] FloatPoint footContact(const VehicleView& view, const float side)
    {
        const float along = view.isApproaching ? k_seatPosition : 1 - k_seatPosition;
        const float offset = side * 2.45f * (1 - view.taper * along);
        return view.farOffset * along + FloatPoint{ offset, 0 };
    }

    void drawRiderHelmet(const SceneFrame& head, const MotorcycleModel model, const bool approaching,
        const float detail, const AtmosphericHaze& haze, const Color shell, const Color dark, const Color sky)
    {
        const auto oval = [&](const FloatPoint center, const float width, const float height, const Color color) {
            head.fillEllipse(center, width, height, SolidColor{ haze(color) });
        };
        const Color trim = Color::between(shell, sky, .62f);
        const Color glass = Color::between(dark, sky, .38f);
        const bool isSport = model == MotorcycleModel::Sport;
        const bool isScooter = model == MotorcycleModel::Scooter;
        const float width = isScooter ? 1.31f : 1.46f;
        oval({}, width, isSport ? 1.67f : 1.51f, dark);
        oval({ 0, -.14f }, width - .09f, isSport ? 1.45f : 1.32f, shell);
        if (detail > 0 && (isSport || isScooter))
        {
            head.drawLine({ 0, -1.27f }, { 0, .91f }, SolidColor{ haze(trim) }, isSport ? .52f : .28f);
        }
        if (approaching)
        {
            const float visorHeight = isSport ? .38f : .55f;
            oval({ 0, visorHeight }, width - .14f, isScooter ? .85f : .64f, dark);
            oval({ -.16f, visorHeight - .15f }, width - .56f, .29f, glass);
            if (model == MotorcycleModel::Courier)
            {
                oval({ 0, .02f }, 1.55f, .34f, trim);
            }
        }
        else if (detail > 0 && !isScooter)
        {
            head.drawLine({ -.64f, .75f }, { .64f, .75f }, SolidColor{ haze(dark) }, .23f);
        }
        if (detail > 0)
        {
            oval({ -.52f, -.82f }, .49f, .24f, trim);
        }
    }

    float vehicleLight(const HighWireTheme theme, const float shade)
    {
        return cityLighting(theme).vehicle.exposure * (1 - .63f * shade);
    }

    struct SignalSpill
    {
        Color reflection;
        Color farGlow;
    };

    // Return the lamp frame so the lens follows the bike even when drawn after the bridge shadow.
    Matrix3x2 drawMotorcycle(const SceneFrame& road, const VehicleView& view, const MotorcycleProfile& profile,
        const Vehicle& vehicle, const Color paint, const Color reflectedLight, const SignalSpill signal,
        const Avenue& avenue, const AtmosphericHaze& haze, const VehicleMoonlight& moonlight, PixelPath& path,
        const std::span<CarLamps> lampsBehind)
    {
        const CityColors colors = haze.colors;
        const HighWireTheme theme = avenue.theme;
        constexpr std::array<CitySwatch, 6> k_helmets{
            0xFFFFEAD5, 0xFFEB7555, 0xFF648BBF, 0xFFEAC353, 0xFF393545, 0xFF8FCAA9
        };
        constexpr std::array<CitySwatch, 8> k_jackets{
            0xFFBF4E46, 0xFF354255, 0xFF487967, 0xFFCC9148, 0xFFE5DBC5, 0xFF413A4B, 0xFF5379A1, 0xFF955655
        };
        const bool isSport = profile.model == MotorcycleModel::Sport;
        const bool isScooter = profile.model == MotorcycleModel::Scooter;
        const bool isTouring = profile.model == MotorcycleModel::Touring;
        const bool isCourier = profile.model == MotorcycleModel::Courier;
        const int index = vehicle.index;
        const RiderPose pose = riderPose(vehicle, profile, view.isApproaching);
        const float shoulderWidth = pose.shoulderWidth;
        const Color jacket = isCourier ? colors(0xFFF2BA42) : colors(k_jackets[index % k_jackets.size()]);
        const float detail = smoothStep(.9f, 3.8f, view.pixelsPerUnit);
        const float light = vehicleLight(theme, avenueShadeAtDepth(view.depth));
        const Color sky = colors.materials().vehicleHighlight;
        const Color dark = ambientColor(theme, colors(0xFF171827));
        const Color finish = Color::between(dark, paint, light * vehiclePaintShare(theme));
        const Color enamel = lampLitPaint(avenue, std::midpoint(vehicle.depth, vehicle.farBumper),
            vehicle.lateral + .5f * vehicle.steeringOffset, finish);
        const Color coat = Color::between(dark, jacket, light);
        const Color shell = Color::between(dark, colors(k_helmets[index % k_helmets.size()]), light);
        const Color trim = Color::between(coat, sky, .76f);
        const Color rim = Color::between(enamel, sky, .5f);
        const Color steel = Color::between(dark, sky, .38f);
        const Color leather = Color::between(dark, sky, .13f);
        const Matrix3x2 bank = Matrix3x2::Rotation(pose.bank);
        const SceneFrame bike = road.within(bank);
        // Keep both tire contacts on the road as the bike banks around the wheelbase.
        const Matrix3x2 toBike = bank.inverseAxes();
        const FloatPoint farOffset = toBike.transformVector(view.farOffset);
        const auto topColor = [&](const Color color, const float position) {
            return moonlight.illuminate(color, view.fromFront(position));
        };
        const auto point = [&](const float across, const float position, const float height) {
            const float along = view.fromFront(position);
            const float x = view.isApproaching ? across : -across;
            return farOffset * along + FloatPoint{ x, -height } * (1 - view.taper * along);
        };
        const auto oval = [&](const FloatPoint center, const float width, const float height, const Color color) {
            bike.fillEllipse(center, width, height, SolidColor{ haze(color) });
        };
        const auto line = [&](const FloatPoint start, const FloatPoint end, const float width, const Color color) {
            bike.drawLine(start, end, SolidColor{ haze(color) }, width);
        };
        const auto fill = [&](const Color color) {
            bike.fillPath(path, SolidColor{ haze(color) });
            path.clear();
        };
        const auto box = [&](const FloatPoint center, const FloatPoint extent, const float radius, const Color color) {
            bike.fillRoundedRectangle(FloatRect::FromCenter(center, extent), radius, SolidColor{ haze(color) });
        };
        const float balance = std::lerp(1.6f, profile.seatHeight - pose.headHeight, pose.footDown);
        const FloatPoint riderShift = { balance * bank.b, 0 };
        const FloatPoint head = point(0, pose.headPosition, pose.headHeight) + riderShift;
        if (!lampsBehind.empty())
        {
            addCurvedPanel(path, {}, farOffset + FloatPoint{ 0, -3 }, .9f, 1.1f);
            clipLampsBehind(lampsBehind, bike.toCanvas, path);
            path.clear();
            addCurvedPanel(path, point(0, .52f, 2.8f), head - FloatPoint{ 0, 1.45f }, shoulderWidth, 1.5f);
            clipLampsBehind(lampsBehind, bike.toCanvas, path);
            path.clear();
        }
        const FloatPoint lamp = view.isApproaching ? point(0, k_bikeLampInset, profile.headlightHeight)
            : point(0, 1 - k_bikeLampInset, profile.taillightHeight);
        const FloatPoint lens = bank.transformVector(lamp);
        const float roadY = k_bikeLampInset * view.farOffset.y;
        road.drawGlow({ lens.x, 2 * roadY - lens.y }, 5.0f, reflectedLight, 2.4f, BlendMode::Additive);
        if (vehicle.turnSignal != 0)
        {
            const float side = vehicle.turnSignal * k_bikeSignalOffset;
            const FloatPoint indicator = bank.transformVector(lamp + FloatPoint{ side, 0 });
            road.drawGlow({ indicator.x, 2 * roadY - indicator.y }, 4.65f * k_bikeSignalScale, signal.reflection,
                2.4f, BlendMode::Additive);
            const float height = view.isApproaching ? profile.taillightHeight : profile.headlightHeight;
            const FloatPoint corner = point(view.isApproaching ? side : -side, view.isApproaching ? 1.0f : 0.0f, height);
            bike.drawGlow(corner, 3.8f * k_bikeSignalScale * (1 - view.taper), signal.farGlow, 1, BlendMode::Additive);
        }
        if (detail > 0)
        {
            const float rearWidth = isTouring ? 2.45f : isCourier || isScooter ? 1.92f : 1.42f;
            addCurvedPanel(path, { 0, .3f }, view.farOffset, view.isApproaching ? 1.3f : rearWidth,
                view.isApproaching ? rearWidth : 1.3f);
            road.fillPath(path, SolidColor{ dark.withOpacity(.35f * detail * (1 - haze.amount)) });
            path.clear();
        }
        const float angle = std::atan2(farOffset.x, -farOffset.y) * .55f;
        const float radius = isScooter ? 1.1f : 1.4f;
        for (const float axle : { .12f, .88f })
        {
            const FloatPoint hub = point(0, axle, radius);
            bike.fillEllipse(hub, profile.tireHalfWidth, radius * 1.6f, SolidColor{ haze(dark) }, angle);
            if (detail > 0)
            {
                bike.fillEllipse(hub, .34f, radius, SolidColor{ haze(steel).withOpacity(.65f * detail) }, angle);
            }
        }
        line(point(0, .12f, 1.5f), point(0, .88f, 1.5f), 1.34f, dark);
        addCurvedPanel(path, point(0, .88f, 3), point(0, .18f, 3.4f), 1.13f, isSport ? 1.78f : 1.45f);
        fill(topColor(enamel, .53f));
        const FloatPoint seat = point(0, k_seatPosition, profile.seatHeight);
        oval(seat, 1.15f, 1.65f, topColor(leather, k_seatPosition));
        if (!isScooter)
        {
            oval(point(0, .34f, 4.2f), isSport ? 1.6f : 1.32f, 1.5f, topColor(enamel, .34f));
        }
        const FloatPoint bars = point(0, .2f, profile.barHeight);
        const FloatPoint barEnd = { profile.gripOffset, 0 };
        line(bars - barEnd, bars + barEnd, .3f, dark);
        const auto drawFront = [&]() {
            if (isSport || isTouring)
            {
                const float width = isSport ? 1.83f : 2.19f;
                addCurvedPanel(path, point(0, .07f, 2.48f), point(0, .23f, profile.barHeight), 1, width, .32f);
                fill(enamel);
                const FloatPoint screen = point(0, .22f, isSport ? 5.38f : 7.12f);
                const FloatPoint base = point(0, .13f, profile.headlightHeight + .28f);
                addCurvedPanel(path, base, screen, width * .73f, isSport ? .87f : 1.65f, .35f);
                fill(leather);
                if (detail > 0)
                {
                    addCurvedPanel(path, FloatPoint::between(base, screen, .38f), screen + FloatPoint{ 0, .12f },
                        width * .56f, isSport ? .75f : 1.44f, .37f);
                    fill(steel);
                    line(screen + FloatPoint{ -.53f, .54f }, screen + FloatPoint{ .29f, .39f }, .14f, rim);
                }
            }
            else if (isScooter)
            {
                const FloatPoint top = point(0, .19f, 5.28f);
                const FloatPoint bottom = point(0, .17f, 1.1f);
                addCurvedPanel(path, bottom, top, 2.05f, 1.73f, .39f);
                fill(rim);
                addCurvedPanel(path, bottom, top, 1.88f, 1.55f, .39f);
                fill(enamel);
                line(top, bottom, .21f, rim);
                oval(bars, 1.45f, .72f, enamel);
            }
            else
            {
                oval(bars, 1.12f, .93f, dark);
                oval(bars - FloatPoint{ 0, .22f }, .86f, .52f, steel);
            }
        };
        const auto drawRear = [&]() {
            if (isTouring)
            {
                for (const float side : { -1.0f, 1.0f })
                {
                    const float x = side * 1.92f;
                    const FloatPoint bag = point(x, view.isApproaching ? .68f : .91f, 2.77f);
                    const FloatPoint top = point(x, view.isApproaching ? .91f : .68f, 3.78f);
                    box(bag, { .92f, 1.12f }, .31f, leather);
                    addCurvedPanel(path, bag, top, .93f, .85f, .19f);
                    fill(topColor(enamel, .795f));
                    if (detail > 0)
                    {
                        box(bag + FloatPoint{ 0, .34f }, { .59f, .14f }, .12f, rim);
                        line(top + FloatPoint{ -.5f, .33f }, top + FloatPoint{ .5f, .33f }, .14f, rim);
                    }
                }
            }
            else if (isCourier)
            {
                const FloatPoint cargo = point(0, view.isApproaching ? .71f : .94f, 5.02f);
                const FloatPoint lid = point(0, view.isApproaching ? .94f : .71f, 6.17f);
                box(cargo, { 2.08f, 1.31f }, .26f, leather);
                box(cargo, { 1.94f, 1.15f }, .19f, coat);
                const FloatPoint seam = cargo - FloatPoint{ 0, .82f };
                addCurvedPanel(path, seam, lid, 2.1f, 2.01f, .14f);
                fill(topColor(Color::between(coat, sky, .24f), .825f));
                const FloatPoint end = { 1.94f, 0 };
                line(seam - end, seam + end, .19f, leather);
                if (detail > 0)
                {
                    box(seam, { .44f, .29f }, .09f, dark);
                    line(cargo + FloatPoint{ -1.53f, .52f }, cargo + FloatPoint{ 1.53f, .52f }, .27f, trim);
                    line(lid + FloatPoint{ -1.38f, .32f }, lid + FloatPoint{ 1.38f, .32f }, .15f, trim);
                }
            }
            else if (isScooter)
            {
                oval(point(0, .76f, 2.66f), 1.97f, 2.05f, enamel);
                oval(point(0, .76f, 3.66f), 1.53f, 1.03f, topColor(leather, .76f));
                line(point(-1.27f, .89f, 2.53f), point(1.27f, .89f, 2.53f), .22f, rim);
            }
            else if (isSport)
            {
                addCurvedPanel(path, point(0, .92f, 3.37f), seat, .97f, 1.66f, .31f);
                fill(topColor(enamel, .71f));
                oval(point(0, .71f, 3.96f), 1.07f, 1.23f, topColor(leather, .71f));
            }
        };
        // Draw the far end first so the rider covers the luggage or the windscreen.
        if (view.isApproaching)
        {
            drawRear();
        }
        else
        {
            drawFront();
        }
        const float peg = isScooter ? .39f : isSport ? .63f : .55f;
        const float elbowHeight = std::lerp(profile.barHeight, pose.shoulderHeight, .44f) - .88f * pose.tuck;
        const Color sleeve = isSport ? finish : isCourier ? leather : coat;
        for (const float side : { -1.0f, 1.0f })
        {
            const float down = side > 0 ? pose.footDown : 0;
            const float kneeOffset = std::lerp(isScooter ? 1.02f : 1.32f, 1.88f, down);
            const FloatPoint knee = point(side * kneeOffset, .42f + .09f * down,
                profile.seatHeight - .38f - .86f * down);
            FloatPoint boot = point(side * 1.45f, peg, 1.48f);
            if (down > 0)
            {
                // Keep the sole level in road coordinates as the bike tips toward the left foot.
                const float left = view.isApproaching ? 1.0f : -1.0f;
                const FloatPoint contact = footContact(view, left);
                boot = FloatPoint::between(boot, toBike.transformVector(contact - FloatPoint{ 0, .65f }), down);
                const FloatPoint sole = bank.transformVector(boot) + FloatPoint{ left * .13f * down, .41f };
                const FloatRect bounds = FloatRect::FromCenter(sole, FloatPoint{ .55f, .24f } * down);
                road.fillEllipse(contact, .84f, .22f, SolidColor{ dark.withOpacity(.52f * down * (1 - haze.amount)) });
                road.fillRoundedRectangle(bounds, .16f * down, SolidColor{ haze(dark) });
            }
            line(seat, knee, .94f, dark);
            line(knee, boot, .76f, leather);
            oval(boot, .49f, .65f, dark);
            const FloatPoint grip = point(side * profile.gripOffset, .2f, profile.barHeight);
            const FloatPoint elbow = point(side * (shoulderWidth + .21f + .35f * pose.tuck), .42f, elbowHeight)
                + riderShift * .4f;
            const FloatPoint shoulder = point(side * shoulderWidth * .65f, pose.shoulderPosition, pose.shoulderHeight - .42f)
                + riderShift * .8f;
            line(shoulder, elbow, 1.1f, sleeve);
            oval(elbow, .55f, .55f, sleeve);
            line(elbow, grip, .86f, sleeve);
            if (detail > 0 && (isSport || isCourier))
            {
                const FloatPoint cuff = FloatPoint::between(elbow, grip, .59f);
                line(cuff - FloatPoint{ .29f, 0 }, cuff + FloatPoint{ .29f, 0 }, .27f, trim);
            }
            oval(grip, .47f, .47f, dark);
            if (detail > 0)
            {
                const FloatPoint mirror = point(side * (isSport ? 2.26f : 2.57f), .15f,
                    profile.barHeight + (isScooter ? 1.36f : .65f));
                line(grip, mirror, .16f, dark);
                oval(mirror, .42f, isScooter ? .42f : .29f, steel);
            }
        }
        const FloatPoint shoulders = point(0, pose.shoulderPosition, pose.shoulderHeight) + riderShift * .8f;
        line(shoulders, head, 1.6f, dark);
        addCurvedPanel(path, seat, shoulders, shoulderWidth * .68f, shoulderWidth, .36f);
        fill(coat);
        if (detail > 0)
        {
            const FloatPoint stripe = FloatPoint::between(seat, shoulders, .62f);
            const bool hasBackpack = (isScooter || profile.model == MotorcycleModel::Roadster) && index % 4 >= 2;
            if (hasBackpack)
            {
                for (const float side : { -1.0f, 1.0f })
                {
                    line(shoulders + FloatPoint{ side * .92f, .35f },
                        stripe + FloatPoint{ side * 1.27f, .79f }, .32f, leather);
                }
                if (!view.isApproaching)
                {
                    const FloatPoint pack = FloatPoint::between(seat, shoulders, .5f);
                    box(pack, { 1.26f, 1.52f }, .63f, leather);
                    box(pack + FloatPoint{ 0, .54f }, { .98f, .66f }, .29f, steel);
                    line(pack - FloatPoint{ .49f, .48f }, pack + FloatPoint{ .49f, -.48f }, .19f, trim);
                }
            }
            else if (isSport || isTouring)
            {
                for (const float side : { -1.0f, 1.0f })
                {
                    const FloatPoint edge = { side * shoulderWidth * .65f, isSport ? -.85f : -.25f };
                    line(stripe, stripe + edge, .42f, trim);
                }
            }
            else if (isCourier || index % 2 == 0)
            {
                const FloatPoint edge = { shoulderWidth * .69f, 0 };
                line(stripe - edge, stripe + edge, .43f, trim);
            }
            if (view.isApproaching)
            {
                line(seat, shoulders, .16f, leather);
            }
        }
        const float headTilt = -std::lerp(.55f, 1.0f, pose.footDown) * pose.bank;
        const SceneFrame headFrame = bike.within(Matrix3x2::Translation(head) * Matrix3x2::Rotation(headTilt));
        drawRiderHelmet(headFrame, profile.model, view.isApproaching, detail, haze, shell, dark, sky);
        if (view.isApproaching)
        {
            drawFront();
        }
        else
        {
            drawRear();
        }
        if (detail > 0)
        {
            const float axle = view.isApproaching ? .12f : .88f;
            const FloatPoint fender = point(0, axle, radius + .87f);
            oval(fender, profile.tireHalfWidth + .12f, .81f, enamel);
            if (view.isApproaching && !isScooter)
            {
                for (const float side : { -1.0f, 1.0f })
                {
                    line(point(side * .65f, axle, 1.32f), point(side * .84f, axle, 3.34f), .18f, steel);
                }
            }
            else if (!view.isApproaching)
            {
                box(fender, { .71f, .31f }, .1f, steel);
            }
        }
        if (isSport || isTouring || isCourier)
        {
            const FloatPoint extent = view.isApproaching ? profile.headlight : profile.taillight;
            box(lamp, { extent.x * 1.16f + .23f, extent.y * .58f + .18f }, .37f, dark);
        }
        else
        {
            oval(lamp, 1.12f, 1.06f, isScooter ? rim : enamel);
            oval(lamp, .95f, .93f, dark);
        }
        return bike.toCanvas * Matrix3x2::Translation(lamp - FloatPoint{ 0, k_lensY });
    }

    void drawVehicle(const SceneFrame& car, const Vehicle& vehicle, const VehicleView& view,
        const WindowReflections::Direction& reflections, const SceneFrame& roadLayer, const SceneFrame& endGlass,
        const SceneFrame& sideGlass, const Color paint, const Avenue& avenue, const AtmosphericHaze& haze,
        const VehicleMoonlight& moonlight, PixelPath& path, const std::span<CarLamps> lampsBehind)
    {
        const CityColors colors = haze.colors;
        const bool isBus = vehicle.isBus;
        const HighWireTheme theme = avenue.theme;
        const WindowReflections::Glass& layers = isBus ? reflections.buses : reflections.cars;
        const float depth = vehicle.depth;
        const float halfWidth = vehicle.halfWidth();
        const float pixelWidth = 2 * halfWidth * view.pixelsPerUnit;
        const float detail = smoothStep(10, 46, pixelWidth);
        const float trim = smoothStep(26, 54, pixelWidth);
        const float shade = avenueShadeAtDepth(depth);
        const float paintShare = vehiclePaintShare(theme);
        const float paintLight = vehicleLight(theme, shade) * paintShare;
        const Color bodyShadow = ambientColor(theme, colors.materials().cityShadow);
        const Color body = Color::between(bodyShadow, paint, paintLight);
        const Color glassShade = ambientColor(theme,
            Color::between(colors(0xFF23263A), colors.materials().cityShadow, shade));
        const Color glass = Color::between(body, glassShade, .88f);
        const Color sky = colors.materials().vehicleHighlight;
        const Color roof = Color::between(body, sky, .16f * paintShare);
        const Color sidePaint = Color::between(body, glass, .41f * detail);
        const auto fill = [&](const Color color) {
            car.fillPath(path, SolidColor{ haze(color) });
            path.clear();
        };
        const auto fillPanel = [&](const FloatRect& bounds, const Color color) {
            car.fillRectangle(bounds, SolidColor{ color });
        };
        const auto scaleAt = [&](const float along) {
            return 1 - along * view.taper;
        };
        const auto point = [&](const float across, const float along, const float height) {
            return view.farOffset * along + FloatPoint{ view.visibleSide * across, -height } * scaleAt(along);
        };
        struct DeckEdge
        {
            float halfWidth;
            float along;
            float height;
        };

        const FloatRect panel = endPanel(vehicle, view);
        const float shoulder = -panel.top;
        const float bottom = std::lerp(-panel.bottom, .13f, detail);
        const CarProfile& profile = view.profile;
        const bool hasHatch = profile.model == CarModel::Hatchback || profile.model == CarModel::Wagon;
        const float sill = view.isApproaching ? profile.frontSill : 1 - profile.rearSill;
        const float farSill = view.isApproaching ? profile.rearSill : 1 - profile.frontSill;
        const float roofStart = view.isApproaching ? profile.roofFront : 1 - profile.roofRear;
        const float roofEnd = view.isApproaching ? profile.roofRear : 1 - profile.roofFront;
        const float roofHeight = profile.roofHeight;
        const float roofHalfWidth = profile.roofHalfWidth;
        const float mirrorPosition = view.isApproaching ? sill + .07f : farSill - .07f;
        const Color distantGlass = haze(glass);
        const Color highlight = haze(Color::between(body, sky, .36f)).withOpacity(trim);
        if (trim > 0)
        {
            const float shadowHalfWidth = halfWidth + .28f;
            addCurvedPanel(path, point(0, 0, -.42f), point(0, 1, 0), shadowHalfWidth,
                shadowHalfWidth * scaleAt(1), isBus ? .10f : k_panelCornerShare);
            const Color shadow = colors(0xFF090916).withOpacity(.34f * trim * (1 - haze.amount));
            car.fillPath(path, SolidColor{ shadow });
            path.clear();
        }
        if (isBus)
        {
            addBusBody(path, point, halfWidth, shoulder, bottom);
        }
        else
        {
            if (trim > 0)
            {
                drawCarMirror(car, path, point, -1, mirrorPosition, distantGlass.withOpacity(trim), highlight);
            }
            addCarBody(path, point, halfWidth, shoulder, bottom);
        }
        const auto addCabin = [&](PixelPath& outline) {
            outline.moveTo(point(0, sill, 3.2f));
            outline.cubicTo(point(4.7f, sill, 3.2f), point(5.5f, sill, 3.5f), point(5.5f, sill + .10f, 3.5f));
            outline.lineTo(point(5.5f, farSill - .12f, 3.5f));
            outline.cubicTo(point(5.5f, farSill, 3.5f), point(roofHalfWidth + .55f, roofEnd, roofHeight),
                point(2.6f, roofEnd, roofHeight));
            outline.lineTo(point(0, roofEnd, roofHeight));
            outline.cubicTo(point(.45f - roofHalfWidth, roofEnd, roofHeight), point(-roofHalfWidth, roofEnd, roofHeight),
                point(-roofHalfWidth - .15f, roofEnd - .12f, roofHeight));
            outline.cubicTo(point(-roofHalfWidth - .35f, roofStart, roofHeight), point(-5.45f, sill, 5),
                point(-5.45f, sill, 4));
            outline.quadTo(point(-5.45f, sill, 3.2f), point(0, sill, 3.2f));
            outline.close();
        };
        if (!lampsBehind.empty())
        {
            clipLampsBehind(lampsBehind, car.toCanvas, path);
            if (!isBus)
            {
                // Separate holes keep the overlap between the cabin and the body opaque.
                PixelPath cabin;
                addCabin(cabin);
                clipLampsBehind(lampsBehind, car.toCanvas, cabin);
            }
        }
        const float reflectionPresence = smoothStep(k_reflectionStartWidth, 28, pixelWidth);
        const float gloss = reflectionPresence * (isBus ? .24f : .36f) * (1 - haze.amount) * paintShare;
        const float axis = (view.lane % 3 + .5f) * k_laneWidth;
        const float row = depth * k_carGlassSize.y / k_reflectionDepth;
        const bool underLamp = overlapsLampPool(depth, vehicle.farBumper);
        const Color deckPaint = haze(roof).withOpacity(1 - gloss);
        Brush deckFinish = SolidColor{ deckPaint };
        if (trim > 0)
        {
            const Color rim = haze(Color::between(roof, sidePaint, trim)).withOpacity(1 - gloss);
            const Color crown = haze(Color::between(roof, sky, .21f * trim)).withOpacity(1 - gloss);
            deckFinish = LinearGradient{
                .stops = {
                    { 0, rim }, { .12f, crown }, { .34f, deckPaint }, { .74f, deckPaint }, { .89f, crown }, { 1, rim }
                }
            };
        }
        const auto drawDeck = [&](const DeckEdge nearEdge, const DeckEdge farEdge, const float tilt,
            const Color accent = Color{ 0 }) {
            const FloatPoint nearCenter = point(0, nearEdge.along, nearEdge.height);
            const FloatPoint farCenter = point(0, farEdge.along, farEdge.height);
            const float nearHalfWidth = nearEdge.halfWidth * scaleAt(nearEdge.along);
            const float farHalfWidth = farEdge.halfWidth * scaleAt(farEdge.along);
            addCurvedPanel(path, nearCenter, farCenter, nearHalfWidth, farHalfWidth, isBus ? .09f : k_panelCornerShare);
            if (gloss > 0)
            {
                const float along = std::midpoint(nearEdge.along, farEdge.along);
                const float depthRow = row * scaleAt(along) / k_paintReduction;
                const ReflectionPatch patch = {
                    .center = {
                        axis / k_paintReduction,
                        k_carGlassSize.y + tilt * depthRow
                    },
                    .halfWidth = .42f * k_laneWidth / k_paintReduction,
                    .height = depthRow * (isBus ? .36f : .24f)
                };
                const SceneFrame reflection = streetReflection(car, farCenter, nearCenter, nearEdge.halfWidth, patch);
                drawReflection(car, reflections.cars.end, reflection, path);
            }
            if (LinearGradient* gradient = std::get_if<LinearGradient>(&deckFinish))
            {
                // Shade across the projected panel, perpendicular to its center line.
                const FloatPoint center = (nearCenter + farCenter) * .5f;
                const FloatPoint centerLine = farCenter - nearCenter;
                const float slope = -centerLine.x / centerLine.y;
                const float width = std::midpoint(nearHalfWidth, farHalfWidth);
                const FloatPoint radius = FloatPoint{ 1, slope } * (width / (1 + slope * slope));
                gradient->startPoint = center - radius;
                gradient->endPoint = center + radius;
            }
            car.fillPath(path, deckFinish);
            if (underLamp)
            {
                // The sky shifts with the panel's tilt. The pool stays over the same patch of asphalt.
                const float nearY = nearEdge.along * view.farOffset.y;
                const float farY = farEdge.along * view.farOffset.y;
                const float slope = (nearCenter.y - farCenter.y) / (nearY - farY);
                const Matrix3x2 lift{ .d = slope, .f = nearCenter.y - slope * nearY };
                const Matrix3x2 toPixels = car.canvas.transform() * car.toCanvas;
                SceneFrame spill = roadLayer;
                spill.toCanvas = toPixels * lift * toPixels.inverse() * roadLayer.toCanvas;
                drawReflection(car, reflections.paintSpill, spill, path);
            }
            if (!accent.isTransparent())
            {
                car.fillPath(path, SolidColor{ accent });
            }
            moonlight.drawSpill(car, path, nearEdge.along, farEdge.along, nearCenter.y, farCenter.y);
            path.clear();
        };

        Brush sideFinish = SolidColor{ haze(sidePaint) };
        Color endPaint = body;
        if (gloss > 0)
        {
            const Bitmap& road = pavementLight(theme);
            const float lane = vehicle.lateral / avenue.roadHalfWidth;
            const auto roadLight = [&](const float across, const float panelDepth) {
                const float distance = panelDepth / k_reflectionDepth;
                const float offset = lane + view.visibleSide * across / k_roadHalfWidth;
                const float x = avenue.lanePoint(panelDepth, offset * avenue.roadHalfWidth).x
                    / (avenue.roadHalfWidth * k_reflectionDepth);
                return streetSample(road, (.5f + .5f * x) * road.width(), distance * road.height());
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
            if (!view.isApproaching || !hasHatch)
            {
                drawDeck({ 5.45f, farSill - .12f, shoulder }, { 5.4f, .99f, shoulder }, .69f);
            }
            if (view.isApproaching && profile.model == CarModel::Pickup)
            {
                drawPickupBed(car, path, point, scaleAt, farSill, 1, distantGlass, haze(roof), trim, moonlight);
            }
            addCabin(path);
        }
        car.fillPath(path, sideFinish);
        path.clear();
        if (detail > 0)
        {
            drawEndPanel(car, vehicle, view, path, SolidColor{ haze(endPaint).withOpacity(detail) });
        }
        const BusProfile& bus = view.bus;
        const bool hasRouteSign = bus.model == BusModel::City || bus.model == BusModel::DoubleDecker;
        const float signHeight = bus.windowTop + 1.18f;
        const float busSill = busWindowBase(view.isApproaching, bus.model);
        // The reflection layer includes haze on the street. The air between the vehicle and the
        // camera covers both the tint and the reflection, even when the pane shows full detail.
        const auto windowTint = [&](const float presence) {
            Color tint = glass.withOpacity(1 - presence);
            tint.paintOverGeneral(haze.air.withOpacity(haze.amount));
            return tint;
        };
        const Color tint = windowTint(reflectionPresence);
        const auto addEndWindow = [&](const FloatPoint base, const FloatPoint top, const float baseHalfWidth,
            const float topHalfWidth) {
            if (trim > 0)
            {
                constexpr float k_sealWidth{ .17f };
                const FloatPoint lip = { 0, k_sealWidth };
                addCurvedPanel(path, base + lip, top - lip, baseHalfWidth + k_sealWidth, topHalfWidth + k_sealWidth);
                car.fillPath(path, SolidColor{ distantGlass.withOpacity(trim) });
                path.clear();
            }
            addCurvedPanel(path, base, top, baseHalfWidth, topHalfWidth);
        };
        if (isBus)
        {
            const Color accent = bus.model == BusModel::Shuttle ? haze(sky).withOpacity(.57f * detail * paintShare)
                : Color{ 0 };
            drawDeck({ 6.95f, 0, shoulder - .45f }, { 6.85f, .99f, shoulder }, .90f, accent);
            const float sweep = bus.model == BusModel::Coach ? 9.3f : 5.95f;
            path.moveTo(point(halfWidth, .02f, 4.25f));
            path.quadTo(point(halfWidth, .5f, 3.9f), point(halfWidth, .98f, 4.25f));
            path.quadTo(point(halfWidth, .5f, sweep), point(halfWidth, .02f, 4.25f));
            path.close();
            fill(bus.model == BusModel::Coach ? Color::between(roof, sky, .46f) : roof);
            const float glassHalfWidth = busGlassHalfWidth(view.isApproaching);
            addEndWindow({ 0, -busSill }, { 0, -bus.windowTop }, glassHalfWidth, glassHalfWidth - .16f);
            if (bus.model == BusModel::DoubleDecker)
            {
                drawWindows(car, path, layers.end, endGlass, tint);
                addEndWindow({ 0, -13.2f }, { 0, -k_upperWindowTop }, 6.48f, 6.25f);
            }
            drawWindows(car, path, layers.end, endGlass, tint);
            addBusSideWindows(path, point, bus, false);
        }
        else
        {
            const float headerHeight = roofHeight - .3f;
            Color accent = 0x00000000;
            if (profile.model == CarModel::Hatchback)
            {
                const Color cap = paint.luminance() > .38f ? glass
                    : Color::between(bodyShadow, colors(0xFFFFF1D9), paintLight);
                accent = haze(cap).withOpacity(.59f * detail);
            }
            if (profile.model == CarModel::Coupe)
            {
                // The sloped pane beyond the roof comes into view as the car passes below.
                const FloatPoint base = point(0, farSill - .015f, 3.65f);
                const FloatPoint top = point(0, roofEnd - .025f, headerHeight);
                if (base.y < top.y)
                {
                    addCurvedPanel(path, top, base, roofHalfWidth * scaleAt(roofEnd), 4.8f * scaleAt(farSill));
                    const Color gleam = haze(Color::between(glass, sky, .24f));
                    car.fillPath(path, LinearGradient::Simple(top, base, distantGlass, gleam));
                    path.clear();
                }
            }
            drawDeck({ roofHalfWidth, roofStart - .055f, headerHeight },
                { roofHalfWidth - .19f, roofEnd - .01f, roofHeight }, .82f, accent);
            if (profile.model == CarModel::Wagon && detail > 0)
            {
                drawRoofRails(car, point, roofStart + .05f, roofEnd - .075f, roofHeight,
                    distantGlass.withOpacity(detail), moonlight.illuminate(highlight, std::midpoint(roofStart, roofEnd)));
            }
            drawDeck({ 5.6f, .015f, view.isApproaching ? 2.78f : 3.15f }, { 5.42f, sill + .06f, 4.3f }, 1.02f);
            if (!view.isApproaching && profile.model == CarModel::Pickup)
            {
                drawPickupBed(car, path, point, scaleAt, 0, sill, distantGlass, haze(roof), trim, moonlight);
            }
            if (view.isApproaching && profile.model == CarModel::Coupe && trim > 0)
            {
                for (const float side : { -1.0f, 1.0f })
                {
                    path.moveTo(point(side * 2.2f, .04f, 3));
                    path.quadTo(point(side * 2.6f, .16f, 3.5f), point(side * 3.7f, sill, 3.65f));
                    path.quadTo(point(side * 2.2f, .16f, 3.5f), point(side * 2.2f, .04f, 3));
                    path.close();
                }
                car.fillPath(path, SolidColor{ highlight });
                path.clear();
            }
            const float header = roofStart + .02f;
            const FloatPoint glassBase = point(0, sill, 3.65f);
            const FloatPoint glassTop = point(0, header, headerHeight);
            const float glassHalfWidth = 4.98f * scaleAt(sill);
            const float glassTopHalfWidth = (roofHalfWidth - .45f) * scaleAt(header);
            addEndWindow(glassBase, glassTop, glassHalfWidth, glassTopHalfWidth);
            const ReflectionPatch patch = {
                .center = {
                    axis,
                    k_carGlassCenter * row
                },
                .halfWidth = k_paneRadius,
                .height = row * (view.isApproaching ? .22f : .19f)
            };
            const SceneFrame windshield = streetReflection(car, glassTop, glassBase, glassHalfWidth, patch);
            drawWindows(car, path, layers.end, windshield, tint,
                { glassTop.y, glassBase.y, windowTint(.80f * reflectionPresence) });
            addCarSideWindows(path, point, view, sill, farSill, roofStart, roofEnd);
        }
        drawWindows(car, path, layers.side, sideGlass, tint);
        if (isBus && hasRouteSign)
        {
            addCurvedPanel(path, { 0, .8f - signHeight }, { 0, -signHeight - .74f }, 5.1f, 4.95f);
        }
        if (profile.model == CarModel::Coupe)
        {
            addCurvedPanel(path, { 0, -1.25f }, { 0, -2.42f }, 5.12f, 5.56f);
        }
        else if (profile.model == CarModel::Hatchback)
        {
            addCurvedPanel(path, { 0, -1.03f }, { 0, -2.34f }, 1.74f, view.isApproaching ? 2.65f : 1.58f);
        }
        else if (profile.model == CarModel::Pickup && view.isApproaching)
        {
            addCurvedPanel(path, { 0, -.99f }, { 0, -2.83f }, 2.54f, 2.86f, .15f);
        }
        else
        {
            const float recessHalfWidth = isBus ? 2.65f : view.isApproaching ? 2.7f : 1.85f;
            addCurvedPanel(path, { 0, -1.18f }, { 0, -2.5f }, recessHalfWidth - .35f, recessHalfWidth);
        }
        addWheels(path, vehicle, view, point);
        fill(glass);
        if (vehicle.hasVisibleBrakeLights && pixelWidth > 7)
        {
            const bool hasHighBrakeLight = hasHatch || profile.model == CarModel::Pickup;
            const FloatPoint center = isBus ? point(0, 0, busSill - .8f) :
                hasHighBrakeLight ? point(0, roofStart, roofHeight - .8f) : point(0, sill + .016f, 4.1f);
            const float presence = smoothStep(7, 16, pixelWidth);
            const LampLight light = lampLight(haze.glowing(colors.materials().brakeLightColor), .64f, presence);
            constexpr FloatPoint k_lens{ 1.65f, .34f };
            constexpr FloatPoint k_reach{ 2.4f / .55f, 2.4f };
            car.fillRoundedRectangle(FloatRect::FromCenter(center, k_lens), .22f, SolidColor{ light.lens });
            drawLampHalo(car, center, k_reach, k_lens.x / k_reach.x, light.halo);
        }
        if (detail == 0)
        {
            return;
        }
        const FloatRect plate = { -1.13f, -2.23f, 1.13f, -1.52f };
        if (isBus)
        {
            const Color cabin = cityLighting(theme).vehicle.busCabin;
            const Color cabinLight = haze.glowing(Color::between(glass, cabin, .34f)).withOpacity(detail);
            fillPanel(plate, cabinLight);
            if (view.isApproaching && hasRouteSign)
            {
                fillPanel({ -.16f, -bus.windowTop, .16f, -busSill }, cabinLight);
            }
            addBusSideWindows(path, point, bus, true);
            car.fillPath(path, SolidColor{ cabinLight });
            path.clear();
            if (hasRouteSign)
            {
                car.fillRoundedRectangle({ -3.2f, -signHeight - .3f, 3.2f, .3f - signHeight }, .25f,
                    SolidColor{ haze.glowing(colors(0xFFFFC67E)).withOpacity(detail) });
            }
            drawBusRoofDetails(car, path, point, view, haze(roof), distantGlass,
                haze(Color::between(glass, cabin, .34f)), highlight, detail, moonlight);
            if (trim > 0)
            {
                drawBusTrim(car, vehicle, view, path, point, distantGlass.withOpacity(trim), highlight);
            }
        }
        else
        {
            if (trim > 0)
            {
                path.moveTo(point(halfWidth, .075f, 2.85f));
                path.quadTo(point(halfWidth, .5f, 3.95f), point(halfWidth, .925f, 2.85f));
                path.quadTo(point(halfWidth, .5f, 3.3f), point(halfWidth, .075f, 2.85f));
                path.close();
                car.fillPath(path, SolidColor{ highlight });
                path.clear();
                drawCarMirror(car, path, point, 1, mirrorPosition, distantGlass.withOpacity(trim), highlight);
                if (profile.model == CarModel::Pickup)
                {
                    car.fillRoundedRectangle({ -4.85f, -1, 4.85f, -.44f }, .28f, SolidColor{ highlight });
                    if (view.isApproaching)
                    {
                        car.drawLine({ -2.5f, -1.88f }, { 2.5f, -1.88f }, SolidColor{ highlight }, .23f);
                    }
                }
            }
            fillPanel(plate, haze(Color::between(glass, sky, .23f)).withOpacity(detail));
        }
    }

    constexpr std::array k_laneSpeeds{ .031f, .032f, .049f, .054f, .030f, .029f };

    float inverseDepthSlope(const float distance)
    {
        return 7.8f + 84 * distance * distance;
    }

    // Newton's method starts at a nearby point on the road.
    float roadDistanceAtDepth(const float depth, float distance)
    {
        const float inverseDepth = 1 / depth;
        for (int step = 0; step < 3; ++step)
        {
            distance += (inverseDepth - 1 / roadDepthAtDistance(distance)) / inverseDepthSlope(distance);
        }
        return distance;
    }

    float bumperSpacing(const float leaderDistance, const float direction, const bool bus, const float gap,
        const float bodyScale, const float lengthShare = 1)
    {
        const float distance = std::clamp(leaderDistance, 0.0f, 1.0f);
        const float depth = roadDepthAtDistance(distance);
        const float body = (carLength(bus, depth) * lengthShare + gap) * bodyScale;
        float behind = depth * (1 - body);
        if (direction > 0)
        {
            // Here the follower's far bumper faces the leader. Its body is drawn at its near bumper's scale.
            behind = depth / (1 - body);
            behind = depth / (1 - (carLength(bus, behind) * lengthShare + gap) * bodyScale);
        }
        return std::abs(roadDistanceAtDepth(behind, distance) - distance);
    }

    float laneCenter(const Avenue& avenue, const int lane)
    {
        return (lane - 2.5f) * avenue.roadHalfWidth / 3;
    }

    constexpr float k_bumperGap{ 5.3f };
    constexpr int k_trafficSteps{ 60 };
    constexpr int k_blinkTicks = 7 * k_trafficSteps / 10;
    constexpr int k_brakeLightHoldTicks = k_blinkTicks / 2;
    constexpr float k_blinkSeconds = static_cast<float>(k_blinkTicks) / k_trafficSteps;
    constexpr int k_advanceSignalTicks = 2 * k_blinkTicks;
    constexpr int k_yieldTicks = 3 * k_blinkTicks;
    constexpr float k_minLaneChangeSpeed{ .025f };
    constexpr float k_yieldSpeedShare{ .84f };
    constexpr float k_yieldDecelerationShare{ .35f };
    constexpr float k_crossingClearance{ .03f };
    constexpr int k_shortFlashTicks = k_trafficSteps / 6;
    constexpr int k_flashPairTicks = 4 * k_shortFlashTicks;
    constexpr int k_trafficCycle = k_signalCycleSeconds * k_trafficSteps;
    constexpr int k_trafficAmberTick = static_cast<int>(k_amberStart * k_trafficCycle);

    // The paint and driver traits repeat. Admission depends only on the space at the entrance.
    constexpr int k_driverSeedCount = k_busInterval * 4096;
    constexpr float k_roadLaneWidth{ k_roadHalfWidth / 3 };
    constexpr float k_maxCarOffset{ 4.5f };
    constexpr float k_maxRiderOffset{ 5.5f };
    constexpr float k_centerApproach{ 2.4f };
    constexpr float k_centerPass{ -3.8f };
    constexpr int k_curbGap{ 3 };
    constexpr int k_riderGapCount = k_curbGap + 1;
    constexpr float k_curbPosition = k_roadHalfWidth - k_motorcycleHalfWidth - 1;

    int laneFromCenter(const int side, const int lane)
    {
        return side == 0 ? 2 - lane : 3 + lane;
    }

    int dividerForLane(const int lane)
    {
        return lane == 2 ? 2 : 1;
    }

    float passingPosition(const int gap, const float offset, const float roadScale)
    {
        const float preference = offset / k_maxRiderOffset;
        if (gap == 0)
        {
            return k_centerApproach - .65f * (1 - preference);
        }
        if (gap == k_curbGap)
        {
            return k_curbPosition;
        }
        // Hold one line past the whole queue, allowing for the widest vehicle on that side.
        const float halfWidth = gap == 2 && offset > 0 ? k_busHalfWidth : k_carHalfWidth;
        const float room = .5f * k_roadLaneWidth - k_maxCarOffset / roadScale - halfWidth - k_motorcycleHalfWidth;
        return gap * k_roadLaneWidth + preference * .78f * room;
    }

    float headlightFlash(const int index, const float elapsedTicks)
    {
        // The pause lasts as long as the first flash. Some drivers hold the second one twice as long.
        float progress = elapsedTicks / k_shortFlashTicks;
        if (progress >= 2)
        {
            progress -= 2;
            if (pseudoRandom(index, 53) < .5f)
            {
                progress *= .5f;
            }
        }
        return smoothStep(0, .15f, progress) * (1 - smoothStep(.65f, 1, progress));
    }

    int TrafficFlow::Driver::turnSignal() const
    {
        return signalTicks % k_blinkTicks >= k_blinkTicks / 2 ? signalDirection : 0;
    }

    void steerVehicle(Vehicle& vehicle, const Avenue& avenue, const float position, const float startPosition,
        const float steeringDistance, const float shift, const float lengthShare, const float speed = 0)
    {
        const float progress = std::clamp((position - startPosition) / steeringDistance, 0.0f, 1.0f);
        // The quintic and its first two derivatives join the straight lanes smoothly.
        const float blend = progress * progress * progress * (10 + progress * (6 * progress - 15));
        const float turn = progress * (1 - progress);
        const float across = shift * 30 * turn * turn;

        // Resolve the tangent on the road before foreshortening the car along the avenue.
        const float depth = vehicle.depth;
        const float foreshortening = carLength(false, depth) / k_carRoadLength;
        const float roadScale = avenue.roadHalfWidth / k_roadHalfWidth;
        const float body = k_carRoadLength * lengthShare * roadScale;
        const float forward = steeringDistance * inverseDepthSlope(std::abs(position)) * depth
            * (avenue.height - avenue.horizon) / (avenue.laneScale(depth) * foreshortening);
        // The point on the path moves from the rear bumper to the nose over the turn.
        const float tangent = std::hypot(forward + body, across);
        const float cosine = (forward + body) / tangent;
        const float sine = (position < 0 ? -across : across) / tangent;
        const float pivot = position < 0 ? 1 - progress : progress;
        vehicle.widthAxis = { cosine, sine * foreshortening };
        vehicle.steeringOffset = body * sine;
        vehicle.lateral += shift * blend - pivot * vehicle.steeringOffset;
        vehicle.farBumper = std::lerp(depth, vehicle.farBumper, cosine);
        if (vehicle.isMotorcycle)
        {
            // Bank into the first curve and back the other way as the bike straightens.
            const float rate = speed / steeringDistance;
            const float acceleration = shift / roadScale * 60 * turn * (1 - 2 * progress) * rate * rate;
            vehicle.lean = .26f * std::atan(acceleration / 45);
        }
    }

    Traffic TrafficFlow::trafficAt(const Avenue& avenue, const SceneTime signal, const CrosswalkTraffic& crosswalk)
    {
        const double time = static_cast<double>(signal.cycleTime) * k_trafficCycle;
        const int tick = static_cast<int>(time) + 1;
        const float fraction = static_cast<float>(time - (tick - 1));
        int steps = tick - m_tick;
        if (signal.cyclesPassed != m_cycle)
        {
            steps = m_cycle < signal.cyclesPassed && m_cycle + 1 == signal.cyclesPassed ? steps + k_trafficCycle : -1;
        }
        // On a seek or resize, replay from the last amber with a full, moving road.
        if (m_tick < 0 || steps < 0 || steps > k_trafficCycle || m_bodyScale != avenue.depthFractionPerRoadUnit())
        {
            fill(avenue, signal);
            steps = (tick - k_trafficAmberTick + k_trafficCycle) % k_trafficCycle + 1;
        }
        const float roadScale = avenue.roadHalfWidth / k_roadHalfWidth;
        for (int step = steps - 1; step >= 0; --step)
        {
            const int phase = (tick - step + k_trafficCycle) % k_trafficCycle;
            changeLanes(0, phase, crosswalk.greenStart);
            changeLanes(3, phase, crosswalk.greenStart);
            for (int i = 0; i < std::ssize(m_lanes); ++i)
            {
                advanceCars(m_lanes[i], phase, crosswalk.greenStart, crosswalk.leadStarts[i]);
                admit(m_lanes[i], i, false, roadScale);
            }
            for (int side = 0; side < std::ssize(m_riders); ++side)
            {
                const int crossingTick = phase > k_trafficCycle / 2 ? phase - k_trafficCycle : phase;
                filterTraffic(side, static_cast<float>(crossingTick) / k_trafficSteps, crosswalk.crossings, roadScale);
                admit(m_riders[side], static_cast<int>(m_lanes.size()) + side, false, roadScale);
            }
        }
        m_tick = tick;
        m_cycle = signal.cyclesPassed;

        Traffic traffic;
        for (int i = 0; i < std::ssize(m_lanes); ++i)
        {
            const Lane& lane = m_lanes[i];
            std::vector<Vehicle>& vehicles = traffic.lanes[i];
            vehicles.reserve(lane.drivers.size());
            const float laneX = laneCenter(avenue, i);
            const LaneChange& change = m_changes[i / 3];
            for (const Driver& car : lane.drivers)
            {
                const float position = std::lerp(car.previous, car.position, fraction);
                const float distance = lane.direction * position;
                if (distance >= 0 && distance < lane.farDistance)
                {
                    const float depth = roadDepthAtDistance(distance);
                    // Reserve the same following distance for all cars, but light each at its own bumper.
                    const float lengthShare = car.isBus ? busProfile(car.index).lengthShare
                        : carProfile(car.index).lengthShare;
                    const float length = carLength(car.isBus, depth) * lengthShare * m_bodyScale;
                    const float farBumper = depth * (1 - length * avenue.laneScale(depth));
                    const float flash = car.flashTicks > 0
                        ? headlightFlash(car.index, k_flashPairTicks - car.flashTicks + fraction) : 0;
                    const bool brakeLights = lane.direction > 0 && (car.isBraking || car.brakeLightTicks > 0);
                    vehicles.push_back({ car.index, car.isBus, depth, farBumper, laneX + car.lateralOffset,
                        brakeLights, 0, car.turnSignal(), flash });
                    if (car.index == change.driver && change.steeringDistance > 0)
                    {
                        const float shift = laneCenter(avenue, change.to) - laneX;
                        steerVehicle(vehicles.back(), avenue, position, change.startPosition, change.steeringDistance,
                            shift, lengthShare);
                    }
                }
            }
            // Draw both queues from far to near so a roof can hide the next bumper.
            if (lane.direction < 0)
            {
                std::ranges::reverse(vehicles);
            }
        }
        for (int side = 0; side < std::ssize(m_riders); ++side)
        {
            const Lane& riders = m_riders[side];
            for (const Driver& rider : riders.drivers)
            {
                const float position = std::lerp(rider.previous, rider.position, fraction);
                const float distance = riders.direction * position;
                if (rider.path.isArriving || distance < 0 || distance >= riders.farDistance)
                {
                    continue;
                }
                const float depth = roadDepthAtDistance(distance);
                const float length = carLength(false, depth) * k_bikeLengthShare * m_bodyScale;
                const float farBumper = depth * (1 - length * avenue.laneScale(depth));
                const RiderPath& path = rider.path;
                Vehicle bike = {
                    .index = rider.index, .isBus = false, .depth = depth, .farBumper = farBumper,
                    .lateral = riders.direction * path.start * roadScale,
                    .hasVisibleBrakeLights = riders.direction > 0 && (rider.isBraking || rider.brakeLightTicks > 0),
                    .steeringOffset = 0, .turnSignal = rider.turnSignal(), .headlightFlash = 0,
                    .isMotorcycle = true, .riderSpeed = rider.speed
                };
                if (path.steeringDistance > 0 && path.leadTicks == 0)
                {
                    const float shift = riders.direction * (path.target - path.start) * roadScale;
                    steerVehicle(bike, avenue, position, path.startPosition, path.steeringDistance,
                        shift, k_bikeLengthShare, rider.speed);
                }
                // Keep the travel direction even when a rider briefly crosses the center line.
                const float offset = riders.direction * (bike.lateral + .5f * bike.steeringOffset) / roadScale;
                const int lane = laneFromCenter(side, std::clamp(static_cast<int>(offset / k_roadLaneWidth), 0, 2));
                std::vector<Vehicle>& vehicles = traffic.lanes[lane];
                const auto next = std::ranges::lower_bound(vehicles, depth, std::less{}, &Vehicle::depth);
                vehicles.insert(next, bike);
            }
        }
        return traffic;
    }

    void TrafficFlow::fill(const Avenue& avenue, const SceneTime signal)
    {
        m_changes = {};
        m_bodyScale = avenue.depthFractionPerRoadUnit();
        // Headlights and taillights both fade to zero at the back of the arch.
        const float tunnelBack = roadDistanceAtDepth(avenue.tunnelBackDepth(), .7f);
        // Leave room above the walkers' heads in the lower camera's view.
        const float nearEdge = roadDistanceAtDepth(k_signalCrossingDepth * (1 + k_crosswalkDepthSpan),
            k_signalCrossingDistance);
        const int seed = static_cast<int>(signal.cyclesPassed % k_driverSeedCount);
        const auto firstLane = static_cast<std::uint32_t>(signal.cyclesPassed) * static_cast<std::uint32_t>(m_lanes.size());
        const float farStop = -roadDistanceAtDepth(k_signalCrossingDepth * (1 - k_vehicleStopGap * m_bodyScale),
            k_signalCrossingDistance);
        const float nearStop = nearEdge - bumperSpacing(nearEdge, 1, false, k_vehicleStopGap, m_bodyScale);
        const float nearBusStop = nearEdge - bumperSpacing(nearEdge, 1, true, k_vehicleStopGap, m_bodyScale);
        const auto populate = [&](Lane& lane, const int i, const int home) {
            lane.drivers.clear();
            lane.arrivals.seed(9871u + 2654435761u * (firstLane + i));
            lane.nextIndex = i * k_driverSeedCount + (seed + k_driverSeedCount + i) % k_driverSeedCount;
            lane.waitingIndex = -1;
            lane.direction = home < 3 ? -1.0f : 1.0f;
            lane.farDistance = tunnelBack;
            lane.stopLine = home < 3 ? farStop : nearStop;
            if (i >= std::ssize(m_lanes))
            {
                // Place the front wheel past the paint. Positions are measured at the near wheel.
                const float edge = home < 3 ? k_signalCrossingDepth : k_signalCrossingDepth * (1 + k_crosswalkDepthSpan);
                const float depth = edge / (1 - lane.direction * k_riderStopGap * m_bodyScale);
                const float front = roadDistanceAtDepth(depth, k_signalCrossingDistance);
                lane.stopLine = home < 3 ? -front : front - bumperSpacing(front, 1, false, 0, m_bodyScale, k_bikeLengthShare);
                lane.crosswalkExit = home < 3 ? -nearEdge + bumperSpacing(nearEdge, 1, false, 3, m_bodyScale, k_bikeLengthShare)
                    : k_signalCrossingDistance + bumperSpacing(k_signalCrossingDistance, -1, false, 3, m_bodyScale);
            }
            lane.busStopLine = home < 3 ? farStop : nearBusStop;
            std::size_t count{};
            do
            {
                count = lane.drivers.size();
                admit(lane, i, true, avenue.roadHalfWidth / k_roadHalfWidth);
            }
            while (count != lane.drivers.size());
        };
        for (int i = 0; i < std::ssize(m_lanes); ++i)
        {
            populate(m_lanes[i], i, i);
        }
        for (int side = 0; side < std::ssize(m_riders); ++side)
        {
            populate(m_riders[side], static_cast<int>(m_lanes.size()) + side, laneFromCenter(side, 0));
        }
    }

    void TrafficFlow::admit(Lane& lane, const int laneIndex, const bool isFilling, const float roadScale)
    {
        const float entry = lane.entryPosition();
        const int index = lane.nextIndex;
        const bool isRider = laneIndex >= std::ssize(m_lanes);
        if (!isRider && !isFilling)
        {
            const Lane& riders = m_riders[laneIndex / 3];
            if (!riders.drivers.empty())
            {
                const Driver& rear = riders.drivers.back();
                if (rear.position - entry < .065f && laneIndex == laneFromCenter(laneIndex / 3, rear.path.lane))
                {
                    return;
                }
            }
        }
        const bool isBus = (laneIndex == 0 || laneIndex == 5) && index % k_busInterval == 0;
        float position = lane.exitPosition();
        float room = std::numeric_limits<float>::infinity();
        float rearSpeed = 0;
        if (!lane.drivers.empty())
        {
            const Driver& rear = lane.drivers.back();
            const bool isNearerBus = lane.direction < 0 ? rear.isBus : isBus;
            position = rear.position - bumperSpacing(lane.direction * rear.position, lane.direction,
                isNearerBus, k_bumperGap, m_bodyScale);
            rearSpeed = rear.speed;
            room = position - entry;
            if (isFilling)
            {
                // On a seek, place the cars as if those entry intervals had already elapsed.
                room = lane.entryDelay * rearSpeed;
                position -= room;
            }
            if (position < entry)
            {
                return;
            }
            if (!isFilling && lane.entryDelay > 0)
            {
                lane.entryDelay -= 1.0f / k_trafficSteps;
                return;
            }
        }
        const auto draw = [&]() {
            return static_cast<float>(lane.arrivals()) / static_cast<float>(std::minstd_rand::max());
        };
        const float cruise = isRider ? std::lerp(.071f, .096f, draw())
            : k_laneSpeeds[laneIndex] * (4.0f / 3) * std::lerp(.85f, 1.75f, draw());
        const float reaction = std::lerp(.25f, .45f, pseudoRandom(index, 29));
        const float ramp = (isBus ? 1.5f : .75f) + 1.15f * pseudoRandom(index, 13);
        const float start = isFilling ? position : entry;
        const float acceleration = cruise / ramp;
        // A faster arrival needs enough road to brake behind the last car.
        const float speed = std::min(cruise, std::sqrt(rearSpeed * rearSpeed + 2 * acceleration * room));
        const float preference = 2 * pseudoRandom(index, 6) - 1;
        float offset = k_maxCarOffset * preference;
        if (isRider)
        {
            offset = std::copysign(std::lerp(1.5f, k_maxRiderOffset, std::abs(preference)), preference);
            // Stagger riders on arrival so the leader's turns never change the offset.
            if (!lane.drivers.empty() && std::abs(lane.drivers.back().lateralOffset - offset) < k_motorcycleHalfWidth)
            {
                offset = -offset;
            }
        }
        // Drivers keep their lateral offset when changing lanes. Allow for the mirrors on the curb side.
        const float outerEdge = k_roadHalfWidth - .5f * k_roadLaneWidth + lane.direction * offset / roadScale
            + (isBus ? k_busHalfWidth + 2 : k_carHalfWidth + 1);
        lane.drivers.push_back({
            .index = index,
            .isBus = isBus,
            .blocksCurb = !isRider && outerEdge > k_curbPosition - k_motorcycleHalfWidth,
            .lateralOffset = offset,
            .reaction = reaction,
            .cruise = cruise,
            .acceleration = acceleration,
            .position = start,
            .previous = start - speed / k_trafficSteps,
            .speed = speed,
            .startDelay = reaction,
            .rollAcceleration = acceleration,
            .isBraking = speed == 0,
            .canChangeLanes = !isRider && !isBus && pseudoRandom(index, 41) < .80f,
            .canFlash = !isRider && !isBus && pseudoRandom(index, 43) < .10f
        });
        if (isRider)
        {
            RiderPath& path = lane.drivers.back().path;
            path.lane = std::min(2, static_cast<int>(3 * pseudoRandom(index, 23)));
            path.gap = dividerForLane(path.lane);
        }
        // Short intervals group arrivals together. Occasional longer pauses leave gaps for passing.
        const float interval = draw();
        lane.entryDelay = isRider ? std::lerp(2.2f, 5.3f, interval)
            : std::lerp(.10f, 2.4f, interval * interval * interval);
        // Keep driver seeds small enough for pseudoRandom to distinguish neighbors.
        lane.nextIndex = laneIndex * k_driverSeedCount + (index + 1) % k_driverSeedCount;
    }

    void TrafficFlow::stopAtAmber(Lane& lane) const
    {
        // If everyone on the road is already committed, stop the next arrival.
        lane.waitingIndex = lane.nextIndex;
        for (const Driver& car : lane.drivers)
        {
            const float brakingDistance = .5f * car.speed * car.speed / car.acceleration;
            if (car.position + brakingDistance <= (car.isBus ? lane.busStopLine : lane.stopLine))
            {
                lane.waitingIndex = car.index;
                break;
            }
        }
    }

    void TrafficFlow::advanceCars(Lane& lane, const int tick, const float greenStart, const float leadStart) const
    {
        if (greenStart == 0)
        {
            lane.waitingIndex = -1;
        }
        else if (tick == k_trafficAmberTick)
        {
            stopAtAmber(lane);
        }
        if (lane.waitingIndex >= 0 && tick < k_trafficAmberTick)
        {
            const float reaction = std::max(0.0f, std::lerp(-.30f, 2.2f, pseudoRandom(lane.waitingIndex, 29)));
            const float release = leadStart > 0 ? leadStart * k_signalCycleSeconds : greenStart * k_signalCycleSeconds + reaction;
            if (tick * (1.0f / k_trafficSteps) >= release)
            {
                lane.waitingIndex = -1;
            }
        }
        advance(lane, {}, tick, greenStart, leadStart > 0);
    }

    bool TrafficFlow::canCrossCenter(const int side, const Driver& rider, const float seconds,
        const float roadScale) const
    {
        for (const Driver& other : m_riders[1 - side].drivers)
        {
            if (other.path.gap == 0)
            {
                return false;
            }
        }
        const float direction = m_riders[side].direction;
        // Check the approach to the double line before looking at oncoming traffic.
        for (const Driver& car : m_lanes[laneFromCenter(side, 0)].drivers)
        {
            const float edge = k_roadLaneWidth / 2 + direction * car.lateralOffset / roadScale - k_carHalfWidth;
            if (std::abs(car.position - rider.position) < .15f && edge < k_centerApproach + k_motorcycleHalfWidth + 3)
            {
                return false;
            }
        }
        const Lane& opposite = m_lanes[laneFromCenter(1 - side, 0)];
        const float oncomingEntry = -opposite.entryPosition();
        if (oncomingEntry - rider.position < .16f && (opposite.drivers.empty() || opposite.entryDelay <= seconds))
        {
            return false;
        }
        for (const Driver& car : opposite.drivers)
        {
            const float separation = -car.position - rider.position;
            const float closing = std::max(car.speed, car.cruise) + rider.cruise;
            const float carX = k_roadLaneWidth / 2 - direction * car.lateralOffset / roadScale;
            if (separation > -.045f && separation < closing * seconds + .045f
                && (carX + k_centerPass < k_carHalfWidth + k_motorcycleHalfWidth + 1.8f
                    || m_changes[1 - side].driver == car.index))
            {
                return false;
            }
        }
        return true;
    }

    bool walkersInPath(const std::vector<PedestrianCrossing>& crossings, const float x, const float arrival,
        const float departure)
    {
        constexpr float k_clearance{ 11 };
        for (const PedestrianCrossing& walker : crossings)
        {
            if (walker.entry > departure || walker.entry + walker.firstHalf + walker.secondHalf < arrival)
            {
                continue;
            }
            const auto timeAt = [&](const float offset) {
                const float along = walker.side * offset / k_roadHalfWidth;
                const float time = walker.firstHalf - along * (along > 0 ? walker.firstHalf : walker.secondHalf);
                const float brisk = std::max(0.0f, time - walker.usualSeconds);
                return walker.entry + time - brisk + brisk / walker.briskPace;
            };
            if (timeAt(x + walker.side * k_clearance) <= departure && timeAt(x - walker.side * k_clearance) >= arrival)
            {
                return true;
            }
        }
        return false;
    }

    void TrafficFlow::filterTraffic(const int side, const float seconds,
        const std::vector<PedestrianCrossing>& crossings, const float roadScale)
    {
        constexpr float k_passSeconds{ 1.25f };
        constexpr float k_passClearance = k_blinkSeconds + k_passSeconds + .5f;
        constexpr float k_minReturnSeconds{ 1.6f };
        constexpr float k_returnClearance = 2 * k_blinkSeconds + k_minReturnSeconds + k_passClearance;
        constexpr float k_centerSeconds{ .85f };
        const float untilAmber = (k_amberStart - 1) * k_signalCycleSeconds - seconds;
        const bool approachingAmber = untilAmber >= 0 && untilAmber <= k_returnClearance;
        Lane& riders = m_riders[side];
        const float direction = riders.direction;
        const LaneChange& change = m_changes[side];
        // Riders queue separately along the double line, both lane dividers and the curb.
        std::array<const Driver*, k_riderGapCount> leaders{};
        std::array<int, k_riderGapCount> waitingIndices;
        waitingIndices.fill(-1);
        for (Driver& rider : riders.drivers)
        {
            RiderPath& path = rider.path;
            const int previousGap = path.gap;
            const auto lanePosition = [&]() {
                return (path.lane + .5f) * k_roadLaneWidth + rider.lateralOffset;
            };
            const auto steerTo = [&](const float target, const float duration, const int leadTicks) {
                path.target = target;
                path.leadTicks = leadTicks;
                path.startPosition = rider.position;
                path.steeringDistance = duration * rider.cruise;
                rider.signalDirection = direction * (target - path.start) > 0 ? 1 : -1;
                rider.signalTicks = 2 * k_blinkTicks;
            };
            const auto beginPass = [&](const int gap) {
                path.gap = gap;
                path.isPassing = true;
                path.hasCrossedLine = false;
                steerTo(passingPosition(gap, rider.lateralOffset, roadScale), k_passSeconds, k_blinkTicks);
            };

            // A rider returning to a lane joins the queue for that lane's divider.
            std::array<bool, k_riderGapCount> blockedGaps{};
            for (const Driver& other : riders.drivers)
            {
                if (other.path.gap == path.gap || std::abs(other.position - rider.position) > .25f)
                {
                    continue;
                }
                const bool isAhead = other.position > rider.position;
                const Driver& front = isAhead ? other : rider;
                const Driver& rear = isAhead ? rider : other;
                const float closing = std::max(0.0f, rear.cruise - front.speed);
                if (followingLimit(front, rear, direction) - rear.position < k_passClearance * closing)
                {
                    blockedGaps[other.path.gap] = true;
                }
            }

            // A car falling behind can clear the rider while the indicator is still blinking.
            const int leadTicks = path.isPassing ? k_advanceSignalTicks : path.leadTicks;
            const float lead = static_cast<float>(leadTicks) / k_trafficSteps;
            std::array<float, 3> room;
            room.fill(std::numeric_limits<float>::infinity());
            for (int lane = 0; lane < std::ssize(room); ++lane)
            {
                const int index = laneFromCenter(side, lane);
                const Lane& traffic = m_lanes[index];
                for (const Driver& car : traffic.drivers)
                {
                    const float ahead = car.position - rider.position;
                    if (std::abs(ahead) > k_returnClearance * rider.cruise)
                    {
                        continue;
                    }
                    const bool isNearerCar = ahead * direction < 0;
                    const float distance = direction * std::max(car.position, rider.position);
                    const float body = bumperSpacing(distance, direction, isNearerCar && car.isBus,
                        2, m_bodyScale, isNearerCar ? 1 : k_bikeLengthShare);
                    // A car headed for the red light can join the queue before the rider finishes merging.
                    const bool willStop = (approachingAmber || traffic.waitingIndex >= 0) && car.position <= traffic.stopLine;
                    const float pace = car.isBraking ? std::max(0.0f, car.speed - car.acceleration * .5f * k_passSeconds)
                        : car.speed;
                    const float followingSpeed = std::max(car.speed, car.cruise);
                    const float closing = ahead > 0 ? rider.cruise - (willStop ? 0 : pace) : followingSpeed - rider.speed;
                    const float gain = ahead < 0 ? std::max(0.0f, -closing) * lead : 0;
                    const float margin = std::abs(ahead) - body + gain;
                    const float time = (margin - .003f) / std::max(.0015f, closing);
                    room[lane] = std::min(room[lane], time);
                    const bool mergingOut = car.index == change.driver && change.to == laneFromCenter(side, 2);
                    if ((lane == 2 || mergingOut) && car.blocksCurb && time < k_returnClearance)
                    {
                        blockedGaps[k_curbGap] = true;
                    }
                    if (car.index == change.driver)
                    {
                        const int target = lane + (side == 0 ? -1 : 1) * (change.to - change.from);
                        room[target] = std::min(room[target], time);
                    }
                }
                if (blockedGaps[dividerForLane(lane)])
                {
                    room[lane] = -std::numeric_limits<float>::infinity();
                }
            }

            const auto passingGap = [&]() {
                return path.lane == 2 && !blockedGaps[k_curbGap] ? k_curbGap : dividerForLane(path.lane);
            };
            const float toStop = riders.stopLine - rider.position;
            const bool isStopped = rider.speed < .012f && !path.isArriving;
            const Driver* leader = leaders[path.gap];
            const bool isFollowing = leader && leader->speed < rider.speed
                && followingLimit(*leader, rider, direction) - rider.position < rider.speed;
            const bool canReturn = !isStopped && !isFollowing && !path.isCommitted;
            if (path.isArriving)
            {
                const int preferred = path.lane;
                for (int offset = 1; offset <= 2 && room[path.lane] < k_passClearance; ++offset)
                {
                    const int alternative = (preferred + offset) % 3;
                    if (room[alternative] > room[path.lane])
                    {
                        path.lane = alternative;
                    }
                }
                path.isPassing = room[path.lane] < k_passClearance;
                if (path.isPassing && preferred == 2 && !blockedGaps[k_curbGap])
                {
                    path.lane = preferred;
                }
                path.gap = path.isPassing ? passingGap() : dividerForLane(path.lane);
                path.start = path.isPassing ? passingPosition(path.gap, rider.lateralOffset, roadScale) : lanePosition();
                path.target = path.start;
                path.isArriving = false;
            }
            if (path.isCommitted && rider.position >= riders.crosswalkExit)
            {
                path.isCommitted = false;
            }
            if (path.leadTicks > 0)
            {
                --path.leadTicks;
                path.startPosition = rider.position;
                // A short opening can close again while the rider is still signaling on the divider.
                if (!path.isPassing && room[path.lane] < k_passClearance + path.steeringDistance / rider.cruise)
                {
                    path.isPassing = true;
                    path.target = path.start;
                    path.steeringDistance = 0;
                    path.leadTicks = 0;
                    rider.signalTicks %= k_blinkTicks;
                }
            }
            if (path.steeringDistance > 0 && rider.position - path.startPosition >= path.steeringDistance)
            {
                path.start = path.target;
                path.steeringDistance = 0;
                if (!path.isPassing)
                {
                    path.gap = dividerForLane(path.lane);
                }
                else if (path.target == k_centerPass)
                {
                    steerTo(passingPosition(0, rider.lateralOffset, roadScale), k_centerSeconds, 0);
                }
            }
            if (path.steeringDistance == 0 && !path.isPassing && room[path.lane] < k_passClearance && !isStopped)
            {
                if (path.lane == 0)
                {
                    const bool useCenter = !blockedGaps[0] && room[1] < k_passClearance
                        && pseudoRandom(rider.index, 63) < .35f && canCrossCenter(side, rider, k_passClearance, roadScale);
                    beginPass(useCenter ? 0 : 1);
                }
                else if (path.lane == 2)
                {
                    beginPass(passingGap());
                }
                else
                {
                    beginPass(room[2] > room[0] ? 2 : 1);
                }
            }
            else if (path.isPassing && path.steeringDistance == 0 && rider.signalTicks == 0 && canReturn)
            {
                // Leave room to hold the lane after merging, even if the next car is slower.
                const int other = path.lane < path.gap ? path.gap : path.gap - 1;
                if (other >= 0 && other < std::ssize(room) && room[other] > room[path.lane]
                    && room[other] > k_returnClearance)
                {
                    path.lane = other;
                }
                if (room[path.lane] > k_returnClearance)
                {
                    const float open = smoothStep(k_returnClearance, k_returnClearance + 3, room[path.lane]);
                    path.isPassing = false;
                    steerTo(lanePosition(), std::lerp(k_minReturnSeconds, 2.6f, open), k_advanceSignalTicks);
                }
                else if (path.gap == 0 && !path.hasCrossedLine && rider.speed > .04f
                    && (toStop > .12f || rider.position > riders.crosswalkExit)
                    && canCrossCenter(side, rider, k_blinkSeconds + 2 * k_centerSeconds, roadScale))
                {
                    path.hasCrossedLine = true;
                    steerTo(k_centerPass, k_centerSeconds, k_blinkTicks);
                }
            }
            if (path.steeringDistance > 0 && rider.signalTicks <= k_blinkTicks)
            {
                rider.signalTicks += k_blinkTicks;
            }

            // Compare the time the whole bike needs on the crossing with each walker's route.
            const float lookAhead = rider.cruise * (k_passClearance + 1.25f);
            if (waitingIndices[path.gap] < 0 && !path.isCommitted && toStop >= 0 && toStop < lookAhead
                && !crossings.empty())
            {
                const auto travelTime = [&](const float distance) {
                    const float acceleration = rider.acceleration;
                    const float ramp = std::max(0.0f, (rider.cruise - rider.speed) / acceleration);
                    const float travel = ramp * (rider.speed + .5f * acceleration * ramp);
                    if (travel < distance)
                    {
                        return ramp + (distance - travel) / rider.cruise;
                    }
                    return (std::sqrt(rider.speed * rider.speed + 2 * acceleration * distance) - rider.speed) / acceleration;
                };
                // Walkers can lose time steering around one another or take a diagonal off the stripes.
                const float arrival = seconds + travelTime(toStop) - .32f;
                const float departure = seconds + travelTime(riders.crosswalkExit - rider.position) + .45f;
                if (walkersInPath(crossings, direction * path.target, arrival, departure))
                {
                    const int gap = passingGap();
                    const float pass = passingPosition(gap, rider.lateralOffset, roadScale);
                    if (!path.isPassing && path.steeringDistance == 0 && !isStopped && !isFollowing
                        && arrival - seconds > k_passClearance && arrival - seconds < k_passClearance + .9f
                        && !walkersInPath(crossings, direction * pass, arrival, departure))
                    {
                        beginPass(gap);
                        path.isCommitted = true;
                    }
                    else
                    {
                        waitingIndices[path.gap] = rider.index;
                    }
                }
                else if (toStop <= .5f * rider.speed * rider.speed / rider.acceleration + .003f)
                {
                    path.isCommitted = std::ranges::any_of(crossings, [&](const PedestrianCrossing& walker) {
                        return walker.entry <= departure && walker.entry + walker.firstHalf + walker.secondHalf >= arrival;
                    });
                }
            }
            if (path.gap != previousGap)
            {
                rider.queueOffset = 0;
            }
            leaders[path.gap] = &rider;
        }
        advance(riders, waitingIndices);
        // Riders in separate queues can pass one another.
        std::ranges::sort(riders.drivers, std::greater{}, &Driver::position);
    }

    bool TrafficFlow::riderInWay(const int from, const Driver& car, const float duration, const float wait) const
    {
        const Lane& riders = m_riders[from / 3];
        const float start = car.position + car.speed * wait;
        for (const Driver& rider : riders.drivers)
        {
            const float ahead = rider.position + rider.speed * wait - start;
            const float closing = ahead > 0 ? std::max(car.cruise, car.speed) - rider.speed : rider.cruise - car.speed;
            // A rider can reach the divider sooner if the merging driver has to slow down.
            const float reserve = ahead < 0 ? rider.cruise * car.reaction : 0;
            if (std::abs(ahead) < .035f + reserve + std::max(0.0f, closing) * duration)
            {
                return true;
            }
        }
        return false;
    }

    float TrafficFlow::followingLimit(const Driver& leader, const Driver& follower, const float direction) const
    {
        const bool isNearerBus = direction < 0 ? leader.isBus : follower.isBus;
        return leader.position - bumperSpacing(direction * leader.position, direction, isNearerBus,
            k_bumperGap, m_bodyScale);
    }

    TrafficFlow::PassingRoom TrafficFlow::passingRoom(const Driver& car, const Driver* leader, const Lane& target,
        const float duration) const
    {
        const float direction = target.direction;
        const auto& adjacent = target.drivers;
        const auto rear = std::ranges::lower_bound(adjacent, car.position, std::greater{}, &Driver::position);
        // Return only once the slower vehicle is behind the gap in the original lane.
        if (car.returnLane >= 0
            && std::ranges::find(rear, adjacent.end(), car.passedDriver, &Driver::index) == adjacent.end())
        {
            return {};
        }
        const float leaderSpeed = leader ? leader->speed : car.speed;
        PassingRoom room = { .ahead = std::numeric_limits<float>::infinity(), .canOvertake = true };
        if (rear != adjacent.begin())
        {
            const Driver& front = *std::prev(rear);
            const float gap = followingLimit(front, car, direction) - car.position;
            const float closing = std::max(0.0f, car.speed - front.speed);
            // Reserve the distance lost while matching the speed of the car ahead.
            room.ahead = gap - .5f * closing * closing / car.acceleration;
            if (room.ahead < car.reaction * std::max(.35f * car.speed, closing))
            {
                return {};
            }
            room.canOvertake = front.speed >= 1.08f * leaderSpeed || room.ahead >= car.cruise;
        }
        if (rear == adjacent.end())
        {
            // Allow for the next arrival, including a bus, when the gap extends to the entrance.
            const Driver arrival = { .isBus = true, .position = direction < 0 ? -1.0f : 0.0f };
            if (followingLimit(car, arrival, direction) - arrival.position < car.cruise * duration)
            {
                return {};
            }
        }
        else
        {
            const float gap = followingLimit(car, *rear, direction) - rear->position;
            const float pace = std::min(car.speed, leaderSpeed);
            const float closing = std::max(0.0f, rear->speed - pace);
            const float brakingDistance = .5f * closing * closing / rear->acceleration;
            if (gap < rear->reaction * rear->speed + brakingDistance)
            {
                // Ask only a driver behind the rear bumper who can make room by easing off.
                const float yieldSpeed = k_yieldSpeedShare * rear->speed;
                if (gap < closing * rear->reaction || yieldSpeed > pace)
                {
                    return {};
                }
                constexpr float k_wait = static_cast<float>(k_yieldTicks) / k_trafficSteps;
                const float reduction = rear->speed - yieldSpeed;
                const float brakingTime = reduction / (k_yieldDecelerationShare * rear->acceleration);
                const float gain = reduction * (k_wait - rear->reaction - .5f * brakingTime);
                if (gap + (pace - rear->speed) * k_wait + gain < rear->reaction * yieldSpeed)
                {
                    return {};
                }
                room.yieldingDriver = rear->index;
                room.yieldSpeed = yieldSpeed;
            }
        }
        return room;
    }

    float passSpeedRatio(const int from, const int to)
    {
        return std::max(1.15f, k_laneSpeeds[to] / k_laneSpeeds[from]);
    }

    TrafficFlow::LaneChange TrafficFlow::findLaneChange(const int firstLane, const int greenTicks) const
    {
        const float direction = m_lanes[firstLane].direction;
        const float crossing = direction * k_signalCrossingDistance;
        const float clear = crossing + k_crossingClearance;
        LaneChange choice;
        float nearest = std::numeric_limits<float>::infinity();
        for (int from = firstLane; from < firstLane + 3; ++from)
        {
            const Lane& lane = m_lanes[from];
            const auto& drivers = lane.drivers;
            for (std::size_t i = 0; i < drivers.size(); ++i)
            {
                const Driver& car = drivers[i];
                if (car.speed < k_minLaneChangeSpeed || car.signalTicks > 0
                    || (!car.canChangeLanes && car.returnLane < 0))
                {
                    continue;
                }
                const Driver* leader = i > 0 ? &drivers[i - 1] : nullptr;
                bool shouldPass = false;
                if (car.returnLane < 0 && leader && car.cruise >= 1.15f * leader->speed)
                {
                    const float closing = std::max(0.0f, car.speed - leader->speed);
                    const float gap = followingLimit(*leader, car, direction) - car.position;
                    shouldPass = gap <= car.speed + closing * k_blinkSeconds;
                }
                const int steeringTicks = static_cast<int>((1.75f + 1.5f * car.reaction) * k_trafficSteps);
                // The signal and its queue constrain only drivers still approaching the crossing.
                const bool isQueued = leader
                    && (leader->speed < .55f * leader->cruise || car.speed < .55f * car.cruise);
                if (car.position < clear && (greenTicks == 0 || isQueued))
                {
                    continue;
                }
                const bool isNearCrossing = std::abs(car.position - crossing) <= .25f;
                const float steeringTime = static_cast<float>(steeringTicks) / k_trafficSteps;
                const float ratio = car.returnLane >= 0 ? passSpeedRatio(car.returnLane, from) : 1.0f;
                const float pace = std::min(car.speed, car.cruise / ratio);
                LaneChange change;
                PassingRoom best;
                for (const int to : { from - 1, from + 1 })
                {
                    if (to < firstLane || to >= firstLane + 3
                        || (car.returnLane >= 0 && to != car.returnLane))
                    {
                        continue;
                    }
                    const PassingRoom room = passingRoom(car, leader, m_lanes[to], steeringTime);
                    const bool isOvertaking = shouldPass && room.canOvertake;
                    if (room.ahead <= 0 || (!isNearCrossing && !isOvertaking && car.returnLane < 0))
                    {
                        continue;
                    }
                    const bool hasBetterGap = best.isClear() == room.isClear()
                        ? room.ahead > best.ahead : room.isClear();
                    if (!hasBetterGap)
                    {
                        continue;
                    }
                    const int signalTicks = room.isClear() ? k_advanceSignalTicks : k_yieldTicks;
                    const int duration = signalTicks + steeringTicks;
                    const float wait = static_cast<float>(signalTicks) / k_trafficSteps;
                    const float start = car.position + car.speed * wait;
                    const float finish = start + pace * steeringTime;
                    const float farthest = direction < 0 ? -car.position : finish;
                    if ((car.position < clear && duration >= greenTicks)
                        || roadDepthAtDistance(farthest) < k_tunnelDepth || (start < clear && finish >= lane.stopLine))
                    {
                        continue;
                    }
                    // A rider can pass while the driver waits for a gap.
                    if (riderInWay(from, car, steeringTime, wait))
                    {
                        continue;
                    }
                    best = room;
                    change = {
                        .driver = car.index,
                        .from = from,
                        .to = to,
                        .steeringStart = signalTicks,
                        .duration = duration,
                        .yieldingDriver = room.yieldingDriver,
                        .yieldSpeed = room.yieldSpeed,
                        .isOvertaking = isOvertaking
                    };
                }
                if (change.driver >= 0)
                {
                    // Give the shared middle lane to the maneuver nearest the crossing.
                    const float midpoint = .5f * (change.steeringStart + change.duration) / k_trafficSteps;
                    const float distance = std::abs(car.position + car.speed * midpoint - crossing);
                    if (distance < nearest)
                    {
                        nearest = distance;
                        choice = change;
                    }
                }
            }
        }
        return choice;
    }

    void TrafficFlow::changeLanes(const int firstLane, const int tick, const float greenStart)
    {
        // Every change uses the middle lane. Reserve one gap at a time in each direction.
        LaneChange& change = m_changes[firstLane / 3];
        if (change.driver < 0)
        {
            if (tick % (k_trafficSteps / 10) != 0)
            {
                return;
            }
            int greenTicks = k_trafficCycle;
            if (greenStart > 0)
            {
                greenTicks = tick >= greenStart * k_trafficCycle ? std::max(0, k_trafficAmberTick - tick) : 0;
            }
            change = findLaneChange(firstLane, greenTicks);
            if (change.driver < 0)
            {
                return;
            }
        }
        else
        {
            ++change.elapsed;
        }

        Lane& source = m_lanes[change.from];
        Lane& target = m_lanes[change.to];
        const auto car = std::ranges::find(source.drivers, change.driver, &Driver::index);
        if (car == source.drivers.end())
        {
            change = {};
            return;
        }
        if (change.elapsed == 0)
        {
            if (car->returnLane >= 0)
            {
                const float ratio = passSpeedRatio(change.to, change.from);
                car->cruise /= ratio;
                car->acceleration /= ratio;
            }
            car->signalDirection = change.to - change.from;
        }
        // Keep one full blink in reserve until the car clears the old lane.
        if (car->signalTicks <= k_blinkTicks)
        {
            car->signalTicks += k_blinkTicks;
        }
        const auto rear = std::ranges::lower_bound(target.drivers, car->position, std::greater{}, &Driver::position);
        const auto cancel = [&]() {
            if (change.yieldingDriver >= 0)
            {
                car->canChangeLanes = false;
            }
            car->signalTicks = 0;
            car->returnLane = -1;
            car->passedDriver = -1;
            change = {};
        };
        if (change.yieldingDriver >= 0 && change.elapsed <= change.steeringStart)
        {
            if (rear == target.drivers.end() || rear->index != change.yieldingDriver || car->speed == 0)
            {
                cancel();
                return;
            }
            // Until the gap opens, neither car has a new leader to follow.
            if (change.elapsed < change.steeringStart)
            {
                return;
            }
        }
        if (change.elapsed == change.steeringStart)
        {
            // Recheck the crossing and the room to react before steering.
            const float remaining = static_cast<float>(change.duration - change.elapsed) / k_trafficSteps;
            const float clear = source.direction * k_signalCrossingDistance + k_crossingClearance;
            const float distance = car->speed * remaining;
            const float finish = car->position + distance;
            const Driver* leader = car == source.drivers.begin() ? nullptr : &*std::prev(car);
            const PassingRoom room = passingRoom(*car, leader, target, car->reaction);
            if (car->speed < k_minLaneChangeSpeed || !room.isClear()
                || (change.isOvertaking && (!leader || !room.canOvertake))
                || (source.direction > 0 && roadDepthAtDistance(finish) < k_tunnelDepth)
                || (car->position < clear && finish >= source.stopLine)
                || riderInWay(change.from, *car, remaining))
            {
                cancel();
                return;
            }
            change.startPosition = car->position;
            change.steeringDistance = distance;
        }
        if (change.steeringDistance > 0 && car->position - change.startPosition >= change.steeringDistance)
        {
            if (car->returnLane >= 0)
            {
                car->returnLane = -1;
                car->passedDriver = -1;
            }
            else if (change.isOvertaking)
            {
                const float speedRatio = passSpeedRatio(change.from, change.to);
                car->cruise *= speedRatio;
                car->acceleration *= speedRatio;
                if (car != source.drivers.begin() && pseudoRandom(car->index, 59) < .8f)
                {
                    car->returnLane = change.from;
                    car->passedDriver = std::prev(car)->index;
                }
            }
            car->canChangeLanes = false;
            target.drivers.insert(rear, *car);
            const auto follower = source.drivers.erase(car);
            if (follower != source.drivers.end())
            {
                follower->catchUpTime = 3.0f;
            }
            change = {};
            return;
        }

        // Both lanes keep the gap open until the car clears its old lane.
        if (rear != target.drivers.begin())
        {
            const Driver& front = *std::prev(rear);
            source.merge = { car->index, followingLimit(front, *car, source.direction), front.speed };
        }
        if (rear != target.drivers.end())
        {
            target.merge = { rear->index, followingLimit(*car, *rear, target.direction), car->speed };
        }
        // A slowdown can close the gap to a rider after the driver starts crossing the divider.
        if (change.steeringDistance > 0)
        {
            const int side = firstLane / 3;
            const int inner = laneFromCenter(side, 0);
            const int divider = change.from == inner || change.to == inner ? 1 : 2;
            Lane& riders = m_riders[side];
            for (const Driver& rider : riders.drivers)
            {
                const RiderPath& path = rider.path;
                if (path.gap != divider || (!path.isPassing && path.steeringDistance == 0))
                {
                    continue;
                }
                if (rider.position < car->position)
                {
                    riders.merge = { rider.index, followingLimit(*car, rider, riders.direction), car->speed };
                    break;
                }
                const float limit = followingLimit(rider, *car, source.direction);
                if (source.merge.follower < 0 || limit < source.merge.position)
                {
                    source.merge = { car->index, limit, rider.speed };
                }
            }
        }
    }

    void TrafficFlow::advance(Lane& lane, const std::span<const int> riderStops, const int tick,
        const float greenStart, const bool hasEarlyStart) const
    {
        constexpr float k_step = 1.0f / k_trafficSteps;
        const float seconds = tick * k_step;
        const float green = greenStart * k_signalCycleSeconds;
        const bool canFlashOnGreen = greenStart == 0
            || (seconds >= green && tick + k_flashPairTicks < k_trafficAmberTick);
        const bool canFlashOnRed = tick + k_flashPairTicks < greenStart * k_trafficCycle;
        const int side = lane.direction < 0 ? 0 : 1;
        const LaneChange& change = m_changes[side];
        const bool riding = !riderStops.empty();
        bool isClearing = lane.waitingIndex >= 0 && tick >= k_trafficAmberTick;
        struct Queue
        {
            const Driver* leader{};
            int queuedAhead{};
        };
        std::array<Queue, k_riderGapCount> queues{};
        for (Driver& car : lane.drivers)
        {
            const int queueIndex = riderStops.empty() ? 0 : car.path.gap;
            const int waitingIndex = riderStops.empty() ? lane.waitingIndex : riderStops[queueIndex];
            auto& [leader, queuedAhead] = queues[queueIndex];
            car.previous = car.position;
            float limit = std::numeric_limits<float>::infinity();
            float limitSpeed = 0;
            float spacing = 0;
            if (leader)
            {
                const bool isNearerBus = lane.direction < 0 ? leader->isBus : car.isBus;
                spacing = bumperSpacing(lane.direction * leader->position, lane.direction, isNearerBus, k_bumperGap,
                    m_bodyScale);
                if (queuedAhead > 0 || leader->index == waitingIndex)
                {
                    ++queuedAhead;
                }
                if (queuedAhead > 0 && leader->isBraking && leader->speed < .6f * leader->cruise)
                {
                    // Hold the same clearance for this stop, with occasional larger gaps.
                    const float choice = pseudoRandom(car.index, static_cast<float>(waitingIndex));
                    const float clearance = 3.5f + 8.0f * choice * choice;
                    const float stopped = bumperSpacing(lane.direction * leader->position, lane.direction,
                        isNearerBus, clearance, m_bodyScale);
                    const float moving = smoothStep(0, .6f * leader->cruise, leader->speed);
                    car.queueOffset = (stopped - spacing) * (1 - moving);
                }
                else if (car.queueOffset != 0)
                {
                    // Recover the moving gap gradually, without moving a waiting car.
                    const float travel = .5f * (leader->position - leader->previous);
                    car.queueOffset -= std::clamp(car.queueOffset, -travel, travel);
                }
                spacing += car.queueOffset;
                limit = leader->position - spacing;
                limitSpeed = leader->speed;
            }
            if (car.index == lane.merge.follower && lane.merge.position < limit)
            {
                limit = lane.merge.position;
                limitSpeed = lane.merge.speed;
            }
            // Keep the gap until the bike clears the lane, or longer if the vehicle blocks the curb.
            const Lane& adjacent = riding ? m_lanes[laneFromCenter(side, car.path.lane)] : m_riders[side];
            for (const Driver& other : adjacent.drivers)
            {
                if (other.position <= car.position)
                {
                    break;
                }
                const Driver& rider = riding ? car : other;
                const RiderPath& path = rider.path;
                if (path.isArriving || (!riding && &lane != &m_lanes[laneFromCenter(side, path.lane)]))
                {
                    continue;
                }
                const bool atCurb = path.gap == k_curbGap && (riding ? other : car).blocksCurb;
                const bool inLane = path.isPassing
                    ? !path.hasCrossedLine && path.steeringDistance > 0
                        && rider.position - path.startPosition < .75f * path.steeringDistance
                    : path.leadTicks == 0;
                if (!atCurb && !inLane)
                {
                    continue;
                }
                const float behind = followingLimit(other, car, lane.direction);
                if (behind < limit)
                {
                    limit = behind;
                    limitSpeed = other.speed;
                }
            }
            if (car.index == waitingIndex)
            {
                isClearing = false;
                limit = std::min(limit, car.isBus ? lane.busStopLine : lane.stopLine);
                limitSpeed = 0;
            }

            const float gap = std::max(0.0f, limit - car.position);
            const float previousSpeed = car.speed;
            const bool isRolling = hasEarlyStart && seconds < green && waitingIndex < 0 && leader;
            if (previousSpeed == 0 && leader && limitSpeed > 0 && car.startDelay > 0)
            {
                car.startDelay -= k_step;
                if (isRolling)
                {
                    // Use only half the freed space before green so the follower can keep accelerating.
                    const float remaining = std::max(k_step, green - seconds);
                    car.rollAcceleration = std::min(car.acceleration, spacing / (remaining * remaining));
                }
            }
            const float acceleration = isRolling ? car.rollAcceleration : car.acceleration;
            const bool isYielding = car.index == change.yieldingDriver && change.elapsed < change.steeringStart
                && change.elapsed >= car.reaction * k_trafficSteps;
            // Pass the remaining time down the line only as each car pulls away.
            if (previousSpeed == 0 || car.index == waitingIndex || queuedAhead > 0
                || car.index == change.driver || car.index == lane.merge.follower || isYielding)
            {
                car.catchUpTime = 0;
            }
            else if (leader && leader->catchUpTime > 0 && leader->speed > previousSpeed && gap < previousSpeed)
            {
                car.catchUpTime = std::max(car.catchUpTime, leader->catchUpTime - car.reaction);
            }
            // Ease back to cruising speed over the last second.
            const float catchUp = smoothStep(0, 1, car.catchUpTime);
            car.catchUpTime = std::max(0.0f, car.catchUpTime - k_step);
            const float desiredSpeed = car.cruise * (1 + .30f * catchUp);
            float targetSpeed = std::max(desiredSpeed, previousSpeed - acceleration * k_step);
            if (isYielding)
            {
                const float easing = previousSpeed - k_yieldDecelerationShare * acceleration * k_step;
                targetSpeed = std::min(targetSpeed, std::max(change.yieldSpeed, easing));
            }
            // Drivers committed at amber keep going while their stopping distance allows it.
            const bool canCoast = !isClearing || car.position > lane.direction * k_signalCrossingDistance + car.cruise;
            if (limitSpeed > 0 && canCoast)
            {
                // Look farther ahead when catching up so the driver eases off before reaching the next car.
                constexpr float k_followSeconds = .35f;
                const float closingSpeed = previousSpeed - limitSpeed;
                const float anticipation = std::lerp(.35f, 2.0f, catchUp);
                // Give a signaling driver time to enter the gap before closing up behind it.
                const bool isMakingRoom = car.index == lane.merge.follower && car.index != change.driver;
                const float headway = k_followSeconds + (isMakingRoom ? 1.5f * car.reaction : 0);
                const float room = gap - anticipation * car.reaction * closingSpeed - headway * previousSpeed;
                const float response = room / (5 * car.reaction * car.reaction);
                const float adjustedSpeed = std::max(.70f * limitSpeed, previousSpeed + response * k_step);
                targetSpeed = std::min(targetSpeed, adjustedSpeed);
            }
            const float safeSpeed = std::sqrt(limitSpeed * limitSpeed + 2 * car.acceleration * gap);
            float speed = std::min({ targetSpeed, safeSpeed, previousSpeed + acceleration * k_step });
            if (previousSpeed == 0 && leader && car.startDelay > 0)
            {
                speed = 0;
            }
            car.position += std::min(gap, speed * k_step);
            car.speed = car.position == car.previous ? 0.0f : speed;
            if (car.speed == 0 && limitSpeed == 0)
            {
                car.startDelay = car.index == waitingIndex ? 0.0f : car.reaction;
                if (car.index != change.driver)
                {
                    car.returnLane = -1;
                    car.passedDriver = -1;
                }
            }
            // Ignore small corrections in speed to keep the brake lights from flickering.
            const bool isSlowing = previousSpeed - car.speed > .25f * car.acceleration * k_step;
            car.isBraking = car.speed == 0 || isSlowing;
            // Keep the lamps lit after a slowdown, but release them immediately when pulling away from a stop.
            if (car.isBraking)
            {
                car.brakeLightTicks = car.speed == 0 ? 0 : 1 + k_brakeLightHoldTicks;
            }
            else if (car.brakeLightTicks > 0)
            {
                --car.brakeLightTicks;
            }
            if (car.signalTicks > 0)
            {
                --car.signalTicks;
            }
            if (car.flashTicks > 0)
            {
                --car.flashTicks;
            }
            else if (car.canFlash)
            {
                const float depth = roadDepthAtDistance(lane.direction * car.position);
                const bool isFollowing = leader && !isYielding && car.index != change.driver
                    && car.index != lane.merge.follower && leader->index != change.driver;
                // Only the first three followers can lose patience at a red light.
                const bool isStopped = canFlashOnRed && isFollowing && queuedAhead > 0 && queuedAhead <= 3
                    && depth < 1.15f && car.speed == 0 && leader->speed == 0;
                const bool isFollowingOnGreen = canFlashOnGreen && isFollowing && depth < .88f;
                const bool isWaiting = isFollowingOnGreen && leader->index == waitingIndex;
                const bool isHeldBack = isFollowingOnGreen && depth > .24f
                    && leader->speed >= .7f * leader->cruise && car.speed >= .9f * leader->speed
                    && car.speed < .8f * car.cruise && gap < .65f * car.speed;
                car.heldTicks = isStopped || isWaiting || isHeldBack ? car.heldTicks + 1 : 0;
                // Some drivers will wait through the whole red and flash only if the queue stalls on green.
                const float patience = isStopped ? std::lerp(6.0f, 40.0f, pseudoRandom(car.index, 47))
                    : (isWaiting ? 3.5f : 5.0f) * car.reaction;
                if (car.heldTicks >= patience * k_trafficSteps)
                {
                    car.flashTicks = k_flashPairTicks;
                    car.canFlash = false;
                }
            }
            leader = &car;
        }
        lane.merge = {};
        const float exit = lane.exitPosition();
        while (!lane.drivers.empty() && lane.drivers.front().previous >= exit)
        {
            lane.drivers.erase(lane.drivers.begin());
        }
    }

    bool canPaintInRows(const Canvas& canvas)
    {
        return canvas.backend()->type() == BackendType::Cpu && canvas.transform() == Matrix3x2::Identity()
            && !Cpu::g_rasterBuffers.hasActiveClip;
    }

    struct BeamPool
    {
        Matrix3x2 transform;
        IntRect area;
        Brush light;
    };

    void compositeBeams(const PixelView& target, const std::span<const BeamPool> beams)
    {
        IntRect bounds{};
        for (const BeamPool& beam : beams)
        {
            bounds.unionWith(beam.area);
        }
        // Each worker owns whole rows and applies overlapping beams in their original order.
        constexpr int k_bandHeight = 64;
        spreadOverCores((bounds.height() + k_bandHeight - 1) / k_bandHeight, [&](const int i) {
            const int y = bounds.top + i * k_bandHeight;
            const IntRect band = { bounds.left, y, bounds.right, y + k_bandHeight };
            for (const BeamPool& beam : beams)
            {
                IntRect area = beam.area;
                if (area.intersectWith(band))
                {
                    const PixelView pixels = target.subView(area.toFloat());
                    Cpu::g_rasterBuffers.composite(pixels, beam.light, &beam.transform, 1, false,
                        BlendMode::Additive);
                }
            }
        });
    }

    void drawHeadlightBeams(const Avenue& avenue, const SceneFrame& ground, const Traffic& traffic)
    {
        const float height = avenue.height - avenue.horizon;
        const float roadScale = avenue.roadHalfWidth / k_roadHalfWidth;
        const FloatRect clip = ground.canvas.clipBox();
        const bool useRows = canPaintInRows(ground.canvas);
        std::vector<BeamPool> pools;
        for (int lane = 3; lane < std::ssize(traffic.lanes); ++lane)
        {
            for (const Vehicle& vehicle : traffic.lanes[lane])
            {
                const float nearDepth = vehicle.farBumper;
                const HeadlightBeams beams = beamsFrom(vehicle, avenue.theme);
                // The vehicles drawn over the pavement mask the beams and leave the spill beside them visible.
                const float farDepth = std::max(k_tunnelDepth, nearDepth - beams.reach);
                const float halfLength = (nearDepth - farDepth) * .5f;
                const float front = vehicle.lateral + vehicle.steeringOffset;
                // Light can enter the frame before the vehicle does.
                const FloatPoint farPoint = avenue.lanePoint(farDepth, beamCenter(vehicle, farDepth));
                const FloatPoint nearPoint = avenue.lanePoint(nearDepth, front);
                const FloatPoint tip = ground.toCanvas.transform(farPoint);
                const FloatPoint bumper = ground.toCanvas.transform(nearPoint);
                if (tip.y >= clip.bottom || bumper.y <= clip.top || bumper.y - tip.y < 1)
                {
                    continue;
                }
                const float middle = std::midpoint(nearDepth, farDepth);
                const float nearScale = nearDepth * avenue.laneScale(nearDepth);
                const float farScale = farDepth * avenue.laneScale(farDepth);
                const float middleScale = std::midpoint(nearScale, farScale);
                const float halfWidth = 10 * roadScale * middleScale;
                const float intensity = .65f * beams.strength;
                const AtmosphericHaze haze = avenue.streetHaze(nearDepth);
                const Color light = haze.glowing(haze.colors.materials().headlightBeamColor);
                const RadialGradient beam{
                    .offset = { 0, .84f }, .radiusX = 1, .radiusY = 1,
                    .stops = { { 0, light.withOpacity(intensity) }, { .20f, light.withOpacity(.60f * intensity) },
                        { .62f, light.withOpacity(.18f * intensity) }, { 1, light.withOpacity(0) } }
                };
                const float offset = vehicle.lampOffset() * roadScale;
                forEachLamp(offset, [&](const float x) {
                    const SceneFrame pool = ground.within({ .a = halfWidth,
                        .c = .5f * (nearPoint.x - farPoint.x) + x * (.5f * (nearScale - farScale)),
                        .d = height * halfLength,
                        .e = std::midpoint(nearPoint.x, farPoint.x) + x * middleScale,
                        .f = avenue.horizon + height * middle });
                    if (!useRows)
                    {
                        pool.fillRectangle({ -1, -1, 1, 1 }, beam, BlendMode::Additive);
                        return;
                    }
                    // The gradient fades to zero at the unit circle. Its projected ellipse
                    // bounds all the light, so the sheared rectangle needs no separate mask.
                    const Matrix3x2& axes = pool.toCanvas;
                    const FloatPoint extent = { std::hypot(axes.a, axes.c), std::hypot(axes.b, axes.d) };
                    IntRect area = FloatRect::FromCenter(axes.transform({}), extent).roundedOut();
                    if (area.intersectWith(clip.roundedOut()))
                    {
                        pools.push_back({ axes, area, beam });
                    }
                });
            }
        }
        if (!pools.empty())
        {
            compositeBeams(ground.canvas.backend()->stagingView(clip), pools);
        }
    }

    struct VehiclePaints
    {
        std::array<Color, 10> cars;
        std::array<Color, 4> buses;
    };

    Color vehiclePaint(const HighWireTheme theme, const Vehicle& vehicle)
    {
        static const auto s_paints = cityThemeTable([]<HighWireTheme lighting>() {
            constexpr CityColors colors{ lighting };
            const auto paint = [](const int shop, const float lightness) {
                const Hsl tint{ shopAt(lighting, shop).windowLight };
                return Hsl{ tint.hue, tint.saturation > 0 ? .82f : 0.0f, lightness }.toColor();
            };
            return VehiclePaints{
                .cars = {
                    paint(0, .26f), paint(1, .64f), 0xFF000000,
                    paint(2, .69f), paint(3, .52f), paint(1, .30f),
                    paint(0, .58f), paint(3, .24f), paint(2, .31f), colors(0xFFFFFFFF)
                },
                .buses = { paint(1, .54f), paint(2, .62f), paint(3, .48f), paint(0, .57f) }
            };
        });
        const VehiclePaints& paints = s_paints[static_cast<std::size_t>(theme)];
        // The seed identifies the entry lane even after a lane change.
        const int entryLane = vehicle.index / k_driverSeedCount;
        return vehicle.isBus ? paints.buses[(vehicle.index / k_busInterval) % paints.buses.size()]
            : paints.cars[(vehicle.index + 2 * entryLane) % paints.cars.size()];
    }

    struct ProjectedVehicle
    {
        std::size_t position;
        Matrix3x2 transform;
        VehicleView view;
        float proximity;
        float radius;
        float reach;
        bool deferLamps;
    };

    struct TrafficBatch
    {
        std::vector<ProjectedVehicle> vehicles{};
        IntRect bounds{};
        std::optional<PixelView> pixels{};
        std::vector<CarLamps> lamps{};
    };

    IntRect vehicleBounds(const Vehicle& vehicle, FloatRect footprint, const float unit, const float reach)
    {
        // Include the double-decker roof, the leaning rider and the reflected lights on the road.
        const float side = vehicle.isMotorcycle ? 13 : std::max(10.0f, vehicle.lampOffset() + reach);
        footprint.left -= side * unit;
        footprint.right += side * unit;
        footprint.top -= (vehicle.isBus ? 23 : vehicle.isMotorcycle ? 17 : 13) * unit;
        footprint.bottom += (vehicle.isMotorcycle ? 11 : 9) * unit;
        return footprint.inflated(2).roundedOut();
    }

    std::vector<TrafficBatch> projectTraffic(const Avenue& avenue, const SceneFrame& ground,
        const Traffic& traffic, const float farDepth, const float nearDepth, const bool canDefer, const bool useBatches,
        const int mirrorSide = 0)
    {
        const float groundHeight = avenue.height - avenue.horizon;
        const float roadShiftX = groundHeight * ground.toCanvas.c / ground.toCanvas.a;
        const LaneProjection lanes{ avenue, mirrorSide };
        const float roadScale = avenue.roadHalfWidth / k_roadHalfWidth;
        const FloatRect clip = ground.canvas.clipBox();
        const float groundScale = ground.toCanvas.getScaleFactor();
        const float shadowEdge = avenue.horizon + groundHeight * nearestBridgeShadowDepth();
        const IntRect screen = IntRect::FromSize(ground.canvas.size());
        std::vector<TrafficBatch> batches;
        std::vector<std::pair<ProjectedVehicle, IntRect>> visible;
        int lampBottom = 0;
        for (int lane = 0; lane < std::ssize(traffic.lanes); ++lane)
        {
            const bool approaching = lane < 3;
            const std::vector<Vehicle>& vehicles = traffic.lanes[lane];
            for (std::size_t i = 0; i < vehicles.size(); ++i)
            {
                const Vehicle& vehicle = vehicles[i];
                const auto& [index, bus, depth, farBumper, lateral, hasVisibleBrakeLights, steering, turnSignal,
                    headlightFlash, isMotorcycle, riderSpeed, widthAxis, lean] = vehicle;
                if (depth < farDepth || depth >= nearDepth)
                {
                    continue;
                }
                // The two projected bumpers set both the direction and the change of scale along the body.
                if (farBumper >= depth)
                {
                    continue;
                }
                const ProjectedLanePoint nearEnd = lanes.at(depth, lateral);
                // Shorten the reflected body about its near bumper without moving it off its lane.
                const float endDepth = std::lerp(depth, farBumper, nearEnd.distanceScale);
                const ProjectedLanePoint farEnd = lanes.at(endDepth, lateral + steering);
                const float taper = 1 - farEnd.scale / nearEnd.scale;
                const float scale = nearEnd.scale * roadScale;
                // Road parallax shifts the far bumper sideways with depth. Upright panels stay vertical.
                FloatPoint farOffset = (farEnd.point - nearEnd.point) * (1 / scale);
                farOffset.x -= roadShiftX * (depth - endDepth) / scale;
                SceneFrame car = ground.within(Matrix3x2::Translation(nearEnd.point) * Matrix3x2::Scale(scale));
                car.toCanvas.c = 0;
                float visibleSide = mirrorSide == 0 ? (approaching ? 1.0f : -1.0f) : std::copysign(1.0f, farOffset.x);
                if (widthAxis.y != 0)
                {
                    // Turn the width of the car across the road while keeping its pillars upright.
                    const Matrix3x2 heading = {
                        .a = widthAxis.x,
                        .b = mirrorSide == 0 ? widthAxis.y : -widthAxis.y
                    };
                    car.toCanvas = car.toCanvas * heading;
                    farOffset = heading.inverseAxes().transformVector(farOffset);
                    visibleSide = std::copysign(1.0f, farOffset.x);
                }
                const float pixelsPerUnit = scale * groundScale;
                // Allow for the roof and the lamp halos outside the segment joining the bumpers.
                const FloatRect footprint = FloatRect::FromPoints(car.toCanvas.transform({}),
                    car.toCanvas.transform(farOffset));
                if (!clip.intersects(footprint.inflated((bus ? 23 : 13) * pixelsPerUnit)))
                {
                    continue;
                }
                const float proximity = smoothStep(.06f, .45f, depth);
                const float lens = lensHalfWidth(1 - proximity);
                const float rearRadius = hasVisibleBrakeLights ? 5.4f : 3.2f;
                const float radius = (approaching ? 4.2f + 2.6f * headlightFlash : rearRadius) * lens;
                const float signalOffset = isMotorcycle ? k_bikeSignalOffset : k_turnSignalOffset;
                const float reach = turnSignal == 0 ? radius : std::max(radius, k_turnSignalHalo * lens + signalOffset);
                IntRect bounds{};
                if (useBatches)
                {
                    bounds = vehicleBounds(vehicle, footprint, pixelsPerUnit, reach);
                    if (!bounds.intersectWith(screen))
                    {
                        continue;
                    }
                }
                const bool deferLamps = canDefer && nearEnd.point.y + (k_lensY - reach) * scale <= shadowEdge;
                const VehicleView view = { farOffset, taper, approaching, visibleSide, pixelsPerUnit, lane, depth,
                    bus || isMotorcycle ? CarProfile{} : carProfile(index), bus ? busProfile(index) : BusProfile{} };
                visible.emplace_back(ProjectedVehicle{ i, car.toCanvas, view, proximity, radius, reach, deferLamps },
                    bounds);
                if (deferLamps)
                {
                    lampBottom = std::max(lampBottom, bounds.bottom);
                }
            }
        }

        // A rider and a merging car can cover each other while assigned to different lanes.
        std::ranges::stable_sort(visible, {}, [](const auto& item) { return item.first.view.depth; });
        // Keep the deferred lamps with every body that can mask them, including tall buses.
        std::size_t maskedCount = visible.size();
        if (useBatches)
        {
            while (maskedCount > 0 && visible[maskedCount - 1].second.top >= lampBottom)
            {
                --maskedCount;
            }
        }
        constexpr int k_distantBatchPixels = 24000;
        for (std::size_t i = 0; i < visible.size(); ++i)
        {
            const auto& [vehicle, bounds] = visible[i];
            bool startBatch = i == 0;
            if (i > 0 && i >= maskedCount)
            {
                IntRect combined = batches.back().bounds;
                combined.unionWith(bounds);
                startBatch = !canDefer || combined.width() * combined.height() > k_distantBatchPixels;
            }
            if (startBatch)
            {
                batches.emplace_back();
            }
            TrafficBatch& batch = batches.back();
            batch.vehicles.push_back(vehicle);
            batch.bounds.unionWith(bounds);
        }
        return batches;
    }

    void drawReflectedVehicle(const Avenue& avenue, const SceneFrame& car, const ProjectedVehicle& item,
        const Vehicle& vehicle, const MoonReflection& moon, PixelPath& path)
    {
        const VehicleView& view = item.view;
        const AtmosphericHaze haze = avenue.streetHaze(vehicle.depth);
        const VehicleMoonlight moonlight{ moon, avenue, vehicle, 1 - haze.amount };
        const float illumination = vehicleLight(avenue.theme, avenueShadeAtDepth(vehicle.depth));
        const Color shadow = ambientColor(avenue.theme, haze.colors.materials().cityShadow);
        const Color paint = Color::between(shadow, vehiclePaint(avenue.theme, vehicle),
            illumination * vehiclePaintShare(avenue.theme));
        const Color body = haze(paint);
        const Color glass = haze(shadow);
        const Color roof = haze(Color::between(paint, haze.colors.materials().vehicleHighlight, .32f));
        const float width = vehicle.halfWidth();
        const auto scaleAt = [&](const float along) {
            return 1 - along * view.taper;
        };
        const auto point = [&](const float across, const float along, const float height) {
            return view.farOffset * along + FloatPoint{ view.visibleSide * across, -height } * scaleAt(along);
        };
        const auto fill = [&](const Color color) {
            car.fillPath(path, SolidColor{ color });
            path.clear();
        };
        const auto panel = [&](const float start, const float end, const float base, const float top,
            const float halfWidth, const Color color) {
            addCurvedPanel(path, point(0, start, base), point(0, end, top),
                halfWidth * scaleAt(start), halfWidth * scaleAt(end));
            fill(color);
        };
        SceneFrame lamps = car;
        if (vehicle.isMotorcycle)
        {
            const MotorcycleProfile bike = motorcycleProfile(vehicle.index + vehicle.index / k_driverSeedCount);
            const float height = view.isApproaching ? bike.headlightHeight : bike.taillightHeight;
            panel(0, 1, .4f, bike.seatHeight, 1.6f, glass);
            const RiderPose pose = riderPose(vehicle, bike, view.isApproaching);
            const Matrix3x2 bank = Matrix3x2::Rotation(-pose.bank);
            const auto upright = [&](const float along, const float elevation) {
                return view.farOffset * along + bank.transformVector({ 0, -elevation * scaleAt(along) });
            };
            const auto rider = [&](const float position, const float elevation) {
                return upright(view.fromFront(position), elevation);
            };
            const FloatPoint seat = rider(k_seatPosition, bike.seatHeight);
            const FloatPoint shoulders = rider(pose.shoulderPosition, pose.shoulderHeight);
            if (pose.footDown > 0)
            {
                const FloatPoint contact = footContact(view, view.isApproaching ? -1.0f : 1.0f);
                car.drawLine(seat, contact, SolidColor{ glass }, .86f * pose.footDown);
            }
            car.drawLine(seat, shoulders, SolidColor{ body }, 2 * pose.shoulderWidth);
            car.fillCircle(rider(pose.headPosition, pose.headHeight), 1.65f, SolidColor{ roof });
            const FloatPoint lens = upright(k_bikeLampInset, height);
            lamps.toCanvas = car.toCanvas * Matrix3x2::Translation(lens - FloatPoint{ 0, k_lensY });
        }
        else if (vehicle.isBus)
        {
            const BusProfile& bus = view.bus;
            addBusBody(path, point, width, bus.height, .85f);
            fill(body);
            panel(0, 1, bus.height, bus.height, width - .4f, moonlight.illuminate(roof, .5f));
            panel(0, 0, bus.sideSill, bus.windowTop, width - .7f, glass);
            if (bus.model == BusModel::DoubleDecker)
            {
                panel(0, 0, 13.2f, k_upperWindowTop, width - .7f, glass);
            }
            addBusSideWindows(path, point, bus, false);
            fill(Color::between(glass, roof, .47f));
        }
        else
        {
            const CarProfile& profile = view.profile;
            const float sill = view.isApproaching ? profile.frontSill : 1 - profile.rearSill;
            const float farSill = view.isApproaching ? profile.rearSill : 1 - profile.frontSill;
            const float start = view.isApproaching ? profile.roofFront : 1 - profile.roofRear;
            const float end = view.isApproaching ? profile.roofRear : 1 - profile.roofFront;
            addCarBody(path, point, width, 3.5f, .55f);
            fill(body);
            // Keep the body, roof and lamps when the reflection is too small to resolve the windows.
            const bool showWindows = 2 * width * view.pixelsPerUnit >= 6;
            if (showWindows)
            {
                panel(0, sill, 3.1f, 3.6f, width - .45f, moonlight.illuminate(roof, .5f * sill));
                addQuad(path, point(5.5f, sill, 3.4f), point(5.5f, farSill, 3.4f),
                    point(profile.roofHalfWidth, end, profile.roofHeight),
                    point(profile.roofHalfWidth, start, profile.roofHeight));
                fill(body);
                panel(sill, start, 3.5f, profile.roofHeight, profile.roofHalfWidth, glass);
            }
            panel(start, end, profile.roofHeight, profile.roofHeight, profile.roofHalfWidth,
                moonlight.illuminate(roof, std::midpoint(start, end)));
            if (showWindows)
            {
                addCarSideWindows(path, point, view, sill, farSill, start, end);
                fill(glass);
            }
        }
        const Color emission = lampEmission(haze, view.isApproaching, vehicle.hasVisibleBrakeLights);
        const float flash = view.isApproaching ? vehicle.headlightFlash : 0;
        const float presence = smoothStep(k_tunnelDepth, k_tunnelDepth * 1.35f, vehicle.depth);
        LampLight indicator{};
        if (vehicle.turnSignal != 0)
        {
            indicator = lampLight(haze.glowing(haze.colors(k_turnSignalColor)), .65f, presence);
        }
        const CarLamps reflected = {
            .car = lamps,
            .offset = vehicle.lampOffset(),
            .distance = 1 - item.proximity,
            .isApproaching = view.isApproaching,
            .emission = emission,
            .haloRadius = item.radius * view.pixelsPerUnit,
            .presence = presence,
            .turnSignal = -vehicle.turnSignal,
            .signalGlow = indicator.halo,
            .signalLens = indicator.lens,
            .headlightFlash = flash,
            .lensScale = { 1.2f, 1.5f }
        };
        reflected.draw();
    }

    [[nodiscard]] Bitmap windowLayer(const Avenue& avenue, const Matrix3x2& toMask, const IntSize size, const auto& draw)
    {
        Canvas canvas{ std::make_unique<Cpu::CpuBackend>(size) };
        canvas.backend()->setTransparentBase(true);
        const IntRect whole = IntRect::FromSize(size);
        canvas.beginPaint(nullptr, whole);
        const SceneFrame frame = { canvas, avenue.frame.width, avenue.frame.height, avenue.scale, toMask };
        draw(frame);
        Bitmap* pixels = nullptr;
        canvas.endPaint(nullptr, whole, pixels);
        return std::move(*pixels);
    }

    [[nodiscard]] Color windowReflection(const Bitmap& mask, const Bitmap& roadPaint, const FloatPoint window,
        const Color car)
    {
        const float u = window.x - .5f;
        const float v = window.y - .5f;
        if (u < 0 || v < 0 || u >= mask.width() - 1 || v >= mask.height() - 1)
        {
            return k_noColor;
        }
        const int x = static_cast<int>(u);
        const int y = static_cast<int>(v);
        const Color* upper = mask.pixel(x, y);
        const Color* lower = upper + mask.stride();
        const float horizontal = u - x;
        const float vertical = v - y;
        const auto across = [&](const Color* row) {
            return row[0].red * (1 - horizontal) + row[1].red * horizontal;
        };
        const float coverage = across(upper) * (1 - vertical) + across(lower) * vertical;
        const int reflectance = static_cast<int>(coverage * (k_buildingWindowReflectance * 256 / 255) + .5f);
        if (!reflectance)
        {
            return k_noColor;
        }
        // Composite the car over the paint before applying the glass reflectance to both.
        Color surface = car;
        if (!car.isFullyOpaque())
        {
            const Color* top = roadPaint.pixel(x, y);
            const Color* bottom = top + roadPaint.stride();
            if (top[0].alpha | top[1].alpha | bottom[0].alpha | bottom[1].alpha)
            {
                const int rightWeight = static_cast<int>(horizontal * 256);
                surface = top[0];
                surface.blend0256(top[1], rightWeight);
                Color below = bottom[0];
                below.blend0256(bottom[1], rightWeight);
                surface.blend0256(below, static_cast<int>(vertical * 256));
                Cpu::compositePixel(surface, car, 256);
            }
        }
        Color result = k_noColor;
        result.blend0256(surface, reflectance);
        return result;
    }

    struct ReflectionBand
    {
        const Bitmap& traffic;
        IntPoint origin;
        const Bitmap& mask;
        const Bitmap& roadPaint;
        Matrix3x2 toMask;
        IntRect area;
        int firstRow;
        Bitmap& reflection;
    };

    constexpr int k_reflectionTexelSize = 4;
    constexpr int k_reflectionRows = 12;

    void filterWindowReflection(const ReflectionBand& band)
    {
        const auto& [traffic, origin, mask, roadPaint, toMask, area, firstRow, reflection] = band;
        const int endRow = std::min(firstRow + k_reflectionRows, area.bottom);
        for (int y = firstRow; y < endRow; ++y)
        {
            Color* row = reflection.pixel(0, y - area.top);
            const Color* cars = traffic.pixel(area.left - origin.x, y - origin.y);
            for (int x = 0; x < area.width(); ++x)
            {
                const FloatPoint window = toMask.transform({ area.left + x + .5f, y + .5f });
                row[x] = windowReflection(mask, roadPaint, window, cars[x]);
            }
        }
    }

    // One extra texel on each side supplies the neighbors used by linear filtering.
    [[nodiscard]] IntRect reflectionBounds(const IntRect& area)
    {
        return Matrix3x2::Scale(1.0f / k_reflectionTexelSize).mapRect(area.toFloat()).inflated(1).roundedOut();
    }

    // A window can show road paint even when no vehicle passes its facade.
    [[nodiscard]] IntRect paintArea(const Bitmap& pixels)
    {
        const IntRect area = IntRect::FromSize(pixels.size());
        IntRect content{};
        for (int y = area.top; y < area.bottom; ++y)
        {
            const Color* row = pixels.pixel(0, y);
            int left = area.left;
            while (left < area.right && row[left].isTransparent())
            {
                ++left;
            }
            if (left == area.right)
            {
                continue;
            }
            int right = area.right;
            while (row[right - 1].isTransparent())
            {
                --right;
            }
            content.unionWith({ left, y, right, y + 1 });
        }
        return content;
    }

    void compositeReflection(const Bitmap& source, const IntPoint origin, const IntRect& bounds, const PixelView& target)
    {
        const IntRect clip = IntRect::intersection(bounds, target.clippedPixels());
        if (clip.empty())
        {
            return;
        }
        // Interpolate between texel centers, skipping blocks where all four samples are clear.
        constexpr int k_weightStep = 256 / k_reflectionTexelSize;
        for (int y = 0; y + 1 < source.height(); ++y)
        {
            const int top = origin.y + y * k_reflectionTexelSize + k_reflectionTexelSize / 2;
            const int first = std::max(top, clip.top);
            const int end = std::min(top + k_reflectionTexelSize, clip.bottom);
            if (first >= end)
            {
                continue;
            }
            const Color* upper = source.pixel(0, y);
            const Color* lower = upper + source.stride();
            for (int x = 0; x + 1 < source.width(); ++x)
            {
                if (!(upper[x].alpha | upper[x + 1].alpha | lower[x].alpha | lower[x + 1].alpha))
                {
                    continue;
                }
                const int left = origin.x + x * k_reflectionTexelSize + k_reflectionTexelSize / 2;
                const int start = std::max(left, clip.left);
                const int right = std::min(left + k_reflectionTexelSize, clip.right);
                if (start >= right)
                {
                    continue;
                }
                for (int row = first; row < end; ++row)
                {
                    Color leftColor = upper[x];
                    Color rightColor = upper[x + 1];
                    const int weight = (row - top) * k_weightStep + k_weightStep / 2;
                    leftColor.blend0256(lower[x], weight);
                    rightColor.blend0256(lower[x + 1], weight);
                    Color* destination = target.scanLineAbs({ start, row });
                    for (int column = start; column < right; ++column)
                    {
                        Color value = leftColor;
                        value.blend0256(rightColor, (column - left) * k_weightStep + k_weightStep / 2);
                        Cpu::addPixel(destination[column - start], value);
                    }
                }
            }
        }
    }

    Canvas& trafficBuffer(std::unique_ptr<Canvas>& buffer, const IntSize size)
    {
        if (!buffer)
        {
            buffer = std::make_unique<Canvas>(std::make_unique<Cpu::CpuBackend>(size));
            buffer->backend()->setTransparentBase(true);
        }
        else if (buffer->size() != size)
        {
            buffer->resize(size);
        }
        return *buffer;
    }

    void TrafficReflections::layoutWindows(const Avenue& avenue)
    {
        m_layoutSize = { avenue.frame.width, avenue.frame.height };
        m_facades.clear();
        const BridgeShadow bridge{ avenue };
        forEachBuilding(avenue, k_tunnelDepth, std::numeric_limits<float>::infinity(), [&](const Building& building) {
            const float middle = std::midpoint(building.back, building.front);
            const auto edge = std::ranges::upper_bound(k_buildingLayerEdges, middle);
            const std::size_t layer = bridge.reachesBuilding(building.back) ? 0
                : static_cast<std::size_t>(edge - k_buildingLayerEdges.begin() - 1);
            const float height = avenue.height - avenue.horizon;
            const float story = (height - building.roof) / building.heightInStories;
            const FloatRect panes = FloatRect::FromPoints(building.wallPoint(avenue, building.back, 0),
                building.wallPoint(avenue, building.front, height - k_shopFacadeFloors * story));
            m_facades.push_back({ building, layer, panes });
        });
    }

    void TrafficReflections::prepare(const Avenue& avenue, const SceneFrame& ground, const Traffic& traffic,
        const FloatPoint citySway, const Matrix3x2& device, const IntRect& clip)
    {
        if (m_layoutSize != FloatPoint{ avenue.frame.width, avenue.frame.height })
        {
            layoutWindows(avenue);
        }
        const auto placement = [&](const Facade& facade) {
            if (facade.layer == 0)
            {
                return device * ground.toCanvas;
            }
            const FloatPoint shift = citySway * ((k_horizonParallax + k_buildingDepths[facade.layer]) / avenue.scale);
            return device * avenue.frame.toCanvas * Matrix3x2::Translation(shift);
        };
        std::array<std::vector<ReflectionBand>, 2> bands;
        const MoonReflection moon{ avenue };
        spreadOverCores(2, [&](const int index) {
            const int side = index == 0 ? -1 : 1;
            IntRect visible{};
            for (Facade& facade : m_facades)
            {
                if (facade.building.side != side)
                {
                    continue;
                }
                facade.area = placement(facade).mapRect(facade.bounds).roundedOut();
                if (facade.area.intersectWith(clip))
                {
                    visible.unionWith(facade.area);
                }
            }
            if (visible.empty())
            {
                return;
            }
            // Keep the sampling grid fixed to the screen as the camera moves.
            const Matrix3x2 trafficScale = Matrix3x2::Scale(1.0f / k_reflectionTexelSize);
            const IntRect region = reflectionBounds(visible);
            const Matrix3x2 toTraffic = Matrix3x2::Translation(-region.topLeft().toFloat()) * trafficScale;
            const IntRect whole = IntRect::FromSize(region.dimensions());
            const Cpu::HeldRasterClip heldClip{};
            Canvas& canvas = trafficBuffer(m_canvases[index], whole.dimensions());
            canvas.beginPaint(nullptr, whole);
            const SceneFrame road = {
                canvas, ground.width, ground.height, ground.unit, toTraffic * device * ground.toCanvas
            };
            const std::vector<TrafficBatch> batches = projectTraffic(avenue, road, traffic, k_tunnelDepth,
                std::numeric_limits<float>::infinity(), false, true, side);
            PixelPath path;
            for (const TrafficBatch& batch : batches)
            {
                for (const ProjectedVehicle& item : batch.vehicles)
                {
                    const Vehicle& vehicle = traffic.lanes[item.view.lane][item.position];
                    const SceneFrame car = { canvas, road.width, road.height, road.unit, item.transform };
                    drawReflectedVehicle(avenue, car, item, vehicle, moon, path);
                }
            }
            Bitmap* pixels = nullptr;
            canvas.endPaint(nullptr, whole, pixels);

            const Matrix3x2 fromTraffic = toTraffic.inverse();
            for (Facade& facade : m_facades)
            {
                if (facade.building.side != side || facade.area.empty())
                {
                    continue;
                }
                const Matrix3x2 wall = placement(facade);
                const float detail = wall.getScaleFactor() > 1.5f * avenue.scale ? 2.5f : 1.0f;
                const FloatPoint extent = facade.bounds.dimensions();
                constexpr float k_maxMaskSide = 2048;
                const float scale = std::min(avenue.scale * detail / k_reflectionTexelSize,
                    k_maxMaskSide / std::max(extent.x, extent.y));
                const IntSize size = (extent * scale).rounded().componentMax({ 1, 1 }) + IntSize{ 2, 2 };
                const Matrix3x2 toMask = Matrix3x2::FromExtent(facade.bounds.topLeft(), extent,
                    FloatRect::FromSize(size.toFloat()).inflated(-1));
                if (facade.mask.size() != size)
                {
                    facade.mask = windowLayer(avenue, toMask, size, [&](const SceneFrame& frame) {
                        drawStreetWindowMask(avenue, frame, facade.building);
                    });
                    // The paint stays fixed on the wall as the camera moves.
                    facade.roadPaint = windowLayer(avenue, toMask, size, [&](const SceneFrame& frame) {
                        drawReflectedRoadMarks(avenue, frame, reflectRoadMarks(avenue, side));
                    });
                    const IntRect paint = paintArea(facade.roadPaint);
                    facade.paintBounds = paint.empty() ? FloatRect{} : toMask.inverse().mapRect(paint.toFloat().inflated(.5f));
                }
                IntRect occupied{};
                if (!facade.paintBounds.empty())
                {
                    occupied = IntRect::intersection(wall.mapRect(facade.paintBounds).roundedOut(), facade.area);
                }
                for (const TrafficBatch& batch : batches)
                {
                    IntRect bounds = fromTraffic.mapRect(batch.bounds.toFloat()).roundedOut();
                    if (bounds.intersectWith(facade.area))
                    {
                        occupied.unionWith(bounds);
                    }
                }
                facade.area = occupied;
                if (occupied.empty())
                {
                    continue;
                }
                const IntRect samples = reflectionBounds(occupied);
                facade.reflection.resize(samples.dimensions());
                const Matrix3x2 texelsToMask = toMask * wall.inverse() * Matrix3x2::Scale(k_reflectionTexelSize);
                for (int y = samples.top; y < samples.bottom; y += k_reflectionRows)
                {
                    bands[index].push_back({ *pixels, region.topLeft(), facade.mask, facade.roadPaint,
                        texelsToMask, samples, y, facade.reflection });
                }
            }
        });
        const int leftCount = static_cast<int>(bands.front().size());
        spreadOverCores(leftCount + static_cast<int>(bands.back().size()), [&](const int i) {
            filterWindowReflection(i < leftCount ? bands.front()[i] : bands.back()[i - leftCount]);
        });
    }

    void TrafficReflections::draw(Canvas& canvas, const std::size_t layer) const
    {
        const ScopedCanvasTransform devicePixels{ canvas };
        for (const Facade& facade : m_facades)
        {
            if (facade.layer == layer && !facade.area.empty())
            {
                const IntPoint origin = reflectionBounds(facade.area).topLeft() * k_reflectionTexelSize;
                if (canvas.backend()->type() == BackendType::Cpu)
                {
                    const PixelView target = canvas.backend()->stagingView(facade.area.toFloat());
                    compositeReflection(facade.reflection, origin, facade.area, target);
                    canvas.backend()->commitStagingView(target);
                }
                else
                {
                    const ScopedCanvasClip clip{ canvas, facade.area.toFloat() };
                    const ScopedCanvasTransform transform{ canvas, Matrix3x2::Translation(origin.toFloat())
                        * Matrix3x2::Scale(k_reflectionTexelSize) };
                    const FloatRect source = FloatRect::FromSize(facade.reflection.size().toFloat());
                    canvas.drawPixelView(facade.reflection.pixelView({}, source), 1, BlendMode::Additive);
                }
            }
        }
    }

    void paintTrafficBatch(TrafficBatch& batch, std::unique_ptr<Canvas>& buffer, const auto& draw)
    {
        const IntRect whole = IntRect::FromSize(batch.bounds.dimensions());
        const FloatPoint origin = batch.bounds.topLeft().toFloat();
        const Cpu::HeldRasterClip heldClip{};
        Canvas& canvas = trafficBuffer(buffer, whole.dimensions());
        canvas.beginPaint(nullptr, whole);
        // Keep lamp masks in screen coordinates for the pass after the bridge shadow.
        canvas.setTransform(Matrix3x2::Translation(-origin.x, -origin.y));
        draw(batch, canvas);
        Bitmap* pixels = nullptr;
        canvas.endPaint(nullptr, whole, pixels);
        batch.pixels = pixels->pixelView(origin);
    }

    void TrafficDrawing::draw(const Avenue& avenue, const SceneFrame& ground, WindowReflections& windowReflections,
        const Traffic& traffic, const float farDepth, const float nearDepth,
        std::vector<CarLamps>* deferredLamps, const std::function<void()>& drawBehind)
    {
        const float roadScale = avenue.roadHalfWidth / k_roadHalfWidth;
        const float slopeScale = k_layerAspect / avenue.roadHalfWidth;
        const float cameraHeight = (avenue.height - avenue.horizon) / roadScale;
        Canvas& surface = ground.canvas;
        const FloatRect clip = surface.clipBox();
        const BackendType backend = surface.backend()->type();
        const bool useRows = canPaintInRows(surface);
        const bool useBatches = useRows
            || (backend == BackendType::Direct2D && surface.transform() == Matrix3x2::Identity());
        // A vehicle can grow past the worker limit. Keep its source images until Direct2D takes them.
        const ReflectionScope sources{ backend == BackendType::Direct2D ? &windowReflections : nullptr };
        std::vector<TrafficBatch> batches = projectTraffic(avenue, ground, traffic, farDepth, nearDepth,
            deferredLamps != nullptr, useBatches);

        // Direct2D can draw a large close-up faster than it can be rasterized and uploaded.
        constexpr int k_vehiclePixelLimit = 128000;
        constexpr int k_batchPixelLimit = 256000;
        bool cacheBus = false;
        std::vector<TrafficBatch*> toPaint;
        for (TrafficBatch& batch : batches)
        {
            const IntSize size = batch.bounds.dimensions();
            const int limit = batch.vehicles.size() == 1 ? k_vehiclePixelLimit : k_batchPixelLimit;
            const bool useWorker = useRows || (useBatches && size.x * size.y <= limit);
            if (useWorker)
            {
                toPaint.push_back(&batch);
            }
            // Prepare each reflection on the calling thread. Workers only read the CPU layers.
            const BackendType target = useWorker ? BackendType::Cpu : backend;
            WindowReflections::Set& layers = target == BackendType::Cpu
                ? windowReflections.cpu : windowReflections.device;
            for (const ProjectedVehicle& item : batch.vehicles)
            {
                WindowReflections::Direction& direction = item.view.isApproaching ? layers.approaching : layers.receding;
                direction.paintSpill.prepare({ .bounds = FloatRect::FromSize(k_reflectionSize), .backend = target });
                const Vehicle& vehicle = traffic.lanes[item.view.lane][item.position];
                const float width = 2 * vehicle.halfWidth() * item.view.pixelsPerUnit;
                if (!vehicle.isMotorcycle && width > k_reflectionStartWidth)
                {
                    prepareReflections(direction, target, vehicle.isBus);
                    // Leave room for several frames of growth before Direct2D takes over the bus.
                    if (useWorker && backend == BackendType::Direct2D && vehicle.isBus && item.view.isApproaching
                        && batch.vehicles.size() == 1 && size.x * size.y >= 3 * k_vehiclePixelLimit / 4)
                    {
                        cacheBus = true;
                    }
                }
            }
        }

        if (cacheBus)
        {
            cacheBusReflection(surface, windowReflections);
        }

        constexpr float k_reflectance{ .34f };
        const MoonReflection moon{ avenue };
        const auto drawBatch = [&](TrafficBatch& batch, Canvas& canvas) {
            PixelPath path;
            const WindowReflections::Set& set = canvas.backend()->type() == BackendType::Cpu
                ? windowReflections.cpu : windowReflections.device;
            for (const auto& [i, transform, view, proximity, radius, reach, deferLamps] : batch.vehicles)
            {
                const bool approaching = view.isApproaching;
                const std::vector<Vehicle>& vehicles = traffic.lanes[view.lane];
                const Vehicle& vehicle = vehicles[i];
                const auto& [index, bus, depth, farBumper, lateral, hasVisibleBrakeLights, steering, turnSignal,
                    headlightFlash, isMotorcycle, riderSpeed, widthAxis, lean] = vehicle;
                SceneFrame car = { canvas, ground.width, ground.height, ground.unit, transform };
                // Lamps drawn after the tunnel's shade fade in across its solid share.
                const float lampPresence = deferredLamps
                    ? smoothStep(farDepth,
                        farDepth + (k_tunnelDepth - farDepth) * k_tunnelShadeSolidShare, depth)
                    : 1.0f;
                const CarProfile& profile = view.profile;
                const std::span<CarLamps> lampsBehind = batch.lamps;
                const AtmosphericHaze haze = avenue.streetHaze(depth);
                const VehicleMoonlight moonlight{ moon, avenue, vehicle, isMotorcycle ? 1 : 1 - haze.amount };
                const float offset = vehicle.lampOffset();
                const Color emission = lampEmission(haze, approaching, hasVisibleBrakeLights);
                // Mirror each lamp across the road before the body covers the top of its reflection.
                const float flash = approaching ? headlightFlash : 0.0f;
                const float intensity = hasVisibleBrakeLights ? 2.2f : 1 + 1.6f * flash;
                const Color reflectedLight = emission.withOpacity(k_reflectance * intensity * proximity * lampPresence);
                if (!isMotorcycle)
                {
                    forEachLamp(offset, [&](const float x) {
                        if (x * turnSignal <= 0)
                        {
                            car.drawGlow({ x, -k_lensY }, 5.0f, reflectedLight, 2.4f, BlendMode::Additive);
                        }
                    });
                }
                LampLight indicator{};
                SignalSpill signal{};
                if (turnSignal != 0)
                {
                    const Color amber = haze.glowing(haze.colors(k_turnSignalColor));
                    const float glowShare = isMotorcycle ? .65f : 1;
                    indicator = lampLight(amber, .645f * glowShare, lampPresence);
                    const float glow = glowShare * lampPresence;
                    signal.reflection = amber.withOpacity(1.75f * k_reflectance * proximity * glow);
                    signal.farGlow = amber.withOpacity(.48f * glow);
                    if (isMotorcycle)
                    {
                        indicator.lens = indicator.lens.faded(.85f);
                    }
                    else
                    {
                        const float x = turnSignal * (offset + k_turnSignalOffset);
                        car.drawGlow({ x, -k_lensY }, 4.65f, signal.reflection, 2.4f, BlendMode::Additive);
                        // The body hides the far indicator and leaves its glow around the corner.
                        const float farScale = 1 - view.taper;
                        const FloatPoint corner = view.farOffset + FloatPoint{ x, k_lensY } * farScale;
                        car.drawGlow(corner, 3.8f * farScale, signal.farGlow, 1, BlendMode::Additive);
                    }
                }
                const Color paint = vehiclePaint(avenue.theme, vehicle);
                FloatPoint lensScale = approaching ? profile.headlights : profile.taillights;
                const float lampScale = car.toCanvas.getScaleFactor();
                if (isMotorcycle)
                {
                    const MotorcycleProfile motorcycle = motorcycleProfile(index + index / k_driverSeedCount);
                    car.toCanvas = drawMotorcycle(car, view, motorcycle, vehicle, paint, reflectedLight, signal,
                        avenue, haze, moonlight, path, lampsBehind);
                    lensScale = approaching ? motorcycle.headlight : motorcycle.taillight;
                }
                else
                {
                    const WindowReflections::Direction& layers = approaching ? set.approaching : set.receding;
                    const FloatRect road = reflectionBounds(avenue, approaching ? -1 : 1);
                    const SceneFrame reflection = {
                        canvas, k_reflectionSize.x, k_reflectionSize.y, 1,
                        canvas.transform() * ground.toCanvas * Matrix3x2::FromExtent({}, k_reflectionSize, road)
                    };
                    const float laneX = laneCenter(avenue, view.lane);
                    const float laneScale = avenue.laneScale(depth);
                    const float projectedLane = lateral * laneScale + avenue.roadCenterX(depth) / depth;
                    const float laneOffset = (projectedLane - laneX) * slopeScale;
                    const float paneOffset = std::midpoint(k_carSideSillOffset, profile.roofHalfWidth + .1f);
                    const float paneX = projectedLane + view.visibleSide * paneOffset * roadScale * laneScale;
                    const SceneFrame sideGlass = bus
                        ? reflection.within(Matrix3x2::Translation(busSideOffset(view, laneOffset, cameraHeight), 0))
                        : carSideReflection(reflection, paneX * slopeScale, approaching);
                    const SceneFrame endGlass = bus
                        ? busEndReflection(car, view, (lateral - laneX) / roadScale, cameraHeight)
                        : reflection;
                    drawVehicle(car, vehicle, view, layers, reflection, endGlass, sideGlass, paint, avenue, haze,
                        moonlight, path, lampsBehind);
                    if (bus)
                    {
                        lensScale = approaching ? view.bus.headlights : view.bus.taillights;
                    }
                    if (!approaching)
                    {
                        // A bike alongside the car leaves the next driver's headlights in view.
                        for (std::size_t next = i + 1; next < vehicles.size(); ++next)
                        {
                            const Vehicle& follower = vehicles[next];
                            if (follower.farBumper > vehicle.depth)
                            {
                                lightRearPanel(car, vehicle, view, follower, avenue.theme, haze, roadScale, path);
                            }
                            if (!follower.isMotorcycle)
                            {
                                break;
                            }
                        }
                    }
                }
                const float distance = 1 - proximity;
                const float haloRadius = radius * lampScale;
                const FloatRect bounds = FloatRect::FromPoints(car.toCanvas.transform({ -offset, k_lensY }),
                    car.toCanvas.transform({ offset, k_lensY })).inflated(reach * lampScale);
                if (!clip.intersects(bounds))
                {
                    continue;
                }
                const CarLamps lamps = {
                    { deferLamps ? surface : canvas, car.width, car.height, car.unit, car.toCanvas },
                    offset, distance, approaching, emission, haloRadius, bounds, lampPresence, {}, turnSignal,
                    indicator.halo, indicator.lens, flash, lensScale
                };
                // Only lights under the bridge shadow need a second pass.
                if (deferLamps)
                {
                    batch.lamps.push_back(lamps);
                }
                else
                {
                    lamps.draw();
                }
            }
        };
        if (m_surfaceSize != surface.size())
        {
            m_canvases.clear();
            m_surfaceSize = surface.size();
        }
        const auto paintBatches = [&]() {
            if (toPaint.empty())
            {
                return;
            }
            // Start the largest jobs first. The same buffers then serve the largest vehicles
            // even as they enter and leave the frame in different lanes.
            std::ranges::sort(toPaint, std::greater{}, [](const TrafficBatch* batch) {
                return batch->bounds.width() * batch->bounds.height();
            });
            if (m_canvases.size() < toPaint.size())
            {
                m_canvases.resize(toPaint.size());
            }
            spreadOverCores(static_cast<int>(toPaint.size()), [&](const int i) {
                paintTrafficBatch(*toPaint[i], m_canvases[i], drawBatch);
            });
        };
        // Workers paint the vehicles into their own canvases while the caller draws the road.
        if (drawBehind && !toPaint.empty())
        {
            const auto paintCpuBatches = [&]() {
                // The scene's thread limit is local to the calling thread.
                constexpr int k_vehicleThreads = 8;
                const auto limit = limitSpreadOverCores(k_vehicleThreads);
                paintBatches();
            };
            std::future<void> painting = useRows ? std::async(paintCpuBatches) : std::async(paintBatches);
            drawBehind();
            painting.get();
        }
        else
        {
            if (drawBehind)
            {
                drawBehind();
            }
            paintBatches();
        }
        // Workers finish out of order. Composite their batches from far to near.
        std::vector<PixelView> views;
        if (useRows)
        {
            views.reserve(batches.size());
        }
        for (TrafficBatch& batch : batches)
        {
            if (useRows)
            {
                views.push_back(*batch.pixels);
            }
            else if (!batch.pixels)
            {
                drawBatch(batch, surface);
            }
            else
            {
                surface.drawPixelView(*batch.pixels);
            }
            if (deferredLamps)
            {
                for (CarLamps& lamps : batch.lamps)
                {
                    deferredLamps->push_back(std::move(lamps));
                }
            }
        }
        if (!views.empty())
        {
            surface.drawPixelViews(views);
        }
        if (!useRows)
        {
            m_canvases.clear();
        }
    }
}
