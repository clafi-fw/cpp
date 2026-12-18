module ClaFi.StdActions;

import ClaFi.StdLib;
import ClaFi.Icons.CopyIcon;
import ClaFi.Icons.CutIcon;
import ClaFi.Icons.DeleteIcon;
import ClaFi.Icons.PasteIcon;
import ClaFi.Icons.RedoIcon;
import ClaFi.Icons.RenameIcon;
import ClaFi.Icons.SaveIcon;
import ClaFi.Icons.SelectAllIcon;
import ClaFi.Icons.UndoIcon;
import ClaFi.Icons.WipeIcon;

import ClaFi.Core.Foundation;
import ClaFi.Core.Foundation.EditHistory;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;

namespace ClaFi::StdActions
{
    // **These are constructed before main**, so nothing built here may touch the platform, the
    // theme or the text engine - none of them exists yet. Text is a string and its runs, and
    // EventComponent connects handlers into a map of its own, so both are safe; anything
    // added to an action below has to answer the same question. An icon is a function pointer
    // until the first paint asks it for a shape, so it answers it too.
    //
    // The virtual key code of a letter is its own uppercase character.
    Action cut{
        Text{ L"Cut" },
        Shortcut{ L'X', { .ctrl = true } },
        Shortcut{ Keys::Delete, { .shift = true } },
        Action::OnDrawIcon{ Icons::CutIcon::draw }
    };
    Action copy{
        Text{ L"Copy" },
        Shortcut{ L'C', { .ctrl = true } },
        Shortcut{ Keys::Insert, { .ctrl = true } },
        Action::OnDrawIcon{ Icons::CopyIcon::draw }
    };
    Action paste{
        Text{ L"Paste" },
        Shortcut{ L'V', { .ctrl = true } },
        Shortcut{ Keys::Insert, { .shift = true } },
        Action::OnDrawIcon{ Icons::PasteIcon::draw }
    };
    // Delete removes what is selected. A control whose Delete key means more than that keeps the
    // key: a text box with nothing selected deletes forward, by a character or by a word, and
    // answers this action for the selection alone.
    Action del{
        Text{ L"Delete" },
        Shortcut{ Keys::Delete },
        Action::OnDrawIcon{ Icons::DeleteIcon::draw }
    };
    Action selectAll{
        Text{ L"Select all" },
        Shortcut{ L'A', { .ctrl = true } },
        Action::OnDrawIcon{ Icons::SelectAllIcon::draw }
    };
    // No shortcut. Every key that would read as Clear is one an application may want for itself,
    // and a key given here is given to every application at once. One that wants it says so:
    //
    //     StdActions::clear.setShortcut({ Keys::Delete, { .alt = true } });
    Action clear{
        Text{ L"Clear" },
        Action::OnDrawIcon{ Icons::WipeIcon::draw }
    };

    HistoryTarget historyTarget(const Action& action, FormBase& form, Control& presenter)
    {
        Control* subject = action.subject(form, &presenter);
        if (!subject)
            return {};

        GetEditHistoryEvent request{};
        subject->emitEvent(request);
        return { subject, request.history };
    }

    ActionList ExpansionActions::items()
    {
        return { &m_expandAll, &m_collapseAll, &m_collapseOthers };
    }

    void ExpansionActions::connect(Control& owner, Handlers handlers)
    {
        owner.onGetActionState([this, expand = std::move(handlers.canExpand),
            collapse = std::move(handlers.canCollapse),
            others = std::move(handlers.canCollapseOthers)](GetActionStateEvent& event) {
            if (&event.action == &m_expandAll)
                event.claim({ .enabled = expand() });
            else if (&event.action == &m_collapseAll)
                event.claim({ .enabled = collapse() });
            else if (&event.action == &m_collapseOthers)
                event.claim({ .enabled = !others || others() });
        });
        owner.onActionClick([this, expand = std::move(handlers.expandAll),
            collapse = std::move(handlers.collapseAll),
            others = std::move(handlers.collapseOthers)](ActionClickEvent& event) {
            if (&event.action == &m_expandAll)
                expand();
            else if (&event.action == &m_collapseAll)
                collapse();
            else if (&event.action == &m_collapseOthers)
                others();
        });
    }

    namespace
    {
        void writeHistoryTooltip(const Action& action, AdjustTooltipEvent& event)
        {
            if (!event.header.caption.empty() || !event.control.enabled())
            {
                return;
            }

            // The subject lookup takes the same mutable presenter as a click.
            Control& presenter = const_cast<Control&>(event.control);
            const IEditHistory* history = historyTarget(action, presenter.form(), presenter).history;
            if (!history)
            {
                return;
            }

            Text step{};
            if (&action == &undo && history->undoDepth() != 0)
            {
                history->writeUndoStep(0, step);
            }
            else if (&action == &redo && history->redoDepth() != 0)
            {
                history->writeRedoStep(0, step);
            }
            if (!step.empty())
            {
                event.header.caption << action.text() << L" " << step;
            }
        }
    }

    Action undo{
        Text{ L"Undo" },
        Shortcut{ L'Z', { .ctrl = true } },
        Action::OnDrawIcon{ Icons::UndoIcon::draw },
        OnEvent{ [](AdjustTooltipEvent& event) {
            writeHistoryTooltip(undo, event);
        } }
    };
    Action redo{
        Text{ L"Redo" },
        Shortcut{ L'Y', { .ctrl = true } },
        Shortcut{ L'Z', { .shift = true, .ctrl = true } },
        Action::OnDrawIcon{ Icons::RedoIcon::draw },
        OnEvent{ [](AdjustTooltipEvent& event) {
            writeHistoryTooltip(redo, event);
        } }
    };

    Action save{
        Text{ L"Save" },
        Shortcut{ L'S', { .ctrl = true } },
        Action::OnDrawIcon{ Icons::SaveIcon::drawSaveIcon }
    };
    // No icon. It is presented beside Save rather than instead of it - the second half of a split
    // button, a line in a menu - and in both places the word is what tells the two apart. A
    // picture differing from Save's only in some corner would be read as the same command.
    Action saveAs{
        Text{ L"Save as" },
        Shortcut{ L'S', { .shift = true, .ctrl = true } }
    };
    // **The key is stated here and answered by the control.** WithInPlaceEdit takes F2 in its own
    // nestedKeyDown, so the press never reaches the shortcut scopes and there is no contest - the
    // same shape a text box's Delete has. It has to be answered there: the subject walk starts at
    // the focused control, and a container holding the focus answers for itself rather than for the
    // item it is on, so a tile inside a StackView is never reached from a shortcut. What the
    // shortcut here buys is the key printed on the menu line.
    Action rename{
        Text{ L"Rename" },
        Shortcut{ Keys::F2 },
        Action::OnDrawIcon{ Icons::RenameIcon::draw }
    };
    // No key and no icon. Every editor spells the key differently, and a key given here is given
    // to every application at once; one that wants a key says so, as it would for clear.
    Action reindent{
        Text{ L"Reindent" }
    };
    constexpr KeyCode k_slashVirtualKey = 0xbf;  // OEM_2 on a US keyboard
    Action toggleComment{
        Text{ L"Toggle comment" },
        Shortcut{ k_slashVirtualKey, { .ctrl = true } }
    };
    // No icon: a search is typed where the subject's page shows one, and the command only takes
    // the user there.
    Action find{
        Text{ L"Find" },
        Shortcut{ L'F', { .ctrl = true } }
    };
    Action findNext{
        Text{ L"Find next" },
        Shortcut{ Keys::F3 }
    };
    Action findPrevious{
        Text{ L"Find previous" },
        Shortcut{ Keys::F3, { .shift = true } }
    };

    void registerAll()
    {
        // The application's scope is one object for the whole process and outlives any single
        // WindowApplicationBase, so a second application starting would otherwise register the same
        // set behind the first one. One registration is all there is.
        static bool registered = false;
        if (registered)
            return;
        registered = true;

        AppActions& actions = AppActions::get();
        actions.add(cut);
        actions.add(copy);
        actions.add(paste);
        actions.add(del);
        actions.add(selectAll);
        // Carries no shortcut, so nothing in the scope can ever match it. Added anyway, so the
        // scope holds the standard set whole and an application that gives it a key needs to do
        // no more than that.
        actions.add(clear);
        actions.add(undo);
        actions.add(redo);
        actions.add(save);
        actions.add(saveAs);
        actions.add(rename);
        actions.add(reindent);
        actions.add(toggleComment);
        actions.add(find);
        actions.add(findNext);
        actions.add(findPrevious);
    }

}
