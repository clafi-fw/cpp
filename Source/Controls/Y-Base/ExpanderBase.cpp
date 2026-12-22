module ClaFi.Controls.Base.ExpanderBase;

import ClaFi.Core.AppTheme_AnimationSlots;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine;
import ClaFi.Core.TextEngine.Layout;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.System.Animation;
import ClaFi.Core.System.Scaler;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    void ExpanderButton::setExpanded(Control& host, const bool expanded)
    {
        const float target = expanded ? 1.0f : 0.0f;
        if (!host.isPainted() || !host.shownInTree())
        {
            host.stopAnimation(AnimationSlots::Expander);
            m_factor = target;
            return;
        }
        host.animate(AnimationSlots::Expander, m_factor, target, [this](AnimateParams& params) {
            m_factor = params.value;
            invalidate();
        });
    }

    float TreeRows::scaledTextOffset(const Scaler& scaler, const std::size_t level)
    {
        // Each part rounds to pixels separately when the header lays out its button.
        return scaler.scale(indent(level)) + scaler.scale(MarkSize)
            + scaler.scale(MarkPadding) * 2.0f + scaler.scale(Gap);
    }

    // ExpanderHeader

    CursorShape ExpanderHeader::cursor() const
    {
        return m_hoveredLink ? CursorShape::Hand : PanelBase::cursor();
    }

    void ExpanderHeader::setTreeIndent(const std::optional<float> indent)
    {
        if (m_treeIndent == indent)
            return;
        m_treeIndent = indent;
        const ExpanderViewMode layout = indent ? ExpanderViewMode::TreeNode : m_viewMode;
        const bool leadingButton = layout == ExpanderViewMode::TreeNode || layout == ExpanderViewMode::Ellipsis;
        if (leadingButton != (leftBar() == &m_button))
            swapLeftAndRightBars();
        setTextPlacement(textPlacementFor(layout));
        if (m_viewMode == ExpanderViewMode::Divider)
            suppressChild(*body(), indent.has_value());
        invalidateFormAlign();
    }

    void ExpanderHeader::nestedMouseMove(const MouseMoveEvent& event)
    {
        PanelBase::nestedMouseMove(event);
        if (hoverLink(&event.control == this ? linkAt(event.posOnForm) : std::nullopt))
        {
            Tooltip::hoveredZoneChanged();
        }
    }

    void ExpanderHeader::hoverLeave()
    {
        PanelBase::hoverLeave();
        hoverLink({});
    }

    // Only a mouse click lands on a link - a key names no point in the label, and Return answers
    // for the keyboard in nestedKeyDown. **A click from a key toggles the section**, as a
    // mouse click on the chevron does; a mouse click on the strip leaves that to the chevron and
    // to a double click. A tree node's click is its row's pick from either, and toggles nothing.
    void ExpanderHeader::click(ClickEvent& event)
    {
        if (Input::mouse().active())
        {
            std::optional<TextLink> link = linkAt(event.clickPos());
            if (link.has_value())
            {
                event.stopPropagation();
                followLink(std::move(link->target), event.stamp);
                return;
            }
        }
        else if (m_viewMode != ExpanderViewMode::TreeNode)
        {
            toggleIntoView();
        }
        PanelBase::click(event);
    }

    void ExpanderHeader::nestedAdjustTooltip(AdjustTooltipEvent& event)
    {
        if (!m_hoveredLink || !isDirectlyHovered())
        {
            PanelBase::nestedAdjustTooltip(event);
            return;
        }

        const FloatRect anchor = textBounds(formContext(), boundsInForm());
        GetLinkTooltipEvent linkEvent{ *this, m_hoveredLink->target, m_hoveredLink->range, event,
            anchor };
        emitEvent(linkEvent);
        linkEvent.writeDefaultTooltip();
    }

    // **A link is what the menu is about** where one stands under the pointer or, from the
    // keyboard, where the focus is on the header - the label's first link then. A handler that
    // has shown the link's menu stops the request; one that has not leaves it to go on up as from
    // anywhere else on the header.
    void ExpanderHeader::nestedContextPopup(ContextPopupEvent& event)
    {
        std::optional<TextLink> link;
        if (event.mousePos)
        {
            link = linkAt(*event.mousePos);
        }
        else if (event.control == this)
        {
            link = firstLink();
        }
        if (link)
        {
            emitEvent<LinkContextPopupEvent>(*this, std::move(*link), event);
            if (event.propagationStopped())
                return;
        }
        PanelBase::nestedContextPopup(event);
    }

    // **Return follows the label's first link** where the label has one, as Return on a grid cell
    // follows the cell's, and is the header's own click where it has none. Handled before the
    // follow, which may take down the page the header stands on.
    //
    // **Right opens the header and Left closes it**, as on a tree node, and the header keeps both
    // keys when there is nothing to open or close. A tree node leaves those to the tree, where
    // Left climbs to the node above and Right steps into the rows.
    void ExpanderHeader::nestedKeyDown(KeyDownEvent& event)
    {
        if (event.key == Keys::Return)
        {
            std::optional<TextLink> link = firstLink();
            if (link)
            {
                event.handled = true;
                followLink(std::move(link->target), event.stamp);
                return;
            }
        }
        const bool opens = Shortcut{ Keys::Right }.matches(event);
        if (opens || Shortcut{ Keys::Left }.matches(event))
        {
            const bool acts = opens != m_expanded;
            if (acts)
                toggleIntoView();
            if (acts || m_viewMode != ExpanderViewMode::TreeNode)
            {
                event.handled = true;
                return;
            }
        }
        PanelBase::nestedKeyDown(event);
    }

    void ExpanderHeader::followLink(std::wstring target, const InputStamp stamp)
    {
        LinkClickEvent::activate(*this, form(), std::move(target), stamp);
    }

    DrawTextResult ExpanderHeader::drawText(PaintEvent& event, const FloatRect& textBounds,
        const Text& text)
    {
        return drawTextWithHover(event, textBounds, text, m_hoveredLink ? m_hoveredLink->range : TextRange{});
    }

    // **The header's own gestures open a section into view.** setExpanded leaves the view where it
    // stands - a tree built again with its nodes open, Expand all, a reveal - and a caller that
    // wants a scroll asks for one of its own.
    void ExpanderHeader::expandIntoView()
    {
        setExpanded(true);
        scrollSectionIntoView();
    }

    void ExpanderHeader::toggleIntoView()
    {
        if (m_expanded)
            setExpanded(false);
        else
            expandIntoView();
    }

    // Asked the way paintOwnText draws the label: the same box, and the point measured from where
    // the anchor put the block in it.
    std::optional<TextLink> ExpanderHeader::linkAt(const PointInForm point) const
    {
        const FormContext& context = formContext();
        Text buffer;
        const Text& label = adjustedText(context, buffer, EventPhase::Paint);
        if (!label.firstLink())
            return std::nullopt;
        const FloatRect bounds = textBounds(context, boundsInForm());
        if (!FloatRect::intersection(bounds, visibleRectInForm()).contains(point))
        {
            return std::nullopt;
        }
        return textEngine().linkAt(context, label, bounds, textAnchor(), point, wordWrap(), textFormat());
    }

    std::optional<TextLink> ExpanderHeader::firstLink() const
    {
        Text buffer;
        const Text& label = adjustedText(formContext(), buffer, EventPhase::Paint);
        return label.firstOwnedLink();
    }

    bool ExpanderHeader::hoverLink(std::optional<TextLink> link)
    {
        if (link == m_hoveredLink)
        {
            return false;
        }
        m_hoveredLink = std::move(link);
        invalidate();
        return true;
    }
}
