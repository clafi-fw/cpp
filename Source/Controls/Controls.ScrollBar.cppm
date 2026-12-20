export module ClaFi.Controls.ScrollBar;

import ClaFi.Controls.Base.SliderBase;
import ClaFi.Icons.ScrollMark;
import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.Core.Foundation;
import ClaFi.StdLib;

namespace ClaFi::Controls
{

    // The bar a scroll box is moved by.
    export class ScrollBar : public SliderBase
    {
    public:
        // Not the inherited constructors: the role has to be set, and it has to be set for every
        // scroll bar rather than at each creation site. A scroll bar is hovered whenever the
        // pointer is on it or on one of its parts, which is the whole of what ClickTarget::Self
        // claims - and a press keeps the focus where it is, unlike on Slider, which takes it.
        template<typename... Args>
        explicit ScrollBar(const CreateParams& params, Args&&... args)
            :
            SliderBase{ params, SliderViewMode::ScrollBar, Spacing{ 0.0f }, Elements::ScrollBar,
                std::forward<Args>(args)... }
        {
            setClickTarget(ClickTarget::Self);
            setMouseFocus(MouseFocus::Keep);
        }
    public:
        std::wstring_view diagnosticText() const override { return L"ScrollBar"; }
        void setScrollRange(const ScrollRange& range);
        [[nodiscard]] float maxPosition() const { return m_scrollRange.maxPosition(); }
        // How far a button press or a wheel notch moves the position, in scaled pixels.
        void setStepSize(float value) { m_stepSize = value; }
    protected:
        [[nodiscard]] ScrollRange scrollRange() const override { return m_scrollRange; }
        float stepSize() override { return m_stepSize; }
        [[nodiscard]] float buttonSize() const override;
        void adjustButtonMetrics(AdjustMetricsEvent& event) const override { event.metrics = event.styleMetrics(event.indices().scrollButton); }
        void adjustButtonPaint(AdjustPaintEvent&) override;
        [[nodiscard]] FloatInset buttonInset() const override { return {}; }
        void adjustThumbMetrics(AdjustMetricsEvent& event) const override { event.metrics = event.styleMetrics(event.indices().scrollThumb); }
        void adjustThumbPaint(AdjustPaintEvent&) override;
        void adjustPaint(AdjustPaintEvent& event) override { SliderBase::adjustPaint(event); event.setDisabledBlendAmount(0.0f); }

        void paintButtonMark(PaintEvent&, float size, ScrollDirection) override;
        void paintThumb(PaintEvent& pp) override;
    private:
        ScrollRange m_scrollRange{};
        // Stated by the box with every range it hands over, so there is never a range without one.
        float m_stepSize{};
    };


    //----------------------------------------------------------------------------


    // ScrollBar

    float ScrollBar::buttonSize() const
    {
        const ControlMetrics& buttonMetrics = styleMetrics(indices().scrollButton);
        if (axis() == ScrollAxis::Vertical)
            return buttonMetrics.minSize.y;
        return buttonMetrics.minSize.x;
    }

    void ScrollBar::adjustButtonPaint(AdjustPaintEvent& event)
    {
        event.setColorRules(event.indices().scrollButton);
        event.setDisabledBlendAmount(1.0f);
    }

    void ScrollBar::adjustThumbPaint(AdjustPaintEvent& event)
    {
        event.setColorRules(event.indices().scrollThumb);
        event.setDisabledBlendAmount(1.0f);
    }

    void ScrollBar::paintButtonMark(PaintEvent& event, float size, ScrollDirection scrollDirection)
    {
        // Packed the same way ButtonBase packs one for its own icon. It belongs in
        // SliderBase::paintButton, so that the virtual takes the icon event directly and both
        // marks are reached the same way - that move waits on Slider's mark, which still reads
        // controlBounds off the paint event, and DrawIconEvent cannot offer that without
        // depending on Foundation.
        DrawIconEvent iconEvent = event.iconEvent(event.centerRect(size, size));
        Icons::ScrollMark::draw(iconEvent, axis(), scrollDirection);
    }

    void ScrollBar::paintThumb(PaintEvent& event)
    {
        FloatRect rect = event.controlBounds();
        float margin = event.scaler().scaled3F * (1.0f - hotFactor());
        if (axis() == ScrollAxis::Vertical)
        {
            rect.inflateX(-event.scaler().scaled1 - margin);
        }
        else
            rect.inflateY(-event.scaler().scaled1 - margin);
        float radius = event.radius();
        radius = std::min(radius, rect.shortSide() / 2.0f);
        event.canvas().fillRoundedRectangle(rect, radius, radius, event.surfaceRgb());
    }
}
