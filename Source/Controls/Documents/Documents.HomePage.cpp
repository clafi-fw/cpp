module ClaFi.Documents.HomePage;

import ClaFi.Documents.BasePage;
import ClaFi.Documents.Browser;
import ClaFi.Documents.Folder;
import ClaFi.Documents.List;
import ClaFi.Documents.Utils;

import ClaFi.Browser.Actions;
import ClaFi.Browser.Control;
import ClaFi.Browser.PageData;

import ClaFi.Icons.DeleteIcon;

import ClaFi.Controls.Button;
import ClaFi.Controls.InPlaceEdit;
import ClaFi.Controls.Base.StackBase;
import ClaFi.Controls.Menu;
import ClaFi.Controls.MessageDialog;
import ClaFi.Controls.SplitButton;
import ClaFi.Controls.StackView;

import ClaFi.StdActions;

import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;

import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::Documents
{
    using namespace Controls;

    void DocumentsHomePageBase::restoreListViewMode()
    {
        m_tiles->setListViewMode(savedListViewMode());
    }

    void DocumentsHomePageBase::selectItemByPagePath(const std::wstring_view value)
    {
        m_tiles->setCurrentFileName(fileNameOfPage(value));
    }

    void DocumentsHomePageBase::rebuildStorageTiles(const std::wstring_view selection)
    {
        m_newButton.invalidateState();
        m_exploreButton.invalidateState();
        if (!m_storageTiles || !m_tiles)
        {
            return;
        }
        if (!selection.empty())
        {
            m_tiles->selectFileNameAfterRebuild(selection);
        }
        m_tiles->rebuild();
    }

    // **The tile the user is on**, which a right click has just moved the current item to, so the
    // browser's Open and Open in new tab are about the tile the menu was raised from as well as
    // about the one the keyboard stands on.
    std::wstring DocumentsHomePageBase::pathToOpen()
    {
        return tilePagePath(m_tiles->currentFileName());
    }

    void DocumentsHomePageBase::connectTiles(IDocumentTiles& tiles)
    {
        m_tiles = &tiles;
        documentsRebuilt();
        StackView& view = tiles.view();
        view.connectEvent([this](DocumentListViewModeChangeEvent& event) {
            const DocumentListViewMode mode = event.sender().listViewMode();
            auto& browser = static_cast<DocumentsBrowserBase&>(tab().browserControl());
            m_viewButton.invalidate();
            browser.saveListViewMode(m_storageTiles != nullptr, mode);
        });
        m_viewButton.onDrawIcon([this](DrawIconEvent& event) {
            drawListViewIcon(event, m_tiles->listViewMode());
        });
        m_viewButton.onDropdown([this](DropdownEvent&) {
            showViewMenu();
        });

        // Answered by the page, not by the button: the toolbar button, the Delete key and a menu
        // item carrying the same action all land here, and the selection they act on is this
        // page's.
        onGetActionState([this](GetActionStateEvent& event) {
            if (&event.action == &StdActions::del)
                event.claim({ .enabled = canDeleteSelectedFiles() });
        });
        onActionClick([this](ActionClickEvent& event) {
            // Under whatever presented the command, so a question about it stands where the user
            // is looking. The Delete key presents nothing, and the toolbar button is where the
            // command lives on this page.
            if (&event.action == &StdActions::del)
                deleteSelectedFiles(event.presenter ? *event.presenter : m_deleteButton);
        });

        m_selectionChanged = view.onSelectionChange([](SelectionChangeEvent&) {
            StdActions::del.invalidateState();
        });
        m_currentItemChanged = view.onCurrentItemChange([this](CurrentItemChangeEvent&) {
            m_propertiesButton.invalidateState();
            m_exploreButton.invalidateState();
            StdActions::del.invalidateState();
        });
        view.connectEvent([this](DocumentsRebuiltEvent&) {
            documentsRebuilt();
        });

        // **A press on the tile opens the document, and the keyboard's press is a press.** Return
        // and Space on the tile the keyboard stands on arrive as an ordinary click, so the mouse's
        // single click and the keyboard's press are one event, and the form is what tells them
        // apart. A modifier makes the press a selection command rather than an activation.
        view.onNestedClick([this](NestedClickEvent& event) {
            DocumentTile* tile = m_tiles->currentTile();
            if (!tile || tile != &event.clickedControl)
                return;
            if (!event.form.isKeyboardClick() || event.modifiers.ctrl || event.modifiers.shift)
                return;
            openDocument(*tile, event.stamp);
        });
        view.onNestedDoubleClick([this](NestedDoubleClickEvent& event) {
            DocumentTile* tile = m_tiles->currentTile();
            if (!tile || tile != &event.clickedControl)
                return;
            // **The gesture is spent here.** A double click that nothing stopped is read by the
            // form as the press it also is, and that press would act on a tile the navigation is
            // about to take down.
            event.stopPropagation();
            openDocument(*tile, event.stamp);
        });
        view.onNestedMiddleClick([this](NestedMiddleClickEvent& event) {
            for (const DocumentTile* tile : m_tiles->tiles())
            {
                if (tile->containsNested(&event.clickedControl, CheckSelf::Yes))
                {
                    event.stopPropagation();
                    openTileInNewTab(*tile);
                    return;
                }
            }
        });
    }

    DocumentListViewMode DocumentsHomePageBase::savedListViewMode() const
    {
        const auto& browser = static_cast<const DocumentsBrowserBase&>(browserControl());
        return browser.savedListViewMode(m_storageTiles != nullptr);
    }

    DocumentEditHandler DocumentsHomePageBase::editHandler()
    {
        return [this](DocumentTile& tile, AcceptEditEvent& event) {
            acceptTileEdit(tile, event);
        };
    }

    DocumentMenuHandler DocumentsHomePageBase::menuHandler()
    {
        return [this](DocumentTile& tile, ContextPopupEvent& event) {
            showTileMenu(tile, event);
        };
    }

    void DocumentsHomePageBase::documentsRebuilt()
    {
        for (DocumentTile* tile : m_tiles->tiles())
            identifyHistoryControl(*tile, std::wstring{ tile->fileName() });
        if (!m_fileNameToRename.empty())
            renameAfterAlign(m_fileNameToRename);
    }

    std::wstring DocumentsHomePageBase::tilePagePath(const std::wstring_view fileName) const
    {
        if (m_storageTiles || primaryStorage())
        {
            return pagePathOfDocument(fileName);
        }
        const auto& browser = static_cast<const DocumentsBrowserBase&>(browserControl());
        return browser.documentPath(storageFolder(), fileName);
    }

    const DocumentTile* DocumentsHomePageBase::availableTile() const
    {
        const DocumentTile* tile = m_tiles ? m_tiles->currentTile() : nullptr;
        return tile && tile->folder().available() ? tile : nullptr;
    }

    DocumentsFolder* DocumentsHomePageBase::selectedStorage() const
    {
        const DocumentTile* tile = availableTile();
        return tile ? tile->storage() : nullptr;
    }

    DocumentsFolder* DocumentsHomePageBase::folderToExplore() const
    {
        return m_storageTiles ? selectedStorage() : &storageFolder();
    }

    void DocumentsHomePageBase::showViewMenu()
    {
        Menu menu{ m_viewButton };
        const DocumentListViewMode current = m_tiles->listViewMode();
        for (const DocumentListViewMode mode : k_documentListViewModes)
        {
            MenuItem& item = menu.add(
                k_buttonIconSize,
                Button::OnDrawIcon{ [mode](DrawIconEvent& event) {
                    drawListViewIcon(event, mode);
                } },
                Text{ listViewModeName(mode) },
                OnClick{ [this, mode](ClickEvent&) {
                    m_tiles->setListViewMode(mode);
                } }
            );
            if (mode == current)
            {
                item.setIndicatorVisibility(IndicatorVisibility::Always);
                item.onGetState([](GetStateEvent& event) {
                    event.state.selected = true;
                    event.stopPropagation();
                });
                menu.focusOnShow(item);
            }
        }
        menu.executeUnder(m_viewButton);
    }

    void DocumentsHomePageBase::openFolder()
    {
        const DocumentsFolder* storage = folderToExplore();
        if (!storage || !storage->available())
        {
            return;
        }

        FilePaths selectedFiles;
        if (!m_storageTiles && m_tiles)
        {
            for (const Control* item : m_tiles->view().selection())
            {
                selectedFiles.push_back(static_cast<const DocumentTile*>(item)->path());
            }
            if (const DocumentTile* tile = availableTile(); selectedFiles.empty() && tile)
            {
                selectedFiles.push_back(tile->path());
            }
        }
        Platform::openFolder(&form(), storage->directory(), selectedFiles);
    }

    void DocumentsHomePageBase::editStorage(DocumentsFolder* storage)
    {
        auto& browser = static_cast<DocumentsBrowserBase&>(tab().browserControl());
        Control& button = storage ? m_propertiesButton : static_cast<Control&>(m_newButton);
        browser.editStorage(button, storage);
    }

    void DocumentsHomePageBase::showProperties()
    {
        const DocumentTile* tile = availableTile();
        if (!tile)
        {
            return;
        }
        if (DocumentsFolder* storage = tile->storage())
        {
            editStorage(storage);
            return;
        }
        auto& browser = static_cast<DocumentsBrowserBase&>(tab().browserControl());
        browser.showDocumentProperties(m_propertiesButton, {
            .storage = tile->folder(),
            .file = tile->path()
        });
    }

    bool DocumentsHomePageBase::canDeleteSelectedFiles() const
    {
        if (m_storageTiles)
        {
            return selectedStorage() != nullptr;
        }
        const auto& selection = m_tiles->view().selection();
        return storageFolder().canWrite() && !selection.empty()
            && std::ranges::all_of(selection, [this](const Control* item) {
                return storageFolder().canWriteFile(static_cast<const DocumentTile*>(item)->path());
            });
    }

    // **Asked for on a tick**, because the rebuild that created the tile is still on the stack: it
    // holds the list this tile is in, and clears it, and the editor runs a message loop of its
    // own. The tile has no layout yet either, so the editor waits for the form to settle by
    // itself - see WithInPlaceEdit::openEditor.
    void DocumentsHomePageBase::renameAfterAlign(const std::wstring_view fileName)
    {
        m_fileNameToRename = fileName;
        m_renameTimer.start(MilliSeconds{ 0u });
    }

    void DocumentsHomePageBase::renamePendingTile()
    {
        // Found again rather than kept as a pointer: another rebuild may have run in between and
        // taken the tile with it.
        DocumentTile* tile = m_tiles->tileByFileName(m_fileNameToRename);
        m_fileNameToRename.clear();
        if (!tile)
            return;
        // **The focus**, not just the current item: the focus is still on the button that made the
        // document, which is where it would go back to when the editor closes.
        tile->setFocus();
        tile->openEditor();
    }

    void DocumentsHomePageBase::acceptTileEdit(DocumentTile& tile, AcceptEditEvent& event)
    {
        const std::wstring newName = storageFolder().renameFile(tile.path(), event);
        if (newName.empty())
            return;
        // **The file is renamed and this tile still says otherwise** until the folder reports, and
        // the watch behind that waits out a quiet period first. The rebuild replaces this tile
        // with one that reads the same.
        tile.text().clear();
        tile.text() << event.text.plainText();
        // A name is as many lines as it needs inside a fixed width, so a new one is a new height.
        tile.invalidateFormAlign();
        // **A rename moves the tile the list remembers.** The file name is the whole of a tile's
        // identity here, so the one to come back to after the rebuild is under the new name.
        m_tiles->selectFileNameAfterRebuild(newName);
    }

    // **The menu names four commands and settles none of them.** Rename is answered by the tile,
    // against the caption that is the file's name; Delete by the page, against the selection;
    // Open and Open in new tab by the browser, against the path this page names for whichever
    // tile is current.
    void DocumentsHomePageBase::showTileMenu(DocumentTile& tile, ContextPopupEvent& event)
    {
        Menu menu{ tile };
        if (!tile.storage())
        {
            menu.addToCommandBar(StdActions::rename);
        }
        menu.addToCommandBar(StdActions::del);
        menu.add(Browser::Actions::Open);
        menu.add(Browser::Actions::OpenInNewTab);
        // The tile has answered, so nothing above it raises a second menu behind this one. Said
        // before the menu runs, because a command is free to take this tile down with it.
        event.stopPropagation();
        menu.execute();
    }

    // **Open is the command, and the browser answers it**, on a wait rather than from inside the
    // press that asked. The tile is the presenter: it is where the command was given.
    void DocumentsHomePageBase::openDocument(Control& presenter, const InputStamp stamp)
    {
        Browser::Actions::Open.invoke(form(), &presenter, stamp);
    }

    void DocumentsHomePageBase::openTileInNewTab(const DocumentTile& tile)
    {
        auto& browser = static_cast<DocumentsBrowserBase&>(tab().browserControl());
        const std::wstring path = tilePagePath(tile.fileName());
        if (path.empty())
        {
            return;
        }
        if (Browser::PageData* page = browser.findPageData(path))
        {
            browser.addTab(*page, {}, Browser::SelectTab::No);
        }
    }

    void DocumentsHomePageBase::createNewFile(const DocumentTemplate* documentTemplate)
    {
        std::error_code error;
        const std::wstring fileName = storageFolder().createFile(documentTemplate, error);
        // The folder may have been made along with the file, and Open folder reads whether it is
        // there.
        m_exploreButton.invalidateState();
        if (fileName.empty())
        {
            Text message{ L"Could not create the document in ", appContext().fileLink(storageFolder().directory()), L"." };
            if (error)
                message << L" " << errorDescription(error);
            ContextMessage::show(m_newButton, std::move(message));
            return;
        }

        // A document that has just been made is unnamed in every sense but the file system's, so
        // standing on it and opening an editor over it is the rest of creating it.
        m_tiles->selectFileNameAfterRebuild(fileName);
        m_fileNameToRename = fileName;
    }

    void DocumentsHomePageBase::showTemplates(DropdownEvent& event)
    {
        Menu menu{ event.button() };
        for (const DocumentTemplate& documentTemplate : folder().templates())
        {
            menu.add(
                Text{ documentTemplate.name },
                OnClick{ [this, &documentTemplate](ClickEvent&) {
                    createNewFile(&documentTemplate);
                } }
                );
        }
        menu.executeUnder(event.button());
    }

    void DocumentsHomePageBase::deleteSelectedFiles(Control& initiator)
    {
        if (m_storageTiles)
        {
            if (DocumentsFolder* storage = selectedStorage())
            {
                auto& browser = static_cast<DocumentsBrowserBase&>(tab().browserControl());
                browser.removeStorage(initiator, *storage);
            }
            return;
        }
        if (!canDeleteSelectedFiles() || !confirmDeleting(initiator))
            return;

        // Taken after the question, so a selection the user kept is left standing as it was.
        m_tiles->selectFileNameAfterRebuild(fileNameAfterDeleting());
        Text failures;
        for (Control* item : m_tiles->view().selection())
        {
            const std::filesystem::path& file = static_cast<DocumentTile*>(item)->path();
            std::error_code error;
            if (!storageFolder().deleteFile(file, error))
            {
                if (!failures.empty())
                    failures << k_endLine;
                failures << L"Could not delete " << appContext().fileLink(file) << L".";
                if (error)
                    failures << L" " << errorDescription(error);
            }
        }
        if (!failures.empty())
            ContextMessage::show(initiator, std::move(failures));
    }

    std::wstring DocumentsHomePageBase::fileNameAfterDeleting()
    {
        std::wstring previous{};
        bool seenSelected = false;
        for (DocumentTile* tile : m_tiles->tiles())
        {
            if (m_tiles->view().selection().contains(tile))
            {
                seenSelected = true;
                continue;
            }
            if (seenSelected)
                return tile->fileName();
            previous = tile->fileName();
        }
        return previous;
    }

    bool DocumentsHomePageBase::confirmDeleting(Control& initiator)
    {
        // The one edited document where there is exactly one, so the question can name it.
        // Cleared by the second, which is where a count is all that can be said.
        const DocumentTile* soleEdited{};
        int selectedCount = 0;
        int editedCount = 0;
        for (Control* item : m_tiles->view().selection())
        {
            const DocumentTile* tile = static_cast<const DocumentTile*>(item);
            ++selectedCount;
            if (!folder().isEdited(tile->path()))
                continue;
            soleEdited = editedCount == 0 ? tile : nullptr;
            ++editedCount;
        }

        // Nothing selected carries any work, so there is nothing to lose and nothing to ask.
        if (editedCount == 0)
            return true;

        // **One question for the whole selection, and it settles all of it.** The first line is
        // what stands to be lost - the one document by its name, several by how many of the
        // selection they are. The second is the question itself.
        // See Documents#documentinquestiontext
        const DocumentKind& kind = folder().kind();
        Text message{};
        if (soleEdited)
        {
            message << appContext().fileLink(soleEdited->path(), soleEdited->stem()) << L" has been edited.";
        }
        else
        {
            const std::wstring subject = std::to_wstring(editedCount)
                .append(L" ")
                .append(kind.nounPlural);
            message << documentInQuestionText(subject)
                << L" of " << selectedCount << L" have been edited.";
        }
        message << k_endLine
            << L"Are you sure you want to permanently delete "
            << (soleEdited ? L"it?" : L"them?");

        MessageDialog dialog{
            initiator,
            std::wstring{ L"Delete " }.append(soleEdited ? kind.noun : kind.nounPlural),
            message,
            Icons::DeleteIcon::drawDocumentDelete
        };
        dialog.add(DialogAnswer::Yes);
        dialog.add(DialogAnswer::No);
        // Dismissed without an answer is no, which is what makes Escape the safe way out of a
        // question about something that cannot be brought back.
        return dialog.execute() == DialogAnswer::Yes;
    }
}
