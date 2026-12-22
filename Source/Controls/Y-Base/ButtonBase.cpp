module ClaFi.Controls.Base.ButtonBase;

import ClaFi.Icons.CheckMark;
import ClaFi.Icons.DialogIcon;
import ClaFi.Icons.OpenChevron;

import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.AppTheme_Theme;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;
import ClaFi.Core.Context.DrawIconEvent;

namespace ClaFi::Controls
{

    // The selection mark. A mouse click on it is its button's - see ButtonSurface::nestedClick.
    class SelectionIndicator : public Control
    {
    public:
        using Control::Control;
        ClickTarget clickTarget() const override { return ClickTarget::Self; }
    };

    // ButtonSurface

    ButtonSurface::~ButtonSurface()
    {
        releaseChildren();
    }

    void ButtonSurface::setIndicatorVisibility(const IndicatorVisibility value)
    {
        if (value == m_indicatorVisibility)
            return;

        m_indicatorVisibility = value;
        applyIndicatorVisibility();
    }

    void ButtonSurface::setIndicatorStyle(const IndicatorStyle value)
    {
        if (value == m_indicatorStyle)
            return;

        m_indicatorStyle = value;
    }

    void ButtonSurface::setShowSelectionOnSurface(const ShowSelectionOnSurface value)
    {
        if (m_showSelectionOnSurface == value)
            return;

        m_showSelectionOnSurface = value;
        if (selectedFactor())
            invalidate();
    }

    void ButtonSurface::applyButtonLayout(const ButtonLayout layout, const IconSize size,
        const IndicatorPlacement placement)
    {
        if (layout == m_buttonLayout && size == m_iconSize && placement == m_indicatorPlacement)
        {
            return;
        }
        m_buttonLayout = layout;
        m_iconSize = size;
        m_indicatorPlacement = placement;
        invalidateFormAlign();
    }

    void ButtonSurface::applyOptionalIconLayout(const ButtonLayout layout, const IconSize size)
    {
        const bool hasIcon = size.x > 0.0f && size.y > 0.0f;
        applyButtonLayout(hasIcon ? layout : ButtonLayout::TextOnly,
            hasIcon ? size : iconSize(), indicatorPlacement());
    }

    void ButtonBase::setButtonLayout(const ButtonLayout layout)
    {
        applyButtonLayout(layout, iconSize(), indicatorPlacement());
    }

    void ButtonBase::setIconSize(const IconSize size)
    {
        applyButtonLayout(buttonLayout(), size, indicatorPlacement());
    }

    void ButtonBase::setIndicatorPlacement(const IndicatorPlacement placement)
    {
        applyButtonLayout(buttonLayout(), iconSize(), placement);
    }

    void ButtonSurface::setEndIcon(EndIcon value)
    {
        if (value == m_endIcon)
            return;

        m_endIcon = value;
        invalidateFormAlign();
    }

    ControlSpan ButtonSurface::controls()
    {
        return m_childCount ? ControlSpan{ m_children.data(), m_childCount } : RichControl::controls();
    }

    void ButtonSurface::adjustChildMetrics(AdjustMetricsEvent& event) const
    {
        if (&event.control != m_indicator)
        {
            RichControl::adjustChildMetrics(event);
            return;
        }

        // Both indicators are sized alike - see AnyIndicator.
        event.metrics = event.styleMetrics(event.indices().selectionIndicator);
        // A mark shown on hover has nothing at rest, so it arrives the way a tool button's
        // surface does.
        if (m_indicatorVisibility == IndicatorVisibility::Hover)
        {
            const ControlMetrics& hoverMetrics = event.styleMetrics(event.indices().hoverIndicator);
            event.metrics.restInset = hoverMetrics.restInset;
            event.metrics.pressInset = hoverMetrics.pressInset;
            event.metrics.surfaceGrowInScale =
                event.styleMetrics(event.indices().toolButton).surfaceGrowInScale;
        }
        switch (m_indicatorStyle)
        {
            case IndicatorStyle::Check:
                break;
            case IndicatorStyle::Radio:
                event.metrics.radius = event.metrics.minSize.y / 2.0f;
                break;
            case IndicatorStyle::Custom:
                break;
        }
    }

    void ButtonSurface::adjustChildPaint(AdjustPaintEvent& event)
    {
        RichControl::adjustChildPaint(event);
        if (&event.control() != m_indicator)
            return;

        // All below is for the indicator

        event.setColorRules(m_indicatorVisibility == IndicatorVisibility::Hover
            ? event.indices().hoverIndicator
            : event.indices().selectionIndicator);

        event.setParentSelectedAmount(1.0f);
        event.setParentPressedAmount(1.0f);

        event.setParentHotAmount(1.0f);
    }

    void ButtonSurface::paintChildSurface(PaintEvent& event)
    {
        if (&event.control() == m_indicator && m_indicatorStyle == IndicatorStyle::Custom)
            return;
        RichControl::paintChildSurface(event);
    }

    // The mark goes over the box's ring, so it is drawn after the frame.
    void ButtonSurface::paintChildFrame(PaintEvent& event)
    {
        if (&event.control() != m_indicator)
        {
            RichControl::paintChildFrame(event);
            return;
        }

        switch (m_indicatorStyle)
        {
            case IndicatorStyle::Check:
            {
                RichControl::paintChildFrame(event);

                // The mark draws as geometry rather than staged pixels. Staging is free on the
                // CPU backend, which hands back a window onto the back buffer, but on a GPU one
                // it is a scratch buffer, a CPU rasterization and a texture upload for every
                // mark on screen, every frame - which is what a list of selected items turns
                // into. As a path it goes to the GPU as a filled outline and to the CPU
                // rasterizer as it did before.
                //
                // The factors handed over are this button's, not the ones on the event. The
                // event belongs to the indicator child, which carries none of the selection,
                // and the mark is drawn by how far pressed and selected have traveled.
                DrawIconEvent iconEvent = event.iconEvent(event.controlBounds());
                Icons::CheckMark::draw(iconEvent, factors());
                break;
            }
            case IndicatorStyle::Radio:
            {
                RichControl::paintChildFrame(event);
                // We already adjusted original surface radius to make it look like a circle,
                // so surface and border are already perfect as they are so now it acts as an
                // outer ring. Now we only need to paint the hole in the "donut".
                //
                // TODO: at 125% this is not quite right - it kind of works, but the indicator
                // bounds need to be snapped into the pixel grid, and the same holds for the
                // check mark. Work out where the snapping belongs.
                if (const float selK = selectedFactor())
                {
                    // hole in the "donut"
                    event.canvas().fillCircle(
                        event.center(),
                        selK * event.scaleF(4.0f),
                        event.textRgb(InkGrade::Strongest));
                }
                break;
            }
            case IndicatorStyle::Custom:
                break;
        }
    }

    void ButtonSurface::adjustPaint(AdjustPaintEvent& event)
    {
        RichControl::adjustPaint(event);
        // Told to the event rather than taken out of the color rules: Button assigns its whole
        // rule set after this runs, and a cleared rule would come straight back with it.
        if (m_showSelectionOnSurface == ShowSelectionOnSurface::No)
            event.dropSelectedSurface();
    }

    void ButtonSurface::paintSurface(PaintEvent& event)
    {
        RichControl::paintSurface(event);
        paintIconLayer(event);
    }

    void ButtonSurface::paintIconLayer(PaintEvent& event)
    {
        if (!showsIcon())
            return;

        FloatRect rect = iconRect(event);
        DrawIconEvent event2 = event.iconEvent(rect);
        drawIcon(event2);
    }

    void ButtonSurface::paintOwnText(PaintEvent& event)
    {
        if (ButtonSurface::showsCaption())
            RichControl::paintOwnText(event);
    }

    void ButtonSurface::visitSearchTexts(const SearchTextVisitor& visit)
    {
        if (ButtonSurface::showsCaption())
            RichControl::visitSearchTexts(visit);
    }

    FloatRect ButtonSurface::iconRect(const PaintEvent& event) const
    {
        FloatRect result = { event.controlBounds(), -event.padding() };
        float contentBottom = result.bottom;
        adjustForIndicator(event.spacing(), result);
        FloatPoint contentBounds = result.dimensions();
        ScaledSize scaledSize = event.scaleF(m_iconSize);
        result.setDimensions(scaledSize);
        switch (m_buttonLayout)
        {
            case ButtonLayout::IconLeft:
                result.offset(0, (contentBounds.y - result.height()) / 2.0f);
                break;
            case ButtonLayout::IconTopCenter:
                result.offset((contentBounds.x - scaledSize.x) / 2.0f, 0.0f);
                break;
            case ButtonLayout::IconBottomLeft:
                result.offset(0.0f, contentBottom - result.bottom);
                break;
            case ButtonLayout::IconOnly:
                // Center
                result.offset((contentBounds - scaledSize) / 2.0f);
                break;
            case ButtonLayout::TextOnly:
            case ButtonLayout::IconTopLeft:
                break;
        }
        return result;
    }

    void ButtonSurface::adjustTextRect(AdjustTextRectEvent& event) const
    {
        adjustForSideParts(event.spacing, event.scale(m_iconSize.x), event.textBounds);
        switch (m_buttonLayout)
        {
            case ButtonLayout::IconTopLeft:
            case ButtonLayout::IconTopCenter:
                event.textBounds.top += event.scale(m_iconSize.y);
                if (event.textBounds.height() > 0)
                    event.textBounds.top += event.spacing.y;
                break;
            case ButtonLayout::IconBottomLeft:
                event.textBounds.bottom -= event.scale(m_iconSize.y);
                if (event.textBounds.height() > 0)
                    event.textBounds.bottom -= event.spacing.y;
                break;
            case ButtonLayout::IconLeft:
            case ButtonLayout::TextOnly:
            case ButtonLayout::IconOnly:
                break;
        }
        RichControl::adjustTextRect(event);
    }

    void ButtonSurface::adjustText(AdjustTextEvent& event) const
    {
        RichControl::adjustText(event);

        if (m_endIcon == EndIcon::None)
            return;

        // Tagged by its kind: two marks of one size compare equal without it.
        const InTextIcon mark{ endIconSize(), [kind = m_endIcon](DrawIconEvent& iconEvent) {
            drawEndIcon(iconEvent, kind);
        }, Tag{ m_endIcon } };
        event.text << FlexSpace{ k_endIconGap } << mark;
    }

    float ButtonSurface::endIconSize() const
    {
        switch (m_endIcon)
        {
            case EndIcon::None:
                return 0.0f;
            case EndIcon::OpensWindow:
                return k_endIconSize;
            case EndIcon::OpensList:
                return k_listMarkSize;
        }
        return 0.0f;
    }

    void ButtonSurface::drawEndIcon(DrawIconEvent& event, EndIcon kind)
    {
        switch (kind)
        {
            case EndIcon::None:
                break;
            case EndIcon::OpensWindow:
                Icons::DialogIcon::draw(event);
                break;
            case EndIcon::OpensList:
                Icons::OpenChevron::drawRight(event);
                break;
        }
    }

    bool ButtonSurface::showsCaption() const
    {
        return m_buttonLayout != ButtonLayout::IconOnly;
    }

    void ButtonSurface::nestedAdjustTooltip(AdjustTooltipEvent& event)
    {
        RichControl::nestedAdjustTooltip(event);

        // The overflown text is a tooltip of its own: the control's own lines, with no header.
        if (event.placement == FormPlacement::OverText)
            return;
        // Menu items already show the caption and shortcut in the menu.
        const ActionPresenterRole role = actionPresenterRole();
        if (role == ActionPresenterRole::MenuItem || role == ActionPresenterRole::SubmenuOpener)
            return;

        GetShortcutEvent shortcutEvent{ *this };
        emitEvent(shortcutEvent);
        const std::wstring shortcut = shortcutEvent.shortcut.text();

        if (showsCaption() && shortcut.empty() && event.text.empty())
            return;

        // A handler can supply the whole caption for a tooltip without a body.
        if (event.header.caption.empty() || !event.text.empty())
        {
            event.header.caption = text();
        }
        event.header.shortcut = shortcut;
    }

    // **An icon-only button does not lay its text out.** Its words are what the tooltip says - see
    // nestedAdjustTooltip - and paintOwnText draws none of them, so they take no space in either
    // pass. calculateContent answers for that mode with the icon alone, and the align pass
    // re-measures a wrapping text against the box the control was granted and takes that answer as
    // its content: a button measuring words it never shows comes out as tall as they are wrapped
    // in its own width - three lines for a three-word tooltip - and spills out of the bar it
    // stands in.
    ScaledSize ButtonSurface::measureText(AlignEvent& event, ScaledSize maxDimensions,
        const Text& text)
    {
        if (!ButtonSurface::showsCaption())
            return {};

        const float iconWidth = event.scale(m_iconSize).x;
        // **A wrapping text is broken in the box it is drawn in**, and the box handed in here is
        // the content's: what stands beside the text is taken off it the way adjustTextRect takes
        // it.
        if (wordWrap())
        {
            FloatRect box = FloatRect::FromSize(maxDimensions.toFloat());
            adjustForSideParts(event.scaledSpacing(), iconWidth, box);
            maxDimensions.x = std::max(box.width(), 0.0f);
        }

        // **A picture standing over the words sets the width**, and the words wrap under it. Asked
        // against the whole box instead, a caption longer than the picture comes out on **one
        // line** and the button is as wide as its name - a button wider than the thing it is built
        // around, and every name a different width. In a lane of equal shares that is worse than
        // untidy: the widest name in the stack sizes every share in it, so one long caption drops
        // a whole column out of the grid. A caption that does not wrap has nothing to wrap under
        // the picture, and stands on one line at its own width. See Controls-Base
        if (wordWrap()
            && iconWidth > 0.0f
            && (hasIconAboveText(m_buttonLayout) || m_buttonLayout == ButtonLayout::IconBottomLeft))
        {
            maxDimensions.x = std::min(maxDimensions.x, iconWidth);
        }

        return RichControl::measureText(event, maxDimensions, text);
    }

    void ButtonSurface::calculateChildren(FormBase& form)
    {
        if (m_indicator)
        {
            const float markSize = form.styleMetrics(form.indices().selectionIndicator).minSize.x;
            const float sz = form.scaler().scale(markSize);
            setControlPlacement(*m_indicator, { 0, 0 }, { sz, sz });
        }
    }

    // An icon-only button lays no text out, so its icon stands where the text would.
    ScaledSize ButtonSurface::calculateContent(AlignEvent& event)
    {
        if (!ButtonSurface::showsCaption())
            return contentAroundText(event, event.scale(m_iconSize));
        return RichControl::calculateContent(event);
    }

    // **The icon and the indicator around the words**, in the measuring pass and the align pass
    // alike. See Controls-Base
    ScaledSize ButtonSurface::contentAroundText(AlignEvent& event,
        const ScaledSize text) const
    {
        const ScaledSize scaledIconSize = event.scale(m_iconSize);
        ScaledSize result = text;

        // Icon
        switch (m_buttonLayout)
        {
            case ButtonLayout::IconLeft:
            {
                if (result.x)
                    result.x += event.scaledSpacingX();

                result.x += scaledIconSize.x;
                result.y = std::max(result.y, scaledIconSize.y);
                break;
            }
            case ButtonLayout::IconTopLeft:
            case ButtonLayout::IconTopCenter:
            case ButtonLayout::IconBottomLeft:
            {
                if (result.y)
                    result.y += event.scaledSpacingY();

                result.y += scaledIconSize.y;
                result.x = std::max(result.x, scaledIconSize.x);
                break;
            }
            case ButtonLayout::TextOnly:
            case ButtonLayout::IconOnly:
                break;
        }

        // Indicator
        if (m_indicatorVisibility != IndicatorVisibility::None)
        {
            ScaledSize indicatorSize = m_indicator->scaledWidth();
            switch (m_indicatorPlacement)
            {
                case IndicatorPlacement::LeftCenter:
                case IndicatorPlacement::TopLeft:
                    if (result.x)
                        result.x += event.scaledSpacingX();

                    result.x += indicatorSize.x;
                    break;
                case IndicatorPlacement::OverlayTopLeft:
                    result.x = std::max(result.x, indicatorSize.x);
                    break;
            }
            result.y = std::max(result.y, indicatorSize.y);
        }
        return result;
    }

    void ButtonSurface::alignContent(AlignEvent& event, ScaledPosition position, ScaledSize& dimensions)
    {
        if (Control::isNotNullAndVisible(m_indicator))
        {
            switch (m_indicatorPlacement)
            {
                case IndicatorPlacement::LeftCenter:
                    // The content box does not begin at {0, 0} when the control separates its child
                    // padding from its content padding, so the indicator follows the given position
                    // rather than the placeholder placement calculateChildren() left it at.
                    setControlScaledLeft(*m_indicator, position.x);
                    placeControlToVerticalCenter(*m_indicator, position.y, position.y + dimensions.y);
                    position.x += m_indicator->scaledWidth();
                    if (dimensions.x)
                        position.x += event.scaledSpacingX();

                    break;
                case IndicatorPlacement::TopLeft:
                case IndicatorPlacement::OverlayTopLeft:
                    break;
            }
        }
        RichControl::alignContent(event, position, dimensions);
    }

    void ButtonSurface::nestedPressDown(PressDownEvent& event)
    {
        injectCtrl(event);
        RichControl::nestedPressDown(event);
    }

    void ButtonSurface::nestedPressUp(PressUpEvent& event)
    {
        // TODO: make PressUpEvent a ClickEventBase so this can go through injectCtrl
        if (&event.control == m_indicator)
        {
            //affects selection in BaseListView
            event.modifiers.ctrl = true;
        }
        RichControl::nestedPressUp(event);
    }

    void ButtonSurface::click(ClickEvent& event)
    {
        injectCtrl(event);
        RichControl::click(event);
    }

    // The mark takes the mouse click on it, and the button's own click is raised from here with
    // Ctrl set. The walk goes on up with Ctrl set too, so a stack above reads a toggle of this
    // item. A handler that stops the button's click spends the whole click.
    void ButtonSurface::nestedClick(NestedClickEvent& event)
    {
        if (&event.clickedControl == m_indicator)
        {
            event.modifiers.ctrl = true;
            ClickEvent ownClick{ *this, event.form, event.stamp };
            ownClick.modifiers = event.modifiers;
            click(ownClick);
            if (ownClick.propagationStopped())
            {
                event.stopPropagation();
                return;
            }
        }
        RichControl::nestedClick(event);
    }

    // A double click on the mark is spent here, which keeps a host that opens on a double click
    // from opening when its mark is pressed twice.
    void ButtonSurface::nestedDoubleClick(NestedDoubleClickEvent& event)
    {
        if (&event.clickedControl == m_indicator)
        {
            event.stopPropagation();
            return;
        }
        RichControl::nestedDoubleClick(event);
    }

    // A key or a call from code leaves the pointer wherever it rests, so only a press reads it.
    void ButtonSurface::nestedControlFocusing(FocusEvent& event)
    {
        if (event.byMouse)
            injectCtrl(event);
        RichControl::nestedControlFocusing(event);
    }

    Control& ButtonSurface::addChild(ControlPtr&& control)
    {
        if (!control)
            noReach("ButtonSurface::addChild was given an empty control");

        if (m_childCount == k_maxChildren)
            noReach("ButtonSurface has room for one child besides the selection indicator");

        Control& result = *control;
        m_children[m_childCount] = std::move(control);
        ++m_childCount;
        return result;
    }

    Control& ButtonSurface::insertIndicator()
    {
        if (m_childCount == k_maxChildren)
            noReach("ButtonSurface has room for one child besides the selection indicator");

        // A derived class may have registered its child before the indicator was ever asked for,
        // so make room at the front rather than appending.
        for (std::size_t i = m_childCount; i != 0; --i)
            m_children[i] = std::move(m_children[i - 1]);

        ++m_childCount;
        m_children[0] = std::make_unique<SelectionIndicator>(CreateParams{ *this });
        return *m_children[0];
    }

    void ButtonSurface::applyIndicatorVisibility()
    {
        if (m_indicatorVisibility == IndicatorVisibility::None)
        {
            if (m_indicator)
                m_indicator->hide();

            return;
        }
        if (!m_indicator)
            m_indicator = &insertIndicator();

        if (!m_indicator->visible())
            m_indicator->show();
        else
            m_indicator->invalidate();
    }

    void ButtonSurface::injectCtrl(ClickEventBase& event)
    {
        if (!m_indicator)
            return;

        // A press on the indicator means the same as a press with Ctrl held: take this item
        // in or out of the selection and leave the rest of it alone.
        //
        // The event does not always say so by itself. The indicator's MouseFocus is Parent, so
        // setFocusByPress climbs past it to the button before it builds the FocusEvent,
        // and that event arrives here already named after the button. What the mouse is over
        // is what still tells the two apart while the mouse is what acted - a key reaching the
        // button leaves the pointer wherever it rests. A hidden indicator cannot be hovered, so
        // the test needs no separate visibility check.
        if (event.control != m_indicator && !indicatorPointedAt())
            return;

        // affects multi-selection behavior (StackView)
        event.modifiers.ctrl = true;
        // actual control to select
        event.control = this;
    }

    bool ButtonSurface::indicatorPointedAt() const
    {
        return m_indicator && Input::mouse().active() && m_indicator->isHovered();
    }

    void ButtonSurface::adjustForIndicator(ScaledSpacing spacing, FloatRect& rect) const
    {
        switch (m_indicatorVisibility)
        {
            case IndicatorVisibility::None:
                break;
            default:
                switch (m_indicatorPlacement)
                {
                    case IndicatorPlacement::LeftCenter:
                    case IndicatorPlacement::TopLeft:
                        rect.left += m_indicator->scaledWidth();
                        if (rect.width() > 0)
                            rect.left += spacing.x;
                        break;
                    case IndicatorPlacement::OverlayTopLeft:
                        break;
                }
                break;
        }
    }

    void ButtonSurface::adjustForSideParts(ScaledSpacing spacing, const float iconWidth,
        FloatRect& rect) const
    {
        adjustForIndicator(spacing, rect);
        if (m_buttonLayout != ButtonLayout::IconLeft)
            return;
        rect.left += iconWidth;
        if (rect.width() > 0)
            rect.left += spacing.x;
    }

    void ButtonBase::bindAlwaysOnTop(FormBase& target)
    {
        bindChoice([&target] {
            return target.isAlwaysOnTop();
        }, [&target] {
            target.setAlwaysOnTop(!target.isAlwaysOnTop());
        }, { .refresh = ChoiceRefresh::Self });
        if (!target.canSetAlwaysOnTop())
        {
            hide();
        }
    }
}
