export module ClaFi.PathArt.HighWire.Railway;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.SceneHelpers;

namespace ClaFi::PathArt::HighWire
{
    export inline constexpr float k_bridgeHalfSpan{ 157 };
    export inline constexpr int k_coachCount{ 3 };
    export inline constexpr float k_coachSpacing{ 76 };

    export float nearestBridgeShadowDepth();

    export float trackBaseY(float distanceToHorizon);

    export struct BridgeShadow
    {
        explicit BridgeShadow(const Avenue& avenue);

        float scale;
        float distanceToHorizon;
        float sideways;
        float reachPerHeight;

        [[nodiscard]] bool reachesBuilding(float backDepth) const;
        [[nodiscard]] float castX(float x, float reach) const;
    };

    export void drawRoadShadow(const Avenue&, const SceneFrame& bridge, const BridgeShadow& projection, float trainX);

    export void drawBuildingShadow(const Avenue&, const SceneFrame& bridge, const BridgeShadow& projection,
        const Building&);

    export void drawTunnelShade(const Avenue&, const SceneFrame& bridge);

    export void drawRailwayBridge(const Avenue&, const SceneFrame& bridge, float distanceToHorizon, float trainX);

    export void drawCrossStreet(const Avenue&, const SceneFrame& bridge, float distanceToHorizon, float cycleTime);
}
