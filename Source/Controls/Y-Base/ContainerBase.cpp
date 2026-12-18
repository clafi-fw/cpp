module ClaFi.Controls.Base.Container;

import ClaFi.Core.Foundation;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    bool ContainerBase::hasVisibleChild() const
    {
        return std::ranges::any_of(controls(), &Control::visible);
    }
}
