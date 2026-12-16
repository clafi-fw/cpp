export module ClaFi.PathArt.HighWire.Choreography;

import ClaFi.StdLib;

namespace ClaFi::PathArt::HighWire
{
    export inline constexpr float k_strideLength{ 88 };
    export inline constexpr float k_footClearance{ 6 };
    export inline constexpr float k_soleLength{ 8.6f };

    export struct WalkerFoot
    {
        float ballX{};
        float lift{};
        float yaw{};
        float load{};
        float rock{};
    };

    export struct WalkerPose
    {
        WalkerFoot farFoot;
        WalkerFoot nearFoot;
        float bodyX{};
        float headYaw{};
        float chestYaw{};
        float hipYaw{};
        float opening{};
        float strideArmSway{};
        float lean{};
        float standing{};
        float acknowledge{};
    };

    export inline constexpr float k_pivotSeconds{ 4.2f };

    enum class WalkAction
    {
        Walk,
        Pose,
        Spin,
        TurnStepTurn,
        Acknowledge
    };

    struct WalkBeat
    {
        int fromStep{};
        int toStep{};
        float duration{};
        WalkAction action{ WalkAction::Walk };
    };

    export struct WirePass
    {
        float startX{};
        float endX{};
        float walkSeconds{};
        int strides{};
        double endTime{};
        std::vector<int> heldSteps;
        std::vector<WalkBeat> beats;
        std::optional<WalkerPose> turnStance{};

        void turnBefore(float seconds, float limit);
        [[nodiscard]] float turnX() const { return turnStance ? turnStance->bodyX : endX; }
        [[nodiscard]] float distanceAt(float stride) const;
        [[nodiscard]] float forwardXAt(float seconds) const;
        [[nodiscard]] float forwardXAt(float seconds, bool& inTurnStepTurn) const;
        [[nodiscard]] WalkerPose poseAt(float seconds) const;
    };

    export float passVariation(std::uint32_t number);

    export WirePass walkingPass(std::uint32_t passNumber, float startX, float endX);
}
