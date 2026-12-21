module;
#include "../Y-Core/System/EventBindings.h"

export module ClaFi.Controls.MessageDialog;

export import ClaFi.Controls.Base.MessageBoxBase;

import ClaFi.Controls.Button;
import ClaFi.Controls.TextBox;

import ClaFi.Core.Foundation;
import ClaFi.Core.System.Events;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::Controls
{
    /// @brief Which answer was given, or nothing where the dialog was dismissed without one -
    /// Escape, or a press outside it. A caller reads nothing as its canceling answer, which is
    /// what makes dismissing it the safe way out.
    export using OptionalDialogAnswer = std::optional<DialogAnswer>;

    // An answer button was clicked. Call keepOpen() to leave the dialog open. See Controls
    export class DialogAnswerEvent : public Event
    {
    public:
        DialogAnswerEvent(DialogAnswer answer, Control& button)
            :
            answer{ answer },
            button{ button }
        {
        }
        const DialogAnswer answer;
        Control& button;
        void keepOpen() { m_shouldCloseDialog = false; }
        [[nodiscard]] bool shouldCloseDialog() const { return m_shouldCloseDialog; }
    private:
        bool m_shouldCloseDialog{ true };
    };

    // A short question and a row of answers. See Controls
    export class MessageDialog : public MessageBoxBase
    {
    public:
        MessageDialog(Control& owner, std::wstring_view title, const Text& message,
            MessageIcon = MessageIcon::None);
        MessageDialog(Control& owner, std::wstring_view title, const Text& message,
            const DrawIconFunc& iconPainter);
    public:
        // An answer button was clicked. Call keepOpen() to leave the dialog open. See Controls
        DECLARE_EVENT(DialogAnswerEvent, OnAnswer, onAnswer)
        // A link in the message was followed. See Controls#messagedialog-onlinkclick
        DECLARE_EVENT(LinkClickEvent, OnLinkClick, onLinkClick)
        /// Adds an answer button at the right end of the row.
        Button& addAnswerButton(DialogAnswer, std::wstring_view caption = {});
        /// Shows the question under the owner by default. Returns when the dialog closes.
        OptionalDialogAnswer execute();
        OptionalDialogAnswer executeYesNo(DialogAnswer initial = DialogAnswer::Yes);
        OptionalDialogAnswer executeOk();
        OptionalDialogAnswer executeWithCancel(DialogAnswer affirmative, std::wstring_view caption = {});
    private:
        OptionalDialogAnswer m_selectedAnswer{};
    };

}
