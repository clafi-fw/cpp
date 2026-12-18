module;
#include "../Y-Core/System/EventBindings.h"
export module ClaFi.Controls.Base.ExpanderBase;

import ClaFi.Controls.Base.PanelBase;
import ClaFi.Controls.Button;
import ClaFi.Controls.Divider;
import ClaFi.Icons.ExpanderMark;
import ClaFi.Core.AppTheme_AnimationSlots;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.Animation;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.Scaler;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;
import ClaFi.Core.Context.DrawIconEvent;

namespace ClaFi::Controls
{
    export namespace TreeRows
    {
        constexpr float Inset = 6.0f;
        constexpr float MarkSize = 12.0f;
        constexpr float MarkPadding = 3.0f;
        constexpr float Gap = 4.0f;
        constexpr float Step = MarkSize + MarkPadding * 2.0f;

        [[nodiscard]] constexpr float indent(std::size_t level)
        {
            return static_cast<float>(level) * Step;
        }

        [[nodiscard]] float textLead(const Scaler&, std::size_t level);
    }

    // What an expander draws of itself: a section its style, the other looks nothing - a
    // control that wears no style paints nothing in any state, which is what leaves it
    // standing on the surface it was put on. The header answers for its own look.
    export [[nodiscard]] inline OptionalElementIndex expanderStyle(ElementIndex style,
        ExpanderViewMode viewMode)
    {
        if (viewMode == ExpanderViewMode::Section)
            return style;
        return std::nullopt;
    }

    // The chevron a header carries, for the mouse alone - the keyboard works the header.
    export class ExpanderButton : public ToolButton
    {
    public:
        template<typename... Args>
        explicit ExpanderButton(const CreateParams&, Args&&...);
    };

    template<typename ...Args>
    ExpanderButton::ExpanderButton(const CreateParams& params, Args &&... args)
        :
        ToolButton{
            params,
            NavigationReach::No,
            MouseFocus::Keep,
            ButtonViewMode::IconOnly,
            IconSize{ TreeRows::MarkSize },
            ShowSelectionOnSurface::No, // visible in grids
            std::forward<Args>(args)...
        }
    {
    }

    export class ToggleExpandedEvent: public Event
    {
    public:
        explicit ToggleExpandedEvent(bool expanded) : m_expanded{ expanded }{}
        bool expanded() const { return m_expanded; }
    private:
        bool m_expanded;
    };

    // The strip an expander is picked and opened by.
    export class ExpanderHeader : public PanelBase
    {
    public:
        std::wstring_view diagnosticText() const override { return L"ExpanderHeader"; }
    public:
        template<typename... Args>
        explicit ExpanderHeader(const CreateParams& params, Args&&...);
    public:
        // Return follows the first link in the label. See Controls#linkclickevent
        DECLARE_EVENT(LinkClickEvent, OnLinkClick, onLinkClick)
        // The link tooltip is anchored to the label. See Controls#getlinktooltipevent
        DECLARE_EVENT(GetLinkTooltipEvent, OnGetLinkTooltip, onGetLinkTooltip)
        // A keyboard request uses the first link. See Controls#linkcontextpopupevent
        DECLARE_EVENT(LinkContextPopupEvent, OnLinkContextPopup, onLinkContextPopup)
    public:
        void invalidateChevron() const { m_button.invalidate(); }
        void toggleExpanded() { setExpanded(!expanded()); }
        bool expanded() const { return m_expanded; }
        float expandedFactor() const { return m_expandedFactor; }
        void setExpanded(bool value);   // leaves the view as it is, unlike the header's gestures
        [[nodiscard]] ExpanderViewMode viewMode() const { return m_viewMode; }
        // The header shows the label in every look, so a host spells the header text one way and
        // the button stays a target of its own.
        void setHeaderText(const Text& value) { text() = value; }
        // How far the content stands in past the left padding, in design units.
        void setLead(float value);
        ExpanderButton& button() { return m_button; }
        const ExpanderButton& button() const { return m_button; }
        // The shape a held header is laid on: its rect with the corners it paints. See
        // PaintEvent::paintHeldBackdrop.
        [[nodiscard]] RoundedRectangleParts silhouette(const PaintEvent& hostEvent, const FloatRect& headerRect) const;
        // The hand while the pointer stands on a link in the label.
        [[nodiscard]] CursorShape cursor() const override;
    protected:
        void setTreeIndent(std::optional<float> indent);
        void adjustPaint(AdjustPaintEvent&) override;
        void nestedMouseMove(const MouseMoveEvent&) override;
        void hoverLeave() override;
        // A mouse click on a link follows it, and a key's click toggles all looks but TreeNode.
        void click(ClickEvent&) override;
        void nestedDoubleClick(NestedDoubleClickEvent&) override;
        void nestedAdjustTooltip(AdjustTooltipEvent&) override;
        void nestedContextPopup(ContextPopupEvent&) override;
        void nestedKeyDown(KeyDownEvent&) override;
        ScaledSize calculateContent(AlignEvent&) override;
        void alignContent(AlignEvent&, ScaledPosition, ScaledSize&) override;
        void adjustTextRect(AdjustTextRectEvent&) const override;
        void paintOwnText(PaintEvent&) override;
        // The label, with the link under the pointer underlined.
        DrawTextResult drawText(PaintEvent&, const FloatRect& textBounds, const Text&) override;
        void paintSurface(PaintEvent& event) override
        {
            PanelBase::paintSurface(event);
        };
    private:
        // A link found in the label: what it names, and the text it covers.
        struct LabelLink
        {
            std::wstring target;
            TextRange range;

            bool operator==(const LabelLink&) const = default;
        };
    private:
        [[nodiscard]] static TextPlacement textPlacementFor(ExpanderViewMode);
        [[nodiscard]] static OptionalElementIndex styleFor(const ControlIndices&, ExpanderViewMode);
        ExpanderButton& createChevronButton();
        void createDividerLine();
        [[nodiscard]] float contentLead() const { return m_lead + m_treeIndent.value_or(0.0f); }
        void drawButton(DrawIconEvent&) const;
        void expandIntoView();
        void toggleIntoView();   // closes an open section, opens a closed one into view
        void scrollSectionIntoView() const;
        void followLink(std::wstring target, InputStamp);
        [[nodiscard]] bool squaresBottomCorners() const;
        // The link under the point, as the label is drawn; nothing where none stands.
        [[nodiscard]] std::optional<LabelLink> linkAt(PointInForm) const;
        // The label's first link, which the keyboard names, since it names no point in the label.
        [[nodiscard]] std::optional<LabelLink> firstLink() const;
        // Underlines the range, or nothing for an empty one, repainting only when that changes.
        bool hoverLink(std::optional<LabelLink>);
    private:
        static constexpr std::wstring_view k_ellipsis = L"\u2026";
        bool m_expanded{ true };
        float m_expandedFactor{ 1.0f };
        float m_lead{};
        std::optional<float> m_treeIndent{};
        std::optional<LabelLink> m_hoveredLink{};
        // The layout names the slot the button is built into.
        ExpanderViewMode m_viewMode;
        ExpanderButton& m_button{ createChevronButton() };
    };

    // ExpanderHeader

    template<typename ...Args>
    ExpanderHeader::ExpanderHeader(const CreateParams& params, Args&&... args)
        :
        PanelBase{
            params,
            NavigationReach::Yes,
            MouseFocus::Self,
            ClickTarget::Self,
            // What the expander draws of itself, which is what the header is sized and painted by.
            styleFor(params.indices(), READ_PROPERTY(ExpanderViewMode, ExpanderViewMode::Section)),
            Padding{ 4.0f },
            Spacing{ 4.0f },
            // The same, which is what places its text.
            textPlacementFor(READ_PROPERTY(ExpanderViewMode, ExpanderViewMode::Section)),
            std::forward<Args>(args)...
        },
        m_viewMode{ READ_PROPERTY(ExpanderViewMode, ExpanderViewMode::Section) } // the same, kept
    {
        m_button.connectEvent<DrawIconEvent>(this, &ExpanderHeader::drawButton);
        m_button.onClick([this](ClickEvent& event) {
            toggleIntoView();
            // In the tree look the header is a row of the view around it, and a click climbing
            // past the button would pick that row. The button opens the node and nothing more.
            if (m_viewMode == ExpanderViewMode::TreeNode)
                event.stopPropagation();
        });
        createDividerLine();
    }

    void ExpanderHeader::setExpanded(bool value)
    {
        if (m_expanded == value)
            return;
        // Read before the body goes: a header is held over its body, so once the body is hidden
        // nothing says how far the header had been carried.
        const float travel = floatOffset().y;
        m_expanded = value;
        // The ellipsis a collapsed header draws past the button is the header's to repaint.
        if (m_viewMode == ExpanderViewMode::Ellipsis)
            invalidate();
        float newValue = value ? 1.0f : 0.0f;
        // A mark nobody has seen has nothing to turn from.
        if (isPainted() && visible())
        {
            animate(AnimationSlots::Expander, m_expandedFactor, newValue,
                [this](AnimateParams& params) {
                    m_expandedFactor = params.value;
                    invalidateChevron();
                });
        }
        else
            m_expandedFactor = newValue;
        ToggleExpandedEvent event{ m_expanded };
        emitEvent(event);
        if (!m_expanded && travel != 0.0f)
        {
            // A held header goes home on collapse, and home is above the window: the strip under
            // the pointer would vanish and everything below it jump up. Scrolling back by the
            // travel puts home on the line the header was held on, so it stays where it was
            // clicked and only what is under it changes.
            scrollViewBy({ 0.0f, -travel });
        }
    }

    void ExpanderHeader::setLead(float value)
    {
        if (m_lead == value)
            return;

        m_lead = value;
        invalidateFormAlign();
    }

    RoundedRectangleParts ExpanderHeader::silhouette(const PaintEvent& hostEvent, const FloatRect& headerRect) const
    {
        const float radius = hostEvent.scaleF(designMetrics().radius);
        const float bottomRadius = squaresBottomCorners() ? 0.0f : radius;
        return { .bounds = headerRect, .radii = { radius, radius, bottomRadius, bottomRadius } };
    }

    void ExpanderHeader::adjustPaint(AdjustPaintEvent& event)
    {
        PanelBase::adjustPaint(event);
        if (squaresBottomCorners())
        {
            event.setCornerRadius(Corner::BottomRight, 0.0f);
            event.setCornerRadius(Corner::BottomLeft, 0.0f);
        }
    }

    // The label is the header's in every look, and nothing else along the strip claims a double
    // click, so the whole header answers one. A double click landing on the button toggles twice
    // over - once from the click inside it, once from here - and lands back where it started,
    // which is what a double click on a chevron already means.
    void ExpanderHeader::nestedDoubleClick(NestedDoubleClickEvent& event)
    {
        PanelBase::nestedDoubleClick(event);
        toggleIntoView();
    }

    // Counted in the floor only where there is one, the way the padding is.
    ScaledSize ExpanderHeader::calculateContent(AlignEvent& event)
    {
        ScaledSize result = PanelBase::calculateContent(event);
        const float scaledLead = event.scale(contentLead());
        result.x += scaledLead;
        if (event.composedMinSize.x > 0.0f)
            event.composedMinSize.x += scaledLead;
        return result;
    }

    // The parts are laid out in the width the lead leaves, then carried past it.
    void ExpanderHeader::alignContent(AlignEvent& event, ScaledPosition position,
        ScaledSize& contentSize)
    {
        const float scaledLead = event.scale(contentLead());
        {
            const float bodyWidth = std::max(0.0f, contentSize.x - scaledLead);
            const ScopedPushPop<float> width{ contentSize.x, bodyWidth };
            PanelBase::alignContent(event, position, contentSize);
        }
        for (ControlPtr& child : controls())
            offsetControl(child.get(), { scaledLead, 0.0f });
    }

    void ExpanderHeader::adjustTextRect(AdjustTextRectEvent& event) const
    {
        PanelBase::adjustTextRect(event);
        event.textBounds.offset(event.scale(contentLead()), 0.0f);
    }

    // A collapsed ellipsis header trails its button with a muted ellipsis on the label's line, set
    // in the style the label ends in.
    void ExpanderHeader::paintOwnText(PaintEvent& event)
    {
        PanelBase::paintOwnText(event);
        if (m_treeIndent || m_viewMode != ExpanderViewMode::Ellipsis || m_expanded)
            return;
        Text buffer;
        const Text& label = adjustedText(event.formContext(), buffer, EventPhase::Paint);
        if (label.empty())
            return;
        Text ellipsis = label.selectedText({ label.plainText().size() - 1, 1 });
        ellipsis.replaceText({ 0, 1 }, Text{ ColoredText{ InkGrade::Muted, k_ellipsis } });
        const FloatRect content{ event.controlBounds(), -event.padding() };
        FloatRect bounds = textBounds(event);
        bounds.left = content.left + m_button.boundsInParent().right + event.spacing().x;
        bounds.right = content.right;
        // The base's draw: the hovered link is a range of the label, not of this text.
        PanelBase::drawText(event, bounds, ellipsis);
    }

    // A panel sets a Left label at its left edge, before the left bar, and a body label after the
    // left bar. The divider look holds its label Left to free the body slot for the line, and the
    // ellipsis look to have the button in its left bar follow the label. A section and a tree
    // node leave the label in the body, which puts it after the chevron a tree node leads with.
    TextPlacement ExpanderHeader::textPlacementFor(ExpanderViewMode viewMode)
    {
        if (viewMode == ExpanderViewMode::Divider || viewMode == ExpanderViewMode::Ellipsis)
            return TextPlacement::Left;
        return TextPlacement::Body;
    }

    // A section's header is a filled strip, and the tree look's a tool button that shows its
    // hover, its focus and its pick. A divider's header and an ellipsis's name nothing, and paint
    // only the focus ring.
    OptionalElementIndex ExpanderHeader::styleFor(const ControlIndices& indices,
        const ExpanderViewMode viewMode)
    {
        switch (viewMode)
        {
            case ExpanderViewMode::Section:
                return indices.sectionHeader;
            case ExpanderViewMode::TreeNode:
                return indices.toolButton;
            case ExpanderViewMode::Divider:
            case ExpanderViewMode::Ellipsis:
                break;
        }
        return std::nullopt;
    }

    // TreeNode leads the strip with the button and Ellipsis sets it straight after
    // the label; the other two put it at the far end, past the label and past whatever the header
    // carries between them. On a header that paints nothing - a divider's or an ellipsis's - the
    // button wears a button's look, with a surface at rest; elsewhere a tool button's.
    ExpanderButton& ExpanderHeader::createChevronButton()
    {
        if (m_viewMode == ExpanderViewMode::Divider)
            return createRightBar<ExpanderButton>(Elements::Button);
        if (m_viewMode == ExpanderViewMode::Ellipsis)
            return createLeftBar<ExpanderButton>(Elements::Button);
        if (m_viewMode == ExpanderViewMode::TreeNode)
            return createLeftBar<ExpanderButton>();
        return createRightBar<ExpanderButton>();
    }

    // The line takes the body slot, stretched to what the label and the chevron leave, so it runs
    // between the two. Only the divider look carries one: a section's header is a filled strip,
    // and a tree node's label has that slot.
    void ExpanderHeader::createDividerLine()
    {
        if (m_viewMode != ExpanderViewMode::Divider)
            return;
        createBody<Controls::Divider>(VerticalAlign::Center);
    }

    void ExpanderHeader::drawButton(DrawIconEvent& event) const
    {
        Icons::ExpanderMark::draw(event, m_expandedFactor);
    }

    // A section is its header and its body together, so what is brought into view is the host
    // that holds both. The host shows its body in answer to ToggleExpandedEvent, and a control
    // that has just been shown still measures as it did while hidden, so the scroll waits for
    // the alignment rather than forcing one: asked now it would scroll to the rect the section
    // had while collapsed. Collapsing needs none of this - what is left of the section is where
    // it already was.
    void ExpanderHeader::scrollSectionIntoView() const
    {
        if (Control* host = parent())
            host->scrollIntoViewOnAlign();
    }

    // A section's header sits on its open body, so the corners between the two are squared. A
    // tree row's surface is its own and keeps all four.
    bool ExpanderHeader::squaresBottomCorners() const
    {
        return m_expanded && m_viewMode == ExpanderViewMode::Section;
    }

}
