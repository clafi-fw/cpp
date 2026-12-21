module ClaFi.Controls.HistoryButton;

import ClaFi.Controls.SplitButton;
import ClaFi.Controls.StepsMenu;

import ClaFi.StdActions;

import ClaFi.Core.Foundation;
import ClaFi.Core.Foundation.EditHistory;
import ClaFi.Core.TextEngine.Text;

import ClaFi.StdLib;

namespace ClaFi::Controls
{
    void HistoryButton::dropdown(DropdownEvent& event)
    {
        // The history is the one the face's click would act on: the same walk, from the button.
        const Action& action = actionOf(m_direction);
        const auto [subject, steps] = StdActions::historyTarget(action, event.form, event.button());
        if (!steps)
            return;

        IEditHistory& history = *steps;
        const bool undoing = m_direction == HistoryDirection::Undo;
        const std::size_t depth = undoing ? history.undoDepth() : history.redoDepth();
        // A menu on the owner form would dismiss the editor whose history it shows.
        const bool editing = event.form.activePopup() == &subject->form();
        StepsMenu menu{ editing ? *subject : *event.control, action.text() };
        for (std::size_t i = 0; i != depth; ++i)
        {
            Text step{};
            if (undoing)
                history.writeUndoStep(i, step);
            else
                history.writeRedoStep(i, step);
            menu.addStep(step);
        }

        const std::size_t taken = menu.executeUnder(editing ? *subject : event.button());
        if (taken == 0)
            return;
        if (undoing)
            history.undo(taken);
        else
            history.redo(taken);
    }

    Action& HistoryButton::actionOf(const HistoryDirection direction)
    {
        if (direction == HistoryDirection::Undo)
            return StdActions::undo;
        return StdActions::redo;
    }
}
