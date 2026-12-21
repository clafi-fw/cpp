module ClaFi.Controls.MessageDialog;

import ClaFi.Icons.MessageIcons;

import ClaFi.Controls.Button;
import ClaFi.Controls.TextBox;

import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::Controls
{
    // MessageDialog

    MessageDialog::MessageDialog(Control& owner, const std::wstring_view title,
        const Text& message, const MessageIcon icon)
        :
        MessageDialog{ owner, title, message, Icons::iconPainterOf(icon) }
    {
    }

    MessageDialog::MessageDialog(Control& owner, const std::wstring_view title,
        const Text& message, const DrawIconFunc& iconPainter)
        :
        MessageBoxBase{ owner, title, message, iconPainter }
    {
        // The message is what the dialog says, not what it asks the user to write. Read-only is
        // the whole of that: the box still takes the focus and still selects and copies, so the
        // text can be got out, and there is nothing in it the user can change and then be asked
        // about.
        promptBox().setReadOnly(ReadOnly::Yes);
        // The same event, so a handler that stops it keeps the box from opening the target.
        promptBox().onLinkClick([this](LinkClickEvent& event) {
            emitEvent(event);
        });
    }

    Button& MessageDialog::addAnswerButton(const DialogAnswer answer, const std::wstring_view caption)
    {
        return addAnswer(answer, [this, answer](ClickEvent& event) {
            // The handler can open another dialog with the clicked button as its owner.
            DialogAnswerEvent answerEvent{ answer, *event.control };
            emitEvent(answerEvent);
            if (!answerEvent.shouldCloseDialog())
                return;

            // Store the answer before closeForm stops the event.
            m_selectedAnswer = answer;
            event.closeForm();
        }, caption);
    }

    OptionalDialogAnswer MessageDialog::execute()
    {
        runDialog();
        return m_selectedAnswer;
    }

    OptionalDialogAnswer MessageDialog::executeYesNo(const DialogAnswer initial)
    {
        addAnswerButton(DialogAnswer::Yes);
        Button& no = addAnswerButton(DialogAnswer::No);
        if (initial == DialogAnswer::No)
            no.makeCurrentItem();
        return execute();
    }

    OptionalDialogAnswer MessageDialog::executeWithCancel(const DialogAnswer affirmative,
        const std::wstring_view caption)
    {
        addAnswerButton(affirmative, caption);
        addAnswerButton(DialogAnswer::Cancel);
        return execute();
    }

    OptionalDialogAnswer MessageDialog::executeOk()
    {
        addAnswerButton(DialogAnswer::Ok);
        return execute();
    }
}
