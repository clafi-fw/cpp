module ClaFi.Controls.ScrollBox;

import ClaFi.Controls.Base.PanelBase;
import ClaFi.Controls.Base.SliderBase;
import ClaFi.Controls.ScrollBar;
import ClaFi.Core.Foundation;
import ClaFi.Core.System.Scaler;
import ClaFi.Core.System.UiTypes;

namespace ClaFi::Controls
{
    void ScrollBox::resetScrollPosition()
    {
        // The pointer has not moved the content here, so the mouse-down anchor does not follow it.
        m_scrolledInDragOrByWheel = false;
        m_horizontalScrollBar.setPosition(0.0f);
        m_verticalScrollBar.setPosition(0.0f);
    }

    FloatRect ScrollBox::viewportInForm(FormBase& form) const
    {
        return bodySlotInForm(form.contentOriginOfControl(this));
    }

    void ScrollBox::updateScrollMinSize(AlignEvent& event) const
    {
        // The bars and fixed strips still contribute their own minimum size, even if a bar
        // is taller than the body. Recompute the arrangement with only the body reduced.
        ScaledSize bodyMin = bodyMinSize();
        if (allowsScrolling(ScrollAxis::Vertical))
            bodyMin.y = 0.0f;
        if (allowsScrolling(ScrollAxis::Horizontal))
            bodyMin.x = 0.0f;
        event.composedMinSize = composeMinSize(event, bodyMin);
    }

    void ScrollBox::alignContent(AlignEvent& event, const ScaledPosition position,
        ScaledSize& contentSize)
    {
        PanelBase::alignContent(event, position, contentSize);

        if (Control* control = body())
        {
            const FloatPoint step = scaler().scaleF(m_bodyScrollMetrics.stepSize);
            m_horizontalScrollBar.setStepSize(step.x);
            m_verticalScrollBar.setStepSize(step.y);

            m_horizontalScrollBar.setScrollRange({
                .viewportExtent = bodyRect().width(),
                .contentExtent = control->scaledWidth()
            });
            m_verticalScrollBar.setScrollRange({
                .viewportExtent = bodyRect().height(),
                .contentExtent = control->scaledHeight()
            });

            offsetControl(control, {
                -m_horizontalScrollBar.position(),
                -m_verticalScrollBar.position()
            });
        }
        settleAutoVerticalBar(event);
    }

    bool ScrollBox::isScrollBody(Control& control)
    {
        return &control == body();
    }

    bool ScrollBox::allowsScrolling(const ScrollAxis axis) const
    {
        if (m_scrollBars == ScrollBars::Both || m_scrollBars == ScrollBars::Auto)
            return true;
        return axis == ScrollAxis::Vertical
            ? m_scrollBars == ScrollBars::Vertical
            : m_scrollBars == ScrollBars::Horizontal;
    }
}
