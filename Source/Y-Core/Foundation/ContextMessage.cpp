module ClaFi.Core.Foundation;

import :ContextMessage;
import :Control;
import :Form;
import :Tooltip;

import ClaFi.Core.System.UiTypes;
import ClaFi.Core.TextEngine.Text;

import ClaFi.StdLib;

namespace ClaFi
{
    Control* ContextMessage::s_control{ nullptr };
    Text ContextMessage::s_text{};
    ContextMessage::Clock::time_point ContextMessage::s_raisedAt{};

    void ContextMessage::show(Control& about, Text text)
    {
        s_control = &about;
        s_text = std::move(text);
        s_raisedAt = Clock::now();

        // Taken down before it is put up, rather than moved onto the new words: a tooltip already
        // standing about this control was measured and placed from what the control says for
        // itself, and a message is a different answer in a different place. Nothing on this path
        // ends the message being raised - what ends one is the pointer moving on and the user
        // acting, and neither of those is happening inside this call.
        Tooltip::stopAndHide();
        about.form().tooltip().showRightNow(about);
    }

    bool ContextMessage::justRaised()
    {
        return s_control && Clock::now() - s_raisedAt < k_movesIgnoredFor;
    }

    bool ContextMessage::answer(const Control& about, AdjustTooltipEvent& event)
    {
        if (s_control != &about)
            return false;
        event.text << s_text;
        const bool wholeForm = !about.parent();
        event.placement = wholeForm ? FormPlacement::Center : FormPlacement::BottomLeft;
        event.anchorRect = wholeForm ? about.form().geometry() : about.boundsInForm();
        return true;
    }

    void ContextMessage::forget()
    {
        s_control = nullptr;
        s_text.clear();
    }

}
