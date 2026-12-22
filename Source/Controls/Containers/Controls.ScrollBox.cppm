export module ClaFi.Controls.ScrollBox;

import ClaFi.Controls.Panel;
import ClaFi.Controls.Button;
import ClaFi.Controls.ScrollBar;
import ClaFi.Controls.Base.SliderBase;
import ClaFi.Controls.Base.PanelBase;
import ClaFi.Diagnostic.Log;
import ClaFi.Diagnostic.Options;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Props;
import ClaFi.Core.Foundation;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    // Which scroll bars the box carries.
    export enum class ScrollBars
    {
        Both,
        Vertical,
        Horizontal,
        None,
        // A bar on whichever axis the content overruns, and none on the axis it fits. See Controls
        Auto
    };

    // A box that scrolls whatever stands in it, with the bars it is told to carry.
    export class ScrollBox : public PanelBase
    {
    public:
        using PanelBase::createBody;
        using PanelBase::createTopBar;
    public:
        template<typename... Args>
        explicit ScrollBox(const CreateParams& params, Args&&... args);
    public:
        std::wstring_view diagnosticText() const override { return L"ScrollBox"; }
        // Fills the corner - the square the two bars leave between them - so what is put here
        // stands only while **both** bars are up, and a box that shows one bar shows no corner. The
        // control is sized by itself and the horizontal bar shortens by it; a corner nothing was
        // put in is k_cornerSize wide, which is what holds the horizontal bar clear of the
        // vertical one.
        template<IsControl ControlClass, typename... Args>
        ControlClass& createCorner(Args&&... args)
        {
            return m_corner.createBody<ControlClass>(std::forward<Args>(args)...);
        }
    public:
        void setScrollBars(ScrollBars value);
        [[nodiscard]] std::optional<FloatPoint> scrollPosition() const override;
        void setScrollPosition(FloatPoint) override;
        // Returns both axes to zero immediately, without a glide.
        void resetScrollPosition();
        // Overrides the surface behind the scroll bars. An empty value uses the body's surface.
        void setScrollBarSurface(std::optional<Hsl> value) { m_scrollBarSurface = value; }
        ScrollBar& verticalScrollBar() const { return m_verticalScrollBar; }
        [[nodiscard]] FloatRect viewportInForm(FormBase& form) const override;
    protected:
        [[nodiscard]] FloatPoint scrollTravelRemaining() const override;
        void scrollBy(FloatPoint) override;
        ScaledSize calculateContent(AlignEvent&) override;
        // Excludes the body's minimum size on each axis that can scroll.
        void updateScrollMinSize(AlignEvent& event) const;
        void alignContent(AlignEvent& event, ScaledPosition position,
            ScaledSize& contentSize) override;
        bool isScrollBody(Control& control) override;
        [[nodiscard]] bool scrollsChild(const Control&, ScrollAxis) const override;
        // The body's height is its own while the box scrolls it. See Item-Containers
        [[nodiscard]] bool isChildHeightGiven(const Control&) const override;

        // Keeps what the body measured and how it asks to be scrolled, for the pass and its paint.
        void calculateChildren(FormBase&) override;
        void adjustChildMetrics(AdjustMetricsEvent&) const override;
        void bodySlotSettled(AlignEvent&) override;
        // The slot and, below it, the room past the body's end.
        [[nodiscard]] ScaledSize bodyExtent() const override;
        void adjustChildViewport(AdjustViewportEvent& event) const override;
        void adjustChildClip(const Control& child, FloatRect& clip) const override;
        // The slot and the bars beside it and below it, which the body's frame runs round.
        [[nodiscard]] std::optional<FloatRect> childSurfaceBounds(const Control&) const override;
        void adjustChildPaint(AdjustPaintEvent&) override;
        // Everything but the bars, which the body's frame stage paints - see paintChildFrame.
        void paintChildren(PaintEvent&) override;
        void paintChildSurface(PaintEvent&) override;
        void paintChildFrame(PaintEvent&) override;
        void childPainted(PaintEvent& event) override;

        void scrollChildIntoView(Control&, FloatRect) override;
        void childShownChanged(Control&) override;
        // Search the content and the top bar. The scroll bars and corner are outside the search.
        [[nodiscard]] bool isChildSearchable(const Control&) const override;
        // user input
        void nestedMouseWheel(MouseWheelEvent&) override;
        void nestedMouseHWheel(MouseWheelEvent&) override;
        void nestedDrag(DragEvent&) override;
        void nestedPressDown(PressDownEvent&) override;
        void nestedPressUp(PressUpEvent&) override;
    private:
        using PanelBase::createRightBar;
        using PanelBase::createBottomBar;
    private:
        [[nodiscard]] FloatRect bodySlotInForm(FloatPoint contentOriginInForm) const;
        // Whether a body stands in the box, whose frame stage then paints the bars.
        [[nodiscard]] bool barsPaintedByBody() const;
        // Whether the box allows the body to scroll along this axis.
        [[nodiscard]] bool allowsScrolling(ScrollAxis axis) const;
        void showBars(bool verticalVisible, bool horizontalVisible) const;
        // Whether Auto wants the vertical bar beside content this tall. See Controls#auto
        [[nodiscard]] bool autoVerticalBarNeeded(const AlignEvent&, float contentHeight) const;
        // Whether Auto wants the horizontal bar beside content this wide. See Controls#auto
        [[nodiscard]] bool autoHorizontalBarNeeded(const AlignEvent&, float contentWidth) const;
        // Stands the bars named and measures the content again beside them.
        [[nodiscard]] ScaledSize remeasureWithBars(AlignEvent& event, bool verticalVisible,
            bool horizontalVisible);
        // Answers the vertical bar from the slot the body was laid out into. See Controls#auto
        void settleAutoVerticalBar(AlignEvent&);
        void wheelScrolled(MouseWheelEvent&, ScrollBar&, float steps);
        void startOrStopAutoScrolling(SliderBase::ScrollButton& button, float current, float boundary);
        void bodyScrolled(FloatPoint change);
    private:
        static constexpr float k_autoScrollZone = 16.0f;
        // What an unfilled corner comes to: the width of the vertical bar, so the horizontal one
        // stops where the vertical one begins.
        static constexpr float k_cornerSize = 12.0f;
        // Past this the pointer is not asking for more - it is making the same request from
        // further away, and an unbounded multiplier would carry the content off in one frame.
        static constexpr float k_maxAutoScrollSpeed = 8.0f;
        // Under this past the slot is the measure's rounding, not content out of sight.
        static constexpr float k_overrunTolerance{ 1.0f };
    private:
        // The color the body's surface resolved to. What paints across the gap between the body
        // and something standing beside it needs the color and not the rule: a vertical tab strip
        // is the body of a ScrollBox, and its open tab meets the page **through** the strip's
        // scroll bar, which is outside the body. The body's own paint is the only place the rules
        // are settled into a color.
        Color m_actualBodyColor{};
        Hsl m_bodySurfaceHsl{}; // what the bars stand on, inside the body's frame
        CornerRadii m_bodyCornerRadii{}; // the frame's corners, which the bars turn with
        std::optional<Hsl> m_scrollBarSurface{};
        // What the box was told to show. Both bars stand until something says otherwise, which
        // is what they do with no ScrollBars prop passed at all.
        ScrollBars m_scrollBars{ ScrollBars::Both };
        // The width of the body's viewport **in design units**, taken with the scale that laid it
        // out - see adjustChildMetrics, the only reader, and bodySlotSettled, the only writer.
        float m_viewportWidthInDesign{};
        // Whether the body stood past its slot the last time one was laid out. See Controls#auto
        std::optional<bool> m_bodyOverranSlot{};
        // The height the body measured. Laid out past the end, its height holds the room as well.
        float m_bodyMeasuredHeight{};
        // How the body asks to be scrolled, read beside its measured height.
        ScrollMetrics m_bodyScrollMetrics{};
        ScrollBar& m_verticalScrollBar{ createRightBar<ScrollBar>(ScrollAxis::Vertical) };
        Panel& m_bottomBar{ createBottomBar<Panel>(Elements::ScrollBar) };
        ScrollBar& m_horizontalScrollBar{
            m_bottomBar.createBody<ScrollBar>(ScrollAxis::Horizontal) };
        Panel& m_corner{ m_bottomBar.createRightBar<Panel>(MinSize{ k_cornerSize, 0.0f }) };
        bool m_scrolledInDragOrByWheel{};
        bool m_inDrag{};
        float m_autoScrollZone{};
    };


//-----------------------------------------------------------------------------


    template<typename ...Args>
    ScrollBox::ScrollBox(const CreateParams& params, Args &&... args)
        :
        PanelBase{ params, std::forward<Args>(args)... }
    {
        Props::ifThereIs<ScrollBars>([&](const auto& p) {
            setScrollBars(p);
            }, std::forward<Args>(args)...);

        m_horizontalScrollBar.onChange([this](const SliderChangeEvent& params) {
            setControlScaledLeft(*body(), bodyRect().left - params.newPosition);
            bodyScrolled({ params.newPosition - params.previousPosition, 0 });
            });
        m_verticalScrollBar.onChange([this](const SliderChangeEvent& params) {
            setControlScaledTop(*body(), bodyRect().top - params.newPosition);
            bodyScrolled({ 0, params.newPosition - params.previousPosition });
            });

        m_verticalScrollBar.setPadding(0.0f);
    }

    void ScrollBox::setScrollBars(ScrollBars value)
    {
        m_scrollBars = value;
        // Auto names no bar here. It says the content decides, and the content has not been
        // measured yet - so the box starts with neither bar and calculateContent puts up the
        // ones the measurement asks for.
        showBars(
            value == ScrollBars::Both || value == ScrollBars::Vertical,
            value == ScrollBars::Both || value == ScrollBars::Horizontal
        );
    }

    std::optional<FloatPoint> ScrollBox::scrollPosition() const
    {
        return FloatPoint{
            m_horizontalScrollBar.positionTarget(),
            m_verticalScrollBar.positionTarget()
        };
    }

    void ScrollBox::setScrollPosition(const FloatPoint position)
    {
        m_horizontalScrollBar.setPosition(position.x);
        m_verticalScrollBar.setPosition(position.y);
    }

    // A bar that is not up holds both its position and its target at zero, so it names no
    // travel of its own.
    FloatPoint ScrollBox::scrollTravelRemaining() const
    {
        return {
            m_horizontalScrollBar.positionTarget() - m_horizontalScrollBar.position(),
            m_verticalScrollBar.positionTarget() - m_verticalScrollBar.position(),
        };
    }

    // From where the bar is, not where it is heading: the caller has measured `delta` against the
    // view as it stands, and a glide in flight is ended where it stands.
    void ScrollBox::scrollBy(FloatPoint delta)
    {
        // The pointer has not moved the content here, so the mouse-down anchor does not follow it.
        m_scrolledInDragOrByWheel = false;
        if (delta.x != 0.0f)
            m_horizontalScrollBar.setPosition(m_horizontalScrollBar.position() + delta.x);
        if (delta.y != 0.0f)
            m_verticalScrollBar.setPosition(m_verticalScrollBar.position() + delta.y);
    }

    ScaledSize ScrollBox::calculateContent(AlignEvent& event)
    {
        ScaledSize result = PanelBase::calculateContent(event);
        if (m_scrollBars == ScrollBars::Auto)
        {
            // Against the content maximum rather than the box's: what comes back from here is the
            // content, and Control::calculate is what adds the padding and applies the maximum to
            // the sum. The two are compared on the same terms.
            //
            // **Answered against a maximum, so a pass that states none answers nothing** - the bars
            // stay as they stand. A form measuring what to **ask** a placement for is measured
            // against no maximum by design: that pass is where it finds out what it wants.
            // Re-deciding there would take down the bar the pass before it put up, every time - the
            // ask says "no bar, and this is my height", the placement cuts that height, the pass
            // laying the content into the cut window puts the bar back, and the next ask takes it
            // down again. The two passes would disagree for as long as they were asked. See
            // FormBase::initPlacement, which runs them in turn.
            //
            // A box inside another reads the slot the last align found it in, and the maximum
            // answers only until there is one - see settleAutoVerticalBar.
            bool verticalNeeded = autoVerticalBarNeeded(event, result.y);
            bool horizontalNeeded = autoHorizontalBarNeeded(event, result.x);
            if (verticalNeeded != m_verticalScrollBar.shown()
                || horizontalNeeded != m_bottomBar.shown())
            {
                result = remeasureWithBars(event, verticalNeeded, horizontalNeeded);
                // **A bar takes its strip from the other axis**, so what fitted beside no bar is
                // read again beside the one that came up - and only for a bar to come up.
                // See Controls#auto
                verticalNeeded = verticalNeeded || autoVerticalBarNeeded(event, result.y);
                horizontalNeeded = horizontalNeeded || autoHorizontalBarNeeded(event, result.x);
                if (verticalNeeded != m_verticalScrollBar.shown()
                    || horizontalNeeded != m_bottomBar.shown())
                    result = remeasureWithBars(event, verticalNeeded, horizontalNeeded);
            }
        }
        updateScrollMinSize(event);
        return result;
    }

    bool ScrollBox::scrollsChild(const Control& child, const ScrollAxis axis) const
    {
        return &child == body() && allowsScrolling(axis);
    }

    bool ScrollBox::isChildHeightGiven(const Control& child) const
    {
        return PanelBase::isChildHeightGiven(child) && !scrollsChild(child, ScrollAxis::Vertical);
    }

    // The body's height is what it measured only until it is laid out, and laid out past its end
    // it holds the room as well - so it is taken here, where it has just been measured. The
    // metrics are read once beside it: a text answers them off the layout that measure left.
    void ScrollBox::calculateChildren(FormBase& form)
    {
        PanelBase::calculateChildren(form);
        const Control* content = body();
        m_bodyMeasuredHeight = content ? content->scaledHeight() : 0.0f;
        m_bodyScrollMetrics = content ? content->scrollMetrics() : ScrollMetrics{};
    }

    // A body that **wraps** is broken at the width the align pass grants it, and that width is the
    // viewport - so the viewport is a maximum the box states here rather than something the body
    // has to find out by being laid out. Whatever bars are up: a wrapping body is never wider
    // than its slot, so a horizontal bar over one has nothing to carry the view across and no say
    // in what the body is measured against. An unstated maximum reaches the measuring pass as
    // k_maxFloat, and a wrapping body measured against that shapes its whole text at a width no
    // line can reach, which the align pass then discards and pays for again at the real width.
    //
    // Design units, which is what a metric is stated in. Scaler::scale rounds to whole pixels, so
    // a whole-pixel viewport divided by the factor comes back out of the scaling as itself - and
    // the measuring pass and the paint then ask the layout for one width rather than two.
    void ScrollBox::adjustChildMetrics(AdjustMetricsEvent& event) const
    {
        PanelBase::adjustChildMetrics(event);

        if (&event.control != body())
            return;

        // **Only a body that wraps.** A wrapping body is broken at the width the align pass grants
        // it, which is the slot, so the viewport is the one width it is ever shaped at. A body
        // that does not wrap is as wide as its longest line whatever it is offered, and that
        // width is the range the horizontal bar carries the view across: capped here, the body
        // comes out the width of the slot the **previous** pass laid out, so a drag inward hands
        // the bar one mouse move of travel, a drag outward hands it none, and the lines past
        // the edge are clipped with nothing to reach them.
        if (!event.control.wordWrap())
            return;

        // **Only where this box's width is given from outside, asked all the way up.** The viewport
        // is this box's width less its bars, so on a box measured **from** its body the viewport is
        // derived from the very thing it would bound - and that is a ratchet: whatever narrows the
        // body once narrows the box, narrows the viewport, and caps the body there for good. A tab
        // strip that wrapped one label while the DPI changed stayed wrapped, because a wrapped
        // label is narrower and that width became the ceiling. A menu's list lost a scroll bar's
        // width the same way. One level is not enough: a box in a slot of a window placed around
        // its content is still measured from its body, and a section collapsed there would hold
        // the options at the collapsed width once it opened again. See
        // Control::isWidthGivenFromOutside
        //
        // Where the width **is** given - a page filling a window the user sized, a body in a slot
        // of one - the viewport is an independent number and stating it is what keeps a wrapping
        // body from shaping its whole text at a width no line can reach.
        if (!canUseWrapLimit(ScrollAxis::Horizontal))
            return;

        // Before the box has been laid out once there is no viewport to state, and the body
        // measures against the maximum it states for itself.
        if (m_viewportWidthInDesign <= 0.0f)
            return;

        // **A metric is in design units, and so is this one already.** The viewport it came from is
        // scaled pixels measured at the scale of the pass that laid it out, which is not always
        // the scale in force now: converting it here, with whatever factor is current, reads the
        // two at different scales. What that costs is a latch. Take a form from 250% to 100% and
        // back: the viewport measured at 100% divided by 2.5 caps the body at a fifth of the
        // width it needs, the body is what the box is measured from, so the box comes back that
        // narrow and measures the same viewport again. It never recovers, and every label in it
        // stays cut.
        event.metrics.maxSize.x = m_viewportWidthInDesign;
    }

    // **Written before the body is laid out into the slot**, which is what makes it this pass's
    // viewport rather than the last one's. The body reads it through adjustChildMetrics, and that
    // runs inside the very alignControl call PanelBase makes on the line after this one - see
    // PanelBase::bodySlotSettled. A body that **fills** is therefore right on the pass that resized
    // it: the align hands it the slot, and the slot is what it now breaks its lanes at.
    //
    // **And the box still asks for one more pass**, because a body that does **not** fill keeps the
    // width it **measured** - see Control::align - and the measure ran before this line, against
    // the viewport of the pass before. There is no way round that ordering: the viewport is this
    // box's width less its bars, and this box has no width until its own parent lays it out. So the
    // width the align hands over reaches a filling body immediately and a non-filling one on the
    // pass after; the pass after that hands back the same width, which is what ends it. Maximizing
    // with the body aligned Left was where the miss showed - the rows stayed broken at the width
    // the small window had, with the rest of the screen empty beside them.
    //
    // The scale that measured it is the scale in force here, which is why the conversion belongs
    // here and not in adjustChildMetrics.
    void ScrollBox::bodySlotSettled(AlignEvent& event)
    {
        // **Not while the form is asking for a window.** That pass lays the box out at the
        // content's own size and not into a window, so its slot is no viewport - see
        // FormBase::isMeasuringPlacement.
        if (isFormMeasuringPlacement())
            return;
        const float previous = m_viewportWidthInDesign;
        m_viewportWidthInDesign = event.unScale(bodyRect().width());
        // Nothing is owed for the first viewport: with none to state, the body measured against
        // its own maximum and the align pass broke it at the width it was granted.
        if (previous <= 0.0f)
            return;
        if (std::abs(m_viewportWidthInDesign - previous) < k_wrapEpsilon)
            return;
        // Only where the body **reads** the maximum - the same three questions adjustChildMetrics
        // asks before stating it. Where it is not stated, nothing was measured against it.
        const Control* content = body();
        if (!content || !content->wordWrap() || !canUseWrapLimit(ScrollAxis::Horizontal))
            return;
        event.invalidatePass();
    }

    // **The room is laid out as part of the body**, in the one align that lays the body out: its
    // surface paints the room and a press there reaches it. At the end of the travel the last
    // step of the content - a text's last line - stands where the first stands at its start, a
    // padding below the top of the slot.
    ScaledSize ScrollBox::bodyExtent() const
    {
        ScaledSize result = PanelBase::bodyExtent();
        const Control* content = body();
        if (!content || !m_bodyScrollMetrics.allowScrollPastEnd
            || !allowsScrolling(ScrollAxis::Vertical))
            return result;
        const float padding = content->scaledPadding().y;
        const float step = scaler().scaleF(m_bodyScrollMetrics.stepSize.y);
        const float lastStepTop = m_bodyMeasuredHeight - padding - step;
        result.y = std::max(result.y, lastStepTop - padding + result.y);
        return result;
    }

    // The body is laid out to its whole content and carried under the slot by the scroll
    // position, so its own rect says where the content has reached, not where it shows. The
    // viewport is the slot itself: it holds still while the body travels, and it starts below a
    // top bar because PanelBase::alignContent puts the slot there.
    //
    // Stated outright rather than narrowed out of the rect that arrives, which is the body's
    // bounds already clipped into this box: a body scrolled past the top of the slot has that
    // clip standing at the box's own top edge, and the slot's top is no longer recoverable from
    // it. This is still a narrowing - the slot lies inside the body and inside the box alike -
    // so the walk's clip into the ancestors above still holds.
    void ScrollBox::adjustChildViewport(AdjustViewportEvent& event) const
    {
        if (&event.control == body())
            event.viewport = bodySlotInForm(event.control.parentContentOrigin());
    }

    // The slot again, in the coordinates the body's own topLeft is measured in, which is what
    // bodyRect already is. The body is as tall as its whole content and the scroll carries it
    // under the slot, so its bounds cover the bars this box lays out around the slot; without
    // this a press on one of them lands on the body instead.
    void ScrollBox::adjustChildClip(const Control& child, FloatRect& clip) const
    {
        if (&child == body())
            clip.intersectWith(bodyRect());
    }

    // The content box under a top bar: the bars stand at its right and bottom edges, and with
    // none up the slot reaches them itself.
    std::optional<FloatRect> ScrollBox::childSurfaceBounds(const Control& child) const
    {
        if (&child != body())
            return std::nullopt;
        const FloatRect& slot = bodyRect();
        const FloatRect& content = contentRect();
        return FloatRect::FromCorners(slot.topLeft(), content.bottomRight());
    }

    // **The bars stand inside the body's frame**, on the body's surface and turning the frame's
    // corners where they reach one. The body has painted its surface by the time they are
    // painted, so both are this frame's. A host that paints something of its own behind the
    // column names that surface instead.
    //
    // The bottom bar rather than the horizontal scroll bar inside it: what stands behind a bar
    // stands behind the corner square beside it too.
    void ScrollBox::adjustChildPaint(AdjustPaintEvent& event)
    {
        PanelBase::adjustChildPaint(event);
        const bool isVerticalBar = &event.control() == &m_verticalScrollBar;
        if (!isVerticalBar && &event.control() != &m_bottomBar)
            return;
        if (!barsPaintedByBody())
        {
            if (m_scrollBarSurface)
                event.setSurfaceHsl(*m_scrollBarSurface);
            return;
        }
        event.setSurfaceHsl(m_scrollBarSurface ? *m_scrollBarSurface : m_bodySurfaceHsl);
        if (isVerticalBar)
        {
            event.setCornerRadius(Corner::TopRight, m_bodyCornerRadii.topRight);
            if (!m_bottomBar.shown())
                event.setCornerRadius(Corner::BottomRight, m_bodyCornerRadii.bottomRight);
        }
        else
        {
            event.setCornerRadius(Corner::BottomRight, m_bodyCornerRadii.bottomRight);
            event.setCornerRadius(Corner::BottomLeft, m_bodyCornerRadii.bottomLeft);
        }
    }

    // In the order the box holds them. With no body to paint the bars, they are painted here too.
    void ScrollBox::paintChildren(PaintEvent& event)
    {
        if (!barsPaintedByBody())
            return PanelBase::paintChildren(event);
        for (const ControlPtr& child : controls())
        {
            if (child.get() == &m_verticalScrollBar || child.get() == &m_bottomBar)
                continue;
            event.paintChild(*child);
        }
    }

    // The base is what paints the child - see Control::paintChildSurface - so it runs whatever
    // this reads off the event.
    void ScrollBox::paintChildSurface(PaintEvent& event)
    {
        if (&event.control() == body())
        {
            m_actualBodyColor = event.surfaceRgb().fullyOpaque();
            m_bodySurfaceHsl = event.surfaceHsl();
        }
        PanelBase::paintChildSurface(event);
    }

    // **The bars are painted over the body's surface and content and under its frame**, which runs
    // round them - a scrolled body's frame is drawn last. They are painted from this box's event,
    // since they stand in this box and not in the body.
    void ScrollBox::paintChildFrame(PaintEvent& event)
    {
        if (&event.control() == body())
        {
            m_bodyCornerRadii = event.cornerRadii();
            const PaintEvent& boxEvent = *event.parentEvent();
            boxEvent.paintChild(m_verticalScrollBar);
            boxEvent.paintChild(m_bottomBar);
        }
        PanelBase::paintChildFrame(event);
    }

    void ScrollBox::childPainted(PaintEvent& event)
    {
        if (&event.control() != body()) return;

        FloatRect viewport = event.viewport();
        // The corners the body paints, so a fade ends on the same arc the body does.
        CornerRadii corners = event.cornerRadii();
        // A fade says the content carries on past this edge, so it is drawn where the content
        // actually leaves the view. Something held against the scroll at the top - a grid keeping
        // its header there - moves that place to its own inner edge: it is what the rows pass
        // under, and it is opaque, so a fade laid over it would fade the strip and leave the rows
        // arriving beneath it with a hard edge. The sides start below it for the same reason, and
        // the top corners are then the strip's, not the view's.
        if (event.pinnedTop() > 0.0f)
        {
            viewport.top += event.pinnedTop();
            corners.topLeft = 0.0f;
            corners.topRight = 0.0f;
        }
        // A corner of the view a bar stands beside is not one of the frame's.
        if (m_verticalScrollBar.shown())
        {
            corners.topRight = 0.0f;
            corners.bottomRight = 0.0f;
        }
        if (m_bottomBar.shown())
        {
            corners.bottomRight = 0.0f;
            corners.bottomLeft = 0.0f;
        }
        const Color baseColor = event.surfaceRgb().fullyOpaque();

        // A fade is one step of the body deep and comes in over one step of travel, so a text
        // fades by a line.
        auto drawFade = [&](RectSide side, float currentOffset, float fadeSize) {
            if (currentOffset <= 0.0f || fadeSize <= 0.0f)
                return;
            const float intensity = std::min(currentOffset / fadeSize, 1.0f);
            event.canvas().fadeEdge(viewport, corners, side, fadeSize,
                baseColor.withOpacity(intensity));
        };

        if (m_verticalScrollBar.shown())
        {
            const float y = m_verticalScrollBar.position();
            const float maxY = m_verticalScrollBar.maxPosition();
            const float fadeY = event.scaleF(m_bodyScrollMetrics.stepSize.y);

            // A body laid out past its end fades to where its content ends: the room holds nothing.
            const float endY = m_bodyScrollMetrics.allowScrollPastEnd
                ? m_bodyMeasuredHeight - bodyRect().height()
                : maxY;

            drawFade(RectSide::Top, y, fadeY);
            drawFade(RectSide::Bottom, endY - y, fadeY);
        }

        if (m_bottomBar.shown() && m_horizontalScrollBar.shown())
        {
            float x = m_horizontalScrollBar.position();
            float maxX = m_horizontalScrollBar.maxPosition();
            const float fadeX = event.scaleF(m_bodyScrollMetrics.stepSize.x);

            drawFade(RectSide::Left, x, fadeX);
            drawFade(RectSide::Right, maxX - x, fadeX);
        }
    }

    // **Measured where everything comes to rest, not where it stands.** A glide already in flight
    // is going to carry the item by the travel still to come, and the bar is going to end at
    // its target, so the overlaps are taken against where the item will be and the new position
    // is named from where the bar is heading. A run of requests then accumulates - each asks
    // for its own distance on top of the one before it, rather than for ground a glide is still
    // covering. With nothing in flight the target **is** the position and this is the layout as it
    // stands, so the two readings are one.
    //
    // A caller measuring a distance on screen for itself has to read the same view - see
    // Control::viewTravelRemaining - or it names a rect against the view in flight and this
    // scrolls back to it.
    //
    // A glide explains a change to a view the user is already looking at. A box short of its
    // first paint has no such change to explain and nothing on screen to travel from, so it
    // arrives at its position instead - a page being built lands where it belongs.
    void ScrollBox::scrollChildIntoView(Control& item, FloatRect itemRect)
    {
        // A panel's body slot can be empty - every other reader here tests it - and this line was
        // reaching through it. The answer it got was right by accident: containsNested opened
        // with a null-this test, which the language does not define and clang deletes. Asked
        // properly, a box with no body scrolls the same way a box whose body does not hold the
        // item does, which is what the base class is for.
        const Control* content = body();
        if (!content || !content->containsNested(item, CheckSelf::Yes))
            return PanelBase::scrollChildIntoView(item, itemRect);

        // The pointer has not moved the content here, so the mouse-down anchor does not follow
        // it: this scroll answers a control asking to be seen, not a drag or a wheel.
        m_scrolledInDragOrByWheel = false;

        const bool glide = isPainted() && shown();
        auto sendTo = [glide](ScrollBar& bar, float newPosition) {
            if (glide)
                bar.animatePosition(newPosition);
            else
                bar.setPosition(newPosition);
        };

        const FloatRect viewport = bodyRect();
        const FloatRect revealBounds{ viewport, -scaler().scaled8 };

        // The client rect is fixed to the box, and the content is what travels: the item is
        // carried by what is left of the glide, so this is where it comes to rest.
        const FloatPoint travel = scrollTravelRemaining();
        itemRect.offset(-travel);
        const float leftOverlap = revealBounds.left - itemRect.left;
        const float rightOverlap = itemRect.right - revealBounds.right;
        const float topOverlap = revealBounds.top - itemRect.top;
        const float bottomOverlap = itemRect.bottom - revealBounds.bottom;

        // Temporary, for the scroll-into-view defect.
        if constexpr (Diagnostic::Options::logScrollIntoView())
        {
            diagnosticLog(std::format(
                L"intoView item {:.0f} {:.0f} {:.0f} {:.0f}  client {:.0f} {:.0f} {:.0f} {:.0f}"
                L"  lrtb {:.0f} {:.0f} {:.0f} {:.0f}  travel {:.0f} {:.0f}"
                L"  h {:.0f} -> {:.0f}  v {:.0f} -> {:.0f}",
                itemRect.left, itemRect.top, itemRect.right, itemRect.bottom,
                revealBounds.left, revealBounds.top, revealBounds.right, revealBounds.bottom,
                leftOverlap, rightOverlap, topOverlap, bottomOverlap,
                travel.x, travel.y,
                m_horizontalScrollBar.position(), m_horizontalScrollBar.positionTarget(),
                m_verticalScrollBar.position(), m_verticalScrollBar.positionTarget()),
                &item);
        }

        if (m_verticalScrollBar.shown())
        {
            if (itemRect.top < viewport.top && bottomOverlap < 0.0f)
            {
                sendTo(m_verticalScrollBar,
                    m_verticalScrollBar.positionTarget() - topOverlap);
            }
            else if (itemRect.bottom > viewport.bottom && topOverlap < 0.0f)
            {
                sendTo(m_verticalScrollBar,
                    m_verticalScrollBar.positionTarget() + std::min(-topOverlap, bottomOverlap));
            }
        }
        if (m_bottomBar.shown() && m_horizontalScrollBar.shown())
        {
            if (itemRect.left < viewport.left && rightOverlap < 0.0f)
            {
                sendTo(m_horizontalScrollBar,
                    m_horizontalScrollBar.positionTarget() - leftOverlap);
            }
            else if (itemRect.right > viewport.right && leftOverlap < 0.0f)
            {
                sendTo(m_horizontalScrollBar,
                    m_horizontalScrollBar.positionTarget() + std::min(-leftOverlap, rightOverlap));
            }
        }
        // alternatively, we may correct the itemRect here and pass it to the inherited scrollControlIntoView()
        scrollIntoView();
    }

    void ScrollBox::childShownChanged(Control& child)
    {
        PanelBase::childShownChanged(child);
        // The corner already follows its parent, the bottom bar.
        if (&child == &m_verticalScrollBar)
            suppressChild(m_corner, !child.shown());
    }

    bool ScrollBox::isChildSearchable(const Control& child) const
    {
        return &child != &m_verticalScrollBar && &child != &m_bottomBar;
    }

    void ScrollBox::nestedMouseWheel(MouseWheelEvent& event)
    {
        if (m_verticalScrollBar.shown())
            return wheelScrolled(event, m_verticalScrollBar, -event.delta);
        if (m_bottomBar.shown() && m_horizontalScrollBar.shown())
            return wheelScrolled(event, m_horizontalScrollBar, -event.delta);
    }

    void ScrollBox::nestedMouseHWheel(MouseWheelEvent& event)
    {
        if (m_bottomBar.shown() && m_horizontalScrollBar.shown())
            return wheelScrolled(event, m_horizontalScrollBar, event.delta);
    }

    // Answered for a drag that started in the body, where the pointer is carrying the content
    // and leaving the view is a request for more of it. A drag that started on a bar travels up
    // through this box on its way out and asks nothing of it: the caption drags the window, and
    // the system's move loop reports the pointer here for as long as it lasts.
    void ScrollBox::nestedDrag(DragEvent& event)
    {
        const Control* content = body();
        if (!content || !content->containsNested(event.control(), CheckSelf::Yes))
            return;
        if (!event.pastThreshold())
            return;

        m_autoScrollZone = event.form().scaler().scale(k_autoScrollZone);

        FloatRect bounds = viewportInForm(event.form());

        // if the rect is too small making sure that scroll zones do not intersect each other
        const FloatPoint enlargement = FloatPoint{ m_autoScrollZone } - bounds.dimensions() / 2.0f;
        bounds.inflate(enlargement.componentMax({}));

        const ScopedPushPop<bool> dragging{ m_inDrag, true };
        if (m_verticalScrollBar.shown())
        {
            startOrStopAutoScrolling(m_verticalScrollBar.endButton(),
                event.currentPos().y, bounds.bottom);
            startOrStopAutoScrolling(m_verticalScrollBar.beginButton(),
                event.currentPos().y, bounds.top);
        }
        if (m_bottomBar.shown() && m_horizontalScrollBar.shown())
        {
            startOrStopAutoScrolling(m_horizontalScrollBar.endButton(),
                event.currentPos().x, bounds.right);
            startOrStopAutoScrolling(m_horizontalScrollBar.beginButton(),
                event.currentPos().x, bounds.left);
        }
    }

    void ScrollBox::nestedPressDown(PressDownEvent&)
    {
        m_scrolledInDragOrByWheel = false;
    }

    void ScrollBox::nestedPressUp(PressUpEvent& event)
    {
        if (m_scrolledInDragOrByWheel)
        {
            event.handled.propagationStopped = true;
            event.handled.preventClick = true;
        }

        if (m_verticalScrollBar.shown())
        {
            m_verticalScrollBar.endButton().stopAutoScroll();
            m_verticalScrollBar.beginButton().stopAutoScroll();
        }
        if (m_bottomBar.shown() && m_horizontalScrollBar.shown())
        {
            m_horizontalScrollBar.endButton().stopAutoScroll();
            m_horizontalScrollBar.beginButton().stopAutoScroll();
        }
        // after stopping the timers!
        m_scrolledInDragOrByWheel = false;
    }

    // The body slot in form coordinates: the window the body is seen through, and the one
    // answer behind every reader of it. bodyRect is measured from this box's **content** origin -
    // the point a child's topLeft is measured from - so the origin handed in is that point and
    // not the box's bounds, which sit a padding outside it.
    FloatRect ScrollBox::bodySlotInForm(FloatPoint contentOriginInForm) const
    {
        return FloatRect::FromDimensions(contentOriginInForm + bodyRect().topLeft(), bodyRect().dimensions());
    }

    bool ScrollBox::barsPaintedByBody() const
    {
        const Control* content = body();
        return Control::isNotNullAndShown(content);
    }

    void ScrollBox::showBars(bool verticalVisible, bool horizontalVisible) const
    {
        suppressChild(m_verticalScrollBar, !verticalVisible);
        suppressChild(m_bottomBar, !horizontalVisible);
        invalidate();
    }

    bool ScrollBox::autoVerticalBarNeeded(const AlignEvent& event,
        const float contentHeight) const
    {
        if (m_bodyOverranSlot)
            return *m_bodyOverranSlot;
        if (event.scaledMaxHeight() != k_maxFloat)
            return contentHeight > event.maxContentHeight();
        return m_verticalScrollBar.shown();
    }

    bool ScrollBox::autoHorizontalBarNeeded(const AlignEvent& event,
        const float contentWidth) const
    {
        if (event.scaledMaxWidth() != k_maxFloat)
            return contentWidth > event.maxContentWidth();
        return m_bottomBar.shown();
    }

    ScaledSize ScrollBox::remeasureWithBars(AlignEvent& event, const bool verticalVisible,
        const bool horizontalVisible)
    {
        showBars(verticalVisible, horizontalVisible);
        // A hidden bar was never measured at all - calculateChildren passes over what is not
        // visible - and the room one takes is part of what the box comes out as.
        calculateChildren(form());
        return PanelBase::calculateContent(event);
    }

    // **The slot a box inside another got** is the one fact its maximum cannot state: a window cut
    // short by its placement lowers the root's ceiling and no one else's. See Controls#auto
    void ScrollBox::settleAutoVerticalBar(AlignEvent& event)
    {
        if (m_scrollBars != ScrollBars::Auto)
            return;
        // A root is measured against its window already - see FormBase::adjustRootMetrics.
        if (!parent())
            return;
        // **Not while the form is asking for a window.** That pass lays the box out at the
        // content's own size, so its slot is no viewport - see FormBase::isMeasuringPlacement.
        if (isFormMeasuringPlacement())
            return;
        const Control* content = body();
        const bool overran = content
            && content->shown()
            && content->scaledHeight() > bodyRect().height() + k_overrunTolerance;
        m_bodyOverranSlot = overran;
        // The pass this asks for stands the bar the answer names, and the body it lays out gives
        // the same answer: a body laid out narrower is never shorter, nor a wider one taller.
        if (m_verticalScrollBar.visible() && overran != m_verticalScrollBar.shown())
            event.invalidatePass();
    }

    // A notch names a place to send the view to, so the content travels there and is watched on
    // the way. The steps are measured from where the position is heading rather than from where
    // it has reached, so notches arriving faster than a glide lasts add up into one longer
    // journey instead of each one starting the distance over.
    //
    // The event is answered only where a bar takes it: a wheel over a box that scrolls in
    // neither direction belongs to whatever encloses that box.
    void ScrollBox::wheelScrolled(MouseWheelEvent& event, ScrollBar& bar, float steps)
    {
        event.handled = true;
        // The pointer holds still while the content moves under it, so the hover and the
        // mouse-down anchor are carried along with the content for the length of the glide.
        m_scrolledInDragOrByWheel = true;
        bar.animatePositionBySteps(steps);
    }

    void ScrollBox::startOrStopAutoScrolling(SliderBase::ScrollButton& button, float current, float boundary)
    {
        float sign = button.direction() == ScrollDirection::ToBegin ? -1.0f : 1.0f;
        float spot = boundary - sign * m_autoScrollZone;
        float distance = sign * (current - spot);
        if (distance > 0.0f)
        {
            float speed = std::min(1.0f + distance / m_autoScrollZone, k_maxAutoScrollSpeed);
            m_scrolledInDragOrByWheel = true;
            button.startAutoScroll(speed);
        }
        else
            button.stopAutoScroll();
    }

    // The mouse-down anchor and the hover follow the content whenever the content traveled
    // without the pointer carrying it there - a wheel glide, a drag autoscroll. A bar held by
    // the pointer is the one case they do not: the content is moving because the pointer is
    // moving, so an anchor following it would add the content's travel to the pointer's own and
    // every move would name a larger one. The repeat is skipped with it, which also keeps a
    // thumb drag from re-entering itself through the mouse move it would ask for.
    void ScrollBox::bodyScrolled(FloatPoint change)
    {
        // Said before the two answers below, which are about the **pointer** and not about the
        // content: whatever else a scroll does or does not do, the content has moved, and
        // anything holding a picture of where it was has to be told. See FormBase::contentMoved.
        form().contentMoved(*body());

        if (!m_scrolledInDragOrByWheel)
            return;
        if (m_verticalScrollBar.positionHeldByPointer()
            || m_horizontalScrollBar.positionHeldByPointer())
            return;
        form().offsetMouseDownPos(-change);
        if (!m_inDrag)
            form().mouseTick();
    }



    //----------------------------------------------------------------------------


    export template <IsControl BodyType>
        // A scroll box whose body is a control of the named type.
        class ScrollBoxWith : public WithBody<ScrollBox, BodyType>
    {
    public:
        using WithBody<ScrollBox, BodyType>::WithBody;
    };


}
