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
        const std::wstring_view replacement, const bool continueEdit)
    {
        // Keep the unchanged parts of the header out of each keystroke's undo record.
        const std::wstring_view script = text().plainText();
        const std::wstring_view original = script.substr(0, oldLength);
        const auto mismatch = std::ranges::mismatch(original, replacement);
        const std::size_t prefix = mismatch.in1 - original.begin();
        std::size_t end = original.size();
        std::size_t newEnd = replacement.size();
        while (end > prefix && newEnd > prefix && original[end - 1] == replacement[newEnd - 1])
        {
            --end;
            --newEnd;
        }

        // Keep the editor selection on the same text as the header grows or shrinks.
        const auto afterEdit = [end, newEnd](const std::size_t pos) {
            return pos < end ? std::min(pos, newEnd) : newEnd + (pos - end);
        };
        const TextRange before = selection();
        const std::size_t start = afterEdit(before.start);
        const EditSelection landing = {
            .range = { start, afterEdit(before.end()) - start },
            .caretOnLeft = caretPos() == before.start
        };
        applyEdit({ prefix, end - prefix }, Text{ replacement.substr(prefix, newEnd - prefix) },
            continueEdit ? EditKind::Automatic : EditKind::Replace,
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
