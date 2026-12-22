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
        request{ SearchRequest::PickListItem },
        itemIndex{ picked.itemIndex },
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
        if (event.key == Keys::Down && m_box.hasListItems())
            return;
        if (m_box.isListOpen() && (event.key == Keys::Up
            || event.key == Keys::Prior || event.key == Keys::Next))
            return;
        SingleLinePrompt::nestedKeyDown(event);
    }

    // SearchBox

    // The text goes in as an edit rather than as a host write, so it reaches the field's history
    // and raises the search through the one route typing takes.
    void SearchBox::startSearch(const std::wstring_view text)
    {
        if (!text.empty())
            setSearchText(text);
        m_queryField.selectAll();
        m_queryField.setFocus();
    }

    void SearchBox::startSearchFromSelection(const TextBox* source)
    {
        startSearch(source && source->isFocused() ? source->selectedPlainText() : std::wstring_view{});
    }

    void SearchBox::handlePhraseSearch(const SearchRequest request, Searcher& searcher,
        Control& repaintScope, SearchResult* active, Control* returnFocus) const
    {
        switch (request)
        {
            case SearchRequest::RunQuery:
                applyPhraseSearch(searcher, searchText(), repaintScope, active);
                break;
            case SearchRequest::NextMatch:
            case SearchRequest::PreviousMatch:
                if (active)
                    active->moveToMatch(request == SearchRequest::NextMatch
                        ? FindTarget::Next : FindTarget::Previous);
                break;
            case SearchRequest::RestoreFocus:
                if (returnFocus)
                    returnFocus->setFocus();
                break;
            case SearchRequest::PickListItem:
                break;
        }
    }

    // An edit like typing, so it reaches the field's history and raises the search; a text the box
    // holds already raises nothing.
    void SearchBox::setSearchText(const std::wstring_view text)
    {
        if (text == searchText() || !SingleLinePrompt::isValidSingleLine(text))
            return;
        m_queryField.replaceAllText(text);
    }

    void SearchBox::bindFindActions(Control& host, std::function<void()> start,
        std::function<bool()> canStep, std::function<void(FindTarget)> step)
    {
        m_findActionConnections.clear();
        const auto keep = [this](ActionBinding binding) {
            m_findActionConnections.emplace_back(std::move(binding.state));
            m_findActionConnections.emplace_back(std::move(binding.click));
        };
        keep(bindAction(host, StdActions::find, [] { return true; }, std::move(start)));
        keep(bindAction(host, StdActions::findNext, canStep, [step] { step(FindTarget::Next); }));
        keep(bindAction(host, StdActions::findPrevious, std::move(canStep), [step = std::move(step)] {
            step(FindTarget::Previous);
        }));
    }

    // **A count taken over a place says so**: none found there is a count like any other, since
    // the search may find more elsewhere.
    void SearchBox::setMatchStatus(const std::optional<std::size_t> selected,
        const std::size_t count)
    {
        const bool hadMatches = m_matchCount > 0;
        m_matchCount = count;
        if (hadMatches != (count > 0))
        {
            Control::invalidateStates({ &m_previousMatchButton, &m_nextMatchButton });
        }

        Text countLabel{};
        if (!searchText().empty())
        {
            if (count == 0 && m_matchCountSuffix.empty())
            {
                countLabel << StyledText{ TextStyles::SubBody,
                    ColoredText{ InkWell::redInk(), L"No results" } };
            }
            else
            {
                std::wstring countText{};
                if (selected.has_value())
                    countText = std::format(L"{} of {}", *selected + 1, count);
                else if (!m_matchCountSuffix.empty())
                    countText = std::format(L"{} {}", count, m_matchCountSuffix);
                else
                    countText = std::format(L"? of {}", count);
                countLabel << StyledText{ TextStyles::SubBody,
                    ColoredText{ InkGrade::Muted, countText } };
            }
        }
        if (countLabel != m_matchCountLabel.text())
        {
            m_matchCountLabel.setDisplayText(std::move(countLabel), InvalidationScope::Layout);
            suppressChild(m_matchCountLabel, m_matchCountLabel.text().empty());
        }
        if (!m_findActionConnections.empty())
        {
            StdActions::invalidateFind();
        }
    }

    void SearchBox::setMatchStatus(const SearchResult* result)
    {
        if (result)
            setMatchStatus(result->currentMatchIndex(), result->matchCount());
        else
            setMatchStatus(std::nullopt, 0);
    }

    void SearchBox::showList(DropListItems items, const std::optional<std::size_t> highlightedIndex)
    {
        m_list.show(std::move(items), highlightedIndex, m_listPlacement, *this);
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
                requestMatchStep(event.modifiers.shift
                    ? SearchRequest::PreviousMatch : SearchRequest::NextMatch, event.modifiers);
                return;
            case Keys::Escape:
                event.handled = true;
                emitSearchRequest(SearchRequest::RestoreFocus);
                return;
            case Keys::Down:
                if (hasListItems())
                {
                    event.handled = true;
                    emitSearchRequest(SearchRequest::RunQuery);
                    return;
                }
                break;
        }
        Panel::nestedKeyDown(event);
    }

    void SearchBox::connectSearchControls()
    {
        suppressChild(m_tools, true);
        suppressChild(m_matchCountLabel, true);
        m_queryField.onTextEdit(this, &SearchBox::textEdited);
        m_previousMatchButton.onClick([this](ClickEvent& event) {
            requestMatchStep(SearchRequest::PreviousMatch, event.modifiers);
        });
        m_nextMatchButton.onClick([this](ClickEvent& event) {
            requestMatchStep(SearchRequest::NextMatch, event.modifiers);
        });
        m_clearButton.onClick(this, &SearchBox::clearQuery);
        const auto foundAny = [this]() {
            return m_matchCount > 0;
        };
        m_previousMatchButton.bindEnabled(foundAny);
        m_nextMatchButton.bindEnabled(foundAny);
        m_previousMatchButton.onGetShortcut(reportShortcut({ Keys::Return, { .shift = true } }));
        m_nextMatchButton.onGetShortcut(reportShortcut({ Keys::Return }));
    }

    void SearchBox::textEdited()
    {
        suppressChild(m_tools, searchText().empty());
        emitSearchRequest(SearchRequest::RunQuery);
    }

    void SearchBox::requestMatchStep(const SearchRequest value, const KeyModifiers modifiers)
    {
        if (listDismissal() == DropListDismissal::OnPick)
        {
            m_list.hide();
        }
        emitSearchRequest(value, modifiers);
    }

    // The emptied box takes the focus, as what follows a clear is typing.
    void SearchBox::clearQuery()
    {
        m_list.hide();
        setSearchText({});
        m_queryField.setFocus();
    }

    void SearchBox::emitSearchRequest(const SearchRequest value, const KeyModifiers modifiers)
    {
        SearchEvent event{ *this, value };
        event.modifiers = modifiers;
        emitEvent(event);
    }

    void SearchBox::emitListPick(const DropListPick& picked)
    {
        emitEvent<SearchEvent>(*this, picked);
    }
}
