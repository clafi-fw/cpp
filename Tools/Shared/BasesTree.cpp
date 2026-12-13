module ClaFiApps.BasesTree;

import ClaFi.Controls.Base.Container;
import ClaFi.Controls.Base.DropdownControlBase;
import ClaFi.Controls.Menu;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.TextEngine.StyleSheet;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFiApps
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;

    namespace
    {
        constexpr std::wstring_view k_noDerived = L"No derived types";
        // After a crumb whose bases are left out.
        constexpr std::wstring_view k_ellipsis = L"\u2026";

        // The ellipsis as a collapsed expander draws its own.
        [[nodiscard]] Text ellipsisText(const StyleSheet& styles)
        {
            return Text{ styles, ColoredText{ InkGrade::Muted, k_ellipsis } };
        }

        // A line's center where a stroke that wide covers whole pixels.
        [[nodiscard]] float pixelCenter(const float value, const float strokeWidth)
        {
            const bool oddWidth = static_cast<int>(strokeWidth) % 2 == 1;
            return std::floor(value) + (oddWidth ? 0.5f : 0.0f);
        }

        // From a radius above the corner, the turn right into a line ending at endX.
        void turnInto(Graphics::PixelPath& path, const FloatPoint corner, const float endX,
            const float radius)
        {
            path.quadTo(corner, { corner.x + radius, corner.y });
            path.hLineTo(endX);
        }
    }

    // BaseLinkContextPopupEvent

    BaseLinkContextPopupEvent::BaseLinkContextPopupEvent(Control& owner,
        const std::wstring_view linkTarget, ContextPopupEvent& request)
        :
        ::ClaFi::Event{},
        crumb{ owner },
        target{ linkTarget },
        popup{ request }
    {
    }

    // BaseCrumb

    BaseCrumb::BaseCrumb(const CreateParams& params, const BaseNode& node)
        :
        DropdownControlBase{
            params,
            NavigationReach::Yes,
            MouseFocus::Self,
            ClickTarget::Self,
            SecondaryPartPlacement::Left,
            Elements::Button,
            ShowSelectionOnSurface::Yes,
            MinSize{ 0.0f, params.styleMetrics(params.indices().button).minSize.y },
            WordWrap::No,
            VerticalAlign::Center
        },
        m_node{ node }
    {
    }

    // The strip stands at the crumb's edge, inside the child inset alone.
    float BaseCrumb::markCenterX(const FormContext& formContext) const
    {
        const Control& strip = *secondaryPart();
        return childInset(formContext, scaledPadding()).x + strip.scaledWidth() / 2.0f;
    }

    void BaseCrumb::adjustMainText(AdjustTextEvent& event) const
    {
        event.text = m_node.text;
    }

    void BaseCrumb::showDropdown(Control& initiator)
    {
        Menu menu{ initiator };
        menu.setPlaceHolderText(Text{ k_noDerived });
        for (const DerivedType& type : m_node.derived)
        {
            MenuItem& line = menu.add(
                Text{ type.name },
                OnDrawIcon{ type.drawIcon },
                OnClick{ [this, target = type.target](ClickEvent& event) {
                    LinkClickEvent linkEvent{ *this, target, event.stamp };
                    emitEvent(linkEvent);
                } }
            );
            if (!type.current)
                continue;
            line.setShowSelectionOnSurface(ShowSelectionOnSurface::Yes);
            line.onGetState([](GetStateEvent& event) {
                event.state.selected = true;
            });
            line.makeCurrentItem();
            // The scroll range is available after the menu has its window.
            menu.onAligned([&line, scrolled = false](FormAlignedEvent&) mutable {
                if (scrolled)
                    return;
                scrolled = true;
                line.scrollIntoView();
            });
        }
        menu.executeUnder(*secondaryPart(), FormPlacement::BottomRight);
    }

    void BaseCrumb::click(ClickEvent& event)
    {
        DropdownControlBase::click(event);
        if (const std::optional<std::wstring_view> target = m_node.text.firstLink())
        {
            LinkClickEvent linkEvent{ *this, std::wstring{ *target }, event.stamp };
            emitEvent(linkEvent);
        }
    }

    DropdownMarkTurn BaseCrumb::dropdownMarkTurn() const
    {
        return { ChevronTurn::Left, ChevronTurn::Down };
    }


    // BasesTree

    void BasesTree::setBases(BaseNodes bases, const StyleSheet& styles)
    {
        clear();
        m_bases = std::move(bases);
        m_styles = &styles;
        addCrumbs(m_bases, nullptr);
    }

    void BasesTree::clear()
    {
        m_crumbsMap.clear();
        m_parentCrumbs.clear();
        m_links.clear();
        m_branches.clear();
        m_trunks.clear();
        m_ellipses.clear();
        while (!controls().empty())
            controls().back()->deleteSelf();
        m_bases.clear();
    }

    ScaledSize BasesTree::calculateContent(AlignEvent& event)
    {
        return placeCrumbs(event, k_maxFloat);
    }

    // The measuring pass placed the crumbs against no wall. They stand where they are when that
    // fits the room given, and are placed again against its end when it does not. Either way
    // every crumb is then aligned where it stands - the pass that places its strip.
    void BasesTree::alignContent(AlignEvent& event, ScaledPosition, ScaledSize& newSize)
    {
        const ScaledSize measuredSize = scaledSize() - event.scaledPadding() * 2.0f;
        if (measuredSize.x > newSize.x)
            newSize = placeCrumbs(event, newSize.x);
        for (ControlPtr& crumb : controls())
            alignControl(crumb.get(), event, crumb->topLeft(), crumb->scaledSize());
    }

    // The lines go under the crumbs, which are painted after the surface.
    void BasesTree::paintSurface(PaintEvent& event)
    {
        ContainerBase::paintSurface(event);
        if (m_trunks.empty())
            return;
        const FloatPoint origin = event.contentPosition();
        const Color ink = event.textRgb(InkGrade::Subtle);
        const float strokeWidth = event.scaledStrokeWidth(Thickness::Thin);
        const auto snapped = [origin, strokeWidth](const FloatPoint point) {
            return FloatPoint{
                pixelCenter(origin.x + point.x, strokeWidth),
                pixelCenter(origin.y + point.y, strokeWidth),
            };
        };
        Graphics::Canvas& canvas = event.canvas();
        for (const Line& link : m_links)
            canvas.drawLine(snapped(link.from), snapped(link.to), ink, strokeWidth);
        for (const Line& branch : m_branches)
        {
            const FloatPoint corner = snapped(branch.from);
            Graphics::PixelPath path;
            path.moveTo({ corner.x, corner.y - m_cornerRadius });
            turnInto(path, corner, snapped(branch.to).x, m_cornerRadius);
            canvas.drawPath(path, ink, strokeWidth);
        }
        for (const Trunk& trunk : m_trunks)
        {
            const FloatPoint top = snapped(trunk.top);
            const FloatPoint end = snapped({ trunk.endX, trunk.bottomY });
            Graphics::PixelPath path;
            path.moveTo(top);
            path.vLineTo(end.y - m_cornerRadius);
            turnInto(path, { top.x, end.y }, end.x, m_cornerRadius);
            canvas.drawPath(path, ink, strokeWidth);
        }
    }

    void BasesTree::paintOwnText(PaintEvent& event)
    {
        ContainerBase::paintOwnText(event);
        if (m_ellipses.empty())
            return;
        const FloatPoint origin = event.contentPosition();
        const Text ellipsis = ellipsisText(*m_styles);
        for (const FloatRect& place : m_ellipses)
        {
            FloatRect bounds = place;
            bounds.offset(origin);
            drawText(event, bounds, ellipsis);
        }
    }

    // The lines are what Right and Left follow, as a TreeView's do, so a crumb the rows packed
    // beside another is reached from it by Up and Down only.
    Control* BasesTree::navigationNeighbor(const Control& child, const NavigationStep& step)
    {
        const BaseCrumb& crumb = static_cast<const BaseCrumb&>(child);
        if (step.direction == NavigationDirection::Right)
        {
            const BaseNodes& bases = crumb.node().bases;
            return bases.empty() ? nullptr : &crumbOf(bases.front());
        }
        if (step.direction == NavigationDirection::Left)
        {
            const ParentCrumbsMap::const_iterator found = m_parentCrumbs.find(&crumb);
            return found == m_parentCrumbs.end() ? nullptr : found->second;
        }
        return crumbNearLine(crumb.topLeft().y, step.forward(), lineAmongCrumbs(step).x);
    }

    Control* BasesTree::navigationEntry(const NavigationStep& step)
    {
        if (!step.vertical())
            return ContainerBase::navigationEntry(step);
        const bool downward = step.forward();
        const float beforeNearRowY = downward ? -k_maxFloat : k_maxFloat;
        return crumbNearLine(beforeNearRowY, downward, lineAmongCrumbs(step).x);
    }

    ScaledSize BasesTree::placeCrumbs(AlignEvent& event, const float wallX)
    {
        m_links.clear();
        m_branches.clear();
        m_trunks.clear();
        m_ellipses.clear();
        if (m_bases.empty())
            return {};
        Placing placing = {
            .wallX = wallX,
            .spacing = event.scaledSpacing(),
            .ellipsisSize = measureText(event, { k_maxFloat, k_maxFloat },
                ellipsisText(*m_styles)),
        };
        for (const CrumbsMap::value_type& entry : m_crumbsMap)
            placing.rowHeight = std::max(placing.rowHeight, entry.second->scaledHeight());
        placing.rowPitch = placing.rowHeight + placing.spacing.y;
        // Every crumb wears the same strip, so one says where a base stacked under a crumb starts.
        const BaseCrumb& firstCrumb = crumbOf(m_bases.front());
        placing.indent = firstCrumb.markCenterX(event.formContext()) + placing.spacing.x;
        // Leave the dropdown mark and enough of the face to follow the link.
        placing.minCrumbWidth = 2.0f * placing.indent;
        placing.clearance = placing.spacing.x / 2.0f;
        m_cornerRadius = placing.spacing.x / 2.0f;
        placeDirectBases(event, placing);
        return {
            placing.rightX,
            static_cast<float>(placing.lastRow) * placing.rowPitch + placing.rowHeight,
        };
    }

    void BasesTree::placeDirectBases(AlignEvent& event, Placing& placing)
    {
        const float trunkX = event.scale(m_titleIconSize / 2.0f);
        const float x = trunkX + placing.spacing.x;
        Lines stubs;
        int previousRow = -1;
        for (const BaseNode& node : m_bases)
        {
            const int row = freeRow(placing, crumbRoom(placing, node), x, trunkX, previousRow);
            put(placing, node, row, x);
            addStub(placing, stubs, trunkX, row, x);
            previousRow = row;
            placeBases(event, placing, node);
        }
        addTrunk(placing, stubs, trunkX, 0.0f, 0, previousRow);
    }

    // A crumb's first base continues its row where the way up fits before the wall and nothing
    // stands there. Every other base stands under the crumb, on the first row with room for it
    // below the base before it, so the bases keep their order while the rows pack.
    void BasesTree::placeBases(AlignEvent& event, Placing& placing, const BaseNode& parent)
    {
        const BaseCrumb& parentCrumb = crumbOf(parent);
        const int parentRow = rowOf(placing, parentCrumb);
        const float parentRightX = parentCrumb.topLeft().x + parentCrumb.scaledWidth();
        const float parentX = parentCrumb.topLeft().x;
        const float parentBottomY = parentCrumb.topLeft().y + parentCrumb.scaledHeight();
        const float trunkX = parentX + parentCrumb.markCenterX(event.formContext());
        const float x = trunkX + placing.spacing.x;
        // A single chain can continue straight down when another indent would hide the link.
        if (parent.bases.size() == 1 && x + placing.minCrumbWidth > placing.wallX)
        {
            const BaseNode& base = parent.bases.front();
            const int row = freeRow(placing, crumbRoom(placing, base), parentX, trunkX, parentRow);
            put(placing, base, row, parentX);
            m_links.push_back({ { trunkX, parentBottomY }, { trunkX, crumbOf(base).topLeft().y } });
            placeBases(event, placing, base);
            return;
        }

        Lines stubs;
        int previousRow = parentRow;
        bool first = true;
        for (const BaseNode& base : parent.bases)
        {
            if (first && fitsOnRow(placing, parentCrumb, base))
            {
                put(placing, base, parentRow, parentRightX + placing.spacing.x);
                addLink(placing, parentRightX, crumbOf(base).topLeft().x, parentRow);
            }
            else
            {
                const int row = freeRow(placing, crumbRoom(placing, base), x, trunkX, previousRow);
                put(placing, base, row, x);
                addStub(placing, stubs, trunkX, row, x);
                previousRow = row;
            }
            first = false;
            placeBases(event, placing, base);
        }
        if (stubs.empty())
            return;
        addTrunk(placing, stubs, trunkX, parentBottomY, parentRow + 1, previousRow);
    }

    bool BasesTree::fitsOnRow(const Placing& placing, const BaseCrumb& parent,
        const BaseNode& base) const
    {
        const float parentRightX = parent.topLeft().x + parent.scaledWidth();
        const float x = parentRightX + placing.spacing.x;
        if (x + requiredWidth(placing, base) > placing.wallX)
            return false;
        const float rightX = x + crumbRoom(placing, base) + placing.clearance;
        return rowFree(placing, rowOf(placing, parent), { parentRightX, rightX });
    }

    // The first row below the previous one where the crumb, its clearance and the stub reaching
    // it from the trunk meet nothing.
    int BasesTree::freeRow(const Placing& placing, const float width, const float x,
        const float trunkX, const int previousRow) const
    {
        const Span span = {
            std::min(trunkX, x - placing.clearance),
            x + width + placing.clearance,
        };
        int row = previousRow + 1;
        while (!rowFree(placing, row, span))
            ++row;
        return row;
    }

    // The least room a base and everything over it take: every base stacked under its crumb, a
    // row continued being wider. A crumb placed with this much room before the wall can place
    // everything over it, since each base stacked under it has this much less to place in.
    float BasesTree::requiredWidth(const Placing& placing, const BaseNode& base) const
    {
        float innerWidth = 0.0f;
        for (const BaseNode& node : base.bases)
            innerWidth = std::max(innerWidth, requiredWidth(placing, node));
        const float width = crumbRoom(placing, base);
        if (!innerWidth)
            return width;
        return std::max(width, placing.indent + innerWidth);
    }

    float BasesTree::crumbRoom(const Placing& placing, const BaseNode& base) const
    {
        const float width = crumbOf(base).scaledWidth();
        if (!base.basesLeftOut)
            return width;
        return width + placing.spacing.x + placing.ellipsisSize.x;
    }

    // The ellipsis stands a spacing after the crumb, level with the middle of its row.
    void BasesTree::put(Placing& placing, const BaseNode& base, const int row, const float x)
    {
        const float y = static_cast<float>(row) * placing.rowPitch;
        BaseCrumb& crumb = crumbOf(base);
        const float overflow = x + crumbRoom(placing, base) - placing.wallX;
        if (overflow > 0.0f)
        {
            const float width = std::max(placing.minCrumbWidth, crumb.scaledWidth() - overflow);
            setControlScaledWidth(crumb, std::min(width, crumb.scaledWidth()));
        }
        setControlScaledPosition(crumb, { x, y });
        const float rightX = x + crumbRoom(placing, base);
        takeSpan(placing, row, { x, rightX });
        placing.rightX = std::max(placing.rightX, rightX);
        placing.lastRow = std::max(placing.lastRow, row);
        if (!base.basesLeftOut)
            return;
        const ScaledSize size = placing.ellipsisSize;
        m_ellipses.push_back(FloatRect::FromDimensions(
            { rightX - size.x, y + (placing.rowHeight - size.y) / 2.0f }, size));
    }

    void BasesTree::addLink(Placing& placing, const float fromX, const float toX, const int row)
    {
        const float y = rowCenterY(placing, row);
        m_links.push_back({ { fromX, y }, { toX, y } });
        takeSpan(placing, row, { fromX, toX });
    }

    void BasesTree::addStub(Placing& placing, Lines& stubs, const float trunkX, const int row,
        const float x)
    {
        const float y = rowCenterY(placing, row);
        stubs.push_back({ { trunkX, y }, { x, y } });
        takeSpan(placing, row, { trunkX, x });
    }

    // The stubs but the last branch off the trunk; the last is where it turns.
    void BasesTree::addTrunk(Placing& placing, const Lines& stubs, const float trunkX,
        const float topY, const int fromRow, const int toRow)
    {
        for (int row = fromRow; row <= toRow; ++row)
            takeSpan(placing, row, { trunkX, trunkX });
        const Line& last = stubs.back();
        m_trunks.push_back({ .top = { trunkX, topY }, .bottomY = last.from.y, .endX = last.to.x });
        m_branches.insert(m_branches.end(), stubs.begin(), stubs.end() - 1);
    }

    // Touching is not meeting: a link starts where its crumb ends, and a crumb's clearance may
    // end on a line.
    bool BasesTree::rowFree(const Placing& placing, const int row, const Span span)
    {
        const std::size_t index = static_cast<std::size_t>(row);
        if (index >= placing.rows.size())
            return true;
        for (const Span& taken : placing.rows[index])
        {
            if (span.right > taken.left && span.left < taken.right)
                return false;
        }
        return true;
    }

    void BasesTree::takeSpan(Placing& placing, const int row, const Span span)
    {
        const std::size_t index = static_cast<std::size_t>(row);
        if (index >= placing.rows.size())
            placing.rows.resize(index + 1);
        placing.rows[index].push_back(span);
    }

    int BasesTree::rowOf(const Placing& placing, const BaseCrumb& crumb)
    {
        return static_cast<int>(std::lround(crumb.topLeft().y / placing.rowPitch));
    }

    float BasesTree::rowCenterY(const Placing& placing, const int row)
    {
        return static_cast<float>(row) * placing.rowPitch + placing.rowHeight / 2.0f;
    }

    BaseCrumb& BasesTree::crumbOf(const BaseNode& node)
    {
        return *m_crumbsMap.at(&node);
    }

    const BaseCrumb& BasesTree::crumbOf(const BaseNode& node) const
    {
        return *m_crumbsMap.at(&node);
    }

    void BasesTree::addCrumbs(BaseSpan bases, BaseCrumb* parentCrumb)
    {
        for (const BaseNode& base : bases)
        {
            BaseCrumb& newCrumb = add<BaseCrumb>(base);
            m_crumbsMap.emplace(&base, &newCrumb);
            if (parentCrumb)
                m_parentCrumbs.emplace(&newCrumb, parentCrumb);

            newCrumb.onContextPopup([this, &newCrumb](ContextPopupEvent& event) {
                const std::optional<std::wstring_view> target = newCrumb.node().text.firstLink();
                if (target)
                {
                    BaseLinkContextPopupEvent linkEvent{ newCrumb, *target, event };
                    emitEvent(linkEvent);
                }
            });
            newCrumb.onBaseLink([this](LinkClickEvent& event) {
                emitEvent(event);
            });
            addCrumbs(base.bases, &newCrumb);
        }
    }

    FloatPoint BasesTree::lineAmongCrumbs(const NavigationStep& step) const
    {
        return step.line - form().contentOriginOfControl(this);
    }

    // A row is the crumbs standing at one top: put places every crumb of a row at the same y.
    BaseCrumb* BasesTree::crumbNearLine(const float fromTopY, const bool downward,
        const float lineX)
    {
        BaseCrumb* result = nullptr;
        float rowTopY = 0.0f;
        float nearest = k_maxFloat;
        for (BaseCrumb& crumb : controlsAs<BaseCrumb>())
        {
            const float topY = crumb.topLeft().y;
            const bool past = downward ? topY > fromTopY : topY < fromTopY;
            if (!past)
                continue;
            const bool nearerRow = !result || (downward ? topY < rowTopY : topY > rowTopY);
            if (!nearerRow && topY != rowTopY)
                continue;
            const float leftX = crumb.topLeft().x;
            const AxisSpan span = { leftX, leftX + crumb.scaledWidth() };
            const float distance = span.distanceTo(lineX);
            if (nearerRow || distance < nearest)
            {
                result = &crumb;
                rowTopY = topY;
                nearest = distance;
            }
        }
        return result;
    }

}
