module ClaFi.Core.System.Scaler;

import ClaFi.Core.System.UiTypes;

namespace ClaFi
{
    FloatPoint Scaler::unScale(const FloatPoint value) const
    {
        return { unScale(value.x), unScale(value.y) };
    }
}
