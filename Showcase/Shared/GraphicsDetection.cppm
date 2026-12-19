export module ClaFiApps.GraphicsDetection;

import ClaFi.Core.Foundation;
import ClaFi.PathArt.Scene;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFiApps
{
#ifdef _WIN32
    export [[nodiscard]] ClaFi::IntPoint playbackDisplayCenter(const ClaFi::IntRect& bounds);
    export void enterCalibrationFullscreen(ClaFi::FormBase&, const ClaFi::IntRect& bounds);
#endif

    export using DrawCalibrationFrame = std::function<void(ClaFi::PathArt::Scene&, ClaFi::Graphics::Canvas&,
        const ClaFi::FloatRect&, int scalePercent, double seconds)>;

    export void detectGraphicsSettings(ClaFi::Control& owner, ClaFi::PathArt::Scene&, const DrawCalibrationFrame&,
        const std::function<void(ClaFi::FormBase&)>& enterFullscreen = {},
        const std::function<void()>& measurementFinished = {}, const std::function<void()>& firstFrameReady = {});
}
