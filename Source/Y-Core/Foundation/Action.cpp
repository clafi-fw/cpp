module ClaFi.Core.Foundation;

import :Control;
import :Input;
import :Form;

import ClaFi.Core.Context.FormContext;

import ClaFi.Core.TextEngine.Text;

import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;

import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi
{
    Action& appMenuAction()
    {
        // Built on first use, which is a button's constructor. Text is a string and its runs, so
        // nothing here needs the platform or the text engine.
        static Action result{ Text{ L"Application menu" } };
        return result;
    }
    // Shortcut

    bool Shortcut::matches(const KeyDownEvent& event) const
    {
        return !empty()
            && key == event.key
            && modifiers.shift == event.modifiers.shift
            && modifiers.ctrl == event.modifiers.ctrl
            && modifiers.alt == event.modifiers.alt;
    }

    std::wstring Shortcut::text() const
    {
        // Every part is asked of the layout, modifiers included, so the whole line reads the way
        // the keyboard in front of the user is labeled rather than the way this one is.
        const std::wstring name = Platform::keyName(key);
        if (name.empty())
            return {};
        std::wstring result;
        if (modifiers.ctrl)
            result += Platform::keyName(Keys::Ctrl) + L"+";
        if (modifiers.shift)
            result += Platform::keyName(Keys::Shift) + L"+";
        if (modifiers.alt)
            result += Platform::keyName(Keys::Alt) + L"+";
        result += name;
        return result;
    }

    // ActionEventBase

    ActionEventBase::ActionEventBase(const Action& action, Control* control)
        :
        action{ action },
        control{ control }
    {
    }

    // GetActionStateEvent

    void GetActionStateEvent::claim(const ActionState value)
    {
        m_state = value;
        m_claimed = true;
    }

    // ActionClickEvent

    ActionClickEvent::ActionClickEvent(const Action& action, Control* subject, Control* presenter,
        FormBase& form, InputStamp stamp)
        :
        ActionEventBase{ action, subject },
        form{ form },
        presenter{ presenter },
        stamp{ stamp }
    {
    }

    // GetShortcutEvent

    GetShortcutEvent::GetShortcutEvent(const Control& control)
        :
        control{ control }
    {
    }

    namespace
    {
        struct KeepInPlaceEditEvent : Event
        {
            bool keep{};
        };

        // A press on a split button's strip follows the focus policy of the whole button.
        const Control* keepButton(const Control* control)
        {
            while (control && control->mouseFocus() == MouseFocus::Parent)
            {
                control = control->parent();
            }
            return control && control->mouseFocus() == MouseFocus::Keep ? control : nullptr;
        }

        Control* commandEditor(FormBase& form, const Control* presenter)
        {
            FormBase* popup = form.activePopup();
            return popup && keepButton(presenter) ? popup->inPlaceEditor() : nullptr;
        }
    }

    // Action

    Action::~Action()
    {
        for (const Attachment& attachment : m_attachments)
        {
            for (const EventConnection& connection : attachment.connections)
                connection.disconnect();
            if (attachment.holdsWords)
                attachment.control->text().clear();
        }
    }

    void Action::adjustTooltip(AdjustTooltipEvent& event) const
    {
        // Whatever the presenter said of itself wins: an action supplies the body for a presenter
        // with none, and one that spells its own is stating an exception.
        if (!event.text.empty())
        {
            return;
        }
        if (m_tooltipText.empty())
        {
            emitEvent(event);
        }
        else
        {
            event.text << m_tooltipText;
        }
    }

    Shortcut Action::shortcut() const
    {
        if (m_shortcuts.empty())
            return {};
        return m_shortcuts.front();
    }

    void Action::setShortcut(const Shortcut value)
    {
        const bool hadShortcut = !m_shortcuts.empty();
        m_shortcuts.clear();
        if (!value.empty())
            m_shortcuts.push_back(value);
        if (hadShortcut || !value.empty())
        {
            for (const Attachment& attachment : m_attachments)
                attachment.control->invalidateFormAlign();
        }
    }

    void Action::addShortcut(const Shortcut value)
    {
        if (value.empty())
            return;

        if (m_shortcuts.empty())
            setShortcut(value);
        else
            m_shortcuts.push_back(value);
    }

    void Action::setItems(ActionList value)
    {
        m_items = std::move(value);
    }

    Control* Action::subject(FormBase& form, Control* presenter) const
    {
        Control* result = nullptr;
        resolve(form, result, presenter);
        return result;
    }

    ActionState Action::state(FormBase& form, Control* presenter) const
    {
        Control* subject = nullptr;
        return resolve(form, subject, presenter);
    }

    bool Action::invoke(FormBase& form, Control* presenter, InputStamp stamp)
    {
        Control* subject = nullptr;
        if (!resolve(form, subject, presenter).enabled)
            return false;

        Control* editor = commandEditor(form, presenter);
        if (editor && (!subject || &subject->form() != &editor->form()))
        {
            // Accepting the text may rebuild the controls. Stop if the editor refuses or the
            // button goes away, and check availability again before delivering the click.
            ScopedEventConnection gone{ presenter->onDestroy([&presenter](DestroyEvent&) {
                presenter = nullptr;
            }) };
            form.closeActivePopup();
            if (form.activePopup() || !presenter || !resolve(form, subject, presenter).enabled)
            {
                return false;
            }
            if (subject)
            {
                subject->trySetFocus();
            }
        }

        ActionClickEvent event{ *this, subject, presenter, form, stamp };
        if (subject)
            subject->emitEvent(event);
        else
            emitEvent(event);
        return true;
    }

    void Action::attach(RichControl& presenter, const PresenterRole role)
    {
        m_attachments.push_back(Attachment{ .control = &presenter });
        connectPresenter(m_attachments.back(), role);
    }

    // The words go with the action, so a presenter handed to another action next takes that
    // one's.
    void Action::detach(const Control& presenter)
    {
        const auto it = findAttachment(presenter);
        if (it == m_attachments.end())
            return;
        for (const EventConnection& connection : it->connections)
            connection.disconnect();
        if (it->holdsWords)
            it->control->text().clear();
        m_attachments.erase(it);
    }

    bool Action::keepsInPlaceEdit(const Control& control)
    {
        const Control* button = keepButton(&control);
        if (!button)
        {
            return false;
        }
        KeepInPlaceEditEvent event{};
        button->emitEvent(event);
        return event.keep;
    }

    Control* Action::presenterIn(const FormBase& form) const
    {
        for (const Attachment& attachment : m_attachments)
        {
            if (&attachment.control->form() == &form)
                return attachment.control;
        }
        return nullptr;
    }

    void Action::invalidateState()
    {
        const bool dynamicTooltip = hasEventListeners<AdjustTooltipEvent>();
        for (const Attachment& attachment : m_attachments)
        {
            attachment.control->invalidateState();
            if (dynamicTooltip)
            {
                attachment.control->invalidateTooltip();
            }
        }
    }

    void Action::invalidateAll(const std::initializer_list<std::reference_wrapper<Action>> actions)
    {
        for (Action& action : actions)
            action.invalidateState();
    }

    void Action::invalidate() const
    {
        for (const Attachment& attachment : m_attachments)
            attachment.control->invalidate();
    }

    void Action::invalidateText()
    {
        for (const Attachment& attachment : m_attachments)
        {
            if (!attachment.holdsWords)
                continue;
            attachment.control->text() = m_text;
            attachment.control->invalidateFormAlign();
        }
    }

    ActionState Action::resolve(FormBase& form, Control*& subject, Control* presenter) const
    {
        subject = nullptr;

        const EntryControls entries = entryControls(form, presenter);
        for (std::size_t index = 0; index != entries.size(); ++index)
        {
            Control* entry = entries[index];
            if (!entry)
                continue;
            // Two entries naming one control is ordinary - a form whose focus is on its current
            // item does - and walking it twice would only ask the same controls again.
            const auto walked = entries.begin() + index;
            if (std::find(entries.begin(), walked, entry) != walked)
                continue;

            for (Control* control = entry; control; control = control->parent())
            {
                // Stepping over a control that answers nothing costs a pointer chase, so a form
                // of ordinary controls is walked without an event being built at all.
                if (!control->hasEventListeners<GetActionStateEvent>())
                    continue;
                GetActionStateEvent event{ *this, control };
                control->emitEvent(event);
                if (!event.claimed())
                    continue;
                subject = control;
                return event.state();
            }
        }

        if (hasEventListeners<GetActionStateEvent>())
        {
            GetActionStateEvent event{ *this, nullptr };
            emitEvent(event);
            if (event.claimed())
                return event.state();
        }

        // Nothing claimed, and the action has no opinion of its own. It is available if there
        // is anything at all to run or open: an action that carries its work or a list of
        // commands, and says nothing about when, is available whenever nothing else answers.
        return { .enabled = hasEventListeners<ActionClickEvent>() || opensList() };
    }

    Action::EntryControls Action::entryControls(FormBase& form, Control* presenter)
    {
        // A Keep button asks the editor first, even when the editor disables the command.
        // Falling through on a disabled Delete would remove the item whose text is being edited.
        Control* editor = commandEditor(form, presenter);

        // A page can answer for its own toolbar before the focus has ever been on that page.
        // When the presenter has no answer, follow the focus just as a shortcut would. While
        // the editor has the focus, its target supplies that path through the owner form.
        Control* focused = editor ? form.activePopup()->popupTarget() : Input::focusDelegate();
        if (focused && &focused->form() != &form)
        {
            focused = nullptr;
        }

        // A menu takes the focus, so ask what it opened on too, through any enclosing menus.
        // The root's focus delegate is the last, for a form that is neither: the focus is in
        // another window, and this is what this one was last in.
        EntryControls entries{ editor, presenter, focused };
        std::size_t count = 3;
        for (FormBase* at = &form; at && count + 1 < entries.size(); at = at->popupTargetForm())
        {
            if (Control* target = at->popupTarget())
                entries[count++] = target;
        }
        entries[count] = form.rootFocusDelegate();
        return entries;
    }

    void Action::connectPresenter(Attachment& attachment, const PresenterRole role)
    {
        RichControl& presenter = *attachment.control;
        Control* control = attachment.control;
        ConnectionCollection& connections = attachment.connections;
        connections.reserve(k_presenterChannels);

        if (presenter.parent() && keepButton(control))
        {
            attachment.actionTargetChange = presenter.form().connectEvent<ActionTargetChangeEvent>(
                [control](ActionTargetChangeEvent&) {
                    control->invalidateState();
                    control->invalidateTooltip();
                });
        }

        // The control's own text wins. An action supplies the words for a presenter that has
        // none of its own, written here and again by invalidateText, and a presenter that
        // spells its own text is stating an exception.
        if (presenter.text().empty())
        {
            presenter.text() = m_text;
            attachment.holdsWords = true;
        }

        // **Every presenter is asked, and the role decides what its answer means.** The action
        // states the body; the caption and key are the presenter's own - see
        // Action::adjustTooltip and Control-Foundation#action-tooltip.
        connections.push_back(presenter.onAdjustTooltip([this](AdjustTooltipEvent& event) {
            adjustTooltip(event);
        }));

        connections.push_back(presenter.onDrawIcon([this](DrawIconEvent& event) {
            emitEvent(event);
        }));

        // A Display presenter is shown the command and does not deliver it. Its press belongs to
        // whatever routes it - a strip's goes to the button it is part of - and connecting here
        // as well would run the command twice off one press. An Opener's press opens the
        // command's list, which the presenter does for itself.
        // Only a button that delivers a command defers outside dismissal until the click.
        if (role == PresenterRole::Button)
        {
            connections.push_back(presenter.connectEvent([](KeepInPlaceEditEvent& event) {
                event.keep = true;
            }));
        }
        const bool delivers = role == PresenterRole::Button || role == PresenterRole::Line;
        if (delivers)
            connections.push_back(presenter.onClick([this, control](ClickEvent& event) {
                // Answered from the presenter, so the click acts on whatever its own state said
                // it would. Resolved from the focus alone the two can differ: pressing a
                // presenter takes the focus, so the click would ask a question the state was
                // never asked.
                invoke(event.form, control, event.stamp);
            }));

        // The presenter is captured rather than read off the event, which carries it as a
        // const reference. It is the same control either way, and this side already holds it.
        connections.push_back(presenter.onGetState([this, control, role](GetStateEvent& event) {
            // Asked here rather than in attach, because attach runs from the presenter's own
            // constructor: isInteractive() answers for Control while the derived part is still
            // on its way up, and a control that hard-codes its answers - a Grid Row does - never
            // puts them in the property pack either. A state query is the earliest moment the
            // answer is the control's own, and it comes before the first paint.
            if (role != PresenterRole::Display && !control->isInteractive())
                noReach("An action was attached to a control that never delivers a click");
            event.state = state(control->form(), control);
        }));

        connections.push_back(presenter.onGetShortcut([this](GetShortcutEvent& event) {
            event.shortcut = shortcut();
        }));

        connections.push_back(presenter.onDestroy([this](DestroyEvent& event) {
            dropAttachment(event.control);
        }));
    }

    // Trailing return type on purpose: AttachmentCollection is private, and a return type
    // written ahead of the declarator-id is looked up before this definition is inside the
    // class.
    auto Action::findAttachment(const Control& presenter) -> AttachmentCollection::iterator
    {
        return std::ranges::find(m_attachments, &presenter,
            [](const Attachment& attachment) -> const Control* { return attachment.control; });
    }

    void Action::dropAttachment(const Control& presenter)
    {
        const auto it = findAttachment(presenter);
        if (it != m_attachments.end())
            m_attachments.erase(it);
    }

    // Actions

    void Actions::add(Action& action)
    {
        m_actions.push_back(&action);
    }

    void Actions::remove(const Action& action)
    {
        std::erase(m_actions, &action);
        std::erase_if(m_owned, [&action](const std::unique_ptr<Action>& owned) {
            return owned.get() == &action;
        });
    }

    bool Actions::runShortcut(const KeyDownEvent& event, FormBase& form) const
    {
        const auto pressed = [&event](const Shortcut& shortcut){
            return shortcut.matches(event);
        };
        for (Action* action : m_actions)
        {
            if (!std::ranges::any_of(action->shortcuts(), pressed))
                continue;
            if (action->invoke(form, nullptr, event.stamp))
                return true;
        }
        return false;
    }

    // AppActions

    void AppActions::Group::registerOnce(const std::initializer_list<std::reference_wrapper<Action>> actions)
    {
        if (m_registered)
            return;

        m_registered = true;
        AppActions& registry = AppActions::get();
        for (Action& action : actions)
            registry.add(action);
    }

    AppActions& AppActions::get()
    {
        // Built on first use, so nothing depends on the order the statics of a translation unit
        // are initialized in.
        static AppActions result{};
        return result;
    }

}
