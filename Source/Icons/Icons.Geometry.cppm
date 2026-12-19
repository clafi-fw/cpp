export module ClaFi.Icons.Geometry;

import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

namespace ClaFi::Icons
{
    export [[nodiscard]] Graphics::Matrix3x2 strokeTransform(const FloatRect& iconRect, float width);
}
