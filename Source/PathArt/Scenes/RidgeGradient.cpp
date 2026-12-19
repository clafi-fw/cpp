module ClaFi.PathArt.RidgeGradient;

import ClaFi.PathArt.Types;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    Graphics::LinearGradient hazedRidge(const SceneTheme& theme, const float height,
        const float topShare, const float groundY, const float parallax, const Color peak,
        const Color foot)
    {
        constexpr std::size_t k_hazeSteps{ 12 };
        const float top = height * topShare;
        Graphics::LinearGradient rock{
            .startPoint = { 0.0f, top },
            .endPoint = { 0.0f, groundY },
            .stops = {}
        };
        rock.stops.reserve(k_hazeSteps + 1);
        for (std::size_t step = 0; step <= k_hazeSteps; ++step)
        {
            const float position = static_cast<float>(step) / static_cast<float>(k_hazeSteps);
            const float aboveGround = (1.0f - position) * (groundY - top) / height;
            const Color clear = Color::between(peak, foot, position);
            rock.stops.push_back({
                .position = position,
                .color = theme.hazed(clear, parallax, aboveGround)
            });
        }
        return rock;
    }
}
