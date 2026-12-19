module ClaFi.Icons.Geometry;

import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

namespace ClaFi::Icons
{
    Graphics::Matrix3x2 strokeTransform(const FloatRect& iconRect, const float width)
    {
        return Graphics::Matrix3x2::Translation(iconRect.topLeft() + FloatPoint{ width * 0.5f });
    }
}
