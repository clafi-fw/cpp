module ClaFi.PathArt.ClockworkScene;

import ClaFi.PathArt.EscapementSprite;
import ClaFi.PathArt.GearSprite;
import ClaFi.PathArt.Scene;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.PathArt.SceneLayer;
import ClaFi.PathArt.SteamEffect;
import ClaFi.Core.DomEngine_Dt;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    using namespace ::ClaFi::Graphics;

    namespace ClockworkColors
    {
        constexpr Color BackTop{ 0xFF20160F };
        constexpr Color BackBottom{ 0xFF2E2017 };
        constexpr Color PlateLight{ 0xFF3E2D1E };
        constexpr Color PlateShade{ 0xFF22170F };
        constexpr Color PlateRim{ 0x8CA5793A };
        constexpr Color Rivet{ 0xFFB88A42 };
        constexpr Color Lamp{ 0xFFFFB85C };
        constexpr Color Shadow{ 0xFF0A0603 };
        constexpr Color BobShade{ 0xFF7D5418 };
        constexpr Color BobFaceLight{ 0xFFE9BF5C };
        constexpr Color Pallet{ 0xFFC63B52 };
        constexpr Color SteelLight{ 0xFFDFE5EA };
        constexpr Color SteelShade{ 0xFF6B7580 };
        constexpr Color PipeLight{ 0xFFF0A273 };
        constexpr Color PipeShade{ 0xFF7A3618 };
        constexpr Color FlangeLight{ 0xFFE5B25A };
        constexpr Color Valve{ 0xFFB8433A };
        constexpr Color Steam{ 0xFFECE6DA };
        constexpr Color WebSilk{ 0xFFDCCFB9 };
        constexpr Color SpiderShell{ 0xFF293740 };
        constexpr Color SpiderShellLight{ 0xFF74868A };
        constexpr Color SpiderLeg{ 0xFFE0B98D };
        constexpr Color GaugeRimLight{ 0xFFF0C766 };
        constexpr Color GaugeFace{ 0xFFF3EAD6 };
        constexpr Color GaugeInk{ 0xFF3A2A1C };
        constexpr Color Needle{ 0xFF1D1A17 };
    }

    namespace
    {
        constexpr float k_degree{ ::ClaFi::Graphics::radiansOf(1.0f) };
        // Swings of the pendulum per cycle; each crossing of the middle releases one tooth.
        constexpr float k_swingsPerCycle{ 20.0f };
        constexpr GearMetal k_brass{ Color{ 0xFFF0C766 }, Color{ 0xFF8C6223 } };
        constexpr GearMetal k_brassBehind{ Color{ 0xFFC4943F }, Color{ 0xFF5E4015 } };
        constexpr GearMetal k_copper{ Color{ 0xFFE39A6A }, Color{ 0xFF7D3B1C } };
        constexpr GearMetal k_steel{ ClockworkColors::SteelLight, ClockworkColors::SteelShade };
        constexpr float k_valveHeight{ 510.0f };
        constexpr float k_pipeRadius{ 9.0f };
        constexpr FloatPoint k_safetyOutlet{ 13.0f, 0.0f };
        constexpr float k_spiderStartsClimbing{ 0.025f };
        constexpr float k_spiderLosesGrip{ 0.755f };
        constexpr float k_spiderApex{ k_spiderLosesGrip + 0.0125f };
        constexpr float k_silkBreak{ 0.855f };
        constexpr float k_spiderLands{ 0.895f };
        constexpr float k_spiderRecovers{ k_spiderLands + 0.018f };
        constexpr float k_gaugeLowDegrees{ -215.0f };
        constexpr float k_gaugeHighDegrees{ 35.0f };

        struct SafetyValveRelease
        {
            float openingPhase{};
            float scale{};

            [[nodiscard]] constexpr float ageAt(const float phase) const
            {
                return (phase - openingPhase) / (0.0475f * scale);
            }
        };

        constexpr SafetyValveRelease k_topBurst{ k_spiderLosesGrip, 1.0f };

        struct SafetyValveState
        {
            SafetyValveRelease release{ k_topBurst };
            float pressureChange{};
        };

        [[nodiscard]] SafetyValveState safetyValveAt(const SceneTime time)
        {
            const float phase = time.cycleTime;
            SafetyValveState state;
            state.pressureChange = 0.55f * (phase - smoothStep(0.0f, 0.24f, k_topBurst.ageAt(phase)));

            // Seeking to a frame must give the gauge and the outlet the same release history.
            std::minstd_rand random{ 9871u + 2654435761u * static_cast<std::uint32_t>(time.cyclesPassed) };
            const auto randomFraction = [&random]() {
                return static_cast<float>(random()) / static_cast<float>(std::minstd_rand::max());
            };
            const auto nextGap = [&randomFraction]() {
                return std::lerp(0.033f, 0.215f, randomFraction());
            };
            for (float opening = nextGap(); opening < 0.975f; opening += nextGap())
            {
                if (std::abs(opening - k_topBurst.openingPhase) < 0.05f)
                    continue;
                const SafetyValveRelease puff = { opening, std::lerp(0.31f, 0.46f, randomFraction()) };
                const float age = puff.ageAt(phase);
                const float pressureDrop = 0.29f * puff.scale * puff.scale;
                state.pressureChange += pressureDrop * (phase - smoothStep(0.0f, 0.24f, age));
                if (age >= 0.0f && age < 0.7f)
                    state.release = puff;
            }
            return state;
        }

        // How large the movement is drawn, and the point its parts are placed about.
        struct Movement
        {
            float size{};
            FloatPoint center{};
        };

        // Where the pipes lie on the plate, and the valve and the gauge on them.
        struct Pipework
        {
            float pipeY{};
            float pipeX{};
            float valveX{};
            FloatPoint gauge{};
            float gaugeRadius{};
        };

        struct SpiderPose
        {
            FloatPoint position{};
            float turns{};
            float stride{};
            float legSpread{};
        };

        // A narrow frame draws the movement smaller rather than cut it.
        [[nodiscard]] Movement movementIn(const SceneFrame&);
        // The pipework of a movement drawn at `size` about `center`.
        [[nodiscard]] Pipework pipeworkOf(FloatPoint center, float size);
        // The point `distance` from the middle of the gauge, `degrees` round from three o'clock.
        [[nodiscard]] FloatPoint onDial(const Pipework&, float degrees, float distance);
        void drawCornerWeb(const SceneFrame&);
        [[nodiscard]] SceneFrame uprightPipeFrame(const SceneFrame&, const Pipework&, float size);
        [[nodiscard]] SpiderPose spiderAt(float phase);
        void drawSpider(const SceneFrame&, float stride, float legSpread, float eyeWidening);
        void drawSpiderSilk(const SceneFrame&, const Matrix3x2& spider, float phase);
        void drawSpiderAtValve(const SceneFrame&, float phase, const SafetyValveRelease& release);
    }

    void ClockworkScene::prepare(const SceneParams& params)
    {
        m_plate.prepare(params);
        m_pipes.prepare(params);
    }

    // Every gear turns a whole number of teeth and of spokes in a cycle, so the train ends the
    // cycle where it began. See PathArt#clockworkscene
    void ClockworkScene::draw(Canvas& canvas, const FloatRect& bounds, const SceneTime time)
    {
        const SceneFrame frame = SceneFrame::FromBounds(canvas, bounds);
        const Movement movement = movementIn(frame);
        const float size = movement.size;
        const FloatPoint center = movement.center;

        m_plate.draw(frame);

        const float toothSize = 6.2f * size;
        const FloatPoint escapeCenter = center + FloatPoint{ -230.0f * size, -60.0f * size };
        const EscapementPose escapement = escapementAt(escapeCenter, size,
            k_swingsPerCycle * time.cycleTime);
        drawPendulum(frame, escapement);

        const Gear escapeGear = {
            .teeth = 30,
            .center = escapeCenter,
            .phase = escapement.wheelPhase,
            .spokes = 5,
            .metal = k_brass,
            .pitchRadius = 30.0f * toothSize * 0.5f
        };
        const Gear second = meshWith(escapeGear, 12, 20.0f * k_degree, 0, k_copper, toothSize);
        const Gear third = meshWith(second, 36, -32.0f * k_degree, 6, k_brass, toothSize);
        const Gear pinion = {
            .teeth = 12,
            .center = third.center,
            .phase = third.phase,
            .spokes = 0,
            .metal = k_steel,
            .pitchRadius = 12.0f * toothSize * 0.5f
        };
        const Gear great = meshWith(pinion, 40, 80.0f * k_degree, 8, k_brassBehind, toothSize);
        const Gear fifth = meshWith(great, 20, 12.0f * k_degree, 5, k_copper, toothSize);
        const Gear sixth = meshWith(fifth, 15, -62.0f * k_degree, 3, k_brass, toothSize);

        // Each gear casts a soft shadow on whatever stands behind it.
        for (const Gear* gear : { &great, &third, &escapeGear, &second, &fifth, &sixth })
        {
            drawGlow(frame, gear->center + FloatPoint{ 7.0f * size, 9.0f * size },
                gear->pitchRadius * 1.12f, ClockworkColors::Shadow.withOpacity(0.55f));
            drawGear(frame, *gear, toothSize);
        }
        drawGlow(frame, pinion.center + FloatPoint{ 5.0f * size, 6.0f * size },
            pinion.pitchRadius * 1.2f, ClockworkColors::Shadow.withOpacity(0.6f));
        drawGear(frame, pinion, toothSize);
        drawGlow(frame, escapeCenter + FloatPoint{ 5.0f * size, 6.0f * size }, 66.0f * size,
            ClockworkColors::Shadow.withOpacity(0.5f));
        drawEscapement(frame, escapement);
        m_pipes.draw(frame);
        const SafetyValveState safetyValve = safetyValveAt(time);
        drawSteamAndNeedle(frame, center, size, time.cycleTime, safetyValve.pressureChange);
        drawSpiderAtValve(uprightPipeFrame(frame, pipeworkOf(center, size), size), time.cycleTime,
            safetyValve.release);
    }

    SceneBenchmark ClockworkScene::benchmark() const
    {
        // The full safety-valve burst lifts the spider, then its silk breaks over the moving gears.
        static constexpr std::array moments{ 40.0 * k_spiderLosesGrip, 40.0 * k_silkBreak };
        return { moments, std::make_unique<ClockworkScene>() };
    }

    void ClockworkScene::drawIcon(Canvas& canvas, const FloatRect& bounds) const
    {
        constexpr float k_figureSpan{ 525.0f };
        const SceneFrame frame = SceneFrame::Spanning(canvas, bounds, k_figureSpan);
        const float unit = frame.unit;
        const float toothSize = 22.0f * unit;
        const Gear driver = {
            .teeth = 14,
            .center = FloatPoint{ frame.width * 0.5f, frame.height * 0.5f }
                + FloatPoint{ -52.0f, 65.0f } * unit,
            .phase = 0.1f,
            .spokes = 5,
            .metal = k_brass,
            .pitchRadius = 175.0f * unit
        };
        const Gear driven = meshWith(driver, 9, -0.85f, 4, k_copper, toothSize);
        drawGear(frame, driver, toothSize);
        drawGear(frame, driven, toothSize);
    }

    Dom::Dt::Section ClockworkScene::viewSchema()
    {
        return { L"Clockwork", playbackSchema() };
    }

    SceneReadoutColors ClockworkScene::readoutColors() const
    {
        return {
            .field = ClockworkColors::Shadow,
            .series = ClockworkColors::Lamp
        };
    }

    void ClockworkScene::drawPlate(const SceneFrame& frame)
    {
        const float unit = frame.unit;
        const float width = frame.width;
        const float height = frame.height;
        fillBox(frame, { 0.0f, 0.0f, width, height },
            LinearGradient::Simple({ 0.0f, 0.0f }, { width, height }, ClockworkColors::BackTop,
                ClockworkColors::BackBottom));
        const float inset = 14.0f * unit;
        PixelPath plate;
        const float corner = 14.0f * unit;
        plate.drawRoundedRect(FloatRect{ inset, inset, width - inset, height - inset }, corner,
            corner);
        fillShape(frame, plate, LinearGradient::Simple({ 0.0f, 0.0f }, { width * 0.3f, height },
            ClockworkColors::PlateLight, ClockworkColors::PlateShade));
        strokeShape(frame, plate, SolidColor{ ClockworkColors::PlateRim }, 2.0f * unit);
        drawCornerWeb(frame.within(Matrix3x2::Translation(inset, inset) * Matrix3x2::Scale(unit)));

        ScatteredShapes rivets{ frame, SolidColor{ ClockworkColors::Rivet } };
        const float rivetRadius = 3.4f * unit;
        for (float x = inset + 22.0f * unit; x < width - inset - 10.0f * unit; x += 52.0f * unit)
        {
            rivets.next().addCubicEllipse({ x, inset + 10.0f * unit }, rivetRadius, rivetRadius);
            rivets.next().addCubicEllipse({ x, height - inset - 10.0f * unit }, rivetRadius,
                rivetRadius);
        }
        for (float y = inset + 62.0f * unit; y < height - inset - 40.0f * unit; y += 52.0f * unit)
        {
            rivets.next().addCubicEllipse({ inset + 10.0f * unit, y }, rivetRadius, rivetRadius);
            rivets.next().addCubicEllipse({ width - inset - 10.0f * unit, y }, rivetRadius,
                rivetRadius);
        }
        rivets.draw();
        const Movement movement = movementIn(frame);
        const FloatPoint lampAt = movement.center
            - FloatPoint{ 260.0f * movement.size, 260.0f * movement.size };
        drawGlow(frame, lampAt, 420.0f * unit, ClockworkColors::Lamp.withOpacity(0.16f));
    }

    void ClockworkScene::drawPipes(const SceneFrame& frame)
    {
        const FloatRect valveBody{ -7.0f, -6.0f, 7.0f, 4.0f };
        const Movement movement = movementIn(frame);
        const float size = movement.size;
        const Pipework pipework = pipeworkOf(movement.center, size);
        const float inset = 14.0f * frame.unit;
        const float pipeY = pipework.pipeY;
        const float pipeX = pipework.pipeX;
        // A pipe is lit across its width, from `lit` to `shaded`.
        const auto pipeMetal = [](FloatPoint lit, FloatPoint shaded) {
            return LinearGradient::Simple(lit, shaded, ClockworkColors::PipeLight,
                ClockworkColors::PipeShade);
        };
        const FloatPoint gauge = pipework.gauge;
        const float gaugeRadius = pipework.gaugeRadius;
        const float branchHalf = 6.0f * size;
        drawSegment(frame, gauge + FloatPoint{ gaugeRadius, 0.0f }, { pipeX, gauge.y },
            pipeMetal({ 0.0f, gauge.y - branchHalf }, { 0.0f, gauge.y + branchHalf }),
            2.0f * branchHalf, StrokeCap::Butt);

        const float pipeHalf = k_pipeRadius * size;
        const float rightEnd = frame.width - inset;
        drawSegment(frame, { inset, pipeY }, { rightEnd, pipeY },
            pipeMetal({ 0.0f, pipeY - pipeHalf }, { 0.0f, pipeY + pipeHalf }), 2.0f * pipeHalf,
            StrokeCap::Butt);
        const float pipeTop = pipeY - (k_valveHeight - valveBody.bottom) * size;
        drawSegment(frame, { pipeX, pipeY + pipeHalf }, { pipeX, pipeTop },
            pipeMetal({ pipeX - pipeHalf, 0.0f }, { pipeX + pipeHalf, 0.0f }), 2.0f * pipeHalf,
            StrokeCap::Butt);
        const FloatPoint junction = { pipeX, pipeY };
        const FloatPoint junctionCorner = { 14.0f * size, 14.0f * size };
        fillDisc(frame, junction, 14.0f * size,
            pipeMetal(junction - junctionCorner, junction + junctionCorner));
        const SceneFrame upright = uprightPipeFrame(frame, pipework, size);
        const LinearGradient brass = LinearGradient::Simple({ -9.0f, 0.0f }, { 12.0f, 0.0f },
            ClockworkColors::FlangeLight, ClockworkColors::BobShade);
        const float ringTop = valveBody.bottom + 6.0f;
        fillRoundedBox(upright, { -12.0f, ringTop, 12.0f, ringTop + 8.0f }, 2.0f, brass);
        drawSegment(upright, {}, k_safetyOutlet, brass, 6.0f, StrokeCap::Butt);
        drawSegment(upright, k_safetyOutlet - FloatPoint{ 0.0f, 3.5f },
            k_safetyOutlet + FloatPoint{ 0.0f, 3.5f }, SolidColor{ ClockworkColors::FlangeLight },
            2.5f);
        fillBox(upright, valveBody, SolidColor{ ClockworkColors::SteelShade });
        const float flangeHalf = 13.0f * size;
        const LinearGradient flangeMetal = LinearGradient::Simple({ 0.0f, pipeY - flangeHalf },
            { 0.0f, pipeY + flangeHalf }, ClockworkColors::FlangeLight, ClockworkColors::BobShade);
        for (const float flangeX : { movement.center.x - 330.0f * size,
            movement.center.x - 60.0f * size, movement.center.x + 230.0f * size,
            rightEnd - 4.0f * size })
        {
            const FloatRect flange = {
                flangeX - 4.0f * size,
                pipeY - flangeHalf,
                flangeX + 4.0f * size,
                pipeY + flangeHalf
            };
            fillBox(frame, flange, flangeMetal);
        }

        const float valveX = pipework.valveX;
        const FloatRect valve = {
            valveX - 7.0f * size,
            pipeY - 26.0f * size,
            valveX + 7.0f * size,
            pipeY - 8.0f * size
        };
        fillBox(frame, valve, LinearGradient::Simple({ 0.0f, pipeY - 28.0f * size },
            { 0.0f, pipeY }, ClockworkColors::BobFaceLight, ClockworkColors::BobShade));
        drawSegment(frame, { valveX - 16.0f * size, pipeY - 30.0f * size },
            { valveX + 16.0f * size, pipeY - 30.0f * size },
            SolidColor{ ClockworkColors::Valve }, 5.0f * size);

        const FloatPoint gaugeCorner = { gaugeRadius, gaugeRadius };
        fillDisc(frame, gauge, gaugeRadius + 6.0f * size,
            LinearGradient::Simple(gauge - gaugeCorner, gauge + gaugeCorner,
            ClockworkColors::GaugeRimLight, ClockworkColors::BobShade));
        fillDisc(frame, gauge, gaugeRadius, SolidColor{ ClockworkColors::GaugeFace });
        PixelPath ticks;
        for (int i = 0; i <= 10; ++i)
        {
            const float degrees = std::lerp(k_gaugeLowDegrees, k_gaugeHighDegrees,
                static_cast<float>(i) / 10.0f);
            ticks.moveTo(onDial(pipework, degrees, gaugeRadius * (i % 5 == 0 ? 0.7f : 0.8f)));
            ticks.lineTo(onDial(pipework, degrees, gaugeRadius * 0.9f));
        }
        strokeShape(frame, ticks, SolidColor{ ClockworkColors::GaugeInk }, 1.5f * size,
            StrokeCap::Butt);
        const float redRadius = gaugeRadius * 0.86f;
        PixelPath redZone;
        redZone.moveTo(onDial(pipework, 10.0f, redRadius));
        redZone.arcTo({ redRadius, redRadius }, 0.0f, ArcSize::Small, ArcSweep::Clockwise,
            onDial(pipework, k_gaugeHighDegrees, redRadius));
        strokeShape(frame, redZone, SolidColor{ ClockworkColors::Pallet }, 4.0f * size,
            StrokeCap::Butt);
    }

    // Both are laid over the pipes kept whole, the steam after the gauge as well: it never
    // reaches so far.
    void ClockworkScene::drawSteamAndNeedle(const SceneFrame& frame, const FloatPoint center,
        const float size, const float cycleTime, const float safetyPressureChange)
    {
        const Pipework pipework = pipeworkOf(center, size);
        // The valve lets off steam four times a cycle, each burst a dozen puffs.
        const float lowerBurstAge = fractionalPart(cycleTime * 4.0f);
        drawSteam(frame, SteamBurst{
            .vent = { pipework.valveX, pipework.pipeY - 34.0f * size },
            .size = size,
            .time = lowerBurstAge,
            .color = ClockworkColors::Steam
        });

        // Over a full cycle, the pressure gained equals the pressure lost through both valves.
        const float pressure = 0.60f + safetyPressureChange
            + 0.26f * (lowerBurstAge - smoothStep(0.0f, 0.24f, lowerBurstAge));
        const float degrees = std::lerp(k_gaugeLowDegrees, k_gaugeHighDegrees,
            std::clamp(pressure, 0.0f, 1.0f));
        drawSegment(frame, pipework.gauge,
            onDial(pipework, degrees, pipework.gaugeRadius * 0.82f),
            SolidColor{ ClockworkColors::Needle }, 2.4f * size);
        fillDisc(frame, pipework.gauge, 4.0f * size, SolidColor{ ClockworkColors::GaugeInk });
    }

    namespace
    {
        Movement movementIn(const SceneFrame& frame)
        {
            const float size = std::min(frame.unit, frame.width / 920.0f);
            return {
                size,
                { frame.width * 0.5f - 20.0f * size, frame.height * 0.5f }
            };
        }

        Pipework pipeworkOf(const FloatPoint center, const float size)
        {
            const float pipeX = center.x + 372.0f * size;
            return {
                .pipeY = center.y + 262.0f * size,
                .pipeX = pipeX,
                .valveX = center.x + 130.0f * size,
                .gauge = { pipeX - 72.0f * size, center.y - 196.0f * size },
                .gaugeRadius = 40.0f * size
            };
        }

        FloatPoint onDial(const Pipework& pipework, const float degrees, const float distance)
        {
            const float angle = degrees * k_degree;
            return pipework.gauge + FloatPoint{ std::cos(angle), std::sin(angle) } * distance;
        }

        void drawCornerWeb(const SceneFrame& frame)
        {
            constexpr FloatPoint k_hub{ 39.0f, 34.0f };
            // The first five points carry the free edge between the top and left rivets.
            constexpr std::array<FloatPoint, 11> k_anchors{ {
                { 178.0f, 10.0f }, { 116.0f, 36.0f }, { 78.0f, 59.0f }, { 46.0f, 84.0f },
                { 10.0f, 114.0f }, { 10.0f, 62.0f }, { 0.0f, 34.0f }, { 4.0f, 4.0f },
                { 22.0f, 10.0f }, { 60.0f, 0.0f }, { 108.0f, 0.0f }
            } };
            const auto joinWithSilk = [&](PixelPath& path, FloatPoint from, FloatPoint to) {
                const FloatPoint middle = (from + to) * 0.5f;
                path.quadTo(middle + (k_hub - middle) * 0.12f, to);
            };
            PixelPath supports;
            for (const FloatPoint anchor : k_anchors)
            {
                supports.moveTo(k_hub);
                supports.lineTo(anchor);
            }
            supports.moveTo(k_anchors.front());
            for (std::size_t i = 1; i <= 4; ++i)
                joinWithSilk(supports, k_anchors[i - 1], k_anchors[i]);
            strokeShape(frame, supports, SolidColor{ ClockworkColors::WebSilk.withOpacity(0.66f) },
                1.0f);

            constexpr std::size_t k_crossings{ 5 * k_anchors.size() };
            PixelPath spiral;
            FloatPoint previous = k_hub + (k_anchors.front() - k_hub) * 0.08f;
            spiral.moveTo(previous);
            for (std::size_t i = 1; i <= k_crossings; ++i)
            {
                const float progress = static_cast<float>(i) / static_cast<float>(k_crossings);
                const float radius = 0.08f + progress * (0.49f + 0.28f * progress);
                const FloatPoint point = k_hub + (k_anchors[i % k_anchors.size()] - k_hub) * radius;
                joinWithSilk(spiral, previous, point);
                previous = point;
            }
            strokeShape(frame, spiral, SolidColor{ ClockworkColors::WebSilk.withOpacity(0.56f) },
                0.85f);
        }

        SceneFrame uprightPipeFrame(const SceneFrame& frame, const Pipework& pipework,
            const float size)
        {
            return frame.within(Matrix3x2::Translation(pipework.pipeX,
                pipework.pipeY - k_valveHeight * size) * Matrix3x2::Scale(size));
        }

        SpiderPose spiderAt(const float phase)
        {
            constexpr float k_baseX{ 3.0f };
            constexpr float k_landingY{ k_valveHeight - k_pipeRadius - 14.0f };
            constexpr FloatPoint k_apex{ 52.0f, -17.0f };
            constexpr float k_swingWidth{ 10.0f };
            constexpr FloatPoint k_breakPoint{
                k_apex.x - k_swingWidth, std::lerp(k_safetyOutlet.y, k_landingY, 1.0f / 3.0f)
            };
            if (phase < k_spiderLosesGrip)
            {
                const float climb = std::max(0.0f, phase - k_spiderStartsClimbing)
                    / (k_spiderLosesGrip - k_spiderStartsClimbing);
                const float stride = std::sin(k_2Pi * 34.0f * climb);
                const float climbX = std::lerp(k_baseX, k_safetyOutlet.x,
                    smoothStep(0.95f, 1.0f, climb));
                return {
                    .position = { climbX + 0.8f * stride,
                        std::lerp(k_landingY, k_safetyOutlet.y, climb) },
                    .turns = 0.008f * stride,
                    .stride = stride
                };
            }
            if (phase < k_spiderApex)
            {
                const float kick = (phase - k_spiderLosesGrip) / (k_spiderApex - k_spiderLosesGrip);
                const float push = kick * (2.0f - kick);
                return {
                    .position = k_safetyOutlet + (k_apex - k_safetyOutlet) * push,
                    .turns = 0.26f * kick,
                    .legSpread = kick
                };
            }
            if (phase < k_silkBreak)
            {
                const float swing = (phase - k_spiderApex) / (k_silkBreak - k_spiderApex);
                const float arc = 0.75f * k_2Pi * swing;
                return {
                    .position = { k_breakPoint.x + k_swingWidth * std::cos(arc),
                        std::lerp(k_apex.y, k_breakPoint.y, swing * swing) },
                    .turns = std::lerp(0.26f, 0.5f, smoothStep(0.0f, 0.5f, swing))
                        + 0.04f * std::sin(2.0f * arc),
                    .legSpread = 1.0f
                };
            }

            // Carry the swing's velocity into free fall, in units per remaining flight time.
            constexpr float k_flightRatio{ (k_spiderLands - k_silkBreak)
                / (k_silkBreak - k_spiderApex) };
            constexpr FloatPoint k_breakVelocity{
                0.75f * k_2Pi * k_swingWidth * k_flightRatio,
                2.0f * (k_breakPoint.y - k_apex.y) * k_flightRatio
            };
            if (phase < k_spiderLands)
            {
                const float fall = (phase - k_silkBreak) / (k_spiderLands - k_silkBreak);
                constexpr float k_gravityDrop{ k_landingY - k_breakPoint.y - k_breakVelocity.y };
                return {
                    .position = k_breakPoint + k_breakVelocity * fall
                        + FloatPoint{ 0.0f, k_gravityDrop * fall * fall },
                    .turns = 0.5f + fall * (0.35f + 0.58f * fall),
                    .stride = std::sin(3.0f * k_2Pi * fall),
                    .legSpread = 1.0f
                };
            }
            const float bounce = std::min((phase - k_spiderLands) / 0.01f, 1.0f);
            const float recover = smoothStep(k_spiderLands, k_spiderRecovers, phase);
            const float walk = smoothStep(k_spiderLands + 0.025f, 0.99f, phase);
            return {
                .position = { std::lerp(k_breakPoint.x + k_breakVelocity.x, k_baseX, walk),
                    k_landingY - 30.0f * bounce * (1.0f - bounce) },
                .turns = std::lerp(1.43f, 1.75f, recover)
                    + 0.25f * smoothStep(0.975f, 1.0f, phase),
                .stride = std::sin(4.0f * k_2Pi * walk),
                .legSpread = 1.0f - recover
            };
        }

        void drawSpider(const SceneFrame& frame, const float stride, const float legSpread,
            const float eyeWidening)
        {
            PixelPath legs;
            for (const float side : { -1.0f, 1.0f })
            {
                for (int i = 0; i < 4; ++i)
                {
                    const float row = static_cast<float>(i);
                    const float step = (i % 2 == 0 ? side : -side) * stride;
                    const float reach = 14.5f - std::abs(row - 1.5f) + 2.5f * legSpread;
                    legs.moveTo(side * 2.5f, -4.0f + row * 2.0f);
                    legs.lineTo(side * (reach - 4.0f), -12.5f + row * 5.6f + step);
                    legs.lineTo(side * reach, -14.0f + row * 9.0f + 3.0f * step);
                }
            }
            strokeShape(frame, legs, SolidColor{ ClockworkColors::Shadow }, 2.8f);
            strokeShape(frame, legs, SolidColor{ ClockworkColors::SpiderLeg }, 1.35f);
            fillOval(frame, { 0.0f, 4.0f }, 6.5f, 8.0f, LinearGradient::Simple(
                { -4.0f, -2.0f }, { 4.0f, 8.0f }, ClockworkColors::SpiderShellLight,
                ClockworkColors::SpiderShell));
            PixelPath marking;
            marking.moveTo(-3.5f, 3.0f);
            marking.quadTo({ 0.0f, 7.5f }, { 3.5f, 3.0f });
            strokeShape(frame, marking, SolidColor{ ClockworkColors::FlangeLight }, 1.4f);
            fillOval(frame, { 0.0f, -4.5f }, 5.1f, 4.8f,
                SolidColor{ ClockworkColors::SpiderShell });
            const float eyeRadius = std::lerp(1.25f, 3.0f, eyeWidening);
            const float eyeOffset = std::lerp(2.0f, 3.2f, eyeWidening);
            for (const float side : { -1.0f, 1.0f })
            {
                const FloatPoint eye{ side * eyeOffset, -6.5f - eyeWidening };
                fillDisc(frame, eye, eyeRadius, SolidColor{ ClockworkColors::GaugeFace });
                fillDisc(frame, eye, 1.05f * eyeWidening, SolidColor{ ClockworkColors::Needle });
            }
        }

        void drawSpiderSilk(const SceneFrame& frame, const Matrix3x2& spider, const float phase)
        {
            if (phase <= k_spiderLosesGrip || phase >= k_spiderRecovers)
                return;

            constexpr FloatPoint k_spinneret{ 0.0f, 11.0f };
            const FloatPoint spinneret = spider.transform(k_spinneret);
            if (phase < k_silkBreak)
            {
                const float silk = smoothStep(k_spiderLosesGrip, k_spiderApex, phase);
                drawSegment(frame, k_safetyOutlet, spinneret,
                    SolidColor{ ClockworkColors::Steam.withOpacity(0.55f * silk) }, 1.0f);
                return;
            }

            const SpiderPose atBreak = spiderAt(k_silkBreak);
            const FloatPoint spinneretAtBreak = atBreak.position
                + rotated(k_spinneret, k_2Pi * atBreak.turns);
            constexpr int k_segments{ 24 };
            const FloatPoint segment = (k_safetyOutlet - spinneretAtBreak) * (1.0f / k_segments);
            const float fall = (phase - k_silkBreak) / (k_spiderLands - k_silkBreak);
            const float settle = smoothStep(k_spiderLands, k_spiderRecovers, phase);
            PixelPath silk;
            FloatPoint point = spinneret;
            silk.moveTo(point);
            for (int i = 0; i < k_segments; ++i)
            {
                const float along = (static_cast<float>(i) + 0.5f) / k_segments;
                const float slack = smoothStep(0.0f, 0.22f, fall - 0.12f * (1.0f - along));
                const float flutter = 0.65f * slack * std::sin(k_2Pi * (along + fall));
                point += rotated(segment, flutter - k_2Pi * along * settle);
                point.y = std::min(point.y, k_valveHeight - k_pipeRadius);
                silk.lineTo(point);
            }
            strokeShape(frame, silk, SolidColor{ ClockworkColors::Steam.withOpacity(
                0.55f * (1.0f - settle)) }, 1.0f);
        }

        void drawSpiderAtValve(const SceneFrame& frame, const float phase,
            const SafetyValveRelease& release)
        {
            const float steamAge = release.ageAt(phase);
            const float lift = smoothStep(0.0f, 0.075f, steamAge)
                * (1.0f - smoothStep(0.25f, 0.63f, steamAge));
            const float capY = -7.0f - 4.5f * release.scale * lift;
            drawSegment(frame, { 0.0f, capY }, {}, SolidColor{ ClockworkColors::SteelLight }, 3.0f);
            fillRoundedBox(frame, { -10.0f, capY - 3.0f, 10.0f, capY + 2.0f }, 2.0f,
                SolidColor{ ClockworkColors::Valve });
            if (steamAge > 0.0f && steamAge < 0.7f)
            {
                const SceneFrame jet = frame.within(Matrix3x2::Translation(k_safetyOutlet)
                    * Matrix3x2::Rotation(1.16f));
                drawSteam(jet, { .vent = {}, .size = 0.54f * release.scale, .time = steamAge,
                    .color = ClockworkColors::Steam });
            }

            const SpiderPose pose = spiderAt(phase);
            const Matrix3x2 spider = Matrix3x2::Translation(pose.position)
                * Matrix3x2::Rotation(k_2Pi * pose.turns);
            drawSpiderSilk(frame, spider, phase);
            const float steamStartle = smoothStep(0.0f, 0.075f, k_topBurst.ageAt(phase))
                * (1.0f - smoothStep(k_spiderApex, k_silkBreak, phase));
            const float silkStartle = smoothStep(k_silkBreak, k_silkBreak + 0.0035f, phase)
                * (1.0f - smoothStep(k_spiderLands, k_spiderRecovers, phase));
            drawSpider(frame.within(spider), pose.stride, pose.legSpread, steamStartle + silkStartle);
        }
    }
}
