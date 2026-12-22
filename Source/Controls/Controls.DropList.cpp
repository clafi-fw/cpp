module ClaFi.Controls.DropList;

import ClaFi.Controls.Button;
import ClaFi.Controls.Divider;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.Stack;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.Scaler;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi::Controls
{
    namespace
    {
        constexpr float k_tooltipGap = 6.0f;   // how far the tooltip stands off the list's edge

        // Whether every modifier named is held, where any is named.
        [[nodiscard]] bool holdsAll(const KeyModifiers held, const KeyModifiers named)
        {
            if (named.empty())
                return false;
            return (held.shift || !named.shift)
                && (held.ctrl || !named.ctrl)
                && (held.alt || !named.alt);
        }
    }

    // DropListRow

    DropListRow::DropListRow(const CreateParams& params, DropList& list, const std::size_t itemIndex)
        :
        ToolButton{ params,
            ShowSelectionOnSurface::Yes,
            HorizontalTextAnchor::Left,
            // Every row is as wide as the list, which is what a flex space in a line spans to.
            HorizontalAlign::Fill,
            // Reached by the pointer and never focused - the caret stays in the target.
            NavigationReach::No
        },
        m_list{ list },
        m_itemIndex{ itemIndex }
    {
    }

    void DropListRow::adjustText(AdjustTextEvent& event) const
    {
        event.text << m_list.items()[m_itemIndex].text;
    }

    void DropListRow::nestedAdjustTooltip(AdjustTooltipEvent& event)
    {
        const Text& tooltip = m_list.items()[m_itemIndex].tooltip;
        if (tooltip.empty())
            return;
        // Beside the list at this row's height, on a rect spanning it so either side stands clear
        // of the rows. In the list form's coordinates, which the row's own bounds are in.
        const FloatRect listBounds = form().content().boundsInForm();
        const float gap = scaler().scale(k_tooltipGap);
        const FloatRect row = boundsInForm();
        event.anchorRect = { listBounds.left - gap, row.top, listBounds.right + gap, row.bottom };
        event.placement = FormPlacement::Right;
        event.text << tooltip;
    }

    void DropListRow::click(ClickEvent& event)
    {
        m_list.pick({ .itemIndex = m_itemIndex, .modifiers = event.modifiers, .stamp = event.stamp });
    }

    // DropListStack

    DropListStack::DropListStack(const CreateParams& params, DropList& list)
        :
        StackPanel{ params,
            Orientation::Vertical,
            // A scrolled body keeps its measured size. See ComboBoxItemList.
            WordWrap::No
        },
        m_list{ list }
    {
    }

    // Reuse rows by index. The owner can replace the items while a row handles a click.
    void DropListStack::refreshRows(const std::optional<std::size_t> highlightedIndex)
    {
        const DropListItems& items = m_list.items();
        const std::size_t count = items.size();
        for (std::size_t i = m_rows.size(); i < count; ++i)
        {
            m_rows.push_back(&add<DropListRow>(m_list, i));
            m_dividers.push_back(nullptr);
        }
        for (std::size_t i = 0; i != m_rows.size(); ++i)
        {
            suppressChild(*m_rows[i], i >= count);
            // Skip the divider after the last item.
            showDivider(i, i + 1 < count && items[i].dividerBelow);
        }
        highlightItem(highlightedIndex);
        // The text at any index can change when the list is refreshed.
        invalidateFormAlign();
    }

    void DropListStack::highlightItem(const std::optional<std::size_t> itemIndex)
    {
        setHighlightedRow(itemIndex && *itemIndex < m_list.items().size()
            ? m_rows[*itemIndex] : nullptr);
    }

    // **Measured, not assumed**: a row is as tall as its text and padding make it, which a tool
    // button's least height says nothing of. A cap that moved asks for the pass again - the box
    // above was measured against the one before. See AlignEvent::invalidatePass
    ScaledSize DropListStack::calculateContent(AlignEvent& event)
    {
        const ScaledSize result = StackPanel::calculateContent(event);
        const std::vector<Control*> shown = visibleRows();
        if (shown.empty())
            return result;
        const float rowHeight = event.unScale(shown.front()->scaledHeight());
        if (m_list.updateHeightLimit(rowHeight, totalVisibleDividerHeight(event)))
            event.invalidatePass();
        return result;
    }

    std::optional<std::size_t> DropListStack::highlightedIndex() const
    {
        const Control* row = currentItem();
        if (!row)
            return std::nullopt;
        const std::vector<Control*> shown = visibleRows();
        const auto at = std::ranges::find(shown, row);
        if (at == shown.end())
            return std::nullopt;
        return static_cast<std::size_t>(at - shown.begin());
    }

    // With no highlight, Down starts at the first item. Up starts at the last item only
    // when the first item would keep its highlight.
    void DropListStack::moveHighlight(const ScrollDirection direction)
    {
        const std::vector<Control*> shown = visibleRows();
        if (shown.empty())
            return;
        const bool clearAtFirst = m_list.options().upFromFirst == UpFromFirst::ClearHighlight;
        const auto at = std::ranges::find(shown, currentItem());
        if (at == shown.end())
        {
            if (direction == ScrollDirection::ToEnd)
                setHighlightedRow(shown.front());
            else if (!clearAtFirst)
                setHighlightedRow(shown.back());
            return;
        }
        if (direction == ScrollDirection::ToEnd)
        {
            if (std::next(at) != shown.end())
                setHighlightedRow(*std::next(at));
            return;
        }
        if (at != shown.begin())
            setHighlightedRow(*std::prev(at));
        else if (clearAtFirst)
            setHighlightedRow(nullptr);
    }

    void DropListStack::moveHighlightByPage(const ScrollDirection direction)
    {
        const std::vector<Control*> shown = visibleRows();
        if (shown.empty())
            return;
        const auto at = std::ranges::find(shown, currentItem());
        if (at == shown.end())
        {
            setHighlightedRow(shown.front());
            return;
        }

        const bool forward = direction == ScrollDirection::ToEnd;
        const NavigationStep step{
            forward ? NavigationDirection::Down : NavigationDirection::Up,
            NavigationSource::Page
        };
        auto row = at;
        const auto nextRow = [&](Control&) -> Control* {
            if (forward)
                return ++row == shown.end() ? nullptr : *row;
            return row == shown.begin() ? nullptr : *--row;
        };
        if (Control* target = lastStopOnPage(**at, step, windowInForm().height(), nextRow))
            setHighlightedRow(target);
    }

    void DropListStack::updateHighlightedRowTooltip()
    {
        // A pass over a list that is down places nothing anyone can see.
        if (!form().visible())
            return;
        if (Control* row = currentItem())
            form().tooltip().showRightNow(*row);
        else
            Tooltip::stopAndHide();
    }

    bool DropListStack::defaultCanFocusItem(Control& value)
    {
        return value.parent() == this;
    }

    void DropListStack::getControlState(GetStateEvent& event) const
    {
        StackPanel::getControlState(event);
        if (event.propagationStopped())
            return;
        event.state.selected = isItemSelected(event.control);
        event.stopPropagation();
    }

    std::vector<Control*> DropListStack::visibleRows() const
    {
        std::vector<Control*> shown;
        for (DropListRow* row : m_rows)
        {
            if (row->shown())
                shown.push_back(row);
        }
        return shown;
    }

    // **Made where one is first shown**, and moved up to stand right under its row: most lists
    // show none, and a row made later goes in after every divider there is.
    void DropListStack::showDivider(const std::size_t itemIndex, const bool shown)
    {
        Divider* divider = m_dividers[itemIndex];
        if (!divider)
        {
            if (!shown)
                return;
            const std::size_t rowIndex = indexOfFirst([row = m_rows[itemIndex]](const Control& item) {
                return &item == row;
            }).value();
            divider = &add<Divider>(HorizontalAlign::Fill, Padding{ 0.0f, k_dividerPadding });
            moveControl(*divider, rowIndex + 1);
            m_dividers[itemIndex] = divider;
        }
        suppressChild(*divider, !shown);
    }

    // Exclude the divider below the last visible row from the height limit.
    float DropListStack::totalVisibleDividerHeight(const AlignEvent& event) const
    {
        const float rowLimit = m_list.options().maxVisibleRows;
        float result = 0.0f;
        for (std::size_t i = 0; i + 1 < m_dividers.size(); ++i)
        {
            if (static_cast<float>(i + 1) >= rowLimit)
                break;
            const Divider* divider = m_dividers[i];
            if (Control::isNotNullAndShown(divider))
                result += event.unScale(divider->scaledHeight()) + spacing().y;
        }
        return result;
    }

    void DropListStack::setHighlightedRow(Control* row)
    {
        setCurrentItem(row);
        // The next pass also places or dismisses the row's tooltip.
        invalidateFormAlign();
    }

    // DropListForm

    const Control* DropListForm::placementTarget() const
    {
        if (m_anchorControl)
            return m_anchorControl;
        return Form<DropListBox>::placementTarget();
    }

    bool DropListForm::keepsPopupOpenForClick(const Control& control) const
    {
        const Control* anchor = placementTarget();
        return m_dismissal == DropListDismissal::ByOwner && anchor && anchor->containsNested(control);
    }

    // DropList

    DropList::DropList(Control& target, DropListPickHandler pickHandler, const DropListOptions options)
        :
        m_focusTarget{ target },
        m_pickHandler{ std::move(pickHandler) },
        m_options{ options }
    {
    }

    bool DropList::isOpen() const
    {
        return m_popupForm.has_value() && m_popupForm->visible();
    }

    bool DropList::isAboveAnchor() const
    {
        return isOpen() && m_popupForm->window().standsAbove();
    }

    void DropList::setPlacementCallback(std::function<void()> callback)
    {
        m_placementCallback = std::move(callback);
    }

    std::optional<std::size_t> DropList::highlightedIndex()
    {
        if (!isOpen())
            return std::nullopt;
        return m_popupForm->content().body().highlightedIndex();
    }

    void DropList::highlightItem(const std::size_t itemIndex)
    {
        if (isOpen())
        {
            m_popupForm->content().body().highlightItem(itemIndex);
        }
    }

    // **The anchor holds the target**: the target going down takes the list down, so the control
    // the list follows stands for as long as the list does.
    void DropList::show(DropListItems items, const std::optional<std::size_t> highlightedIndex,
        const FormPlacement placement, const Control& anchor)
    {
        if (!anchor.containsNested(m_focusTarget))
            throw std::logic_error{ "A drop list's anchor holds its target" };
        showAt(std::move(items), highlightedIndex, placement, anchor.boundsInForm(), &anchor);
    }

    void DropList::show(DropListItems items, const std::optional<std::size_t> highlightedIndex,
        const FormPlacement placement, const FloatRect& anchor)
    {
        showAt(std::move(items), highlightedIndex, placement, anchor, nullptr);
    }

    void DropList::hide()
    {
        if (!isOpen())
            return;
        // The tooltip beside the current row goes with the list.
        Tooltip::stopAndHide();
        m_popupForm->close();
    }

    void DropList::handleKeyDown(KeyDownEvent& event)
    {
        if (event.handled || !isOpen())
            return;
        const bool canNavigate = m_options.shouldNavigateWithModifiers || event.modifiers.empty();
        switch (event.key)
        {
            case Keys::Up:
            case Keys::Down:
                event.handled = canNavigate && moveHighlight(event.key == Keys::Up
                    ? ScrollDirection::ToBegin : ScrollDirection::ToEnd);
                return;
            case Keys::Prior:
            case Keys::Next:
                event.handled = canNavigate && moveHighlightByPage(event.key == Keys::Prior
                    ? ScrollDirection::ToBegin : ScrollDirection::ToEnd);
                return;
            case Keys::Return:
                event.handled = pickHighlightedItem(event.modifiers, event.stamp);
                return;
            case Keys::Escape:
                event.handled = true;
                hide();
                return;
            case Keys::Tab:
                if (m_options.shouldPickOnTab && pickHighlightedItem(event.modifiers, event.stamp))
                {
                    event.handled = true;
                    return;
                }
                // Closing restores focus to the target. Tab moves it on from there.
                hide();
                return;
        }
    }

    bool DropList::moveHighlight(const ScrollDirection direction)
    {
        if (!isOpen())
            return false;
        m_popupForm->content().body().moveHighlight(direction);
        return true;
    }

    bool DropList::moveHighlightByPage(const ScrollDirection direction)
    {
        if (!isOpen())
            return false;
        m_popupForm->content().body().moveHighlightByPage(direction);
        return true;
    }

    bool DropList::pickHighlightedItem(const KeyModifiers modifiers, const InputStamp stamp)
    {
        const std::optional<std::size_t> itemIndex = highlightedIndex();
        if (!itemIndex.has_value())
            return false;
        pick({ .itemIndex = *itemIndex, .modifiers = modifiers, .stamp = stamp });
        return true;
    }

    void DropList::pick(const DropListPick& picked)
    {
        if (m_options.dismissal == DropListDismissal::OnPick
            && !holdsAll(picked.modifiers, m_options.keepOpenModifiers))
        {
            hide();
        }
        if (m_pickHandler)
            m_pickHandler(picked);
    }

    // At least as wide as the anchor and the least width stated, and placed off the anchor - both
    // read now rather than once, since what the anchor stands for may have moved or grown since
    // the list last stood. In design units, which a popup shares with its parent.
    void DropList::showAt(DropListItems items, const std::optional<std::size_t> highlightedIndex,
        const FormPlacement placement, const FloatRect& anchor, const Control* anchorControl)
    {
        if (items.empty())
        {
            // Hide the popup before clearing the items its rows read.
            hide();
            m_items.clear();
            if (m_popupForm.has_value())
                m_popupForm->content().body().refreshRows(std::nullopt);
            return;
        }
        ensurePopupForm();
        m_items = std::move(items);
        m_popupForm->content().body().refreshRows(highlightedIndex);
        m_popupForm->setAnchorControl(anchorControl);
        m_popupForm->placeUnder(anchor, {
            .placement = placement,
            .clearance = m_options.clearance,
            .minWidth = m_options.minWidth,
        });
        if (isOpen())
            return;
        // Opened at its first row: where the list was left is not on screen to glide from.
        m_popupForm->content().resetScrollPosition();
        m_popupForm->show();
    }

    bool DropList::updateHeightLimit(const float rowHeight, const float dividerHeight)
    {
        const float rowLimit = m_options.maxVisibleRows;
        if (rowLimit <= 0.0f)
            return false;
        const DropListStack& stack = m_popupForm->content().body();
        const float rowsHeight = rowLimit * rowHeight + (rowLimit - 1.0f) * stack.spacing().y
            + dividerHeight + 2.0f * stack.padding().y;
        const float height = rowsHeight + 2.0f * k_padding;
        DropListBox& box = m_popupForm->content();
        if (std::abs(box.maxSize().y - height) < k_heightTolerance)
            return false;
        box.setMaxSize(MaxSize{ k_maxFloat, height });
        return true;
    }

    void DropList::ensurePopupForm()
    {
        if (m_popupForm.has_value())
            return;
        const ControlMetrics& rowMetrics = m_focusTarget.styleMetrics(
            m_focusTarget.indices().toolButton);
        // The shown lines at a tool button's least height until the rows are measured, and no
        // cap where none is stated.
        const float rowLimit = m_options.maxVisibleRows;
        const float height = rowLimit > 0.0f
            ? rowLimit * rowMetrics.minSize.y + 2.0f * k_padding
            : k_maxFloat;
        m_popupForm.emplace(
            m_focusTarget.appContext(),
            WindowRole::Menu,
            &m_focusTarget,
            HostProps{
                Elements::Dropdown,
                // A list taller than its room scrolls - see ComboBox::showDropdown.
                ScrollBars::Auto,
                MaxSize{ k_maxFloat, height },
                Padding{ k_padding },
                // Nothing in the list takes the focus: the rows are reached by the pointer, and
                // by the keys the target hands on.
                ClickTarget::Self,
                MouseFocus::Keep
            },
            BodyProps{ *this }
        );
        // Sized by what is listed, which changes under it as the target asks; and hidden rather
        // than destroyed when nothing is listed, since the next ask may list something again.
        m_popupForm->setAutoFit(AutoFit::Yes);
        m_popupForm->setDismissal(m_options.dismissal);
        m_popupForm->setCloseAction(CloseAction::Hide);
        // The tooltip is placed off the current row's bounds, which the pass that lays the rows out
        // gives, so it is put up from that pass - and the owner told where the list now stands.
        m_alignmentConnection = m_popupForm->onAligned([this](FormAlignedEvent&) {
            m_popupForm->content().body().updateHighlightedRowTooltip();
            if (m_placementCallback)
                m_placementCallback();
        });
    }
}
