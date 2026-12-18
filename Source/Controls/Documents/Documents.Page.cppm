export module ClaFi.Documents.Page;

import ClaFi.Documents.BasePage;
import ClaFi.Documents.Folder;
import ClaFi.Documents.Utils;

import ClaFi.Icons.MessageIcons;
import ClaFi.Icons.PropertiesIcon;

import ClaFi.Controls.Button;
import ClaFi.Controls.Divider;
import ClaFi.Controls.HistoryButton;
import ClaFi.Controls.SplitButton;
import ClaFi.Controls.Stack;

import ClaFi.StdActions;

import ClaFi.Core.DomEngine;
import ClaFi.Core.Foundation;
import ClaFi.Core.Foundation.EditHistory;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.UiTypes;

import ClaFi.Core.Context.AppContext;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::Documents
{
    using namespace Controls;

    export [[nodiscard]] Text notSavedText(const AppContext& context,
        const std::filesystem::path& path, const std::error_code& error);

    // One document, edited in place: the file behind the derived page's editor. See Documents
    export class DocumentPage : public DocumentsBasePage
    {
    public:
        template<typename... Args>
        explicit DocumentPage(const CreateParams&, Args&&...);
    public:
        [[nodiscard]] bool hasUnsavedEdits() const override;
        [[nodiscard]] bool saveEdits(Control& initiator) const override;
        // The tab config node the document stands in, where every edit lands and stays until
        // Save - so a tab restored from settings comes back holding what was not saved.
        [[nodiscard]] Dom::DomNodeBase& documentNode() const;
        // The file this page's document stands in.
        [[nodiscard]] std::filesystem::path documentFile() const;
        // Reads the saved document into the node, and answers whether it could.
        [[nodiscard]] bool loadDocument() const;
    protected:
        // Reads the saved side of the comparison behind hasUnsavedEdits into the node: the page's
        // own file, unless the derived page has another. Answers whether it could.
        [[nodiscard]] virtual bool readSavedDocument(Dom::DomNodeBase& into) const;
        // Names what Undo and Redo act on wherever the focus stands.
        void setEditHistory(IEditHistory&);
    protected:
        static constexpr IconSize k_toolButtonIconSize{ 18.0f };
    private:
        void showProperties();
        [[nodiscard]] bool canWriteBack(std::error_code&) const;
        [[nodiscard]] bool canSaveAs() const;
        // Writes the page's work to its own file, and answers whether it got there.
        [[nodiscard]] bool writeDocument(std::error_code&) const;
        // Writes this page's work to a name the user gives, and takes the tab there. The original
        // is left on the disk as it stands, which is what tells this from Save.
        void saveAs(Control& initiator);
        // Asks for a name and writes the work to it, and does no more than that. Answers the file
        // page path it wrote, or nothing where the user would not give one.
        [[nodiscard]] std::wstring saveAsFile(Control& initiator) const;
        // Puts the name the user typed back to them where a file already stands under it, and
        // answers whether they said to write over it.
        [[nodiscard]] bool confirmReplacing(Control& initiator, const std::filesystem::path& file) const;
    private:
        // A mouse press on either Save action leaves the caret in the editor.
        SplitButton& m_saveButton{ toolBar().add<SplitButton>(
            StdActions::save,
            ButtonViewMode::LeftIcon,
            k_toolButtonIconSize,
            NavigationReach::No,
            MouseFocus::Keep
        ) };
        ToolButton& m_propertiesButton{ toolBar().add<ToolButton>(
            k_toolButtonIconSize,
            ButtonViewMode::LeftIcon,
            Button::OnDrawIcon{ Icons::PropertiesIcon::draw },
            MouseFocus::Keep,
            L"Properties"
        ) };
        Divider& m_dividerBeforeHistory{ toolBar().add<Divider>(Padding{ 4.0f }) };
        // The strips list the steps the history holds.
        HistoryButton& m_undoButton{ toolBar().add<HistoryButton>(
            HistoryDirection::Undo,
            ButtonViewMode::IconOnly,
            k_toolButtonIconSize,
            NavigationReach::No,
            MouseFocus::Keep
        ) };
        HistoryButton& m_redoButton{ toolBar().add<HistoryButton>(
            HistoryDirection::Redo,
            ButtonViewMode::IconOnly,
            k_toolButtonIconSize,
            NavigationReach::No,
            MouseFocus::Keep
        ) };
        IEditHistory* m_editHistory{ nullptr }; // what Undo and Redo act on, where named
        // Set by Save as, which has just written this page's work under another name. What stands
        // in the view state differs from this page's own file and always will - and nothing is at
        // risk by it: the work is on the disk, and the tab is on its way to where it went.
        bool m_savedUnderAnotherName{ false };
    };


    //-------------------------------------------------------------------------


    template<typename... Args>
    DocumentPage::DocumentPage(const CreateParams& params, Args&&... args)
        :
        DocumentsBasePage{ params, std::forward<Args>(args)... }
    {
        // The second half of the button **is** Save as: behind the strip the command names itself
        // in the strip's tooltip and runs off one press.
        m_saveButton.dropdownAction(StdActions::saveAs);
        m_propertiesButton.onClick([this](ClickEvent&) {
            showProperties();
        });

        onGetActionState([this](GetActionStateEvent& event) {
            if (&event.action == &StdActions::save)
            {
                event.claim({});
            }
            else if (&event.action == &StdActions::saveAs)
            {
                event.claim({ .enabled = canSaveAs() });
            }
        });

        onActionClick([this](ActionClickEvent& event) {
            const bool isSave = &event.action == &StdActions::save;
            if (!isSave && &event.action != &StdActions::saveAs)
                return;

            // Under whatever showed the command. The strip is half of the button, so the whole
            // button carries a question or a message about either half - which is also where the
            // shortcut, shown by nothing, puts it.
            Control& shownBy = event.presenter && !m_saveButton.containsNested(event.presenter)
                ? *event.presenter
                : m_saveButton;

            std::error_code error;
            if (isSave && canWriteBack(error))
            {
                // A write leaves nothing on screen to say it happened - the page looks exactly as
                // it did - so the command says so itself, beside the button that ran it.
                const std::wstring_view noun = folder().kind().noun;
                ContextMessage::show(shownBy, writeDocument(error)
                    ? Icons::messageText(MessageIcon::Ok, capitalized(noun).append(L" saved"))
                    : notSavedText(appContext(), documentFile(), error));
                return;
            }

            if (error)
            {
                ContextMessage::show(shownBy, notSavedText(appContext(), documentFile(), error));
                return;
            }

            // **Save as says nothing here.** It takes the tab to the file it wrote, and the page it
            // arrives at is the answer: a message hung off this button would be raised about a
            // control the rebuild is about to destroy - see saveAs.
            saveAs(shownBy);
        });

        // A page naming its history answers for Undo and Redo, and its buttons reach it first.
        onGetActionState([this](GetActionStateEvent& event) {
            if (!m_editHistory)
                return;
            if (&event.action == &StdActions::undo)
                event.claim({ .enabled = m_editHistory->undoDepth() != 0 });
            else if (&event.action == &StdActions::redo)
                event.claim({ .enabled = m_editHistory->redoDepth() != 0 });
        });

        onActionClick([this](ActionClickEvent& event) {
            if (!m_editHistory)
                return;
            if (&event.action == &StdActions::undo)
                m_editHistory->undo(1);
            else if (&event.action == &StdActions::redo)
                m_editHistory->redo(1);
        });

        connectEvent([this](GetEditHistoryEvent& event) {
            event.history = m_editHistory;
        });
    }
}
