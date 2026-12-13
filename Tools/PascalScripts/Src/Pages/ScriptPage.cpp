module PascalScripts_App.ScriptPage;

import ClaFi.Documents.Page;
import ClaFi.Browser.Control;

import ClaFi.Controls.CodeBox;
import ClaFi.Controls.TextBox;

import ClaFi.Core.DomEngine;
// The std::wstring serializer: without it the node's set and get read a string as a sequence.
import ClaFi.Core.Dom_StdSerializers;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.History;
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

    void ScriptEditor::replaceTitleBlock(const std::size_t oldLength,
        const std::wstring_view replacement)
    {
        // Keep a selection in the script on the same text when the header grows or shrinks.
        const auto afterEdit = [oldLength, length = replacement.size()](const std::size_t pos) {
            return pos < oldLength ? std::min(pos, length) : length + (pos - oldLength);
        };
        const TextRange before = selection();
        const std::size_t start = afterEdit(before.start);
        const EditSelection landing = {
            .range = { start, afterEdit(before.end()) - start },
            .caretOnLeft = caretPos() == before.start
        };
        applyEdit({ 0, oldLength }, Text{ replacement }, EditKind::Replace,
            Text{ L"Edit title block" }, landing);
    }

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

    void ScriptPage::setQuery(const std::wstring_view query)
    {
        if (m_searcher.setText(query, SearchSplit::Phrase))
        {
            m_box.invalidate();
        }
        m_found.step(FindTarget::AtSelection);
    }

    void ScriptPage::selectHit(const std::size_t offset)
    {
        m_box.setCaretPos(offset);
        m_found.stepFrom(m_box);
    }

    std::wstring_view ScriptPage::selectedWords() const
    {
        if (!m_box.isFocused())
        {
            return {};
        }
        const TextRange range = m_box.selection();
        const std::wstring_view script = m_box.text().plainText();
        const std::wstring_view text = script.substr(range.start, range.length);
        return text.find_first_of(L"\r\n") == text.npos ? text : std::wstring_view{};
    }
}
