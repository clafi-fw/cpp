module SeeDocs_App.Ui.Editing;

import SeeDocs_App.Edits;
import SeeDocs_App.Ui.PageText;
import SeeDocs_App.Pages;
import SeeDocs_App.Surface;

import ClaFi.Controls.Button;
import ClaFi.Controls.InPlaceEdit;
import ClaFi.Controls.Label;
import ClaFi.Controls.Spacer;
import ClaFi.Controls.Stack;
import ClaFi.Controls.TextBox;

import ClaFi.Icons.MessageIcons;

import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.History;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.InkWell;
import ClaFi.Core.System.UiTypes;

import ClaFi.Core.Context.AppContext;
import ClaFi.StdLib;

namespace SeeDocs_App::Ui
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;

    namespace
    {
        constexpr KeyCode k_saveKey = L'S';
    }

    // Actions

    namespace Actions
    {
        Action editFootnote{
            Text{ L"Edit footnote" },
            Shortcut{ Keys::F2 }
        };
        Action addFootnote{
            Text{ L"Add footnote" }
        };

        void registerAll()
        {
            static bool registered = false;
            if (registered)
                return;
            registered = true;
            AppActions& actions = AppActions::get();
            actions.add(editFootnote);
            actions.add(addFootnote);
        }
    }

    // WordsBox

    void WordsBox::showWords(const Text& words)
    {
        m_shown = words;
        text() = words;
    }

    std::wstring WordsBox::wordsOf(const Text& words) const
    {
        return words.plainText();
    }

    bool WordsBox::edited() const
    {
        return text().plainText() != m_shown.plainText();
    }

    void WordsBox::editModeLeft(const bool accepted)
    {
        PromptBox::editModeLeft(accepted);
        if (readOnly() == ReadOnly::Yes)
            return;
        if (accepted)
            write();
        else if (edited())
            putBack();
    }

    void WordsBox::charPress(CharPressEvent& event)
    {
        if (event.character() == Keys::Return && !takesLineBreaks())
            return;
        PromptBox::charPress(event);
    }

    // **A refused write keeps the words typed**, the reason shown under the box.
    void WordsBox::write()
    {
        const std::wstring refusal = writeWords(wordsOf(text()));
        if (refusal.empty())
            return;
        setRefusal(refusal);
        showRefusal();
    }

    // An edit of the box's own, so Ctrl+Z brings the words typed back.
    void WordsBox::putBack()
    {
        applyEdit({ 0, text().plainText().size() }, m_shown, EditKind::Replace);
    }

    // HintBox

    void HintBox::connectSite(IPageWriter& writer, const CommentSite& site)
    {
        m_writer = &writer;
        m_site = &site;
        setReadOnly(ReadOnly::No);
    }

    // Words taken come back through the page, which is refreshed in place or built again.
    std::wstring HintBox::writeWords(const std::wstring_view words)
    {
        if (!m_writer || !m_site)
            return {};
        // A copy: the write refreshes the page, which moves a new site into the one this reads.
        const CommentSite site = *m_site;
        return m_writer->writeHint(site, words);
    }

    std::wstring HintBox::wordsOf(const Text& words) const
    {
        return markdownOf(words);
    }

    // The mode leaves a line break taken to the box, which types it.
    void HintBox::editModeKeyDown(KeyDownEvent& event)
    {
        m_lineBreakPress = event.key == Keys::Return && event.modifiers.shift
            && !event.modifiers.ctrl && !event.modifiers.alt;
        WordsBox::editModeKeyDown(event);
        if (m_lineBreakPress)
            event.handled = true;
    }

    // FootnoteSlot

    void FootnoteSlot::edit(IPageWriter& writer, FootnoteDraft draft)
    {
        m_writer = &writer;
        m_draft = std::move(draft);
        buildEditor();
        const bool refused = !m_draft.refusal.empty();
        m_box->text() = Text{ m_draft.text };
        m_box->setVisible(!refused);
        m_save->setVisible(!refused);
        if (refused)
        {
            showRefusal(m_draft.refusal);
        }
        else
        {
            m_place->text() = Text{ appContext().fileLink(m_draft.file, m_draft.file.filename().wstring()),
                ColoredText{ InkGrade::Muted, m_draft.place } };
        }
        m_shown.setVisible(false);
        m_editor->setVisible(true);
        m_editing = true;
        if (refused)
            m_cancel->setFocus();
        else
            m_box->setFocus();
        invalidateFormAlign();
    }

    void FootnoteSlot::nestedKeyDown(KeyDownEvent& event)
    {
        if (m_editing && !event.handled)
        {
            if (event.key == Keys::Escape)
            {
                event.handled = true;
                finish(false);
                return;
            }
            if (event.key == k_saveKey && event.modifiers.ctrl && !event.modifiers.alt)
            {
                event.handled = true;
                finish(true);
                return;
            }
        }
        StackPanel::nestedKeyDown(event);
    }

    // The editor is made the first time the footnote is edited and kept: a page holds many
    // footnotes, and most are never opened.
    void FootnoteSlot::buildEditor()
    {
        if (m_editor)
            return;
        m_editor = &add<StackPanel>(Orientation::Vertical, Spacing{ k_editorSpacing });
        m_box = &m_editor->add<TextBox>(
            TextFormat{ TextStyles::Code },
            Padding{ k_editorPadding }
        );
        StackPanel& bar = m_editor->add<StackPanel>(Orientation::Horizontal, Spacing{ k_barSpacing });
        m_place = &bar.add<LabelWithTextLayout>(WordWrap::Yes);
        bar.add<FlexSpacer>();
        m_cancel = &bar.add<Button>(
            L"Cancel",
            TooltipText{ L"Leave the footnote as it was - Escape" },
            Button::OnClick{ [this](ClickEvent&) {
                finish(false);
            } }
        );
        m_save = &bar.add<Button>(
            L"Save",
            TooltipText{ L"Write the footnote into its note - Ctrl+S" },
            Button::OnClick{ [this](ClickEvent&) {
                finish(true);
            } }
        );
    }

    // **A write that was refused keeps the editor up**, the words as typed and the reason in the
    // bar, so nothing typed is lost to a file that changed or a heading in the wrong place. A
    // footnote not written yet that is left goes with its slot.
    void FootnoteSlot::finish(const bool write)
    {
        if (write && m_box->visible())
        {
            const std::wstring refusal = m_writer->writeFootnote(m_draft,
                m_box->text().plainText());
            if (!refusal.empty())
            {
                showRefusal(refusal);
                return;
            }
        }
        m_editing = false;
        m_editor->setVisible(false);
        if (m_draft.placed.has_value() && !write)
        {
            setVisible(false);
            return;
        }
        m_shown.setVisible(true);
        m_shown.setFocus();
        invalidateFormAlign();
    }

    void FootnoteSlot::showRefusal(const std::wstring_view reason)
    {
        m_place->text() = Text{ ColoredText{
            InkWell::redInk(InkGrade::Strong),
            Icons::messageText(MessageIcon::Error, reason)
        } };
        if (!m_draft.file.empty())
            m_place->text() << k_endLine << appContext().fileLink(m_draft.file);
        invalidateFormAlign();
    }
}
