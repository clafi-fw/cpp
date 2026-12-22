module;
#include "../Y-Core/System/EventBindings.h"

export module ClaFi.Controls.SearchBox;

import ClaFi.Controls.Button;
import ClaFi.Controls.DropList;
import ClaFi.Controls.Label;
import ClaFi.Controls.Panel;
import ClaFi.Controls.TextBox;
import ClaFi.Controls.Stack;

import ClaFi.Icons.OpenChevron;
import ClaFi.Icons.XMark;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Searcher;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::Controls
{
    // The action requested by a search box. See Controls#searchbox
    export enum class SearchRequest
    {
        RunQuery,       // The query changed, or Down requested the hidden list again.
        NextMatch,      // Move to the next match.
        PreviousMatch,  // Move to the previous match.
        PickListItem,   // Enter or a click chose an item from the list.
        RestoreFocus    // Escape with the list closed returns focus to the searched content.
    };

    export class SearchBox;

    // A search request and the input that triggered it. See Controls#searchbox
    export struct SearchEvent : public EventOf<SearchBox>
    {
        SearchEvent(SearchBox&, SearchRequest);
        SearchEvent(SearchBox&, const DropListPick&);
        SearchRequest request;
        std::size_t itemIndex{ 0 };   // Zero-based index for SearchRequest::PickListItem.
        KeyModifiers modifiers{};   // held with the key or the click that asked
        InputStamp stamp{};         // Input that triggered the pick.
    };

    class SearchField : public TextBox
    {
    public:
        template<typename... Args>
        explicit SearchField(const CreateParams&, SearchBox&, Args&&...);
    protected:
        void focusChanged() override;   // the list goes down with the focus
        void nestedKeyDown(KeyDownEvent&) override;   // the list's keys go on to the box
    private:
        SearchBox& m_box;
    };

    // A query field with a match count and navigation buttons. See Controls
    export class SearchBox : public Panel
    {
    public:
        template<typename... Args>
        explicit SearchBox(const CreateParams&, Args&&...);
    public:
        // Where the box's list drops: under it from its left edge, or from its right (BottomRight).
        DECLARE_PROPERTY(FormPlacement, listPlacement, FormPlacement::BottomLeft)
        // Modifiers that keep the list open. See Controls#searchbox-listkeepopenmodifiers
        DECLARE_PROPERTY(KeyModifiers, listKeepOpenModifiers, KeyModifiers{})
        // Who closes the results list on a pick or a step. See Controls#searchbox-listdismissal
        DECLARE_PROPERTY(DropListDismissal, listDismissal, DropListDismissal::OnPick)
    public:
        // Reports the requested search action. See Controls#searchbox
        DECLARE_EVENT(SearchEvent, OnSearch, onSearch)
    public:
        std::wstring_view diagnosticText() const override { return L"SearchBox"; }
        [[nodiscard]] const std::wstring& searchText() const { return m_queryField.text().plainText(); }
        // Routes the standard Find actions through the host until rebinding or destruction.
        void bindFindActions(Control& host, std::function<void()> start,
            std::function<bool()> canStep, std::function<void(FindTarget)> step);
        // Selects and focuses the query, replacing it only for a nonempty single-line seed.
        void startSearch(std::wstring_view text = {});
        // Uses the selection only if the source has focus. See Controls#searchbox
        void startSearchFromSelection(const TextBox* source);
        // Handles a phrase search on the active page. See Controls#searchbox-handlephrasesearch
        void handlePhraseSearch(SearchRequest, Searcher&, Control& repaintScope,
            SearchResult* active, Control* returnFocus = nullptr) const;
        // Edits the query without moving focus. Ignores text containing CR, LF or NUL.
        void setSearchText(std::wstring_view);
        // Labels the count when no match is selected. See Controls#searchbox-setmatchstatus
        void setMatchCountSuffix(std::wstring_view suffix) { m_matchCountSuffix = suffix; }
        // Shows the selected match and count. See Controls#searchbox-setmatchstatus
        void setMatchStatus(std::optional<std::size_t> selected, std::size_t count);
        // Pass null to clear the status. See Controls#searchbox-setmatchstatus
        void setMatchStatus(const SearchResult* result);
        // Shows the items with an optional initial highlight.
        void showList(DropListItems, std::optional<std::size_t> highlightedIndex);
        [[nodiscard]] std::optional<std::size_t> highlightedListIndex()
        {
            return m_list.highlightedIndex();
        }
        void highlightListItem(std::size_t itemIndex) { m_list.highlightItem(itemIndex); }
        void hideList() { m_list.hide(); }
        [[nodiscard]] bool isListOpen() const { return m_list.isOpen(); }
        // True if the last list supplied contains items, even when hidden.
        [[nodiscard]] bool hasListItems() const { return !m_list.items().empty(); }
    protected:
        // Enter picks the highlighted item or steps. Escape closes the list, then ends the search.
        void nestedKeyDown(KeyDownEvent&) override;
    private:
        void connectSearchControls();
        void textEdited();
        void requestMatchStep(SearchRequest, KeyModifiers);
        void clearQuery();
        void emitSearchRequest(SearchRequest, KeyModifiers = {});
        void emitListPick(const DropListPick&);
    private:
        SearchField& m_queryField{ createBody<SearchField>(
            *this,
            PlaceholderText{ L"Search..." },
            Padding{ 6.0f, 4.0f },
            VerticalTextAnchor::Center
        ) };
        // The count and the buttons, hidden while the box is empty so the field takes its width.
        StackPanel& m_tools{ createRightBar<StackPanel>(
            Orientation::Horizontal,
            VerticalAlign::Center,
            Spacing{ 0.0f },
            Padding{ 2.0f, 0.0f }
        ) };
        LabelWithTextLayout& m_matchCountLabel{ m_tools.add<LabelWithTextLayout>(
            WordWrap::No,
            Padding{ 6.0f, 0.0f },
            VerticalAlign::Center,
            VerticalTextAnchor::Center
        ) };
        ToolButton& m_previousMatchButton{ m_tools.add<ToolButton>(
            FixedSize{ 20.0f },
            ButtonLayout::IconOnly,
            IconSize{ 10.0f },
            NavigationReach::No,
            ButtonBase::OnDrawIcon{ Icons::OpenChevron::drawUp },
            TooltipText{ L"Go to the previous match" },
            L"Previous"
        ) };
        ToolButton& m_nextMatchButton{ m_tools.add<ToolButton>(
            FixedSize{ 20.0f },
            ButtonLayout::IconOnly,
            IconSize{ 10.0f },
            NavigationReach::No,
            ButtonBase::OnDrawIcon{ Icons::OpenChevron::drawDown },
            TooltipText{ L"Go to the next match" },
            L"Next"
        ) };
        ToolButton& m_clearButton{ m_tools.add<ToolButton>(
            FixedSize{ 20.0f },
            ButtonLayout::IconOnly,
            IconSize{ 8.0f },
            NavigationReach::No,
            ButtonBase::OnDrawIcon{ Icons::XMark::draw },
            L"Clear"
        ) };
        // The field keeps the focus, and Up on the first item clears the highlight.
        DropList m_list{
            m_queryField,
            std::bind_front(&SearchBox::emitListPick, this),
            DropListOptions{ .keepOpenModifiers = m_listKeepOpenModifiers,
                .upFromFirst = UpFromFirst::ClearHighlight,
                .dismissal = m_listDismissal }
        };
        std::wstring m_matchCountSuffix{};
        std::size_t m_matchCount{ 0 };
        std::vector<ScopedEventConnection> m_findActionConnections{};
    };


    //-------------------------------------------------------------------------


    // SearchField

    template<typename... Args>
    SearchField::SearchField(const CreateParams& params, SearchBox& box, Args&&... args)
        :
        TextBox{ params, AllowLineBreaks::No, WordWrap::No, EnterBehavior::Submit,
            std::forward<Args>(args)... },
        m_box{ box }
    {
    }

    // SearchBox

    template<typename... Args>
    SearchBox::SearchBox(const CreateParams& params, Args&&... args)
        :
        // Stated ahead of the caller's own properties: Props::get takes the last of the matching
        // arguments.
        Panel{
            params,
            Elements::Page,
            std::forward<Args>(args)...
        },
        INIT_PROPERTY(listPlacement),
        INIT_PROPERTY(listKeepOpenModifiers),
        INIT_PROPERTY(listDismissal)
    {
        connectSearchControls();
    }
}
