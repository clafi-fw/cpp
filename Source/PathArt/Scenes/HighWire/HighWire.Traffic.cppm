export module ClaFi.PathArt.HighWire.Traffic;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt::HighWire
{
    export struct CarLamps
    {
        SceneFrame car;
        float offset;
        float distance;
        bool isApproaching;
        Color emission;
        float haloRadius;
        FloatRect bounds;
        // How much of a lamp shows where the tunnel's shade hides the car.
        float presence{ 1.0f };
        std::vector<Graphics::PixelPath> clips;

        void draw() const;
    };

    export float curbLaneBrakingTime(int bank, float progress);

    export void drawTraffic(const Avenue&, const SceneFrame& ground, float cycleTime, float greenStart,
        float farDepth, float nearDepth, std::vector<CarLamps>* deferredLamps = nullptr);
}
