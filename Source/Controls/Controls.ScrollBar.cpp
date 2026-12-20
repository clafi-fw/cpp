module ClaFi.Controls.ScrollBar;

import ClaFi.Controls.Base.SliderBase;
import ClaFi.Core.Foundation;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    // Clamp immediately as the viewport resizes. If only the content shrinks, glide back
    // into the new range.
    void ScrollBar::setScrollRange(const ScrollRange& range)
    {
        const bool viewportResized = !sameFactors(m_scrollRange.viewportExtent,
            range.viewportExtent);
        m_scrollRange = range;
        m_scrollRange.contentExtent = std::max(range.contentExtent, range.viewportExtent);

        if (viewportResized)
            setPosition(position(), false);
        else
            revalidatePosition();
        alignThumb();
        // The range determines whether the bar is enabled. Its state also affects how its
        // buttons and thumb are painted.
        invalidateState();
        invalidateChildrenStates();
    }
}
