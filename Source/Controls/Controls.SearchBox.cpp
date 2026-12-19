module ClaFi.Controls.SearchBox;

import ClaFi.Controls.Button;
import ClaFi.Controls.DropList;
import ClaFi.Controls.InPlaceEdit;
import ClaFi.Controls.Label;
import ClaFi.Controls.Panel;
import ClaFi.Controls.Stack;
import ClaFi.Controls.TextBox;

import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Searcher;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.InkWell;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdActions;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    SearchEvent::SearchEvent(SearchBox& box, const SearchRequest request)
        :
        EventOf<SearchBox>{ box },
        request{ request }
    {
    }

    SearchEvent::SearchEvent(SearchBox& box, const DropListPick& picked)
        :
        EventOf<SearchBox>{ box },
        request{ SearchRequest::Pick },
        line{ picked.line },
        modifiers{ picked.modifiers },
        stamp{ picked.stamp }
    {
    }

    // SearchField

    void SearchField::focusChanged()
    {
        SingleLinePrompt::focusChanged();
        if (!isFocused())
            m_box.hideList();
    }

    void SearchField::nestedKeyDown(KeyDownEvent& event)
    {
        if (event.key == Keys::Down && m_box.hasList())
        {
            return;
        }
        SingleLinePrompt::nestedKeyDown(event);
    }

    // SearchBox

    // The text goes in as an edit rather than as a host write, so it reaches the field's history
    // and raises the search through the one route typing takes.
    void SearchBox::startSearch(const std::wstring_view text)
    {
        if (!text.empty())
            setSearchText(text);
        m_field.selectAll();
        m_field.setFocus();
    }

    void SearchBox::startSearchFrom(const TextBox* source)
    {
        startSearch(source && source->isFocused() ? source->selectedPlainText() : std::wstring_view{});
    }

    void SearchBox::handlePhraseSearch(const SearchRequest request, Searcher& searcher,
        Control& repaintScope, SearchResult* active, Control* returnFocus) const
    {
        switch (request)
        {
            case SearchRequest::Search:
                applyPhraseSearch(searcher, searchText(), repaintScope, active);
                break;
            case SearchRequest::Next:
            case SearchRequest::Previous:
                if (active)
                    active->step(request == SearchRequest::Next ? FindTarget::Next : FindTarget::Previous);
                break;
            case SearchRequest::End:
                if (returnFocus)
                    returnFocus->setFocus();
                break;
            case SearchRequest::Pick:
                break;
        }
    }

    // An edit like typing, so it reaches the field's history and raises the search; a text the box
    // holds already raises nothing.
    void SearchBox::setSearchText(const std::wstring_view text)
    {
        if (text == searchText() || !SingleLinePrompt::accepts(text))
            return;
        m_field.replaceAllText(text);
    }

    void SearchBox::bindFindActions(Control& host, std::function<void()> start,
        std::function<bool()> canStep, std::function<void(FindTarget)> step)
    {
        FindActions& actions = m_findActions.emplace();
        actions.state = host.onGetActionState([canStep = std::move(canStep)](GetActionStateEvent& event) {
            if (&event.action == &StdActions::find)
                event.claim({});
            else if (&event.action == &StdActions::findNext || &event.action == &StdActions::findPrevious)
                event.claim({ .enabled = canStep() });
        });
        actions.click = host.onActionClick([start = std::move(start), step = std::move(step)](ActionClickEvent& event) {
            if (&event.action == &StdActions::find)
                start();
            else if (&event.action == &StdActions::findNext)
                step(FindTarget::Next);
            else if (&event.action == &StdActions::findPrevious)
                step(FindTarget::Previous);
        });
    }

    // **A count taken over a place says so**: none found there is a count like any other, since
    // the search may find more elsewhere.
    void SearchBox::setResult(const std::optional<std::size_t> selected, const std::size_t count)
    {
        const bool foundBefore = m_foundCount > 0;
        m_foundCount = count;
        if (foundBefore != (count > 0))
        {
            Control::invalidateStates({ &m_previous, &m_next });
        }

        Text reading{};
        if (!searchText().empty())
        {
            if (count == 0 && m_countPlace.empty())
            {
                reading << StyledText{ TextStyles::SubBody, ColoredText{ InkWell::redInk(), L"No results" } };
            }
            else
            {
                std::wstring counted{};
                if (selected.has_value())
                    counted = std::format(L"{} of {}", *selected + 1, count);
                else if (!m_countPlace.empty())
                    counted = std::format(L"{} {}", count, m_countPlace);
                else
                    counted = std::format(L"? of {}", count);
                reading << StyledText{ TextStyles::SubBody, ColoredText{ InkGrade::Muted, counted } };
            }
        }
        if (reading != m_count.text())
        {
            m_count.setDisplayText(std::move(reading), TextRefresh::Layout);
            m_count.setVisible(!m_count.text().empty());
        }
        if (m_findActions)
            StdActions::invalidateFind();
    }

    void SearchBox::setResult(const SearchResult* result)
    {
        if (result)
            setResult(result->currentIndex(), result->count());
        else
            setResult(std::nullopt, 0);
    }

    void SearchBox::showList(DropListLines lines, const std::optional<std::size_t> current)
    {
        m_list.show(std::move(lines), current, m_listPlacement, *this);
    }

    void SearchBox::nestedKeyDown(KeyDownEvent& event)
    {
        m_list.handleKeyDown(event);
        if (event.handled)
            return;
        switch (event.key)
        {
            case Keys::Return:
                event.handled = true;
                step(event.modifiers.shift ? SearchRequest::Previous : SearchRequest::Next,
                    event.modifiers);
                return;
            case Keys::Escape:
                event.handled = true;
                request(SearchRequest::End);
                return;
            case Keys::Down:
                if (hasList())
                {
                    event.handled = true;
                    request(SearchRequest::Search);
                    return;
                }
                break;
        }
        Panel::nestedKeyDown(event);
    }

    void SearchBox::connectParts()
    {
        m_tools.hide();
        m_count.hide();
        m_field.onTextEdit(this, &SearchBox::textEdited);
        m_previous.onClick([this](ClickEvent& event){
            step(SearchRequest::Previous, event.modifiers);
        });
        m_next.onClick([this](ClickEvent& event){
            step(SearchRequest::Next, event.modifiers);
        });
        m_clear.onClick(this, &SearchBox::clear);
        const auto foundAny = [this]() {
            return m_foundCount > 0;
        };
        m_previous.bindEnabled(foundAny);
        m_next.bindEnabled(foundAny);
        m_previous.onGetShortcut(reportShortcut({ Keys::Return, { .shift = true } }));
        m_next.onGetShortcut(reportShortcut({ Keys::Return }));
    }

    void SearchBox::textEdited()
    {
        m_tools.setVisible(!searchText().empty());
        request(SearchRequest::Search);
    }

    void SearchBox::step(const SearchRequest value, const KeyModifiers modifiers)
    {
        if (listDismissal() == DropListDismissal::OnPick)
        {
            m_list.hide();
        }
        request(value, modifiers);
    }

    // The emptied box takes the focus, as what follows a clear is typing.
    void SearchBox::clear()
    {
        m_list.hide();
        setSearchText({});
        m_field.setFocus();
    }

    void SearchBox::request(const SearchRequest value, const KeyModifiers modifiers)
    {
        SearchEvent event{ *this, value };
        event.modifiers = modifiers;
        emitEvent(event);
    }

    void SearchBox::pick(const DropListPick& picked)
    {
        emitEvent<SearchEvent>(*this, picked);
    }
}
