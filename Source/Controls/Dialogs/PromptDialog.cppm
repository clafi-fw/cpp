module;
#include "../Y-Core/System/EventBindings.h"

export module ClaFi.Controls.PromptDialog;

export import ClaFi.Controls.Base.MessageBoxBase;

import ClaFi.Controls.Button;
import ClaFi.Controls.InPlaceEdit;

import ClaFi.Core.Foundation;

import ClaFi.Core.Context.FormContext;

import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.TextEngine.Types;

import ClaFi.StdLib;

namespace ClaFi::Controls
{
    // A question with one line of text for its answer, dropped under its control. See Controls
    export class PromptDialog : public MessageBoxBase
    {
    public:
        PromptDialog(Control& owner, std::wstring_view title, std::wstring_view value,
            MessageIcon = MessageIcon::None);
        PromptDialog(Control& owner, std::wstring_view title, std::wstring_view value,
            const DrawIconFunc& iconPainter);
    public:
        // The text the user is committing, and the sink's answer to it. See Controls
        DECLARE_EVENT(AcceptEditEvent, OnAccept, onAccept)
        /// The value that was given. Read after execute() has answered true.
        [[nodiscard]] std::wstring text() const;
        /// Drops the question under the control it was raised from and runs it. Answers whether a
        /// value was accepted; a dialog dismissed any other way answers false, which is the
        /// canceling answer.
        bool execute();
    protected:
        [[nodiscard]] Button& acceptButton() { return m_acceptButton; }
        void nestedKeyDown(KeyDownEvent&) override;
    private:
        // Returns true if the handler accepts the text. The sender is the button or text box.
        [[nodiscard]] bool trySubmitText(Control& askedBy);
        Button& addDialogButtons();
    private:
        Button& m_acceptButton;
        bool m_accepted{ false };
    };

}
