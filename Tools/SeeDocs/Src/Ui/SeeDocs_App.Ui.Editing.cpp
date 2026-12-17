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

    // A first click can edit even an empty box. Ctrl+click follows a link.
    bool WordsBox::clickOpensEditor() const
    {
        return !Platform::keyModifiers().ctrl && !selection().length;
    }

    // The press puts a caret in the read-only text for selection. A click that opens
    // the editor leaves the caret to the editor.
    void WordsBox::click(ClickEvent& event)
    {
        if (editorMode() == EditorMode::Editable && !selection().length)
            setEditMode(EditMode::No);
        WithInPlaceEdit::click(event);
    }

    void WordsBox::nestedKeyDown(KeyDownEvent& event)
    {
        if (event.key == Keys::Return && event.modifiers.empty() && openEditor())
        {
            event.handled = true;
            return;
        }
        WithInPlaceEdit::nestedKeyDown(event);
    }

    // Typing can start while the click still waits for a possible double click.
    void WordsBox::charPress(CharPressEvent& event)
    {
        const wchar_t character = event.character();
        if (std::iswprint(character) && openEditor({ &character, 1 }))
            return;
        WithInPlaceEdit::charPress(event);
    }

    // HintBox

    void HintBox::connectSite(IPageWriter& writer, const CommentSite& site)
    {
        onAcceptEdit([&writer, &site](AcceptEditEvent& event) {
            // A successful write refreshes the page and replaces the site.
            const CommentSite current = site;
            const std::wstring refusal = writer.writeHint(current, markdownOf(event.text));
            if (!refusal.empty())
                event.refuse(refusal);
        });
    }

    bool HintBox::followsLinks(const KeyModifiers modifiers) const
    {
        return (editorMode() == EditorMode::None || modifiers.ctrl)
            && LabelWithTextLayout::followsLinks(modifiers);
    }

    void HintBox::appendLinkTooltip(Text& out) const
    {
        if (editorMode() == EditorMode::Editable)
            out << k_endLine << ColoredText{ InkGrade::Muted, L"Ctrl+click to follow" };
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
