module ClaFi.Controls.StepsMenu;

import ClaFi.Controls.Menu;
import ClaFi.Controls.Divider;
import ClaFi.Controls.Panel;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.Stack;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::Controls
{
    StepsMenu::StepsMenu(Control& owner, Text verb)
        :
        StepsMenuForm{
            // The same window as a menu: the pointer and the focus, never the activation.
            owner.appContext(), WindowRole::Menu, &owner,
            Elements::Menu,
            ClickTarget::Self,
            MouseFocus::Keep,
            FocusScope::Yes
        },
        m_verb{ std::move(verb) }
    {
        setAutoFit(AutoFit::Yes);
        m_footerItem.text() = footerText();
        m_footerItem.onClick([this](ClickEvent&) {
            setSelectedStepCount(m_highlightedStepCount);
        });
    }

    void StepsMenu::addStep(const Text& step)
    {
        MenuItem& item = m_list.add<MenuItem>(
            Tag{ m_list.controls().size() },
            WordWrap::No,
            step,
            OnClick{ [this](ClickEvent& event) {
                setSelectedStepCount(stepCountForItem(event.control));
            } }
        );
        // The hover target already identifies the next step, if any.
        item.onHoverLeave([this](HoverLeaveEvent&) {
            setHighlightedStepCount(stepCountForItem(Input::hoveredControl()));
        });
    }

    std::size_t StepsMenu::executeUnder(const Control& control)
    {
        if (empty())
            return 0ull;
        placeUnder(control);
        StepsMenuForm::execute();
        return m_selectedStepCount;
    }

    // Highlight the steps from the top of the list through the current item.
    void StepsMenu::adjustNestedControlVisualState(const Control& control, VisualState& state) const
    {
        const std::size_t place = stepCountForItem(&control);
        if (place != 0ull && place <= m_highlightedStepCount)
            state.hot = true;
    }

    // Entering from outside the list does not trigger a previous item's hover leave.
    void StepsMenu::nestedControlHovered(Control* hovered)
    {
        Panel::nestedControlHovered(hovered);
        if (const std::size_t run = stepCountForItem(hovered))
            setHighlightedStepCount(run);
    }

    // Arrow keys move the highlight with the focus.
    void StepsMenu::nestedControlFocusing(FocusEvent& event)
    {
        Panel::nestedControlFocusing(event);
        if (const std::size_t run = stepCountForItem(event.control))
            setHighlightedStepCount(run);
    }

    std::size_t StepsMenu::stepCountForItem(const Control* control) const
    {
        if (!control)
            return 0ull;
        const std::size_t index = control->tag().get<std::size_t>();
        const ControlSpanC items = m_list.controls();
        if (index >= items.size() || items[index].get() != control)
            return 0ull;
        return index + 1ull;
    }

    // Only the steps between the previous and current counts changed state.
    void StepsMenu::setHighlightedStepCount(const std::size_t value)
    {
        if (value == m_highlightedStepCount)
            return;
        const std::size_t first = std::min(m_highlightedStepCount, value);
        const std::size_t last = std::max(m_highlightedStepCount, value);
        m_highlightedStepCount = value;
        for (const ControlPtr& item : m_list.controls().subspan(first, last - first))
            item->invalidateState();
        // A different count can change the width of the footer.
        m_footerItem.setDisplayText(footerText(), InvalidationScope::Layout);
    }

    // MenuItem closes the popup after the click handler records the selection.
    void StepsMenu::setSelectedStepCount(const std::size_t steps)
    {
        m_selectedStepCount = steps;
    }

    Text StepsMenu::footerText() const
    {
        Text words;
        if (m_highlightedStepCount == 0ull)
            words << L"Cancel";
        else
        {
            words << m_verb << L' ' << std::to_wstring(m_highlightedStepCount);
            words << (m_highlightedStepCount == 1ull ? L" step" : L" steps");
        }
        return words;
    }
}
