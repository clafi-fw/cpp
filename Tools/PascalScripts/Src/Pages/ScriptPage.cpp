module PascalScripts_App.ScriptPage;

import ClaFi.Documents.Page;
import ClaFi.Browser.Control;

import ClaFi.Controls.CodeBox;
import ClaFi.Controls.SearchBox;
import ClaFi.Controls.TextBox;

import ClaFi.StdActions;

import ClaFi.Core.DomEngine;
// The std::wstring serializer: without it the node's set and get read a string as a sequence.
import ClaFi.Core.Dom_StdSerializers;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Searcher;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Url;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace PascalScripts_App
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;

    void ScriptPage::restoreViewState()
    {
        m_box.text().clear();
        m_box.text() << documentNode().get<std::wstring>();
        // The document is what the box measures, so a new one is a new size for the scroll box
        // around it.
        m_box.invalidateFormAlign();
    }

    void ScriptPage::storeViewState() const
    {
        documentNode().set(m_box.text().plainText());
    }

    void ScriptPage::writeCaretReadout()
    {
        m_caretReadout.text() = caretReading(m_box.caretLineColumn());
        // The width is stated, so a repaint is the whole of what a new reading costs.
        m_caretReadout.invalidate();
    }

    Text ScriptPage::caretReading(const TextLineColumn caret)
    {
        return Text{ SizedText{
            k_caretReadoutFontSize,
            std::format(L"Ln {}, Col {}", caret.line, caret.column)
        } };
    }

    void ScriptPage::connectSearchActions()
    {
        onShowAnchor([this](Browser::ShowAnchorEvent& event) {
            const std::wstring_view anchor = event.url.fragment();
            const std::size_t separator = anchor.find(L':');
            if (separator == anchor.npos || separator + 1 == anchor.size())
            {
                return;
            }
            const std::string offset = toUtf8(anchor.substr(0, separator));
            std::size_t position{};
            const char* end = offset.data() + offset.size();
            const auto parsed = std::from_chars(offset.data(), end, position);
            if (parsed.ec != std::errc{} || parsed.ptr != end)
            {
                return;
            }
            m_search.setSearchText(anchor.substr(separator + 1));
            m_box.setCaretPos(position);
            m_found.stepFrom(m_box);
            writeSearchResult();
        });
        onGetActionState([this](GetActionStateEvent& event) {
            if (&event.action == &StdActions::find)
                event.claim({});
            else if (&event.action == &StdActions::findNext
                || &event.action == &StdActions::findPrevious)
            {
                event.claim({ .enabled = m_found.count() != 0 });
            }
        });
        onActionClick([this](ActionClickEvent& event) {
            if (&event.action == &StdActions::find)
                startSearch();
            else if (&event.action == &StdActions::findNext)
                m_found.step(FindTarget::Next);
            else if (&event.action == &StdActions::findPrevious)
                m_found.step(FindTarget::Previous);
        });
    }

    void ScriptPage::startSearch()
    {
        // One line at most: the box keeps to one line, and a longer selection is not a search.
        std::wstring_view selected{};
        if (m_box.isFocused())
        {
            const TextRange range = m_box.selection();
            const std::wstring_view script = m_box.text().plainText();
            selected = script.substr(range.start, range.length);
            if (selected.find(L'\n') != std::wstring_view::npos)
                selected = {};
        }
        m_search.startSearch(selected);
    }

    void ScriptPage::searchRequested(const SearchRequest request)
    {
        switch (request)
        {
            case SearchRequest::Search:
                // The searcher knows nothing of the box, so the bands are repainted from here.
                if (m_searcher.setText(m_search.searchText(), SearchSplit::Phrase))
                    m_box.invalidate();
                m_found.step(FindTarget::AtSelection);
                break;
            case SearchRequest::Next:
                m_found.step(FindTarget::Next);
                break;
            case SearchRequest::Previous:
                m_found.step(FindTarget::Previous);
                break;
            case SearchRequest::End:
                m_box.setFocus();
                break;
            // The box shows no list, so nothing is picked from one.
            case SearchRequest::Pick:
                break;
        }
        writeSearchResult();
    }

    void ScriptPage::writeSearchResult()
    {
        m_search.setResult(m_found.currentIndex(), m_found.count());
        // A presenter keeps the answer it was last given until it is asked again.
        StdActions::findNext.invalidateState();
        StdActions::findPrevious.invalidateState();
    }
}
