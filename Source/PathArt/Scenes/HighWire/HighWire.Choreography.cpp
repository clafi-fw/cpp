module ClaFi.PathArt.HighWire.Choreography;

import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi::PathArt::HighWire
{
    constexpr float k_standingHeelGap{ 31.5f };

    float passVariation(std::uint32_t number)
    {
        number ^= number >> 16;
        number *= 0x7feb352du;
        number ^= number >> 15;
        number *= 0x846ca68bu;
        number ^= number >> 16;
        return static_cast<float>(number >> 8) / 16777216.0f;
    }

    WirePass walkingPass(const std::uint32_t passNumber, const float startX, const float endX)
    {
        WirePass pass;
        pass.startX = startX;
        pass.endX = endX;
        pass.strides = std::max(1, static_cast<int>(std::round((endX - startX) / k_strideLength)));
        const int steps = 2 * pass.strides;
        std::uint32_t noise = passNumber * 0x9e3779b9u + 0x85ebca6bu;
        const auto pick = [&](int low, int high) {
            noise += 0x9e3779b9u;
            std::uint32_t z = noise;
            z ^= z >> 16;
            z *= 0x7feb352du;
            z ^= z >> 15;
            z *= 0x846ca68bu;
            z ^= z >> 16;
            return low + static_cast<int>(z % static_cast<unsigned>(high - low + 1));
        };
        int step = 0;
        const auto addBeat = [&](int toStep, float duration, WalkAction action) {
            pass.beats.push_back({ step, toStep, duration, action });
            pass.walkSeconds += duration;
            step = toStep;
        };
        const auto walkTo = [&](int target) {
            const float stepSeconds = 1.15f + .07f * pick(0, 4);
            addBeat(target, std::abs(target - step) * stepSeconds, WalkAction::Walk);
        };
        while (step < steps)
        {
            const int lastStop = step == 0 && steps >= 4 ? steps - 2 : steps;
            const int stop = std::min(step + pick(3, 5), lastStop);
            walkTo(stop >= steps - 1 ? steps : stop);
            if (step == steps)
            {
                break;
            }
            const int choice = pick(0, 99);
            if (choice < 26)
            {
                walkTo(step - pick(1, std::min(2, step - 1)));
                continue;
            }
            pass.heldSteps.push_back(step);
            if (choice < 34)
            {
                addBeat(step - 1, 5.6f, WalkAction::TurnStepTurn);
            }
            else if (choice < 42)
            {
                addBeat(step, 4.2f, WalkAction::Spin);
            }
            else
            {
                const float poseSeconds = 2.4f + .5f * pick(0, 4);
                if (pick(0, 9) < 4)
                {
                    addBeat(step, 4.6f, WalkAction::Acknowledge);
                }
                else
                {
                    addBeat(step, poseSeconds, WalkAction::Pose);
                }
            }
        }
        return pass;
    }

    float WirePass::distanceAt(const float stride) const
    {
        // Keep the usual stance at each pivot even when the last step falls between stride lengths.
        const float correction = endX - startX - strides * k_strideLength;
        const float along = smoothStep(.25f, strides - .25f, stride);
        const float x = startX + stride * k_strideLength + correction * along;
        for (const int heldStep : heldSteps)
        {
            const float heldStride = .5f * heldStep;
            const float fromPose = stride - heldStride;
            if (std::abs(fromPose) < .5f)
            {
                const float heldAlong = smoothStep(.25f, strides - .25f, heldStride);
                const float narrowing = .25f * (k_strideLength - 2 * k_standingHeelGap) * std::sin(k_2Pi * fromPose);
                return x + (correction * (heldAlong - along) - narrowing) * (1 - smoothStep(.25f, .5f, std::abs(fromPose)));
            }
        }
        return x;
    }

    WalkerPose pivotPose(const float center, const float time, const bool reflected,
        const std::optional<WalkerPose>& stance = {})
    {
        constexpr float pi = std::numbers::pi_v<float>;
        const auto ease = [&](float start, float end) {
            return smoothStep(start, end, time);
        };
        const auto lift = [&](float start, float end) {
            const float arch = std::sin(pi * std::clamp((time - start) / (end - start), 0.0f, 1.0f));
            return arch * arch;
        };
        const float side = reflected ? -1.0f : 1.0f;
        const auto yaw = [&](float fraction) {
            return pi * (reflected ? 1 - fraction : fraction);
        };
        const float farToe = k_soleLength - .25f * k_strideLength;
        const float nearToe = k_soleLength + .25f * k_strideLength;
        const float farStart = stance ? stance->farFoot.ballX - center : farToe;
        const float nearStart = stance ? stance->nearFoot.ballX - center : nearToe;
        const float initialLoad = stance ? stance->farFoot.load : .5f;
        const float load = initialLoad * (1 - ease(0, .48f)) + ease(1.52f, 1.92f) - .5f * ease(3.02f, 3.48f);
        return {
            .farFoot = { center + side * std::lerp(farStart, -farToe, ease(.48f, 1.52f)), 6.8f * lift(.48f, 1.52f),
                         yaw(ease(.48f, 1.52f)), load, 0 },
            .nearFoot = { center + side * std::lerp(nearStart, -nearToe, ease(1.92f, 3.02f)),
                          6.2f * lift(1.92f, 3.02f), yaw(ease(.62f, 2.58f)), 1 - load, 1.4f * lift(.56f, 1.9f) },
            .bodyX = center + side * 14 * (ease(0, 1.35f) - ease(1.74f, 3.23f)),
            .headYaw = yaw(ease(.02f, 1.64f)),
            .chestYaw = yaw(ease(.32f, 2.10f)),
            .hipYaw = yaw(ease(.56f, 2.42f)),
            .opening = ease(.16f, 1.38f) * (1 - ease(2.07f, 3.18f)),
            .lean = side * (std::lerp(1.6f, -1.6f, ease(.53f, 2.87f)) + .9f * lift(.32f, 1.34f)),
        };
    }

    WalkerPose fullTurn(WalkerPose pose, const float phase)
    {
        const bool onNearFoot = pose.nearFoot.ballX > pose.farFoot.ballX;
        WalkerFoot& support = onNearFoot ? pose.nearFoot : pose.farFoot;
        WalkerFoot& freeFoot = onNearFoot ? pose.farFoot : pose.nearFoot;
        const float transfer = smoothStep(0, .12f, phase) * (1 - smoothStep(.89f, 1, phase));
        const float gather = smoothStep(.12f, .30f, phase) * (1 - smoothStep(.73f, .89f, phase));
        pose.headYaw = k_2Pi * smoothStep(.08f, .79f, phase);
        pose.chestYaw = k_2Pi * smoothStep(.13f, .82f, phase);
        pose.hipYaw = k_2Pi * smoothStep(.17f, .85f, phase);
        const float heading = std::cos(pose.hipYaw);
        support.yaw = pose.hipYaw;
        support.load = std::lerp(support.load, 1.0f, transfer);
        support.rock = 3.5f * gather;
        freeFoot.load = 1 - support.load;
        freeFoot.yaw = k_2Pi * smoothStep(.14f, .83f, phase);
        freeFoot.lift = 8 * gather;
        // The ball of the supporting foot stays on the wire as the other foot circles it.
        freeFoot.ballX = std::lerp(freeFoot.ballX, support.ballX - 11 * heading, gather);
        pose.bodyX = std::lerp(pose.bodyX, support.ballX - 3 * heading, gather);
        pose.lean = std::lerp(pose.lean, 2 * std::sin(pose.chestYaw), gather);
        pose.opening = transfer * (.7f - .45f * gather);
        return pose;
    }

    constexpr float k_turnedStepStart{ .31f };
    constexpr float k_turnedStepEnd{ .67f };

    static float strideAt(const WalkBeat& beat, const float phase)
    {
        const float progress = beat.action == WalkAction::TurnStepTurn
            ? smoothStep(k_turnedStepStart, k_turnedStepEnd, phase) : smoothStep(0, 1, phase);
        return .5f * std::lerp(static_cast<float>(beat.fromStep), static_cast<float>(beat.toStep), progress);
    }

    void WirePass::turnBefore(const float seconds, const float limit)
    {
        float beatStart = 0;
        for (const WalkBeat& beat : beats)
        {
            const float beatEnd = beatStart + beat.duration;
            if (beatEnd > seconds && beat.action == WalkAction::Walk && beat.toStep > beat.fromStep
                && distanceAt(.5f * beat.toStep) > limit)
            {
                // Finish the footfall in progress, then use the last landing that fits.
                const float phase = std::max(0.0f, (seconds - beatStart) / beat.duration);
                const int nextStep = static_cast<int>(std::ceil(2 * strideAt(beat, phase)));
                int step = beat.toStep;
                while (step > nextStep && distanceAt(.5f * step) > limit)
                {
                    --step;
                }
                // Invert the beat's easing to reach double support without retiming earlier steps.
                float lower = phase;
                float upper = 1;
                for (int i = 0; i < 24; ++i)
                {
                    const float middle = std::midpoint(lower, upper);
                    if (strideAt(beat, middle) < .5f * step)
                    {
                        lower = middle;
                    }
                    else
                    {
                        upper = middle;
                    }
                }
                const float landing = std::max(seconds, beatStart + upper * beat.duration);
                turnStance = poseAt(landing);
                walkSeconds = landing;
                return;
            }
            beatStart = beatEnd;
        }
    }

    float WirePass::forwardXAt(const float seconds) const
    {
        bool inTurnStepTurn{};
        return forwardXAt(seconds, inTurnStepTurn);
    }

    float WirePass::forwardXAt(float seconds, bool& inTurnStepTurn) const
    {
        // Keep the camera at the furthest stride while she spins or retraces her steps.
        float furthestStride{};
        for (const WalkBeat& beat : beats)
        {
            if (seconds < beat.duration)
            {
                inTurnStepTurn = seconds >= 0 && beat.action == WalkAction::TurnStepTurn;
                return distanceAt(std::max(furthestStride, strideAt(beat, seconds / beat.duration)));
            }

            furthestStride = std::max(furthestStride, .5f * beat.toStep);
            seconds -= beat.duration;
        }
        inTurnStepTurn = false;
        return endX;
    }

    WalkerPose turnStepTurn(WalkerPose pose, const float phase)
    {
        constexpr float pi = std::numbers::pi_v<float>;
        // Each joint holds its opposite profile for the whole intervening footfall.
        const auto yaw = [&](float lead, float finish) {
            return pi * (smoothStep(lead, k_turnedStepStart - finish, phase)
                + smoothStep(k_turnedStepEnd + lead, 1 - finish, phase));
        };
        pose.headYaw = yaw(.005f, .055f);
        pose.chestYaw = yaw(.02f, .025f);
        pose.hipYaw = yaw(.038f, .01f);
        pose.farFoot.yaw = yaw(.03f, .015f);
        pose.nearFoot.yaw = yaw(.04f, .005f);

        const float heading = std::cos(pose.hipYaw);
        const float rotation = std::sin(pose.hipYaw);
        const float pivotWeight = rotation * rotation;
        WalkerFoot& leading = pose.farFoot.ballX < pose.nearFoot.ballX ? pose.farFoot : pose.nearFoot;
        WalkerFoot& trailing = pose.farFoot.ballX < pose.nearFoot.ballX ? pose.nearFoot : pose.farFoot;
        leading.load = std::lerp(leading.load, 1.0f, pivotWeight);
        trailing.load = 1 - leading.load;
        leading.rock = 2.8f * pivotWeight;
        trailing.rock = 1.6f * pivotWeight;
        // The soles pivot about their balls. Their heels shift underneath the hips as the toes turn.
        pose.bodyX += k_soleLength * (1 - heading) + .35f * pivotWeight * (leading.ballX - trailing.ballX);
        pose.lean = heading * pose.lean + 1.4f * rotation;
        pose.opening = .65f * pivotWeight;
        return pose;
    }

    WalkerPose WirePass::poseAt(const float seconds) const
    {
        if (seconds <= 0)
        {
            return pivotPose(startX, k_pivotSeconds + seconds, true);
        }
        if (turnStance && seconds >= walkSeconds)
        {
            return pivotPose(turnX(), seconds - walkSeconds, false, turnStance);
        }
        float localTime = seconds;
        for (const WalkBeat& beat : beats)
        {
            if (localTime < beat.duration)
            {
                const float phase = localTime / beat.duration;
                const float stride = strideAt(beat, phase);
                const bool posing = beat.action == WalkAction::Pose || beat.action == WalkAction::Acknowledge;
                const float standing = posing
                    ? smoothStep(0, 1.2f, localTime) * smoothStep(0, 1.2f, beat.duration - localTime)
                    : 0;
                const float acknowledge = beat.action == WalkAction::Acknowledge
                    ? smoothStep(0, 1.2f, localTime) *
                      (1 - smoothStep(beat.duration - 1.6f, beat.duration, localTime))
                    : 0;
                const float sway =
                    standing * (0.50f * std::sin(1.4f * seconds) + 0.15f * std::sin(2.3f * seconds));
                const auto foot = [&](float offset, float weightShift) {
                    constexpr float transfer{ .04f };
                    const float cycle = stride + offset + .5f * transfer;
                    const float progress = fractionalPart(cycle);
                    const float swing = std::clamp((progress - .5f - transfer) / (.5f - transfer), 0.0f, 1.0f);
                    const float arch = std::sin(swing * std::numbers::pi_v<float>);
                    const float plant = std::floor(cycle) - offset + .25f;
                    const float heel =
                        std::lerp(distanceAt(plant), distanceAt(plant + 1), smoothStep(0, 1, swing));
                    const float weight =
                        smoothStep(0, transfer, progress) * (1 - smoothStep(.5f, .5f + transfer, progress));
                    return WalkerFoot{ heel + k_soleLength, k_footClearance * arch * arch, 0,
                                        weight + weightShift, 0 };
                };
                const WalkerPose pose = {
                    .farFoot = foot(.5f, -.08f * sway),
                    .nearFoot = foot(0, .08f * sway),
                    .bodyX = distanceAt(stride),
                    .strideArmSway = 3.4f * std::sin(k_2Pi * stride),
                    .lean = (1.6f + 2.4f * std::sin(2 * k_2Pi * stride)) + 2.4f * sway,
                    .standing = standing,
                    .acknowledge = acknowledge,
                };
                if (beat.action == WalkAction::Spin)
                {
                    return fullTurn(pose, phase);
                }
                if (beat.action == WalkAction::TurnStepTurn)
                {
                    return turnStepTurn(pose, phase);
                }
                return pose;
            }
            localTime -= beat.duration;
        }
        return pivotPose(endX, seconds - walkSeconds, false);
    }
}
